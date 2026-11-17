#include "sensor_config.h"
#include <string.h>

static sensor_config_t g_cfg;

void sensor_config_init(void)
{
    g_cfg.sample_rate = 10;
    g_cfg.threshold   = 50;
    g_cfg.streaming   = 0;
    g_cfg.reserved    = 0;
}

const sensor_config_t *sensor_config_get(void)
{
    return &g_cfg;
}

static uint16_t build_ack(uint8_t cmd, uint8_t *tx, uint16_t tx_max)
{
    if (tx_max < CFG_FRAME_OVERHEAD + 1) return 0;
    return cfg_build_frame(tx, CFG_ACK, &cmd, 1);
}

uint16_t sensor_config_build_nack(uint8_t cmd, cfg_status_t err,
                                  uint8_t *tx, uint16_t tx_max)
{
    uint8_t p[2] = { cmd, (uint8_t)err };
    if (tx_max < CFG_FRAME_OVERHEAD + 2) return 0;
    return cfg_build_frame(tx, CFG_NACK, p, 2);
}

uint16_t sensor_config_handle_frame(const cfg_frame_t *frame,
                                    uint8_t *tx, uint16_t tx_max)
{
    if ((frame == NULL) || (tx == NULL)) return 0;

    switch (frame->cmd) {
        case CFG_CMD_WRITE: {
            if (frame->length < 2) {
                return sensor_config_build_nack(frame->cmd, CFG_ERR_BAD_PAYLOAD, tx, tx_max);
            }
            uint8_t rate = frame->payload[0];
            if ((rate < SENSOR_RATE_MIN) || (rate > SENSOR_RATE_MAX)) {
                return sensor_config_build_nack(frame->cmd, CFG_ERR_BAD_PAYLOAD, tx, tx_max);
            }
            g_cfg.sample_rate = rate;
            g_cfg.threshold   = frame->payload[1];
            return build_ack(frame->cmd, tx, tx_max);
        }

        case CFG_CMD_READ: {
            /* The read-back frame itself acts as the acknowledgement */
            uint8_t p[3] = { g_cfg.sample_rate, g_cfg.threshold, g_cfg.streaming };
            if (tx_max < CFG_FRAME_OVERHEAD + sizeof(p)) return 0;
            return cfg_build_frame(tx, CFG_CMD_READ, p, sizeof(p));
        }

        case CFG_CMD_START:
            g_cfg.streaming = 1;
            return build_ack(frame->cmd, tx, tx_max);

        case CFG_CMD_STOP:
            g_cfg.streaming = 0;
            return build_ack(frame->cmd, tx, tx_max);

        default:
            return sensor_config_build_nack(frame->cmd, CFG_ERR_UNKNOWN_CMD, tx, tx_max);
    }
}
