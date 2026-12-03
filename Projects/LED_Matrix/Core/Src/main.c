/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : MAX7219 4-in-1 matrix animation demo
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "spi.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "max7219.h"
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef void (*AnimFn)(uint32_t t, uint8_t first);
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define FRAME_MS             40u      /* 25 fps                         */
#define ANIM_DURATION_MS     8000u    /* how long each animation runs   */
#define DISP_W               (MAX7219_NUM_MATRICES * 8)   /* 32 */
#define DISP_H               8

/* Orientation - set these to the same values that worked in scroll.c */
#define DISP_REVERSE_MODULES 1        /* 1 = matrix 0 (DIN side) is on the right */
#define DISP_MIRROR_X        0        /* 1 = bit 0 is the leftmost pixel         */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint8_t  frame[MAX7219_NUM_MATRICES][8];
static uint32_t rng_state = 0x1234ABCDu;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void anim_bounce(uint32_t t, uint8_t first);
static void anim_wave  (uint32_t t, uint8_t first);
static void anim_rain  (uint32_t t, uint8_t first);
static void anim_ripple(uint32_t t, uint8_t first);
static void anim_life  (uint32_t t, uint8_t first);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ---------------- helpers ---------------- */

static uint32_t rnd(void)                     /* xorshift32 */
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rng_state = x;
}

static void fb_clear(void)
{
    memset(frame, 0, sizeof frame);
}

/* x: 0..31 left->right, y: 0..7 top->bottom */
static void px(int x, int y, uint8_t on)
{
    if (x < 0 || x >= DISP_W || y < 0 || y >= DISP_H) return;

    int m = x / 8;
    int c = x % 8;
#if DISP_REVERSE_MODULES
    m = MAX7219_NUM_MATRICES - 1 - m;
#endif
#if DISP_MIRROR_X
    uint8_t mask = (uint8_t)(1u << c);
#else
    uint8_t mask = (uint8_t)(0x80u >> c);
#endif
    if (on) frame[m][y] |= mask;
    else    frame[m][y] &= (uint8_t)~mask;
}

static void rect(int x0, int y0, int x1, int y1)
{
    for (int x = x0; x <= x1; x++) { px(x, y0, 1); px(x, y1, 1); }
    for (int y = y0; y <= y1; y++) { px(x0, y, 1); px(x1, y, 1); }
}

/* ---------------- 1. bouncing 2x2 ball ---------------- */
static void anim_bounce(uint32_t t, uint8_t first)
{
    static int x, y, dx, dy;
    (void)t;

    if (first) { x = 0; y = 0; dx = 1; dy = 1; }

    x += dx;
    y += dy;
    if (x <= 0 || x >= DISP_W - 2) dx = -dx;
    if (y <= 0 || y >= DISP_H - 2) dy = -dy;

    px(x, y, 1);     px(x + 1, y, 1);
    px(x, y + 1, 1); px(x + 1, y + 1, 1);
}

/* ---------------- 2. two travelling sine waves ---------------- */
static void anim_wave(uint32_t t, uint8_t first)
{
    /* round(3.5 + 3.5*sin(2*pi*k/32)), 32 steps per period */
    static const uint8_t sinTab[32] = {
        3,4,4,5,5,6,6,6,7,6,6,6,5,5,4,4,
        3,2,2,1,1,0,0,0,0,0,0,0,1,1,2,2
    };
    (void)first;

    for (int x = 0; x < DISP_W; x++) {
        px(x,     sinTab[(x + t)         & 31u], 1);   /* slow wave, moves left  */
        px(x, 7 - sinTab[(2u * x - t)    & 31u], 1);   /* fast wave, moves right */
    }
}

/* ---------------- 3. rain ---------------- */
static void anim_rain(uint32_t t, uint8_t first)
{
    static int8_t drop[DISP_W];               /* -1 = no drop in this column */

    if (first) memset(drop, -1, sizeof drop);

    if ((t & 1u) == 0) {                      /* update every 2nd frame */
        for (int x = 0; x < DISP_W; x++) {
            if (drop[x] >= 0) {
                if (++drop[x] > DISP_H) drop[x] = -1;
            } else if ((rnd() & 15u) == 0) {
                drop[x] = 0;
            }
        }
    }

    for (int x = 0; x < DISP_W; x++) {
        if (drop[x] >= 0) {
            px(x, drop[x],     1);            /* head */
            px(x, drop[x] - 1, 1);            /* tail */
        }
    }
}

/* ---------------- 4. ripple of rectangles from the centre ---------------- */
static void anim_ripple(uint32_t t, uint8_t first)
{
    (void)first;

    uint32_t step = (t / 4u) % 6u;            /* 0 1 2 3 2 1 ... */
    int k = (step <= 3u) ? (int)step : (int)(6u - step);
    int w = 2 + 4 * k;

    rect(16 - w, 3 - k, 15 + w, 4 + k);
    if (k >= 2) {                             /* inner echo */
        int k2 = k - 2, w2 = 2 + 4 * k2;
        rect(16 - w2, 3 - k2, 15 + w2, 4 + k2);
    }
}

/* ---------------- 5. Conway's Game of Life (wrapping edges) ---------------- */
static void life_seed(uint32_t g[DISP_H])
{
    for (int y = 0; y < DISP_H; y++) g[y] = rnd() & rnd();   /* ~25% alive */
}

static void anim_life(uint32_t t, uint8_t first)
{
    static uint32_t g[DISP_H];                /* bit x of g[y] = cell (x,y) */
    static uint16_t gen;

    if (first || gen > 100u) {
        life_seed(g);
        gen = 0;
    } else if (t % 3u == 0) {                 /* one generation every 120 ms */
        uint32_t n[DISP_H];

        for (int y = 0; y < DISP_H; y++) {
            n[y] = 0;
            for (int x = 0; x < DISP_W; x++) {
                int cnt = 0;
                for (int dy = -1; dy <= 1; dy++) {
                    int yy = (y + dy + DISP_H) % DISP_H;
                    for (int dx = -1; dx <= 1; dx++) {
                        if (dx == 0 && dy == 0) continue;
                        int xx = (x + dx + DISP_W) % DISP_W;
                        cnt += (int)((g[yy] >> xx) & 1u);
                    }
                }
                uint32_t alive = (g[y] >> x) & 1u;
                if (cnt == 3 || (alive && cnt == 2)) n[y] |= (1u << x);
            }
        }

        if (memcmp(n, g, sizeof n) == 0) {    /* static or dead -> reseed */
            life_seed(g);
            gen = 0;
        } else {
            memcpy(g, n, sizeof n);
            gen++;
        }
    }

    for (int y = 0; y < DISP_H; y++)
        for (int x = 0; x < DISP_W; x++)
            if ((g[y] >> x) & 1u) px(x, y, 1);
}

/* ---------------- animation table ---------------- */
static const AnimFn animations[] = {
    anim_bounce,
    anim_wave,
    anim_rain,
    anim_ripple,
    anim_life,
};
#define NUM_ANIMS (sizeof animations / sizeof animations[0])

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  HAL_Delay(100);                     /* let the modules power up */
  MAX7219_Init();
  MAX7219_SetIntensity(4);

  uint8_t  anim      = 0;
  uint8_t  first     = 1;
  uint32_t t         = 0;
  uint32_t animStart = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t frameStart = HAL_GetTick();

    fb_clear();
    animations[anim](t, first);
    MAX7219_WriteFrame(frame);

    first = 0;
    t++;

    if (HAL_GetTick() - animStart >= ANIM_DURATION_MS) {
        anim      = (uint8_t)((anim + 1u) % NUM_ANIMS);
        first     = 1;
        t         = 0;
        animStart = HAL_GetTick();
    }

    while (HAL_GetTick() - frameStart < FRAME_MS) {
        /* hold a steady frame rate */
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
