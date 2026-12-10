/*
 * neo6m_gps.c
 *
 *  Created on: Dec 9, 2026
 *      Author: hussamaldean
 *
 *  Zero-Copy Ping-Pong DMA Driver with strict Buffer Ownership.
 */

#include "neo6m_gps.h"
#include <string.h>
#include <stdlib.h>

#define GPS_BUF_SIZE 1024
#define GPS_LINE_MAX 100

typedef struct {
    uint8_t  data[GPS_BUF_SIZE];
    uint16_t len;
    volatile uint8_t ready;      // 1 = data available for main loop
    volatile uint8_t processing; // 1 = main loop is currently reading this
} GpsBuffer_t;

static UART_HandleTypeDef *gps_huart;
static NEO6M_Data_t gps_data;

static GpsBuffer_t buffers[2];
static volatile uint8_t active_dma_buf = 0; // Which buffer the DMA is writing to

// Sentence assembly state (main loop only)
static char     line_buf[GPS_LINE_MAX];
static uint16_t line_idx = 0;
static uint8_t  in_sentence = 0;

// --- Helpers ---
static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static int nmea_checksum_ok(const char *s) {
    if (*s != '$') return 0;
    s++;
    uint8_t cs = 0;
    while (*s != '\0' && *s != '*') cs ^= (uint8_t)*s++;
    if (*s != '*') return 0;
    int hi = hex_val(s[1]);
    int lo = hex_val(s[2]);
    if (hi < 0 || lo < 0) return 0;
    return cs == (uint8_t)((hi << 4) | lo);
}

static float parse_lat_lon(const char *val, const char *hemi) {
    if (!val || val[0] == '\0' || !hemi || hemi[0] == '\0') return 0.0f;
    double raw = strtod(val, NULL);
    int deg = (int)(raw / 100.0);
    double min = raw - ((double)deg * 100.0);
    double dec = (double)deg + (min / 60.0);
    if (hemi[0] == 'S' || hemi[0] == 'W') dec = -dec;
    return (float)dec;
}

static int split_fields(char *s, char *f[], int max) {
    char *star = strchr(s, '*');
    if (star) *star = '\0';

    int n = 0;
    f[n++] = s;
    for (char *p = s; *p != '\0' && n < max; p++) {
        if (*p == ',') {
            *p = '\0';
            f[n++] = p + 1;
        }
    }
    return n;
}

static void parse_sentence(char *sentence) {
    char *f[24];
    int n = split_fields(sentence, f, 24);

    if (strlen(f[0]) != 6) return;
    const char *type = f[0] + 3;

    if (strcmp(type, "GGA") == 0 && n >= 10) {
        if (strlen(f[1]) >= 6) {
            gps_data.hours   = (f[1][0]-'0')*10 + (f[1][1]-'0');
            gps_data.minutes = (f[1][2]-'0')*10 + (f[1][3]-'0');
            gps_data.seconds = (f[1][4]-'0')*10 + (f[1][5]-'0');
            gps_data.is_valid_time = 1;
        }
        gps_data.fix_quality = (uint8_t)atoi(f[6]);
        gps_data.is_valid_location = (gps_data.fix_quality > 0) ? 1 : 0;
        gps_data.satellites = (uint8_t)atoi(f[7]);
        if (f[8][0]) gps_data.hdop = strtof(f[8], NULL);
        if (f[9][0]) gps_data.altitude = strtof(f[9], NULL);

        if (gps_data.is_valid_location) {
            gps_data.latitude  = parse_lat_lon(f[2], f[3]);
            gps_data.longitude = parse_lat_lon(f[4], f[5]);
        }
    }
    else if (strcmp(type, "RMC") == 0 && n >= 10) {
        if (strlen(f[1]) >= 6) {
            gps_data.hours   = (f[1][0]-'0')*10 + (f[1][1]-'0');
            gps_data.minutes = (f[1][2]-'0')*10 + (f[1][3]-'0');
            gps_data.seconds = (f[1][4]-'0')*10 + (f[1][5]-'0');
            gps_data.is_valid_time = 1;
        }
        if (f[2][0] == 'A') {
            gps_data.is_valid_location = 1;
            gps_data.latitude  = parse_lat_lon(f[3], f[4]);
            gps_data.longitude = parse_lat_lon(f[5], f[6]);
        } else {
            gps_data.is_valid_location = 0;
        }
        if (f[7][0]) {
            float kmh = strtof(f[7], NULL) * 1.852f;
            gps_data.speed_kmh = (kmh < 1.5f) ? 0.0f : kmh;
        }
        if (f[8][0]) gps_data.course_deg = strtof(f[8], NULL);

        if (strlen(f[9]) == 6) {
            gps_data.day   = (f[9][0]-'0')*10 + (f[9][1]-'0');
            gps_data.month = (f[9][2]-'0')*10 + (f[9][3]-'0');
            gps_data.year  = 2000 + (f[9][4]-'0')*10 + (f[9][5]-'0');
        }
    }
}

static void feed_char(char c) {
    if (c == '$') {
        in_sentence = 1;
        line_idx = 0;
        line_buf[line_idx++] = c;
        return;
    }
    if (!in_sentence) return;
    if (c == '\r') return;

    if (c == '\n') {
        line_buf[line_idx] = '\0';
        in_sentence = 0;
        if (nmea_checksum_ok(line_buf)) {
            parse_sentence(line_buf);
        }
        return;
    }

    if (line_idx >= GPS_LINE_MAX - 1) {
        in_sentence = 0;
        return;
    }
    line_buf[line_idx++] = c;
}

// --- Public API ---

void GPS_Init(UART_HandleTypeDef *huart) {
    gps_huart = huart;
    memset(&gps_data, 0, sizeof(NEO6M_Data_t));
    memset(buffers, 0, sizeof(buffers));

    active_dma_buf = 0;

    HAL_UARTEx_ReceiveToIdle_DMA(gps_huart, buffers[0].data, GPS_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(gps_huart->hdmarx, DMA_IT_HT);
    __HAL_UART_ENABLE_IT(gps_huart, UART_IT_IDLE);
}

void GPS_Process(void) {
    for (int i = 0; i < 2; i++) {
        // CRITICAL FIX: Disable interrupts briefly to safely claim the buffer
        __disable_irq();
        if (buffers[i].ready && !buffers[i].processing) {
            buffers[i].processing = 1; // Claim ownership
            buffers[i].ready = 0;      // Clear ready flag
            __enable_irq();

            // Process byte-by-byte
            for (uint16_t j = 0; j < buffers[i].len; j++) {
                feed_char((char)buffers[i].data[j]);
            }

            // Release ownership back to the ISR
            buffers[i].processing = 0;
        } else {
            __enable_irq(); // Always re-enable interrupts
        }
    }
}

const NEO6M_Data_t* GPS_GetData(void) {
    return &gps_data;
}

// --- HAL Callbacks ---

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size) {
    if (huart != gps_huart || Size == 0) return;

    uint8_t current = active_dma_buf;
    uint8_t next = !current;

    buffers[current].len = Size;

    // CRITICAL FIX: Only take the 'next' buffer if it is BOTH not processing
    // AND not ready (i.e., it is completely empty and free).
    if (buffers[next].processing == 0 && buffers[next].ready == 0) {
        buffers[current].ready = 1;
        active_dma_buf = next;
        HAL_UARTEx_ReceiveToIdle_DMA(huart, buffers[next].data, GPS_BUF_SIZE);
    } else {
        // Next buffer is not free.
        // Re-use the current buffer. This will overwrite the data we just marked
        // ready, but it's better than a buffer collision.
        buffers[current].ready = 0; // Unmark ready since we are overwriting it
        HAL_UARTEx_ReceiveToIdle_DMA(huart, buffers[current].data, GPS_BUF_SIZE);
    }

    __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
    __HAL_UART_ENABLE_IT(huart, UART_IT_IDLE);


}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart != gps_huart) return;

    HAL_UART_AbortReceive(huart);
    HAL_UARTEx_ReceiveToIdle_DMA(huart, buffers[active_dma_buf].data, GPS_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
    __HAL_UART_ENABLE_IT(huart, UART_IT_IDLE);
}
