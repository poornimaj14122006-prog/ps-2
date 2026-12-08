/* USER CODE BEGIN Header */
/*
 * Vaccine Cold-Chain Logger
 * MCU: STM32F401RE
 *
 * Current verified stage:
 * - 84 MHz system clock from HSI + PLL
 * - LSI clock for RTC
 * - USART2 diagnostic output
 * - I2C1 device scanner (PB8/PB9)
 * - SPI1 and TFT control-pin initialization
 * - Alert LED, buzzer and user button GPIO
 *
 * NOTE:
 * This file does not yet read temperature or draw text on the TFT.
 * The temperature sensor model and TFT controller must be identified
 * before adding their device-specific driver code.
 */
/* USER CODE END Header */

#include "main.h"
#include <stdio.h>
#include <string.h>

/* Peripheral handles */
I2C_HandleTypeDef hi2c1;
RTC_HandleTypeDef hrtc;
SPI_HandleTypeDef hspi1;
UART_HandleTypeDef huart2;

/* Pin assignments */
#define TFT_CS_GPIO_Port       GPIOA
#define TFT_CS_Pin             GPIO_PIN_4
#define TFT_DC_GPIO_Port       GPIOB
#define TFT_DC_Pin             GPIO_PIN_0
#define TFT_RST_GPIO_Port      GPIOB
#define TFT_RST_Pin            GPIO_PIN_1

#define ALERT_LED_GPIO_Port    GPIOB
#define ALERT_LED_Pin          GPIO_PIN_2
#define BUZZER_GPIO_Port       GPIOB
#define BUZZER_Pin             GPIO_PIN_10

#define USER_BUTTON_GPIO_Port  GPIOC
#define USER_BUTTON_Pin        GPIO_PIN_13

static char uartMessage[64];

/* Function prototypes */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_I2C1_Init(void);
static void MX_RTC_Init(void);
static void MX_SPI1_Init(void);
static void UART_Print(const char *message);
static void I2C_Scanner(void);
void Error_Handler(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_USART2_UART_Init();
    MX_I2C1_Init();
    MX_RTC_Init();
    MX_SPI1_Init();

    /* Keep TFT chip select inactive and alert outputs off */
    HAL_GPIO_WritePin(TFT_CS_GPIO_Port, TFT_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(ALERT_LED_GPIO_Port, ALERT_LED_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);

    HAL_Delay(500);

    UART_Print("\r\n");
    UART_Print("================================\r\n");
    UART_Print(" VACCINE COLD-CHAIN LOGGER\r\n");
    UART_Print(" STM32F401RE\r\n");
    UART_Print(" System clock: 84 MHz\r\n");
    UART_Print("================================\r\n");

    I2C_Scanner();

    while (1)
    {
        /* Read the user button (active-low when wired to GND) */
        if (HAL_GPIO_ReadPin(USER_BUTTON_GPIO_Port, USER_BUTTON_Pin) == GPIO_PIN_RESET)
        {
            UART_Print("User button pressed\r\n");
            HAL_Delay(250); /* simple debounce */
        }

        HAL_Delay(100);
    }
}

/* 84 MHz system clock: HSI 16 MHz -> PLL (M=16, N=336, P=4) */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI |
                                       RCC_OSCILLATORTYPE_LSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.LSIState = RCC_LSI_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM = 16;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
    RCC_OscInitStruct.PLL.PLLQ = 7;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 |
                                  RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }

    /* Select LSI as the RTC clock source */
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC;
    PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
    if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
    {
        Error_Handler();
    }
}

/* I2C1: PB8 = SCL, PB9 = SDA, 100 kHz */
static void MX_I2C1_Init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 100000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&hi2c1) != HAL_OK)
    {
        Error_Handler();
    }
}

/* RTC uses LSI. Calendar is initialized to a placeholder date/time once. */
static void MX_RTC_Init(void)
{
    RTC_TimeTypeDef sTime = {0};
    RTC_DateTypeDef sDate = {0};

    __HAL_RCC_RTC_ENABLE();

    hrtc.Instance = RTC;
    hrtc.Init.HourFormat = RTC_HOURFORMAT_24;
    hrtc.Init.AsynchPrediv = 127;
    hrtc.Init.SynchPrediv = 255;
    hrtc.Init.OutPut = RTC_OUTPUT_DISABLE;
    hrtc.Init.OutPutPolarity = RTC_OUTPUT_POLARITY_HIGH;
    hrtc.Init.OutPutType = RTC_OUTPUT_TYPE_OPENDRAIN;

    if (HAL_RTC_Init(&hrtc) != HAL_OK)
    {
        Error_Handler();
    }

    /* Backup register prevents resetting the calendar on every reset. */
    if (HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR0) != 0x5A5A)
    {
        sTime.Hours = 8;
        sTime.Minutes = 0;
        sTime.Seconds = 0;
        sTime.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
        sTime.StoreOperation = RTC_STOREOPERATION_RESET;

        if (HAL_RTC_SetTime(&hrtc, &sTime, RTC_FORMAT_BIN) != HAL_OK)
        {
            Error_Handler();
        }

        sDate.WeekDay = RTC_WEEKDAY_TUESDAY;
        sDate.Month = RTC_MONTH_DECEMBER;
        sDate.Date = 8;
        sDate.Year = 26; /* 2026 */

        if (HAL_RTC_SetDate(&hrtc, &sDate, RTC_FORMAT_BIN) != HAL_OK)
        {
            Error_Handler();
        }

        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR0, 0x5A5A);
    }
}

/* SPI1: PA5=SCK, PA6=MISO, PA7=MOSI */
static void MX_SPI1_Init(void)
{
    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.Direction = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
    hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial = 10;

    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
        Error_Handler();
    }
}

/* USART2: PA2=TX, PA3=RX, 115200 8-N-1 */
static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
        Error_Handler();
    }
}

/* GPIO and alternate-function pin setup */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* Initial output levels */
    HAL_GPIO_WritePin(GPIOA, TFT_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, TFT_DC_Pin | TFT_RST_Pin |
                      ALERT_LED_Pin | BUZZER_Pin, GPIO_PIN_RESET);

    /* TFT control pins, alert LED and buzzer */
    GPIO_InitStruct.Pin = TFT_CS_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(TFT_CS_GPIO_Port, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = TFT_DC_Pin | TFT_RST_Pin | ALERT_LED_Pin | BUZZER_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* User button PC13: configure pull-up if the button shorts to GND */
    GPIO_InitStruct.Pin = USER_BUTTON_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(USER_BUTTON_GPIO_Port, &GPIO_InitStruct);

    /* SPI1 alternate function: PA5, PA6, PA7 */
    GPIO_InitStruct.Pin = GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* USART2 alternate function: PA2, PA3 */
    GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* I2C1 alternate function: PB8=SCL, PB9=SDA */
    GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

static void UART_Print(const char *message)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)message,
                      (uint16_t)strlen(message), HAL_MAX_DELAY);
}

static void I2C_Scanner(void)
{
    uint8_t address;
    uint8_t found = 0;

    UART_Print("\r\nScanning I2C1 bus on PB8/PB9...\r\n");

    for (address = 1; address < 128; address++)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c1,
                                  (uint16_t)(address << 1),
                                  2, 100) == HAL_OK)
        {
            (void)snprintf(uartMessage, sizeof(uartMessage),
                           "I2C device found at 7-bit address: 0x%02X\r\n",
                           address);
            UART_Print(uartMessage);
            found = 1;
        }
    }

    if (found == 0)
    {
        UART_Print("No I2C device detected. Check sensor type and wiring.\r\n");
    }
    else
    {
        UART_Print("I2C scan completed.\r\n");
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
        /* Stop here if initialization fails */
    }
}
