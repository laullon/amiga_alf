/* Original small, fixed-width font for A.L.F.'s 320-pixel screen. */
#include <exec/memory.h>
#include <graphics/text.h>
#include <proto/exec.h>

#define FIRST ' '
#define LAST '~'
#define WIDTH 6
#define HEIGHT 7
#define CELL_COUNT (LAST - FIRST + 2)
#define STRIDE ((CELL_COUNT * WIDTH + 15) / 16 * 2)

/* The low five bits of each row are the visible pixels, left to right. */
static const UBYTE glyphs[LAST - FIRST + 1][HEIGHT] = {
    ['A'-FIRST] = {14,17,17,31,17,17},
    ['B'-FIRST] = {30,17,30,17,17,30},
    ['C'-FIRST] = {14,17,16,16,17,14},
    ['D'-FIRST] = {28,18,17,17,18,28},
    ['E'-FIRST] = {31,16,30,16,16,31},
    ['F'-FIRST] = {31,16,30,16,16,16},
    ['G'-FIRST] = {14,17,16,19,17,14},
    ['H'-FIRST] = {17,17,31,17,17,17},
    ['I'-FIRST] = {14,4,4,4,4,14},
    ['J'-FIRST] = {7,2,2,2,18,12},
    ['K'-FIRST] = {17,18,28,18,17,17},
    ['L'-FIRST] = {16,16,16,16,16,31},
    ['M'-FIRST] = {17,27,21,17,17,17},
    ['N'-FIRST] = {17,25,21,19,17,17},
    ['O'-FIRST] = {14,17,17,17,17,14},
    ['P'-FIRST] = {30,17,17,30,16,16},
    ['Q'-FIRST] = {14,17,17,17,21,14,1},
    ['R'-FIRST] = {30,17,17,30,18,17},
    ['S'-FIRST] = {15,16,14,1,1,30},
    ['T'-FIRST] = {31,4,4,4,4,4},
    ['U'-FIRST] = {17,17,17,17,17,14},
    ['V'-FIRST] = {17,17,17,17,10,4},
    ['W'-FIRST] = {17,17,17,21,27,17},
    ['X'-FIRST] = {17,10,4,4,10,17},
    ['Y'-FIRST] = {17,17,10,4,4,4},
    ['Z'-FIRST] = {31,2,4,8,16,31},
    ['a'-FIRST] = {0,0,14,1,15,15},
    ['b'-FIRST] = {16,16,30,17,17,30},
    ['c'-FIRST] = {0,0,14,16,16,14},
    ['d'-FIRST] = {1,1,15,17,17,15},
    ['e'-FIRST] = {0,0,14,31,16,14},
    ['f'-FIRST] = {6,8,30,8,8,8},
    ['g'-FIRST] = {0,0,15,17,17,15,14},
    ['h'-FIRST] = {16,16,30,17,17,17},
    ['i'-FIRST] = {4,0,12,4,4,14},
    ['j'-FIRST] = {2,0,6,2,2,18,12},
    ['k'-FIRST] = {16,16,18,28,18,17},
    ['l'-FIRST] = {12,4,4,4,4,14},
    ['m'-FIRST] = {0,0,26,21,21,21},
    ['n'-FIRST] = {0,0,30,17,17,17},
    ['o'-FIRST] = {0,0,14,17,17,14},
    ['p'-FIRST] = {0,0,30,17,17,30,16},
    ['q'-FIRST] = {0,0,15,17,17,15,1},
    ['r'-FIRST] = {0,0,22,25,16,16},
    ['s'-FIRST] = {0,0,15,24,3,30},
    ['t'-FIRST] = {8,8,30,8,8,6},
    ['u'-FIRST] = {0,0,17,17,17,15},
    ['v'-FIRST] = {0,0,17,17,10,4},
    ['w'-FIRST] = {0,0,17,21,21,10},
    ['x'-FIRST] = {0,0,17,10,10,17},
    ['y'-FIRST] = {0,0,17,17,17,15,14},
    ['z'-FIRST] = {0,0,31,6,12,31},
    ['0'-FIRST] = {14,17,19,21,17,14},
    ['1'-FIRST] = {4,12,4,4,4,14},
    ['2'-FIRST] = {14,17,2,4,8,31},
    ['3'-FIRST] = {30,1,14,1,1,30},
    ['4'-FIRST] = {2,6,10,18,31,2},
    ['5'-FIRST] = {31,16,30,1,1,30},
    ['6'-FIRST] = {14,16,30,17,17,14},
    ['7'-FIRST] = {31,1,2,4,8,8},
    ['8'-FIRST] = {14,17,14,17,17,14},
    ['9'-FIRST] = {14,17,17,15,1,14},
    ['*'-FIRST] = {4,4,31,14,14,17},
    ['+'-FIRST] = {0,4,4,31,4,4},
    ['-'-FIRST] = {0,0,0,14},
    ['_'-FIRST] = {0,0,0,0,0,0,31},
    ['.'-FIRST] = {0,0,0,0,0,4},
    ['/'-FIRST] = {1,2,2,4,8,16},
    [':'-FIRST] = {0,0,4,0,0,4},
    ['<'-FIRST] = {0,1,2,4,2,1},
    ['>'-FIRST] = {0,16,8,4,8,16},
    ['?'-FIRST] = {14,17,2,4,0,4},
    ['\''-FIRST] = {4,4,8}
};
static UWORD locations[CELL_COUNT][2];
static struct TextFont compact_font;

struct TextFont *alf_open_compact_font(void)
{
    UBYTE *strike = AllocMem(STRIDE * HEIGHT, MEMF_CHIP | MEMF_CLEAR);
    unsigned int cell, row, x;
    if (!strike) return 0;

    for (cell = 0; cell < CELL_COUNT; cell++) {
        const UBYTE *glyph = glyphs['?'-FIRST];
        if (cell < CELL_COUNT - 1) {
            for (row = 0; row < HEIGHT; row++) {
                if (glyphs[cell][row] || cell == 0) {
                    glyph = glyphs[cell];
                    break;
                }
            }
        }
        locations[cell][0] = cell * WIDTH;
        locations[cell][1] = WIDTH;
        for (row = 0; row < HEIGHT; row++) {
            for (x = 0; x < WIDTH - 1; x++) {
                unsigned int bit = cell * WIDTH + x;
                if (glyph[row] & (16 >> x))
                    strike[row * STRIDE + bit / 8] |= 128 >> (bit & 7);
            }
        }
    }
    compact_font.tf_Message.mn_Node.ln_Name = "ALF Compact";
    compact_font.tf_YSize = HEIGHT;
    compact_font.tf_XSize = WIDTH;
    compact_font.tf_Baseline = 5;
    compact_font.tf_LoChar = FIRST;
    compact_font.tf_HiChar = LAST;
    compact_font.tf_CharData = strike;
    compact_font.tf_Modulo = STRIDE;
    compact_font.tf_CharLoc = locations;
    return &compact_font;
}
