#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

/* Each glyph is 5 columns wide, 7 rows tall (top row = bit 0 of each byte).
 * Bit order per column byte: bit0 = top pixel, bit6 = bottom pixel.
 * A trailing blank column is added by the renderer, giving 6 px advance. */
typedef struct {
    char     ch;
    uint8_t  col[5];
} Glyph5x7;

/* Returns pointer to glyph, or NULL if not in font. */
const Glyph5x7 *font5x7_lookup(char c);

#endif
