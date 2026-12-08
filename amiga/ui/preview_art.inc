/* Original A.L.F. illustrations rendered into bitplanes by tools/preview_art.c. */
static void sky(unsigned int game)
{
    int i;
    pixel_box(0, 0, ART_WIDTH, ART_HEIGHT, SKY);
    pixel_box(0, 0, ART_WIDTH, 19, INK);
    pixel_box(0, 19, ART_WIDTH, 2, PANEL);
    for (i = 0; i < 29; i++) {
        int x = 2 + (i * 43 + game * 17) % 115;
        int y = 2 + (i * 23 + game * 3) % 46;
        pixel_box(x, y, 1, 1, i % 4 ? BLUE : WHITE);
    }
}
static void planet(int cx, int cy)
{
    int row;
    static const unsigned char half_width[] = {4,6,8,9,10,10,11,11,11,11,11,11,10,10,9,8,6,4};
    for (row = 0; row < (int)sizeof(half_width); row++) {
        int half = half_width[row];
        pixel_box(cx - half, cy + row, 2 * half, 1, row < 7 ? GOLD : row < 13 ? CORAL : PLUM);
    }
    line(cx - 16, cy + 14, cx + 17, cy + 5, ROSE);
    line(cx - 13, cy + 16, cx + 15, cy + 8, PLUM);
}
static void terrain(int baseline, int shift, int color)
{
    int x;
    for (x = 0; x < ART_WIDTH; x++) {
        int hill = (x + shift) % 48;
        if (hill > 24) hill = 48 - hill;
        pixel_box(x, baseline - hill / 2, 1, ART_HEIGHT - baseline + hill / 2, color);
    }
}
static void space_scene(unsigned char game)
{
    static const unsigned char ship[] = {0x18,0x3c,0x3c,0x7e,0xff,0xff,0x66,0x24};
    int x, y;
    sky(game);
    planet(86 - game * 3, 11);
    terrain(61, 8 + game * 7, PLUM);
    terrain(68, 34 + game, RIDGE);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            if (ship[y] & (128 >> x))
                pixel_box(36 + 2 * x, 30 + 2 * y, 2, 2, y < 4 ? WHITE : MINT);
        }
    }
    pixel_box(42, 37, 4, 4, SLATE);
    pixel_box(44, 46, 2, 9, CORAL);
    pixel_box(44, 46, 2, 4, GOLD);
}
static void racing_scene(unsigned char game)
{
    int y, horizon = 31, center = game == 1 ? 61 : 54;
    sky(game);
    planet(game == 1 ? 94 : 23, 8);
    terrain(48, 16, PLUM);
    for (y = horizon; y < ART_HEIGHT; y++) {
        int d = y - horizon;
        int edge = 2 + d;
        int mid = center + d / 7;
        if (y >= 49) pixel_box(0, y, ART_WIDTH, 1, (y & 4) ? PANEL : RIDGE);
        pixel_box(mid - edge, y, edge * 2, 1, DARK);
        pixel_box(mid - edge, y, 2, 1, (y & 4) ? CORAL : GOLD);
        pixel_box(mid + edge - 2, y, 2, 1, (y & 4) ? CORAL : GOLD);
        if (y & 4) pixel_box(mid - 1, y, 2, 1, MUTED);
    }
    pixel_box(56, 55, 17, 7, game == 1 ? CORAL : BLUE);
    pixel_box(59, 52, 11, 5, MUTED);
    pixel_box(61, 53, 7, 3, SKY);
    pixel_box(56, 61, 4, 3, DARK);
    pixel_box(69, 61, 4, 3, DARK);
    pixel_box(57, 57, 3, 2, GOLD);
    pixel_box(69, 57, 3, 2, GOLD);
}
static void ruins_scene(unsigned char game)
{
    int i;
    sky(game);
    planet(21 + game * 5, 9);
    terrain(55, game * 7, PLUM);
    terrain(64, 11, RIDGE);
    pixel_box(76, 43, 26, 19, SLATE);
    pixel_box(79, 35, 20, 8, BLUE);
    pixel_box(83, 31, 12, 4, MUTED);
    pixel_box(86, 45, 6, 17, DARK);
    for (i = 0; i < 3; i++) {
        pixel_box(16 + i * 19, 53 + i * 2, 11, 4, MINT);
        pixel_box(19 + i * 19, 57 + i * 2, 5, 5, SLATE);
    }
    pixel_box(0, 66, ART_WIDTH, 4, INK);
}
static void arena_scene(unsigned char game)
{
    int y;
    sky(game);
    pixel_box(0, 29, ART_WIDTH, 13, PLUM);
    for (y = 30; y < 40; y += 3)
        line(0, y, ART_WIDTH - 1, y, RIDGE);
    pixel_box(0, 42, ART_WIDTH, 28, SLATE);
    line(48, 44, 20, 69, MINT);
    line(72, 44, 100, 69, MINT);
    line(41, 52, 79, 52, BLUE);
    line(31, 61, 89, 61, BLUE);
    pixel_box(51, 36, 18, 3, WHITE);
    pixel_box(51, 39, 2, 8, WHITE);
    pixel_box(67, 39, 2, 8, WHITE);
    pixel_box(59, 57, 3, 3, GOLD);
    pixel_box(57, 61, 6, 6, game == 4 ? CORAL : ROSE);
}
static void art(unsigned char game)
{
    if (game == 1 || game == 7) racing_scene(game);
    else if (game == 4 || game == 6) arena_scene(game);
    else if (game == 2 || game == 3 || game == 5) ruins_scene(game);
    else space_scene(game);
    pixel_box(0, ART_HEIGHT - 1, ART_WIDTH, 1, RULE);
}
