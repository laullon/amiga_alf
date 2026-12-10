/* Frozen ALF3 parser from 35a5d2e, test oracle only (GPL-3.0-only).
 * Keep independent of subsequent production parser optimizations. */
#define alf_catalog_begin alf_reference_catalog_begin
#define alf_catalog_feed alf_reference_catalog_feed
#define alf_catalog_finish alf_reference_catalog_finish
#define alf_catalog_parse alf_reference_catalog_parse
/* Bounded ALF3 text parser, independent of Amiga OS and FAT transport.
 * Copy fields into caller-owned records; never retain pointers into input. */
#include "alf_catalog.h"
#include "alf_adf.h"

static int short_name(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static int read_crc(const char *text, uint32_t *out)
{
    size_t i;
    uint32_t crc = 0;
    for (i = 0; i < 8; i++) {
        char ch = text[i];
        unsigned int digit;
        if (ch >= '0' && ch <= '9')
            digit = ch - '0';
        else if (ch >= 'a' && ch <= 'f')
            digit = ch - 'a' + 10;
        else if (ch >= 'A' && ch <= 'F')
            digit = ch - 'A' + 10;
        else
            return 0;
        crc = (crc << 4) | digit;
    }
    *out = crc;
    return 1;
}

static int read_line(const char *line, size_t size, struct alf_catalog_game *game)
{
    size_t i = 0, n = 0;
    unsigned int disks = 0, sector = 0;

    while (i < size && line[i] != '|') {
        unsigned char ch = line[i++];
        if (ch < 32 || ch > 126 || n >= sizeof(game->title) - 1)
            return 0;
        game->title[n++] = ch;
    }
    if (!n || i == size)
        return 0;
    game->title[n] = 0;

    i++;
    n = 0;
    while (i < size && line[i] != '|') {
        if (!short_name(line[i]) || n >= sizeof(game->folder) - 1)
            return 0;
        game->folder[n++] = line[i++];
    }
    if (i == size)
        return 0;
    game->folder[n] = 0;

    i++;
    n = 0;
    while (i < size && short_name(line[i]) && n < 8)
        game->image[n++] = line[i++];
    if (!n || size - i < 5 || line[i] != '.' || line[i+1] != 'A'
        || line[i+2] != 'D' || line[i+3] != 'F' || line[i+4] != '|')
        return 0;
    game->image[n++] = '.';
    game->image[n++] = 'A';
    game->image[n++] = 'D';
    game->image[n++] = 'F';
    game->image[n] = 0;

    i += 5;
    while (i < size && line[i] >= '0' && line[i] <= '9') {
        disks = disks * 10 + (line[i++] - '0');
        if (disks > 99)
            return 0;
    }
    if (!disks || size - i < 9 || line[i++] != '|' || !read_crc(line + i, &game->crc))
        return 0;
    i += 8;
    if (i == size || line[i++] != '|')
        return 0;
    while (i < size && line[i] >= '0' && line[i] <= '9') {
        sector = sector * 10 + (line[i++] - '0');
        if (sector >= ALF_ADF_SECTORS)
            return 0;
    }
    if (sector < ALF_ADF_CYLINDER_SECTORS || size - i < 9 || line[i++] != '|'
        || !read_crc(line + i, &game->sample_crc))
        return 0;
    i += 8;
    game->sample_sector = sector;

    game->category = game->favourite = 0;
    if (i == size || line[i++] != '|') return 0;
    n = 0;
    while (i < size && line[i] != '|') {
        char ch = line[i++];
        if (!((ch >= 'A' && ch <= 'Z') || ch == ' ') || n >= sizeof(game->genre)-1)
            return 0;
        game->genre[n++] = ch;
    }
    if (!n || i == size) return 0;
    game->genre[n] = 0;
    /* Only the two named tabs filter genres; all other genres remain in ALL. */
    if (n == 6 && game->genre[0]=='A' && game->genre[1]=='C' && game->genre[2]=='T'
        && game->genre[3]=='I' && game->genre[4]=='O' && game->genre[5]=='N')
        game->category = 1;
    if (n == 6 && game->genre[0]=='R' && game->genre[1]=='A' && game->genre[2]=='C'
        && game->genre[3]=='I' && game->genre[4]=='N' && game->genre[5]=='G')
        game->category = 2;
    i++;
    n = 0;
    while (i < size && line[i] != '|') {
        char ch = line[i++];
        if ((ch < '0' || ch > '9') || n >= 4) return 0;
        game->year[n++] = ch;
    }
    if (n != 0 && n != 4) return 0;
    game->year[n] = 0;
    if (!n) { game->year[0] = '-'; game->year[1] = 0; }
    if (size - i != 2 || line[i++] != '|' || (line[i] != '0' && line[i] != '1'))
        return 0;
    game->favourite = line[i++] - '0';

    if (i != size)
        return 0;
    game->disks = disks;
    return 1;
}

void alf_catalog_begin(struct alf_catalog_parser *parser, struct alf_catalog_game *games, size_t capacity)
{
    parser->games = games;
    parser->capacity = capacity;
    parser->count = parser->used = 0;
    parser->header = parser->failed = 0;
}

static int consume_line(struct alf_catalog_parser *parser)
{
    size_t size = parser->used;
    if (size && parser->line[size - 1] == '\r') size--;
    if (!parser->header) {
        if (size != 4 || parser->line[0] != 'A' || parser->line[1] != 'L'
            || parser->line[2] != 'F' || parser->line[3] != '3') return -1;
        parser->header = 1;
    } else if (size) {
        if (parser->count == parser->capacity
            || !read_line(parser->line, size, &parser->games[parser->count])) return -1;
        parser->count++;
    }
    parser->used = 0;
    return 0;
}

int alf_catalog_feed(void *context, const uint8_t *bytes, size_t length)
{
    struct alf_catalog_parser *parser = context;
    size_t i;
    if (parser->failed) return -1;
    for (i = 0; i < length; i++) {
        if (bytes[i] == '\n') {
            if (consume_line(parser)) { parser->failed = 1; return -1; }
        } else {
            if (parser->used == sizeof(parser->line)) { parser->failed = 1; return -1; }
            parser->line[parser->used++] = (char)bytes[i];
        }
    }
    return 0;
}

int alf_catalog_finish(struct alf_catalog_parser *parser)
{
    /* The header must have a newline; the final game record may omit one. */
    if (parser->failed || !parser->header) return -1;
    if (parser->used && consume_line(parser)) { parser->failed = 1; return -1; }
    return parser->count ? (int)parser->count : -1;
}

int alf_catalog_parse(const char *text, size_t length, struct alf_catalog_game *games, size_t capacity)
{
    struct alf_catalog_parser parser;
    alf_catalog_begin(&parser, games, capacity);
    if (length > ALF_CATALOG_BYTES || alf_catalog_feed(&parser, (const uint8_t *)text, length)) return -1;
    return alf_catalog_finish(&parser);
}
