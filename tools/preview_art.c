/* Desktop-only rasterizer for the original A.L.F. preview illustrations. */
#include <stdio.h>
#include <stdlib.h>
#include "model.h"
#include "preview_format.h"

static unsigned char pixels[ART_HEIGHT][ART_WIDTH];

static void pixel_box(int x, int y, int width, int height, int color)
{
    int column, row;
    if (x < 0 || y < 0 || width < 1 || height < 1 || x + width > ART_WIDTH
        || y + height > ART_HEIGHT || color < 0 || color >= (1 << DEPTH)) {
        fputs("illustration pixel bounds exceeded\n", stderr);
        exit(1);
    }
    for (row = y; row < y + height; row++) {
        for (column = x; column < x + width; column++) pixels[row][column] = color;
    }
}

static void line(int x0, int y0, int x1, int y1, int color)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0);
    int step_x = x0 < x1 ? 1 : -1, step_y = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        int twice_error = 2 * error;
        pixel_box(x0, y0, 1, 1, color);
        if (x0 == x1 && y0 == y1) return;
        if (twice_error >= dy) { error += dy; x0 += step_x; }
        if (twice_error <= dx) { error += dx; y0 += step_y; }
    }
}

#include "preview_art.inc"

int main(void)
{
    unsigned char game;
    if (printf("%u %u\n", (unsigned int)TILE_BYTES, (unsigned int)ALF_GAME_COUNT) < 0) return 1;
    for (game = 0; game < ALF_GAME_COUNT; game++) {
        unsigned char bitmap[TILE_BYTES] = {0};
        int x, y, plane;
        art(game);
        for (plane = 0; plane < DEPTH; plane++) {
            for (y = 0; y < ART_HEIGHT; y++) {
                for (x = 0; x < ART_WIDTH; x++) {
                    if (pixels[y][x] & (1 << plane))
                        bitmap[plane * TILE_PLANE_BYTES + y * ART_STRIDE + x / 8] |= 128 >> (x & 7);
                }
            }
        }
        if (fwrite(bitmap, 1, sizeof(bitmap), stdout) != sizeof(bitmap)) return 1;
    }
    return fflush(stdout) == EOF;
}
