#ifndef SENSOR_EMULATOR_H
#define SENSOR_EMULATOR_H

#include "config_protocol.h"

/* DATA frame payload (DUT -> Master), 4 bytes:
 *   [0]    sequence counter (wraps at 255)
 *   [1..2] temperature, signed 16-bit big-endian, in 0.1 deg C
 *   [3]    flags
 */
#define SENSOR_DATA_LEN         4
#define SENSOR_FLAG_ALARM       0x01    /* temperature >= threshold */

void sensor_emu_init(void);

/* Call often from the main loop with HAL_GetTick().
 * When streaming is enabled and a sample is due (1 / sample_rate),
 * a DATA frame is written to `tx` and its length returned; otherwise 0. */
uint16_t sensor_emu_poll(uint32_t now_ms, uint8_t *tx, uint16_t tx_max);

#endif /* SENSOR_EMULATOR_H */
