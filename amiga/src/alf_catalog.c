/* Bounded ALF3 text parser, independent of Amiga OS and FAT transport.
 * Complete input lines are parsed in place; only split lines use the bounded
 * scratch buffer. No pointer into input survives feed(), and no heap is used.
 * The table classes are ASCII, independent of locale or signed-char rules.
 */
#include "alf_catalog.h"
#include "alf_adf.h"

/* Speed only this translation unit: the 68000 byte/field loops are hot.
 * Hardware/IRQ/wait code retains the global -Os setting. The extra code and
 * 512-byte lookup tables remain subject to the normal HUNK/memory checks. */
#if defined(__m68k__) && defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("O2")
#endif

enum { PRINTABLE = 1, SHORT_NAME = 2, GENRE = 4, DIGIT = 8 };
const uint8_t alf_catalog_character_flags[256] = {
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    5,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    11,11,11,11,11,11,11,11,11,11,1,1,1,1,1,1,
    1,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
    7,7,7,7,7,7,7,7,7,7,7,1,1,1,1,3,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
};
const uint8_t alf_catalog_hex_digits[256] = {
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    0,1,2,3,4,5,6,7,8,9,255,255,255,255,255,255,
    255,10,11,12,13,14,15,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,10,11,12,13,14,15,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
    255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,
};

#ifdef ALF_CATALOG_68000
/* Internal stack interfaces use full-width scalar arguments. Bounds and
 * terminator checks remain in each helper; no input pointer is retained. */
extern int alf_catalog_field_68000(const char **cursor, const char *end, char *out, uint32_t shape);
extern int alf_catalog_decimal_68000(const char **cursor, const char *end, uint32_t maximum, unsigned int *out);
extern int alf_catalog_crc_68000(const char *text, uint32_t *out);
extern const uint8_t *alf_catalog_find_lf_68000(const uint8_t *bytes, uint32_t length);
#endif
static int take_field(const char **cursor, const char *end, char *out,
                       unsigned int maximum, unsigned int mask, unsigned int separator)
{
#ifdef ALF_CATALOG_68000
    return alf_catalog_field_68000(cursor, end, out, (maximum << 16) | (mask << 8) | separator);
#else
    const char *p = *cursor;
    unsigned int length = 0;
    while (p != end) {
        uint8_t ch = (uint8_t)*p++;
        if (ch == separator) {
            out[length] = 0; *cursor = p; return (int)length;
        }
        if (length == maximum || !(alf_catalog_character_flags[ch] & mask)) return -1;
        out[length++] = (char)ch;
    }
    return -1;
#endif
}
static int take_decimal(const char **cursor, const char *end, unsigned int maximum,
                          unsigned int *out)
{
#ifdef ALF_CATALOG_68000
    return alf_catalog_decimal_68000(cursor, end, maximum, out);
#else
    const char *p = *cursor;
    unsigned int value = 0, digits = 0;
    while (p != end) {
        uint8_t ch = (uint8_t)*p++;
        if (ch == '|') {
            if (!digits) return 0;
            *out = value; *cursor = p; return 1;
        }
        unsigned int digit = (uint8_t)(ch - '0');
        if (digit > 9) return 0;
        value = value * 10 + digit;
        if (value > maximum) return 0;
        digits = 1;
    }
    return 0;
#endif
}
static int take_crc(const char **cursor, const char *end, uint32_t *out)
{
    const char *text = *cursor;
    if (end - text < 9) return 0;
#ifdef ALF_CATALOG_68000
    if (!alf_catalog_crc_68000(text, out)) return 0;
#else
    uint32_t value = 0;
    for (unsigned int i = 0; i < 8; i++) {
        unsigned int digit = alf_catalog_hex_digits[(uint8_t)text[i]];
        if (digit == 255) return 0;
        value = (value << 4) | digit;
    }
    if (text[8] != '|') return 0;
    *out = value;
#endif
    *cursor = text + 9;
    return 1;
}
static int read_line(const char *line, size_t size, struct alf_catalog_game *game)
{
    const char *p = line, *end = line + size;
    unsigned int disks, sector;
    int base, genre, year;
    /* Consume each field once: copy and character validation share one pass.
     * Numeric bounds prevent overflow even with arbitrarily many leading
     * zeroes. This keeps the exact ALF3 grammar and 128-byte line limit. */
    if (take_field(&p, end, game->title, 23, PRINTABLE, '|') < 1
        || take_field(&p, end, game->folder, 8, SHORT_NAME, '|') < 0) return 0;
    base = take_field(&p, end, game->image, 8, SHORT_NAME, '.');
    if (base < 1 || end - p < 4 || p[0] != 'A' || p[1] != 'D' || p[2] != 'F' || p[3] != '|') return 0;
    p += 4;
    game->image[base] = '.';
    game->image[base+1] = 'A'; game->image[base+2] = 'D'; game->image[base+3] = 'F';
    game->image[base+4] = 0;
    if (!take_decimal(&p, end, 99, &disks) || !disks
        || !take_crc(&p, end, &game->crc)
        || !take_decimal(&p, end, ALF_ADF_SECTORS - 1, &sector)
        || sector < ALF_ADF_CYLINDER_SECTORS
        || !take_crc(&p, end, &game->sample_crc)) return 0;
    genre = take_field(&p, end, game->genre, 9, GENRE, '|');
    if (genre < 1) return 0;
    year = take_field(&p, end, game->year, 4, DIGIT, '|');
    if ((year != 0 && year != 4) || end - p != 1 || (*p != '0' && *p != '1')) return 0;
    game->disks = disks;
    game->sample_sector = sector;
    game->favourite = *p - '0';
    game->category = 0;
    if (genre == 6) {
        const char *g = game->genre;
        if (g[0]=='A' && g[1]=='C' && g[2]=='T' && g[3]=='I' && g[4]=='O' && g[5]=='N')
            game->category = 1;
        else if (g[0]=='R' && g[1]=='A' && g[2]=='C' && g[3]=='I' && g[4]=='N' && g[5]=='G')
            game->category = 2;
    }
    if (!year) { game->year[0] = '-'; game->year[1] = 0; }
    return 1;
}
void alf_catalog_begin(struct alf_catalog_parser *parser, struct alf_catalog_game *games, size_t capacity)
{
    parser->games = games;
    parser->capacity = capacity;
    parser->count = parser->used = 0;
    parser->header = parser->failed = 0;
}
static int consume_line(struct alf_catalog_parser *parser, const char *line, size_t size)
{
    if (size && line[size - 1] == '\r') size--;
    if (!parser->header) {
        if (size != 4 || line[0] != 'A' || line[1] != 'L'
            || line[2] != 'F' || line[3] != '3') return -1;
        parser->header = 1;
    } else if (size) {
        if (parser->count == parser->capacity
            || !read_line(line, size, &parser->games[parser->count])) return -1;
        parser->count++;
    }
    parser->used = 0;
    return 0;
}
int alf_catalog_feed(void *context, const uint8_t *bytes, size_t length)
{
    struct alf_catalog_parser *parser = context;
    if (parser->failed) return -1;
    while (length) {
        const uint8_t *start = bytes;
#ifdef ALF_CATALOG_68000
        bytes = alf_catalog_find_lf_68000(bytes, (uint32_t)length);
        length -= (size_t)(bytes - start);
#else
        while (length && *bytes != '\n') { bytes++; length--; }
#endif
        size_t span = (size_t)(bytes - start), size = parser->used + span;
        const char *line = (const char *)start;
        if (span > sizeof(parser->line) - parser->used) goto invalid;
        if (parser->used || !length) {
            /* Preserve a partial line exactly once per input chunk. The
             * common complete-line path neither copies bytes nor updates
             * parser->used for every character. A length-128 line remains
             * valid until an extra byte arrives, matching the old contract. */
            for (size_t i = 0; i < span; i++) parser->line[parser->used + i] = (char)start[i];
            line = parser->line;
        }
        if (!length) { parser->used = size; return 0; }
        if (consume_line(parser, line, size)) goto invalid;
        bytes++; length--; /* consume LF, including an empty trailing line */
    }
    return 0;
invalid:
    parser->failed = 1;
    return -1;
}
int alf_catalog_finish(struct alf_catalog_parser *parser)
{
    /* Header requires LF; the final game record may omit one. */
    if (parser->failed || !parser->header) return -1;
    if (parser->used && consume_line(parser, parser->line, parser->used)) {
        parser->failed = 1; return -1;
    }
    return parser->count ? (int)parser->count : -1;
}
int alf_catalog_parse(const char *text, size_t length, struct alf_catalog_game *games, size_t capacity)
{
    struct alf_catalog_parser parser;
    alf_catalog_begin(&parser, games, capacity);
    if (length > ALF_CATALOG_BYTES || alf_catalog_feed(&parser, (const uint8_t *)text, length)) return -1;
    return alf_catalog_finish(&parser);
}
#if defined(__m68k__) && defined(__GNUC__)
#pragma GCC pop_options
#endif
