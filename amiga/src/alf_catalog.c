#include "alf_catalog.h"

static int short_name(char ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static int read_line(const char *line, size_t size, struct alf_catalog_game *game)
{
    size_t i = 0, n = 0;
    unsigned int disks = 0;
    uint32_t crc = 0;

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
    if (!disks || size - i != 9 || line[i++] != '|')
        return 0;
    while (i < size) {
        char ch = line[i++];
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
    game->disks = disks;
    game->crc = crc;
    return 1;
}

int alf_catalog_parse(const char *text, size_t length, struct alf_catalog_game *games, size_t capacity)
{
    size_t i = 4, count = 0;
    if (length < 5 || text[0] != 'A' || text[1] != 'L' || text[2] != 'F' || text[3] != '1')
        return -1;
    if (text[i] == '\r')
        i++;
    if (i == length || text[i++] != '\n')
        return -1;

    while (i < length) {
        size_t start = i, end;
        while (i < length && text[i] != '\n')
            i++;
        end = i;
        if (end > start && text[end-1] == '\r')
            end--;
        if (end > start) {
            if (count == capacity || !read_line(text + start, end - start, &games[count]))
                return -1;
            count++;
        }
        if (i < length)
            i++;
    }
    return count ? (int)count : -1;
}
