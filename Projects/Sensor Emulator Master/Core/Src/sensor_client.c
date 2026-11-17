#include "sensor_client.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define RX_RING_SIZE 256u   /* power of two */

static UART_HandleTypeDef *g_link;
static UART_HandleTypeDef *g_log;

static volatile uint8_t  rx_ring[RX_RING_SIZE];
static volatile uint16_t rx_head;
static volatile uint16_t rx_tail;

static cfg_stream_t g_rx;
static cfg_frame_t  g_frame;

/* Reply tracking for the blocking requests */
static volatile uint8_t      g_wait_cmd;      /* 0 = not waiting */
static volatile uint8_t      g_reply_done;
static cfg_status_t          g_reply_status;
static sensor_remote_cfg_t   g_reply_cfg;
static volatile uint32_t     g_last_data_tick;

/* ------------------------------------------------------------------ */
void sensor_client_log(const char *fmt, ...)
{
    char buf[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof(buf) - 1) n = sizeof(buf) - 1;
    HAL_UART_Transmit(g_log, (uint8_t *)buf, (uint16_t)n, 100);
}

static const char *cmd_name(uint8_t cmd)
{
    switch (cmd) {
        case CFG_CMD_WRITE: return "WRITE";
        case CFG_CMD_READ:  return "READ";
        case CFG_CMD_START: return "START";
        case CFG_CMD_STOP:  return "STOP";
        default:            return "?";
    }
}

void sensor_client_init(UART_HandleTypeDef *link, UART_HandleTypeDef *log)
{
    g_link = link;
    g_log  = log;
    rx_head = rx_tail = 0;
    g_wait_cmd = 0;
    cfg_stream_init(&g_rx);
}

void sensor_client_rx_isr(const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i++) {
        uint16_t next = (uint16_t)((rx_head + 1u) & (RX_RING_SIZE - 1u));
        if (next == rx_tail) return;               /* full: drop */
        rx_ring[rx_head] = data[i];
        rx_head = next;
    }
}

/* ------------------------------------------------------------------ */
static void print_sample(const cfg_frame_t *f)
{
    if (f->length < SENSOR_DATA_LEN) return;

    uint8_t seq   = f->payload[0];
    int16_t t_x10 = (int16_t)(((uint16_t)f->payload[1] << 8) | f->payload[2]);
    uint8_t flags = f->payload[3];
    int16_t whole = (int16_t)(t_x10 / 10);
    int16_t frac  = (int16_t)(t_x10 % 10);
    if (frac < 0) frac = (int16_t)-frac;

    sensor_client_log("DATA  seq=%3u  T=%d.%d C  %s\r\n",
                      seq, whole, frac,
                      (flags & SENSOR_FLAG_ALARM) ? "ALARM" : "ok");
}

static void handle_frame(const cfg_frame_t *f)
{
    switch (f->cmd) {
        case CFG_CMD_DATA:
            g_last_data_tick = HAL_GetTick();
            print_sample(f);
            break;

        case CFG_ACK:
            if (g_wait_cmd && f->length >= 1 && f->payload[0] == g_wait_cmd) {
                g_reply_status = CFG_OK;
                g_reply_done   = 1;
            }
            break;

        case CFG_NACK:
            if (g_wait_cmd && f->length >= 2 && f->payload[0] == g_wait_cmd) {
                g_reply_status = (cfg_status_t)f->payload[1];
                g_reply_done   = 1;
            }
            break;

        case CFG_CMD_READ:   /* read-back reply */
            if (g_wait_cmd == CFG_CMD_READ && f->length >= 3) {
                g_reply_cfg.sample_rate = f->payload[0];
                g_reply_cfg.threshold   = f->payload[1];
                g_reply_cfg.streaming   = f->payload[2];
                g_reply_status = CFG_OK;
                g_reply_done   = 1;
            }
            break;

        default:
            sensor_client_log("RX unknown frame cmd=0x%02X\r\n", f->cmd);
            break;
    }
}

void sensor_client_process(void)
{
    while (rx_tail != rx_head) {
        uint8_t b = rx_ring[rx_tail];
        rx_tail = (uint16_t)((rx_tail + 1u) & (RX_RING_SIZE - 1u));

        cfg_status_t st = cfg_stream_feed(&g_rx, b, &g_frame);
        if (st == CFG_OK) {
            handle_frame(&g_frame);
        } else if (st != CFG_IN_PROGRESS) {
            sensor_client_log("RX frame error %d\r\n", st);
        }
    }
}

/* ------------------------------------------------------------------ */
static cfg_status_t request(uint8_t cmd, const uint8_t *payload, uint8_t len)
{
    uint8_t tx[CFG_MAX_FRAME];
    uint16_t n = cfg_build_frame(tx, cmd, payload, len);
    if (n == 0) return CFG_ERR_BAD_PAYLOAD;

    g_reply_done   = 0;
    g_reply_status = CFG_IN_PROGRESS;
    g_wait_cmd     = cmd;

    HAL_UART_Transmit(g_link, tx, n, 100);

    uint32_t t0 = HAL_GetTick();
    while (!g_reply_done && (HAL_GetTick() - t0) < SENSOR_REPLY_TIMEOUT_MS) {
        sensor_client_process();
    }
    g_wait_cmd = 0;

    if (!g_reply_done) {
        sensor_client_log("%-5s -> TIMEOUT\r\n", cmd_name(cmd));
    } else if (g_reply_status == CFG_OK) {
        sensor_client_log("%-5s -> ACK\r\n", cmd_name(cmd));
    } else {
        sensor_client_log("%-5s -> NACK (err %d)\r\n", cmd_name(cmd), g_reply_status);
    }
    return g_reply_status;
}

cfg_status_t sensor_client_write(uint8_t sample_rate, uint8_t threshold)
{
    uint8_t p[2] = { sample_rate, threshold };
    sensor_client_log("WRITE rate=%u Hz threshold=%u C\r\n", sample_rate, threshold);
    return request(CFG_CMD_WRITE, p, sizeof(p));
}

cfg_status_t sensor_client_read(sensor_remote_cfg_t *out)
{
    cfg_status_t st = request(CFG_CMD_READ, NULL, 0);
    if (st == CFG_OK) {
        if (out) *out = g_reply_cfg;
        sensor_client_log("      cfg: rate=%u Hz threshold=%u C streaming=%u\r\n",
                          g_reply_cfg.sample_rate, g_reply_cfg.threshold,
                          g_reply_cfg.streaming);
    }
    return st;
}

uint32_t sensor_client_last_data_tick(void) { return g_last_data_tick; }

cfg_status_t sensor_client_start(void) { return request(CFG_CMD_START, NULL, 0); }
cfg_status_t sensor_client_stop(void)  { return request(CFG_CMD_STOP,  NULL, 0); }
