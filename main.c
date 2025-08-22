/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "string.h"
#include "stdio.h"
#include "fonts.h"
#include "ssd1306.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
#define IR_PIN GPIO_PIN_12
#define IR_PORT GPIOB

uint8_t IR_Status = 0;

void ReadIRSensor(void)
{
    // Active LOW sensor: 0 when object detected
    if(HAL_GPIO_ReadPin(IR_PORT, IR_PIN) == GPIO_PIN_RESET) {
        IR_Status = 1; // Object detected
       // HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_SET);   // LED ON
    } else {
        IR_Status = 0; // No object
      //  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET); // LED OFF
    }
}

int TR = 0;
#define TRIG_PIN GPIO_PIN_8
#define TRIG_PORT GPIOA
#define ECHO_PIN GPIO_PIN_15
#define ECHO_PORT GPIOB
uint32_t pMillis;
uint32_t Value1 = 0;
uint32_t Value2 = 0;
uint16_t Distance = 0;  // cm
uint8_t wifiConnected = 0;  // WiFi status flag
uint8_t wifiConnectedFlag = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_TIM2_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */
void DisplayStartupScreen(void);
void DisplayManualMode(void);
void DisplayAutoMode(void);
void MeasureDistance(void);
uint8_t InitializeESP8266(void);
void SendDataToServer(void);
void SendDataToServerAsync(void);
void WiFiTask(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_USART1_UART_Init();
  MX_TIM2_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  // Initialize OLED Display
  SSD1306_Init();
  DisplayStartupScreen();
  SSD1306_Clear();

          // --- TITLE (Top) ---
          SSD1306_GotoXY(20, 0);
          SSD1306_Puts("AUTO MODE", &Font_7x10, 1);
  // Initialize Timer
  HAL_TIM_Base_Start(&htim2);
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);

  // Initialize ESP8266 WiFi
  //wifiConnected = InitializeESP8266();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint32_t lastTRToggle = 0; // in milliseconds
  while (1)
  {
      // Measure distance
      MeasureDistance();
      ReadIRSensor();
      // Update display
      if (HAL_GetTick() - lastTRToggle >= 30000) {
              TR = !TR; // invert TR: 0->1, 1->0
              lastTRToggle = HAL_GetTick();
          }
      if (TR == 1) {
          DisplayManualMode();
          HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
      }
      else {
          DisplayAutoMode();
          HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
      }

      // Handle WiFi in background
      WiFiTask();

      // Send data only if WiFi is connected
      static uint32_t lastSendTime = 0;
      if (HAL_GetTick() - lastSendTime >= 500 && wifiConnectedFlag && !TR) {
          lastSendTime = HAL_GetTick();
          SendDataToServerAsync();  // non-blocking send
      }
      // LED control with hold time
           static uint32_t ledOnUntil = 0;

           if (Distance <= 20 || IR_Status) {
               ledOnUntil = HAL_GetTick() + 400; //
           }

           if (HAL_GetTick() < ledOnUntil) {
               HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_SET);
           } else {
               HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);
           }
      HAL_Delay(50);
  }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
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
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 71;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 65535;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13|GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);

  /*Configure GPIO pins : PC13 PC14 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB11 PB12 PB15 */
  GPIO_InitStruct.Pin = GPIO_PIN_11|GPIO_PIN_12|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PB13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PA8 */
  GPIO_InitStruct.Pin = GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/**
  * @brief Display startup screen on OLED
  * @param None
  * @retval None
  */
void DisplayStartupScreen(void)
{
  SSD1306_Clear();
  SSD1306_GotoXY(10, 5);
  SSD1306_Puts("ULTRASONIC", &Font_11x18, 1);
  SSD1306_GotoXY(30, 25);
  SSD1306_Puts("SENSOR", &Font_11x18, 1);
  SSD1306_GotoXY(20, 45);
  SSD1306_Puts("Starting...", &Font_7x10, 1);
  SSD1306_UpdateScreen();
  HAL_Delay(2000);
}

/**
  * @brief Display manual mode screen
  * @param None
  * @retval None
  */
void DisplayManualMode(void)
{
	static uint32_t lastUpdate = 0;
	    if(HAL_GetTick() - lastUpdate >= 200) {
	        lastUpdate = HAL_GetTick();

	//        SSD1306_Clear();
	//
	//        // --- TITLE (Top) ---
	        SSD1306_GotoXY(20, 0);
	   SSD1306_Puts("SAFE MODE", &Font_7x10, 1);

	        // --- DISTANCE (Big & Centered) ---
	        char distStr[20];
	        sprintf(distStr, "%3d cm", Distance);
	        SSD1306_GotoXY(20, 12);  // y=12 for better spacing
	        SSD1306_Puts(distStr, &Font_16x26, 1);

	        // --- IR STATUS (Below distance) ---
	        char irStr[20];
	        if(IR_Status) strcpy(irStr, "IR: Object");
	        else strcpy(irStr, "IR: Clearr");
	        SSD1306_GotoXY(30, 40);  // y=40 for spacing
	        SSD1306_Puts(irStr, &Font_7x10, 1);

	        // --- WIFI STATUS (Bottom Left) ---
	        SSD1306_GotoXY(0, 52);  // y=52 to fit
	        if(wifiConnectedFlag) {
	            SSD1306_Puts("WiFi: OKk", &Font_7x10, 1);  // Shortened
	        } else {
	            SSD1306_Puts("WiFi: Off", &Font_7x10, 1);  // Shortened
	        }

	        SSD1306_UpdateScreen();
	    }
}

/**
  * @brief Display automatic mode screen
  * @param None
  * @retval None
  */
void DisplayAutoMode(void)
{
    static uint32_t lastUpdate = 0;
    if(HAL_GetTick() - lastUpdate >= 200) {
        lastUpdate = HAL_GetTick();

//        SSD1306_Clear();
//
//        // --- TITLE (Top) ---
        SSD1306_GotoXY(20, 0);
        SSD1306_Puts("AUTO MODE", &Font_7x10, 1);

        // --- DISTANCE (Big & Centered) ---
        char distStr[20];
        sprintf(distStr, "%3d cm", Distance);
        SSD1306_GotoXY(20, 12);  // y=12 for better spacing
        SSD1306_Puts(distStr, &Font_16x26, 1);

        // --- IR STATUS (Below distance) ---
        char irStr[20];
        if(IR_Status) strcpy(irStr, "IR: Object");
        else strcpy(irStr, "IR: Clearr");
        SSD1306_GotoXY(30, 40);  // y=40 for spacing
        SSD1306_Puts(irStr, &Font_7x10, 1);

        // --- WIFI STATUS (Bottom Left) ---
        SSD1306_GotoXY(0, 52);  // y=52 to fit
        if(wifiConnectedFlag) {
            SSD1306_Puts("WiFi: OKk", &Font_7x10, 1);  // Shortened
        } else {
            SSD1306_Puts("WiFi: Off", &Font_7x10, 1);  // Shortened
        }

        SSD1306_UpdateScreen();
    }
}
/**
  * @brief Measure distance using ultrasonic sensor
  * @param None
  * @retval None
  */
void MeasureDistance(void)
{
  // Trigger pulse
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_SET);
  __HAL_TIM_SET_COUNTER(&htim2, 0);
  while (__HAL_TIM_GET_COUNTER(&htim2) < 10); // 10us pulse
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);

  // Wait for echo start
  pMillis = HAL_GetTick();
  while (!(HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN)) && pMillis + 10 > HAL_GetTick());
  Value1 = __HAL_TIM_GET_COUNTER(&htim2);

  // Wait for echo end
  pMillis = HAL_GetTick();
  while ((HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN)) && pMillis + 50 > HAL_GetTick());
  Value2 = __HAL_TIM_GET_COUNTER(&htim2);

  // Calculate distance
  Distance = (Value2 - Value1) * 0.034 / 2;

  // Limit distance to reasonable values
  if (Distance > 400) Distance = 400;
  if (Distance < 2) Distance = 2;


}

/**
  * @brief Initialize ESP8266 WiFi module
  * @param None
  * @retval uint8_t - 1 if successful, 0 if failed
  */
uint8_t InitializeESP8266(void)
{
  char ATcommand[100];
  uint8_t rxBuffer[150] = {0};
  uint8_t ATisOK;

  // Display WiFi initialization status
  SSD1306_Clear();
  SSD1306_GotoXY(10, 10);
  SSD1306_Puts("Initializing", &Font_11x18, 1);
  SSD1306_GotoXY(30, 30);
  SSD1306_Puts("WiFi...", &Font_11x18, 1);
  SSD1306_UpdateScreen();

  // Reset ESP8266
  sprintf(ATcommand, "AT+RST\r\n");
  memset(rxBuffer, 0, sizeof(rxBuffer));
  HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
  HAL_UART_Receive(&huart1, rxBuffer, 512, 100);
  HAL_Delay(500);

  // Set WiFi mode
  ATisOK = 0;
  int retries = 0;
  while (!ATisOK && retries < 5) {
    sprintf(ATcommand, "AT+CWMODE_CUR=1\r\n");
    memset(rxBuffer, 0, sizeof(rxBuffer));
    HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
    HAL_UART_Receive(&huart1, rxBuffer, 512, 1000);
    if (strstr((char *)rxBuffer, "OK")) {
      ATisOK = 1;
    }
    retries++;
    HAL_Delay(500);
  }

  if (!ATisOK) return 0;

  // Connect to WiFi
  ATisOK = 0;
  retries = 0;
  while (!ATisOK && retries < 5) {
    sprintf(ATcommand, "AT+CWJAP_CUR=\"Rasp\",\"abirhossain@rpi\"\r\n");
    memset(rxBuffer, 0, sizeof(rxBuffer));
    HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
    HAL_UART_Receive(&huart1, rxBuffer, 512, 20000);
    if (strstr((char *)rxBuffer, "OK")) {
      ATisOK = 1;
    }
    retries++;
    HAL_Delay(500);
  }

  if (!ATisOK) return 0;

  // Set single connection mode
  ATisOK = 0;
  retries = 0;
  while (!ATisOK && retries < 5) {
    sprintf(ATcommand, "AT+CIPMUX=0\r\n");
    memset(rxBuffer, 0, sizeof(rxBuffer));
    HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
    HAL_UART_Receive(&huart1, rxBuffer, 512, 1000);
    if (strstr((char *)rxBuffer, "OK")) {
      ATisOK = 1;
    }
    retries++;
    HAL_Delay(500);
  }

  // Display connection status
  SSD1306_Clear();
  SSD1306_GotoXY(15, 20);
  if (ATisOK) {
    SSD1306_Puts("WiFi Connected!", &Font_11x18, 1);
  } else {
    SSD1306_Puts("WiFi Failed!", &Font_11x18, 1);
  }
  SSD1306_UpdateScreen();
  HAL_Delay(2000);

  return ATisOK;
}

/**
  * @brief Send data to server
  * @param None
  * @retval None
  */
typedef enum {
    SEND_IDLE,
    SEND_START_TCP,
    SEND_CIPSEND,
    SEND_GET,
    SEND_CLOSE
} SendState;

SendState sendState = SEND_IDLE;
uint32_t sendTimer = 0;

void SendDataToServerAsync(void) {
    static char ATcommand[150];
    static uint8_t rxBuffer[150];
    static char getRequest[150];
    static uint16_t dataLength;

    switch (sendState) {
        case SEND_IDLE:
            // Prepare GET request
            sprintf(getRequest, "GET /update.php?distance=%d&ir=%d HTTP/1.1\r\nHost: cse331.abirhossain.me\r\nConnection: close\r\n\r\n", Distance,IR_Status);
            dataLength = strlen(getRequest);
            sendState = SEND_START_TCP;
            sendTimer = HAL_GetTick();
            break;

        case SEND_START_TCP:
            if (HAL_GetTick() - sendTimer > 1) {  // small delay to avoid blocking
                sprintf(ATcommand, "AT+CIPSTART=\"TCP\",\"cse331.abirhossain.me\",80\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcommand, strlen(ATcommand), 100);
                sendState = SEND_CIPSEND;
                sendTimer = HAL_GetTick();
            }
            break;

        case SEND_CIPSEND:
            if (HAL_GetTick() - sendTimer > 50) {  // wait for ESP ready
                sprintf(ATcommand, "AT+CIPSEND=%d\r\n", dataLength);
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcommand, strlen(ATcommand), 100);
                sendState = SEND_GET;
                sendTimer = HAL_GetTick();
            }
            break;

        case SEND_GET:
            if (HAL_GetTick() - sendTimer > 50) {
                HAL_UART_Transmit(&huart1, (uint8_t*)getRequest, dataLength, 100);
                sendState = SEND_CLOSE;
                sendTimer = HAL_GetTick();
            }
            break;

        case SEND_CLOSE:
            if (HAL_GetTick() - sendTimer > 50) {
                sprintf(ATcommand, "AT+CIPCLOSE\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcommand, strlen(ATcommand), 100);
                sendState = SEND_IDLE; // finished
            }
            break;
    }
}
//
typedef enum {
    WIFI_IDLE,
    WIFI_RESET,
    WIFI_SET_MODE,
    WIFI_CONNECT,
    WIFI_CIPMUX,
    WIFI_DONE,
    WIFI_FAILED
} WiFiState;

WiFiState wifiState = WIFI_IDLE;
uint32_t wifiTimer = 0;
void WiFiTask(void) {
    static char ATcmd[100];
    static uint8_t rxBuffer[150];

    switch(wifiState) {
        case WIFI_IDLE:
            wifiState = WIFI_RESET;
            wifiTimer = HAL_GetTick();
            break;

        case WIFI_RESET:
            if (HAL_GetTick() - wifiTimer > 100) {
                sprintf(ATcmd, "AT+RST\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcmd, strlen(ATcmd), 100);
                wifiState = WIFI_SET_MODE;
                wifiTimer = HAL_GetTick();
            }
            break;

        case WIFI_SET_MODE:
            if (HAL_GetTick() - wifiTimer > 500) {
                sprintf(ATcmd, "AT+CWMODE_CUR=1\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcmd, strlen(ATcmd), 100);
                wifiState = WIFI_CONNECT;
                wifiTimer = HAL_GetTick();
            }
            break;

        case WIFI_CONNECT:
            if (HAL_GetTick() - wifiTimer > 500) {
                sprintf(ATcmd, "AT+CWJAP_CUR=\"Rasp\",\"abirhossain@rpi\"\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcmd, strlen(ATcmd), 100);
                wifiState = WIFI_CIPMUX;
                wifiTimer = HAL_GetTick();
            }
            break;

        case WIFI_CIPMUX:
            if (HAL_GetTick() - wifiTimer > 2000) {
                sprintf(ATcmd, "AT+CIPMUX=0\r\n");
                HAL_UART_Transmit(&huart1, (uint8_t*)ATcmd, strlen(ATcmd), 100);
                wifiState = WIFI_DONE;
                wifiTimer = HAL_GetTick();
            }
            break;

        case WIFI_DONE:
            wifiConnectedFlag = 1;
            break;

        case WIFI_FAILED:
            wifiConnectedFlag = 0;
            break;
    }
}
//
void SendDataToServer(void)
{
  char ATcommand[100];
  uint8_t rxBuffer[150] = {0};
  char getRequest[150];
  uint16_t dataLength;

  sprintf(getRequest, "GET /update.php?distance=%d HTTP/1.1\r\nHost: cse331.abirhossain.me\r\nConnection: close\r\n\r\n", Distance);
  dataLength = strlen(getRequest);

  // 1. Start TCP connection
  sprintf(ATcommand, "AT+CIPSTART=\"TCP\",\"cse331.abirhossain.me\",80\r\n");
  HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
  HAL_UART_Receive(&huart1, rxBuffer, sizeof(rxBuffer), 3000);

  // 2. Tell ESP8266 how many bytes to send
  sprintf(ATcommand, "AT+CIPSEND=%d\r\n", dataLength);
  HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
  HAL_UART_Receive(&huart1, rxBuffer, sizeof(rxBuffer), 2000);

  // 3. Send actual GET request
  HAL_UART_Transmit(&huart1, (uint8_t *)getRequest, dataLength, 1000);
  HAL_UART_Receive(&huart1, rxBuffer, sizeof(rxBuffer), 3000);

  // 4. Close TCP connection
  sprintf(ATcommand, "AT+CIPCLOSE\r\n");
  HAL_UART_Transmit(&huart1, (uint8_t *)ATcommand, strlen(ATcommand), 1000);
  HAL_UART_Receive(&huart1, rxBuffer, sizeof(rxBuffer), 1000);
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
