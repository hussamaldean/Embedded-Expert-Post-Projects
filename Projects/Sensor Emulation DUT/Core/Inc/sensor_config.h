#ifndef SENSOR_CONFIG_H
#define SENSOR_CONFIG_H

#include "config_protocol.h"

/* Valid range for the sample rate (Hz) */
#define SENSOR_RATE_MIN     1
#define SENSOR_RATE_MAX     50

/* Configuration of the emulated sensor */
typedef struct {
    uint8_t  sample_rate;   /* Hz, SENSOR_RATE_MIN..SENSOR_RATE_MAX        */
    uint8_t  threshold;     /* deg C, sample >= threshold sets ALARM flag  */
    uint8_t  streaming;     /* 1 = DATA frames are being sent              */
    uint8_t  reserved;
} sensor_config_t;

/* Called once at boot */
void sensor_config_init(void);

/* Handle one complete, CRC-checked frame from the master.
 * Writes the reply frame into `tx` and returns its length (0 = no reply).
 *
 *   Request                          Reply
 *   WRITE [rate, threshold]     ->   ACK  [WRITE]        / NACK [WRITE, err]
 *   READ  []                    ->   READ [rate, threshold, streaming]
 *   START []                    ->   ACK  [START]
 *   STOP  []                    ->   ACK  [STOP]
 *   anything else               ->   NACK [cmd, CFG_ERR_UNKNOWN_CMD]
 */
uint16_t sensor_config_handle_frame(const cfg_frame_t *frame,
                                    uint8_t *tx, uint16_t tx_max);

/* Build a NACK frame (also used for frames that failed CRC/length checks) */
uint16_t sensor_config_build_nack(uint8_t cmd, cfg_status_t err,
                                  uint8_t *tx, uint16_t tx_max);

/* Accessor for other emulation code */
const sensor_config_t *sensor_config_get(void);

#endif /* SENSOR_CONFIG_H */
