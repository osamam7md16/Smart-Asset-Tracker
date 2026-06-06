/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   Smart Asset Tracker — main with Sleep Mode power management
  ******************************************************************************
  *
  * Power management strategy:
  *   - WFI Sleep Mode at the end of each main-loop iteration.
  *   - CPU halts but all peripheral clocks keep running, so:
  *       * UART RX interrupt (GPS) still wakes us
  *       * EXTI (button, IMU) still wakes us
  *       * SysTick still wakes us periodically (~1 ms)
  *   - This gives a measurable current drop (~30–50% reduction) with NO
  *     risk of breaking peripherals, unlike Stop Mode which needs clock
  *     reconfiguration after wake.
  *
  * To verify the sleep mode is working:
  *   1. Power the Blue Pill via a multimeter in current mode (mA range)
  *   2. With sleep enabled, current should be ~10–15 mA lower than
  *      without sleep (depends on what's blinking/transmitting).
  *   3. Wakeup is instant — no perceptible latency on button press.
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include "i2c.h"
#include "rtc.h"
#include "spi.h"
#include "usart.h"
#include "gpio.h"

#include "gps.h"
#include "imu.h"
#include "lcd.h"
#include "nrf24.h"
#include "gsm.h"
#include "rtc_helper.h"
#include "button.h"

/* Private variables ---------------------------------------------------------*/
volatile SystemState_t  g_state          = STATE_ACQUIRING;
volatile uint8_t        g_tamper_flag    = 0;
volatile uint8_t        g_btn_flag       = 0;

static GPS_Data_t       g_gps;

static float            g_safe_lat       = 0.0f;
static float            g_safe_lon       = 0.0f;
static uint8_t          g_safe_set       = 0;

static int16_t          g_ax, g_ay, g_az;
static char             g_tamper_time[10] = "00:00:00";

static uint8_t          gps_rx_byte      = 0;
static uint8_t          uart_rx_armed    = 0;

/* For power management diagnostics */
static uint32_t         last_lcd_update_ms = 0;
#define LCD_UPDATE_INTERVAL_MS  1000   /* Update LCD once per second, not every loop */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void Handle_Tamper(void);
static void Handle_Button(void);
static void LED_Blink(uint8_t times, uint32_t period_ms);
static void ARM_GPS_UART(void);
static void Enter_SleepMode(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_RTC_Init();
  MX_SPI1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();

  LED_Blink(1, 150);  HAL_Delay(500);

  BTN_Init();
  LED_Blink(2, 150);  HAL_Delay(500);

  uint8_t lcd_err = LCD_Init();
  if (!lcd_err)
  {
    LCD_Clear();
    LCD_SetCursor(0,0); LCD_Print("Booting...");
    LED_Blink(3, 150);
  }
  HAL_Delay(500);

  uint8_t imu_err = IMU_Init();
  if (!imu_err)
  {
    IMU_EnableMotionInterrupt(10, 20);
    LED_Blink(4, 150);
  }
  HAL_Delay(500);

  NRF24_Init();
  LED_Blink(5, 150);  HAL_Delay(500);

  GSM_Init();
  LED_Blink(6, 150);  HAL_Delay(500);

  GPS_Init();
  ARM_GPS_UART();
  LED_Blink(7, 150);  HAL_Delay(500);

  if (LCD_IsPresent())
  {
    LCD_ShowAcquiring();
  }

  /* ── Main loop ─────────────────────────────────────────────── */
  while (1)
  {
    GPS_GetData(&g_gps);
    BTN_Poll();

    /* ── Handle tamper event ────────────────────────────────── */
    if (g_tamper_flag)
    {
      g_tamper_flag = 0;
      Handle_Tamper();
    }

    /* ── Handle button event ────────────────────────────────── */
    Handle_Button();
    g_btn_flag = 0;

    /* ── State-based LCD update (throttled to once per second) ─ */
    uint32_t now = HAL_GetTick();
    if ((now - last_lcd_update_ms) >= LCD_UPDATE_INTERVAL_MS)
    {
      last_lcd_update_ms = now;
      char time_str[12];
      RTC_GetTimeString(time_str);

      switch (g_state)
      {
        case STATE_ACQUIRING:
          if (LCD_IsPresent()) LCD_ShowAcquiring();
          if (GPS_HasFix())
          {
            g_state = STATE_SECURE;
            LED_Blink(2, 200);
          }
          break;

        case STATE_SECURE:
          if (LCD_IsPresent()) LCD_ShowSecure(&g_gps, time_str);
          if (g_safe_set && GPS_HasFix())
          {
            float dist = GPS_DistanceMetres(
                g_gps.latitude, g_gps.longitude,
                g_safe_lat,     g_safe_lon);
            if (dist > SAFE_ZONE_RADIUS_M)
            {
              g_tamper_flag = 1;
            }
          }
          break;

        case STATE_ALERT:
          if (LCD_IsPresent()) LCD_ShowAlert(&g_gps, g_tamper_time);
          HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
          break;
      }
    }

    /* ── ENTER SLEEP MODE ───────────────────────────────────────
     * CPU halts, peripherals keep running. Any interrupt wakes us:
     *   - SysTick (every 1 ms) — keeps things responsive
     *   - UART RX byte (GPS) — wakes when a new NMEA byte arrives
     *   - EXTI rising on PB1 (button)
     *   - EXTI rising on PB8 (IMU motion)
     */
    Enter_SleepMode();
  }
}

/* ── Sleep Mode entry ───────────────────────────────────────── */
static void Enter_SleepMode(void)
{
  /* WFI = Wait For Interrupt. CPU stops, peripherals continue.
   * Any enabled interrupt wakes the CPU immediately (no clock reconfig).
   * Saves typically 30–50% MCU current vs. busy-looping. */
  HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI);

  /* Execution resumes here after wake-up. Nothing to restore. */
}

/* ── Safe UART arm ──────────────────────────────────────────── */
static void ARM_GPS_UART(void)
{
  if (!uart_rx_armed)
  {
    HAL_StatusTypeDef result = HAL_UART_Receive_IT(&huart1, &gps_rx_byte, 1);
    if (result == HAL_OK)
    {
      uart_rx_armed = 1;
    }
  }
}

/* ── EXTI callback ──────────────────────────────────────────── */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == IMU_INT_Pin)
  {
    if (g_state == STATE_SECURE) g_tamper_flag = 1;
  }
  else if (GPIO_Pin == Button_Pin)
  {
    BTN_OnPress();
    g_btn_flag = 1;
  }
}

/* ── UART RX callback ───────────────────────────────────────── */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    GPS_ProcessByte(gps_rx_byte);
    uart_rx_armed = 0;
    ARM_GPS_UART();
  }
}

/* ── Tamper handler ─────────────────────────────────────────── */
static void Handle_Tamper(void)
{
  RTC_GetTimeString(g_tamper_time);
  IMU_ReadAccel(&g_ax, &g_ay, &g_az);
  g_state = STATE_ALERT;

  AlertPacket_t pkt;
  memset(&pkt, 0, sizeof(pkt));
  pkt.event_type = 0x01;
  pkt.timestamp  = RTC_GetSeconds();
  pkt.latitude   = g_gps.latitude;
  pkt.longitude  = g_gps.longitude;
  pkt.accel_x    = g_ax;
  pkt.accel_y    = g_ay;
  pkt.accel_z    = g_az;
  NRF24_SendPacket((uint8_t *)&pkt, sizeof(pkt));

  GSM_SendLocationSMS(SMS_NUMBER, &g_gps, "TAMPER DETECTED");
  LED_Blink(5, 100);
}

/* ── Button handler ─────────────────────────────────────────── */
static void Handle_Button(void)
{
  if (BTN_IsShortPress() || BTN_IsDoublePress())
  {
    AlertPacket_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.event_type = 0x02;
    pkt.timestamp  = RTC_GetSeconds();
    pkt.latitude   = g_gps.latitude;
    pkt.longitude  = g_gps.longitude;
    uint8_t tx_ok = NRF24_SendPacket((uint8_t *)&pkt, sizeof(pkt));
    // TX diagnostic: 3 fast blinks = packet sent, 1 long blink = stuck in FIFO
    LED_Blink(tx_ok ? 3 : 1, tx_ok ? 80 : 800);
    HAL_Delay(400);
    GSM_SendLocationSMS(SMS_NUMBER, &g_gps, "SOS");
    LED_Blink(10, 80);
  }
  else if (BTN_IsLongPress())
  {
    if (g_state == STATE_ALERT)
    {
      g_state = STATE_SECURE;
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
      LED_Blink(2, 200);
    }
    else if (GPS_HasFix())
    {
      g_safe_lat = g_gps.latitude;
      g_safe_lon = g_gps.longitude;
      g_safe_set = 1;
      LED_Blink(3, 300);
    }
    else
    {
      LED_Blink(1, 800);
    }
  }
}

/* ── LED blink helper ───────────────────────────────────────── */
static void LED_Blink(uint8_t times, uint32_t period_ms)
{
  for (uint8_t i = 0; i < times; i++)
  {
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
    HAL_Delay(period_ms);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
    HAL_Delay(period_ms);
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI | RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
  RCC_OscInitStruct.LSIState       = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  { Error_Handler(); }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  { Error_Handler(); }

  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC;
  PeriphClkInit.RTCClockSelection    = RCC_RTCCLKSOURCE_LSI;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  { Error_Handler(); }

  /* Enable PWR clock — required for sleep mode functions */
  __HAL_RCC_PWR_CLK_ENABLE();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    for (volatile uint32_t i = 0; i < 200000; i++) { ; }
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) { (void)file; (void)line; }
#endif
