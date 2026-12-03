#ifndef SCROLL_H
#define SCROLL_H

#include <stdint.h>
#include "max7219.h"

/* Framebuffer dimensions: 4 matrices * 8 cols = 32 px wide, 8 rows tall. */
#define SCROLL_WIDTH   (MAX7219_NUM_MATRICES * 8)
#define SCROLL_HEIGHT  8

/* Initialize the scroll engine. Calls MAX7219_Init() internally. */
void Scroll_Init(void);

/* Start scrolling a new message. Restarts from right edge. */
void Scroll_SetText(const char *msg);

/* Advance one pixel column. Call this periodically (e.g. from a
 * timer callback or a ~30–60 ms delay in the main loop). */
void Scroll_Tick(void);

#endif
