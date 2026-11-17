#include "sensor_emulator.h"
#include "sensor_config.h"

/* Emulated signal: triangle wave between 18.0 and 32.0 deg C,
 * 0.5 deg C per sample, so changing the threshold visibly toggles ALARM. */
#define TEMP_MIN_X10    180
#define TEMP_MAX_X10    320
#define TEMP_STEP_X10   5

static uint32_t g_last_ms;
static uint8_t  g_seq;
static int16_t  g_temp_x10;
static int8_t   g_dir;

void sensor_emu_init(void)
{
    g_last_ms  = 0;
    g_seq      = 0;
    g_temp_x10 = TEMP_MIN_X10;
    g_dir      = 1;
}

static int16_t next_sample(void)
{
    int16_t t = g_temp_x10;

    g_temp_x10 += (int16_t)(g_dir * TEMP_STEP_X10);
    if (g_temp_x10 >= TEMP_MAX_X10) { g_temp_x10 = TEMP_MAX_X10; g_dir = -1; }
    if (g_temp_x10 <= TEMP_MIN_X10) { g_temp_x10 = TEMP_MIN_X10; g_dir =  1; }

    return t;
}

uint16_t sensor_emu_poll(uint32_t now_ms, uint8_t *tx, uint16_t tx_max)
{
    const sensor_config_t *cfg = sensor_config_get();

    if (!cfg->streaming || (cfg->sample_rate == 0)) return 0;
    if (tx_max < CFG_FRAME_OVERHEAD + SENSOR_DATA_LEN) return 0;

    uint32_t period_ms = 1000u / cfg->sample_rate;
    if ((now_ms - g_last_ms) < period_ms) return 0;
    g_last_ms = now_ms;

    int16_t t = next_sample();
    uint8_t flags = 0;
    if (t >= (int16_t)(cfg->threshold * 10)) flags |= SENSOR_FLAG_ALARM;

    uint8_t p[SENSOR_DATA_LEN];
    p[0] = g_seq++;
    p[1] = (uint8_t)((uint16_t)t >> 8);
    p[2] = (uint8_t)((uint16_t)t & 0xFF);
    p[3] = flags;

    return cfg_build_frame(tx, CFG_CMD_DATA, p, SENSOR_DATA_LEN);
}
