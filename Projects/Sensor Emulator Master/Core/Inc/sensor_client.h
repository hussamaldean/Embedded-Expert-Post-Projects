#ifndef SENSOR_CLIENT_H
#define SENSOR_CLIENT_H

#include "stm32f4xx_hal.h"
#include "config_protocol.h"

/* Must match the DUT (sensor_emulator.h) */
#define SENSOR_DATA_LEN         4
#define SENSOR_FLAG_ALARM       0x01

#define SENSOR_REPLY_TIMEOUT_MS 200

typedef struct {
    uint8_t sample_rate;
    uint8_t threshold;
    uint8_t streaming;
} sensor_remote_cfg_t;

/* link : UART wired to the emulated sensor (DUT)
 * log  : UART used for human-readable output (ST-Link VCP) */
void sensor_client_init(UART_HandleTypeDef *link, UART_HandleTypeDef *log);

/* Call from HAL_UARTEx_RxEventCallback with the bytes received on `link` */
void sensor_client_rx_isr(const uint8_t *data, uint16_t len);

/* Call from the main loop: parses incoming frames and prints DATA samples */
void sensor_client_process(void);

/* Blocking requests (sample frames keep being printed while waiting).
 * Return CFG_OK on ACK, CFG_ERR_* from the NACK, or CFG_IN_PROGRESS on timeout. */
cfg_status_t sensor_client_write(uint8_t sample_rate, uint8_t threshold);
cfg_status_t sensor_client_read(sensor_remote_cfg_t *out);
cfg_status_t sensor_client_start(void);
cfg_status_t sensor_client_stop(void);

/* HAL tick of the last DATA frame received (0 = none yet) */
uint32_t sensor_client_last_data_tick(void);

/* printf-style output on the log UART */
void sensor_client_log(const char *fmt, ...);

#endif /* SENSOR_CLIENT_H */
