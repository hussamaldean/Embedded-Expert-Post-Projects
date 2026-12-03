#ifndef MAX7219_H
#define MAX7219_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"   /* pulls in stm32xx_hal.h, hspi1, GPIO defs */
#include "spi.h"
/* ------------------------------------------------------------------ */
/* User configuration                                                  */
/* ------------------------------------------------------------------ */
#define MAX7219_NUM_MATRICES   4
#define MAX7219_CS_PORT        GPIOA
#define MAX7219_CS_PIN         GPIO_PIN_0

/* If you want a different SPI handle, redefine here or override in build */
#ifndef MAX7219_SPI_HANDLE
#define MAX7219_SPI_HANDLE     hspi1
#endif

/* ------------------------------------------------------------------ */
/* MAX7219 register addresses                                          */
/* ------------------------------------------------------------------ */
#define MAX7219_REG_NOOP        0x00
#define MAX7219_REG_DIGIT0      0x01   /* row 0 ... rows 1..8 use 0x01..0x08 */
#define MAX7219_REG_DECODE      0x09
#define MAX7219_REG_INTENSITY   0x0A
#define MAX7219_REG_SCANLIMIT   0x0B
#define MAX7219_REG_SHUTDOWN    0x0C
#define MAX7219_REG_DISPLAYTEST 0x0F

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

/* Bring up the whole daisy-chain. Call once after HAL/SPI init. */
void MAX7219_Init(void);

/* Broadcast a single register write to every chip in the chain. */
void MAX7219_WriteAll(uint8_t reg, uint8_t data);

/* Clear all matrices (all LEDs off). */
void MAX7219_Clear(void);

/* Set global brightness, 0 (min) .. 15 (max). Broadcast to all chips. */
void MAX7219_SetIntensity(uint8_t intensity);

/* Send a raw 16-bit command to a single chip in the chain.
 * index 0 = nearest chip (DIN side), index N-1 = farthest.
 * NOTE: this sends No-Ops for the other chips, so it is slow; for
 * animation-style updates use MAX7219_WriteFrame(). */
void MAX7219_SetRow(uint8_t matrixIndex, uint8_t row, uint8_t data);

/* Fastest way to refresh everything: one CS-low burst containing
 * 16-bit writes for every row of every matrix. frame points to
 * [MAX7219_NUM_MATRICES][8] bytes, row 0 = top row.
 * Byte bit 7 = leftmost LED of that row. */
void MAX7219_WriteFrame(const uint8_t frame[MAX7219_NUM_MATRICES][8]);

/* Internal helper exposed for convenience: send one 16-bit
 * (reg,data) pair with CS driven low/high around it. */
void MAX7219_Send(uint8_t reg, uint8_t data);

#ifdef __cplusplus
}
#endif

#endif /* MAX7219_H */
