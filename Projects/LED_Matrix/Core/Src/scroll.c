#include "scroll.h"
#include "font5x7.h"
#include <string.h>

#define GLYPH_ADVANCE  6      /* 5 px glyph + 1 px spacing */

static const char   *g_text   = NULL;
static int32_t       g_offset = 0;   /* px offset of text start, going negative */
static int32_t       g_textW  = 0;   /* total pixel width of the message */
static uint8_t       g_fb[SCROLL_WIDTH]; /* single row buffer reused per row */

/* ------------------------------------------------------------------ */
/* Render one row of the whole message into a 32-bit strip.            */
/* row: 0..7  (0 = top)                                                */
/* ------------------------------------------------------------------ */
static void render_row(uint8_t row, uint8_t out[SCROLL_WIDTH])
{
    memset(out, 0, SCROLL_WIDTH);

    if (!g_text) return;

    int32_t penX = g_offset;

    for (const char *p = g_text; *p; p++) {
        const Glyph5x7 *g = font5x7_lookup(*p);

        /* Draw the 5 columns of this glyph */
        for (int cx = 0; cx < 5; cx++) {
            int32_t x = penX + cx;

            /* Column pixel for this row: bit position = row */
            uint8_t colBits = g->col[cx];           /* bit0 = top row */
            uint8_t pix     = (colBits >> row) & 1u;

            if (pix && x >= 0 && x < SCROLL_WIDTH) {
                out[x] |= (uint8_t)(1u << row);
            }
        }
        penX += GLYPH_ADVANCE;
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void Scroll_Init(void)
{
    MAX7219_Init();
    MAX7219_SetIntensity(4);
}

void Scroll_SetText(const char *msg)
{
    g_text   = msg;
    g_textW  = (int32_t)strlen(msg) * GLYPH_ADVANCE;
    /* Start fully off the right edge */
    g_offset = SCROLL_WIDTH;
}

/* Orientation switches - flip these to match your module */
#define SCROLL_REVERSE_MODULES  1   /* 1 = matrix 0 (DIN side) is on the right */
#define SCROLL_MIRROR_X         0   /* 1 = bit 0 is the leftmost pixel        */

static void build_frame(uint8_t frame[MAX7219_NUM_MATRICES][8])
{
    uint8_t strip[SCROLL_WIDTH];

    for (uint8_t row = 0; row < 8; row++) {
        render_row(row, strip);

        for (uint8_t m = 0; m < MAX7219_NUM_MATRICES; m++) {
#if SCROLL_REVERSE_MODULES
            uint8_t dst = (uint8_t)(MAX7219_NUM_MATRICES - 1 - m);
#else
            uint8_t dst = m;
#endif
            uint8_t byte = 0;
            for (uint8_t c = 0; c < 8; c++) {
                uint8_t on = (strip[m * 8 + c] >> row) & 1u;
#if SCROLL_MIRROR_X
                byte |= (uint8_t)(on << c);
#else
                byte |= (uint8_t)(on << (7 - c));
#endif
            }
            frame[dst][row] = byte;
        }
    }
}

void Scroll_Tick(void)
{
    if (!g_text) return;
    uint8_t frame[MAX7219_NUM_MATRICES][8];
    build_frame(frame);
    MAX7219_WriteFrame(frame);

    g_offset--;
    if (g_offset < -g_textW) g_offset = SCROLL_WIDTH;
}
