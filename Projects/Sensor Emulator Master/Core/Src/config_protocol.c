#include "config_protocol.h"
#include <string.h>

uint8_t cfg_checksum(const uint8_t *data, uint16_t len)
{
    uint8_t crc = 0;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
    }
    return crc;
}

uint16_t cfg_build_frame(uint8_t *out,
                         uint8_t cmd,
                         const uint8_t *payload,
                         uint8_t payload_len)
{
    if (out == NULL) return 0;
    if (payload_len > CFG_MAX_PAYLOAD) return 0;
    if ((payload_len > 0) && (payload == NULL)) return 0;

    uint16_t idx = 0;
    out[idx++] = CFG_START_BYTE;
    out[idx++] = cmd;
    out[idx++] = payload_len;

    for (uint8_t i = 0; i < payload_len; i++) {
        out[idx++] = payload[i];
    }

    out[idx] = cfg_checksum(out, idx);
    idx++;

    return idx;
}

cfg_status_t cfg_parse_frame(const uint8_t *buf,
                             uint16_t size,
                             cfg_frame_t *frame)
{
    if ((buf == NULL) || (frame == NULL)) return CFG_ERR_TOO_SHORT;
    if (size < CFG_FRAME_OVERHEAD)       return CFG_ERR_TOO_SHORT;
    if (buf[0] != CFG_START_BYTE)        return CFG_ERR_BAD_START;

    uint8_t cmd     = buf[1];
    uint8_t payload = buf[2];

    if (payload > CFG_MAX_PAYLOAD)       return CFG_ERR_TOO_LONG;
    if (size < (uint16_t)(payload + CFG_FRAME_OVERHEAD))
                                         return CFG_ERR_TOO_SHORT;

    /* Checksum covers START..last payload byte */
    uint8_t expected = cfg_checksum(buf, (uint16_t)(payload + 3));
    if (expected != buf[3 + payload])    return CFG_ERR_BAD_CRC;

    frame->cmd    = cmd;
    frame->length = payload;
    if (payload > 0) {
        memcpy(frame->payload, &buf[3], payload);
    }
    return CFG_OK;
}

void cfg_stream_init(cfg_stream_t *s)
{
    if (s == NULL) return;
    s->state = CFG_RX_WAIT_START;
    s->idx   = 0;
    s->len   = 0;
}

cfg_status_t cfg_stream_feed(cfg_stream_t *s, uint8_t byte, cfg_frame_t *frame)
{
    if ((s == NULL) || (frame == NULL)) return CFG_ERR_TOO_SHORT;

    switch (s->state) {
        case CFG_RX_WAIT_START:
            if (byte == CFG_START_BYTE) {
                s->idx = 0;
                s->buf[s->idx++] = byte;
                s->state = CFG_RX_CMD;
            }
            return CFG_IN_PROGRESS;          /* noise before START is ignored */

        case CFG_RX_CMD:
            s->buf[s->idx++] = byte;
            s->state = CFG_RX_LEN;
            return CFG_IN_PROGRESS;

        case CFG_RX_LEN:
            if (byte > CFG_MAX_PAYLOAD) {
                s->state = CFG_RX_WAIT_START;
                return CFG_ERR_TOO_LONG;
            }
            s->buf[s->idx++] = byte;
            s->len   = byte;
            s->state = (byte == 0) ? CFG_RX_CRC : CFG_RX_PAYLOAD;
            return CFG_IN_PROGRESS;

        case CFG_RX_PAYLOAD:
            s->buf[s->idx++] = byte;
            if (s->idx == (uint16_t)(3 + s->len)) {
                s->state = CFG_RX_CRC;
            }
            return CFG_IN_PROGRESS;

        case CFG_RX_CRC:
        default:
            s->buf[s->idx++] = byte;
            s->state = CFG_RX_WAIT_START;
            /* Re-use the block parser for the final validation */
            return cfg_parse_frame(s->buf, s->idx, frame);
    }
}
