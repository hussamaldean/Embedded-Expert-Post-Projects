#include "max7219.h"

/* ------------------------------------------------------------------ */
/* Low-level helpers                                                   */
/* ------------------------------------------------------------------ */

/* Wait until SPI has finished shifting out the last bit.
 * Very important before raising CS, otherwise MAX7219 latches
 * a partial frame. */
static inline void max7219_wait_idle(void)
{
    while (__HAL_SPI_GET_FLAG(&MAX7219_SPI_HANDLE, SPI_FLAG_BSY) != RESET) {
        /* spin */
    }
}

/* Send 16 bits as (reg, data) with CS already low. */
static inline void max7219_send_pair(uint8_t reg, uint8_t data)
{
    HAL_SPI_Transmit(&MAX7219_SPI_HANDLE, &reg,  1, HAL_MAX_DELAY);
    HAL_SPI_Transmit(&MAX7219_SPI_HANDLE, &data, 1, HAL_MAX_DELAY);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void MAX7219_Send(uint8_t reg, uint8_t data)
{
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_RESET);
    max7219_send_pair(reg, data);
    max7219_wait_idle();
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_SET);
}

void MAX7219_WriteAll(uint8_t reg, uint8_t data)
{
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_RESET);
    for (uint8_t i = 0; i < MAX7219_NUM_MATRICES; i++) {
        max7219_send_pair(reg, data);
    }
    max7219_wait_idle();
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_SET);
}

void MAX7219_Init(void)
{
    /* Idle CS high */
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_SET);

    /* Leave test mode */
    MAX7219_WriteAll(MAX7219_REG_DISPLAYTEST, 0x00);

    /* No BCD decoding - we want raw bitmaps */
    MAX7219_WriteAll(MAX7219_REG_DECODE, 0x00);

    /* All 8 rows active */
    MAX7219_WriteAll(MAX7219_REG_SCANLIMIT, 0x07);

    /* Medium brightness */
    MAX7219_WriteAll(MAX7219_REG_INTENSITY, 0x08);

    /* Normal operation (out of shutdown) */
    MAX7219_WriteAll(MAX7219_REG_SHUTDOWN, 0x01);

    /* Blank everything */
    MAX7219_Clear();
}

void MAX7219_Clear(void)
{
    for (uint8_t row = MAX7219_REG_DIGIT0;
         row <= MAX7219_REG_DIGIT0 + 7; row++) {
        MAX7219_WriteAll(row, 0x00);
    }
}

void MAX7219_SetIntensity(uint8_t intensity)
{
    if (intensity > 0x0F) intensity = 0x0F;
    MAX7219_WriteAll(MAX7219_REG_INTENSITY, intensity);
}

void MAX7219_SetRow(uint8_t matrixIndex, uint8_t row, uint8_t data)
{
    if (matrixIndex >= MAX7219_NUM_MATRICES) return;
    if (row < MAX7219_REG_DIGIT0 || row > MAX7219_REG_DIGIT0 + 7) return;

    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_RESET);

    /* First bits shifted out travel farthest. Loop from the chip
     * with the highest index down to 0. Only the target index gets
     * the real write; everyone else gets a No-Op. */
    for (int i = MAX7219_NUM_MATRICES - 1; i >= 0; i--) {
        if (i == (int)matrixIndex) {
            max7219_send_pair(row, data);
        } else {
            max7219_send_pair(MAX7219_REG_NOOP, 0x00);
        }
    }

    max7219_wait_idle();
    HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_SET);
}

void MAX7219_WriteFrame(const uint8_t frame[MAX7219_NUM_MATRICES][8])
{
    for (uint8_t row = 0; row < 8; row++) {
        uint8_t reg = MAX7219_REG_DIGIT0 + row;

        HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_RESET);

        /* Farthest chip's data first, nearest (M0) last */
        for (int m = MAX7219_NUM_MATRICES - 1; m >= 0; m--) {
            max7219_send_pair(reg, frame[m][row]);
        }

        max7219_wait_idle();
        HAL_GPIO_WritePin(MAX7219_CS_PORT, MAX7219_CS_PIN, GPIO_PIN_SET);  /* latch this row */
    }
}
