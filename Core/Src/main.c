/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "fonts.h"
#include "ssd1306.h"
#include "stdio.h"
#include "string.h"
#include "rc522.h"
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
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;


SPI_HandleTypeDef hspi1;


TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart1;


/* USER CODE BEGIN PV */


/* USER CODE END PV */


/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM1_Init(void);
static void MX_SPI1_Init(void);
static void MX_TIM3_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
uchar Read_MFRC522(uchar addr);   // in rc522.c


/* USER CODE END PFP */


/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define DHT11_PORT GPIOB
#define DHT11_PIN GPIO_PIN_9
uint8_t RHI, RHD, TCI, TCD, SUM;
uint32_t pMillis, cMillis;
char strCopy[15];


int previous = -1;      // last IR state (-1 = not read yet)
uint32_t lastDht = 0;   // time of last DHT11 read


uint8_t rfidBuf[MAX_LEN];   // data from RC522
uint8_t lastUid[4] = {0};   // UID of the last card shown
uint8_t cardHeld = 0;       // 1 while a card stays on the reader
uint8_t missCount = 0;      // polls in a row with no card
uint8_t showingMsg = 0;     // 1 while the top line shows a card message
uint32_t msgShownAt = 0;    // when the message was put on screen
uint32_t msgTime = 0;       // how long the message stays (ms)

// ---- Servo bolt (TIM1 CH1 on PA8, 1 tick = 1 us) ----
#define SERVO_LOCKED  1000  // pulse width (us) for bolt closed
#define SERVO_OPEN    2000  // pulse width (us) for bolt open
#define OPEN_TIME_MS  5000  // bolt stays open this long

uint8_t unlocked = 0;       // 1 while the bolt is open
uint32_t unlockedAt = 0;    // when the bolt was opened


void microDelay (uint16_t delay)
{
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  while (__HAL_TIM_GET_COUNTER(&htim3) < delay);
}

// ---- HC-SR04: TRIG = PB10, ECHO = PB11 (5V tolerant pin) ----
#define TRIG_PORT GPIOB
#define TRIG_PIN  GPIO_PIN_10
#define ECHO_PORT GPIOB
#define ECHO_PIN  GPIO_PIN_11
int16_t doorCm = -1;        // last distance in cm (-1 = no echo)
uint32_t lastSonar = 0;     // time of last HC-SR04 reading

// ---- Door limits: change these after measuring your box ----
#define DOOR_CLOSED_MAX  8   // cm: this close or closer = door CLOSED
#define DOOR_OPEN_MIN   15   // cm: this far or farther = door OPEN
#define DOOR_UNKNOWN 0
#define DOOR_CLOSED  1
#define DOOR_OPEN    2
uint8_t doorState = DOOR_UNKNOWN;   // accepted door state
uint8_t doorCand  = DOOR_UNKNOWN;   // state seen in the latest readings
uint8_t doorCount = 0;              // same state seen this many times in a row

// ---- Water sensor (soil moisture probe, AO on PA1 = ADC1 channel 1) ----
#define WATER_LIMIT 3500   // ADC value below this = water on the floor
uint16_t waterRaw = 4095;  // last ADC reading (4095 = completely dry)
uint8_t leak = 0;          // 1 when water is detected
uint8_t showWater = 0;     // line 2 alternates: 0 = temp/humidity, 1 = water value
char climateStr[20] = "--.-C --%  ";  // last good DHT11 text

// ---- Messages to the laptop (USART1: PA9 = TX, PA10 = RX, 115200) ----
char txBuf[180];            // one JSON line
uint8_t dhtValid = 0;       // 1 after the first good DHT11 reading
uint8_t lastTI = 0, lastTD = 0, lastRH = 0;   // last good DHT11 values

void Send_Line (void)       // sends txBuf to the laptop
{
  HAL_UART_Transmit(&huart1, (uint8_t *)txBuf, strlen(txBuf), 100);
}

char rxBuf[96];             // one reply line from the laptop
#define REPLY_TIMEOUT_MS 1500   // wait this long for the dashboard's answer

// reads one line (ending in \n) from the laptop; returns its length, 0 on timeout
int UART_ReadLine (char *buf, int size, uint32_t timeoutMs)
{
  int n = 0;
  uint8_t c;
  uint32_t t0 = HAL_GetTick();
  while (HAL_GetTick() - t0 < timeoutMs)
  {
    if (HAL_UART_Receive(&huart1, &c, 1, 10) == HAL_OK)
    {
      if (c == '\n') { buf[n] = 0; return n; }
      if (c != '\r' && n < size - 1) buf[n++] = c;
    }
  }
  buf[n] = 0;
  return 0;
}

// copies the value of "name":"..." from the reply (at most maxLen letters)
void Reply_Name (const char *reply, char *out, int maxLen)
{
  const char *p = strstr(reply, "\"name\":\"");
  int i = 0;
  if (p) {
    p += 8;
    while (*p && *p != '"' && i < maxLen) out[i++] = *p++;
  }
  out[i] = 0;
}

uint16_t Water_Read (void)
{
  HAL_ADC_Start(&hadc1);
  HAL_ADC_PollForConversion(&hadc1, 10);
  uint16_t v = HAL_ADC_GetValue(&hadc1);
  HAL_ADC_Stop(&hadc1);
  return v;
}

// returns distance in cm, or -1 if no echo came back
int16_t HCSR04_Read (void)
{
  uint32_t t0;
  uint16_t start, stop;

  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_SET);   // 10 us pulse
  microDelay(10);
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);

  t0 = HAL_GetTick();
  while (HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == GPIO_PIN_RESET)
  {
    if (HAL_GetTick() - t0 > 10) return -1;   // echo never started
  }
  start = __HAL_TIM_GET_COUNTER(&htim3);

  t0 = HAL_GetTick();
  while (HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == GPIO_PIN_SET)
  {
    if (HAL_GetTick() - t0 > 30) return -1;   // echo too long
  }
  stop = __HAL_TIM_GET_COUNTER(&htim3);

  return (uint16_t)(stop - start) / 58;       // microseconds to cm
}


uint8_t DHT11_Start (void)
{
  uint8_t Response = 0;
  GPIO_InitTypeDef GPIO_InitStructPrivate = {0};
  GPIO_InitStructPrivate.Pin = DHT11_PIN;
  GPIO_InitStructPrivate.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStructPrivate.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStructPrivate.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStructPrivate); // set the pin as output
  HAL_GPIO_WritePin (DHT11_PORT, DHT11_PIN, 0);   // pull the pin low
  HAL_Delay(20);   // wait for 20ms
  HAL_GPIO_WritePin (DHT11_PORT, DHT11_PIN, 1);   // pull the pin high
  microDelay (30);   // wait for 30us
  GPIO_InitStructPrivate.Mode = GPIO_MODE_INPUT;
  GPIO_InitStructPrivate.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStructPrivate); // set the pin as input
  microDelay (40);
  if (!(HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN)))
  {
    microDelay (80);
    if ((HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN))) Response = 1;
  }
  pMillis = HAL_GetTick();
  cMillis = HAL_GetTick();
  while ((HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis)
  {
    cMillis = HAL_GetTick();
  }
  return Response;
}


uint8_t DHT11_Read (void)
{
  uint8_t a, b = 0;
  for (a=0;a<8;a++)
  {
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while (!(HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis)
    {  // wait for the pin to go high
      cMillis = HAL_GetTick();
    }
    microDelay (40);   // wait for 40 us
    if (!(HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN)))   // if the pin is low
      b&= ~(1<<(7-a));
    else
      b|= (1<<(7-a));
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while ((HAL_GPIO_ReadPin (DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis)
    {  // wait for the pin to go low
      cMillis = HAL_GetTick();
    }
  }
  return b;
}
// ---- Buzzer (active type, + leg on PB12 = BUZZER, other leg to GND) ----
uint8_t  beepLeft  = 0;     // beeps still to play in the current pattern
uint8_t  beepIsOn  = 0;     // 1 while the buzzer is sounding
uint16_t beepOnMs  = 0;     // length of one beep
uint16_t beepOffMs = 0;     // silence between beeps
uint32_t beepStepAt = 0;    // when the current on/off part started
uint32_t lastAlarm = 0;     // when the leak alarm last beeped

// start a pattern: count beeps of onMs, with offMs silence between them
void Beep (uint8_t count, uint16_t onMs, uint16_t offMs)
{
  beepLeft = count;
  beepOnMs = onMs;
  beepOffMs = offMs;
  beepIsOn = 1;
  beepStepAt = HAL_GetTick();
  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
}

// call this often: turns the buzzer on and off without stopping the program
void Buzzer_Update (void)
{
  if (beepLeft == 0) return;
  uint32_t now = HAL_GetTick();
  if (beepIsOn && now - beepStepAt >= beepOnMs)        // end of one beep
  {
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
    beepIsOn = 0;
    beepStepAt = now;
    beepLeft--;
  }
  else if (!beepIsOn && now - beepStepAt >= beepOffMs) // start the next beep
  {
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    beepIsOn = 1;
    beepStepAt = now;
  }
}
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
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_SPI1_Init();
  MX_TIM3_Init();
  MX_ADC1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_ADCEx_Calibration_Start(&hadc1);            // calibrate the ADC once
  HAL_TIM_Base_Start(&htim3);                     // DHT11 microsecond timer
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);       // servo signal on PA8
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_LOCKED);
  SSD1306_Init();
  MFRC522_Init();
  Beep(1, 80, 0);                                 // short chirp: board started
  /* USER CODE END 2 */


  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */


    /* USER CODE BEGIN 3 */
    // ---- RFID: show card ID once per tap ----
    if (MFRC522_Request(PICC_REQIDL, rfidBuf) == MI_OK &&
        MFRC522_Anticoll(rfidBuf) == MI_OK)
    {
      missCount = 0;
      if (!cardHeld || memcmp(lastUid, rfidBuf, 4) != 0)   // new tap
      {
        memcpy(lastUid, rfidBuf, 4);
        cardHeld = 1;

        // ask the laptop: may this card open the door?
        sprintf(txBuf, "{\"event\":\"CARD_SCANNED\",\"uid\":\"%02X%02X%02X%02X\",\"kit\":\"KIT-01\",\"present\":%s}\n",
                rfidBuf[0], rfidBuf[1], rfidBuf[2], rfidBuf[3],
                (HAL_GPIO_ReadPin(IR_OUT_GPIO_Port, IR_OUT_Pin) == GPIO_PIN_RESET) ? "true" : "false");
        __HAL_UART_CLEAR_OREFLAG(&huart1);   // forget any old byte before asking
        Send_Line();

        SSD1306_GotoXY(0, 0);
        SSD1306_Puts("CHECKING...", &Font_11x18, 1);
        SSD1306_UpdateScreen();

        int got = UART_ReadLine(rxBuf, sizeof(rxBuf), REPLY_TIMEOUT_MS);
        if (got > 0 && strstr(rxBuf, "\"cmd\":\"ALLOW"))   // ALLOW_PICKUP or ALLOW_RETURN
        {
          char name[7];
          Reply_Name(rxBuf, name, 6);
          __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_OPEN);
          unlocked = 1;
          unlockedAt = HAL_GetTick();
          sprintf(strCopy, "OPEN %-6s", name);   // e.g. "OPEN Sayed "
          msgTime = OPEN_TIME_MS;
          Beep(1, 150, 0);                        // one beep: door open
        }
        else if (got > 0 && strstr(rxBuf, "UNKNOWN"))    // card not registered: show its ID
        {
          sprintf(strCopy, "ID:%02X%02X%02X%02X",
                  rfidBuf[0], rfidBuf[1], rfidBuf[2], rfidBuf[3]);
          msgTime = 3000;
          Beep(2, 100, 100);                      // two beeps: not allowed
        }
        else if (got > 0)                                 // DENY for another reason
        {
          strcpy(strCopy, "DENIED     ");
          msgTime = 2000;
          Beep(2, 100, 100);                      // two beeps: not allowed
        }
        else                                              // dashboard not running
        {
          strcpy(strCopy, "NO SERVER  ");
          msgTime = 2000;
          Beep(3, 60, 60);                        // three quick beeps: laptop not answering
        }
        SSD1306_GotoXY(0, 0);
        SSD1306_Puts(strCopy, &Font_11x18, 1);
        SSD1306_UpdateScreen();
        showingMsg = 1;
        msgShownAt = HAL_GetTick();
      }
    }
    else
    {
      // card counts as removed after 10 empty polls (about 0.5 s)
      if (missCount < 10) missCount++;
      else cardHeld = 0;
    }


    // close the bolt after OPEN_TIME_MS, but only once the door is CLOSED
    if (unlocked && HAL_GetTick() - unlockedAt >= OPEN_TIME_MS &&
        doorState == DOOR_CLOSED)
    {
      __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_LOCKED);
      unlocked = 0;
    }

    // when the message time is over, go back to the kit status
    if (showingMsg && HAL_GetTick() - msgShownAt >= msgTime)
    {
      showingMsg = 0;
      previous = -1;   // forces the kit line to be redrawn
    }


    // ---- IR sensor: kit present when IR_OUT = 0 ----
    int present = (HAL_GPIO_ReadPin(IR_OUT_GPIO_Port, IR_OUT_Pin) == GPIO_PIN_RESET);
    int topState = leak ? 2 : present;     // 2 = water warning, 1 = kit, 0 = empty
    if (!showingMsg && topState != previous)
    {
      SSD1306_GotoXY(0, 0);
      if (topState == 2)      SSD1306_Puts("WATER LEAK!", &Font_11x18, 1);
      else if (topState == 1) SSD1306_Puts("KIT PRESENT", &Font_11x18, 1);
      else                    SSD1306_Puts("SLOT EMPTY ", &Font_11x18, 1);
      SSD1306_UpdateScreen();
      previous = topState;
    }


    // ---- DHT11: read every 2 seconds ----
    if (HAL_GetTick() - lastDht >= 2000)
    {
      lastDht = HAL_GetTick();
      if (DHT11_Start())
      {
        RHI = DHT11_Read(); // Relative humidity integral
        RHD = DHT11_Read(); // Relative humidity decimal
        TCI = DHT11_Read(); // Celsius integral
        TCD = DHT11_Read(); // Celsius decimal
        SUM = DHT11_Read(); // Check sum
        if (RHI + RHD + TCI + TCD == SUM)
        {
          sprintf(climateStr, "%d.%dC %d%%  ", TCI, TCD, RHI);   // e.g. 23.4C 55%
          lastTI = TCI; lastTD = TCD; lastRH = RHI; dhtValid = 1;
        }
      }

      // water sensor
      waterRaw = Water_Read();
      leak = (waterRaw < WATER_LIMIT);

      // STATUS message to the laptop, one line of JSON
      {
        const char *doorTxt = (doorState == DOOR_CLOSED) ? "CLOSED" :
                              (doorState == DOOR_OPEN)   ? "OPEN" : "UNKNOWN";
        const char *kitTxt  = (HAL_GPIO_ReadPin(IR_OUT_GPIO_Port, IR_OUT_Pin) == GPIO_PIN_RESET) ? "true" : "false";
        char tempTxt[8], humTxt[6];
        if (dhtValid) { sprintf(tempTxt, "%d.%d", lastTI, lastTD); sprintf(humTxt, "%d", lastRH); }
        else          { strcpy(tempTxt, "null"); strcpy(humTxt, "null"); }
        sprintf(txBuf, "{\"event\":\"STATUS\",\"present\":%s,\"door\":\"%s\",\"door_cm\":%d,\"temp_c\":%s,\"humidity_pct\":%s,\"water\":%d,\"leak\":%s,\"locked\":%s}\n",
                kitTxt, doorTxt, doorCm, tempTxt, humTxt, waterRaw,
                leak ? "true" : "false", unlocked ? "false" : "true");
        Send_Line();
      }

      // line 2 alternates every 2 s: temperature/humidity, then water value
      if (showWater) sprintf(strCopy, "WATER %4d ", waterRaw);
      else           strcpy(strCopy, climateStr);
      showWater = !showWater;
      SSD1306_GotoXY(0, 20);
      SSD1306_Puts(strCopy, &Font_11x18, 1);
      SSD1306_UpdateScreen();
    }


    // ---- HC-SR04: door distance every 200 ms ----
    if (HAL_GetTick() - lastSonar >= 200)
    {
      lastSonar = HAL_GetTick();
      doorCm = HCSR04_Read();

      // which band is this reading in?
      uint8_t band;
      if (doorCm < 0)                     band = DOOR_UNKNOWN;
      else if (doorCm <= DOOR_CLOSED_MAX) band = DOOR_CLOSED;
      else if (doorCm >= DOOR_OPEN_MIN)   band = DOOR_OPEN;
      else                                band = DOOR_UNKNOWN;

      // accept a new state only after 3 readings in a row agree
      if (band == doorCand) { if (doorCount < 3) doorCount++; }
      else { doorCand = band; doorCount = 1; }
      if (doorCount >= 3) doorState = doorCand;

      // e.g. "CLOSED  5cm", "OPEN   25cm", "?      11cm"
      const char *name = (doorState == DOOR_CLOSED) ? "CLOSED" :
                         (doorState == DOOR_OPEN)   ? "OPEN  " : "?     ";
      if (doorCm < 0)
        sprintf(strCopy, "%s  ---", name);   // 11 chars, clears old text
      else
        sprintf(strCopy, "%s%3dcm", name, doorCm);
      SSD1306_GotoXY(0, 40);
      SSD1306_Puts(strCopy, &Font_11x18, 1);
      SSD1306_UpdateScreen();
    }

    // ---- Water alarm: one long beep every second while water is found ----
    if (leak && beepLeft == 0 && HAL_GetTick() - lastAlarm >= 1000)
    {
      lastAlarm = HAL_GetTick();
      Beep(1, 400, 0);
    }
    Buzzer_Update();

    HAL_Delay(50);
    Buzzer_Update();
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};


  /** Initializes the RCC Oscillators according to the specified parameters
in the RCC_OscInitTypeDef structure.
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
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}


/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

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
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{


  /* USER CODE BEGIN SPI1_Init 0 */


  /* USER CODE END SPI1_Init 0 */


  /* USER CODE BEGIN SPI1_Init 1 */


  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */


  /* USER CODE END SPI1_Init 2 */


}


/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{


  /* USER CODE BEGIN TIM1_Init 0 */


  /* USER CODE END TIM1_Init 0 */


  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};


  /* USER CODE BEGIN TIM1_Init 1 */


  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 71;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 19999;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */


  /* USER CODE END TIM1_Init 2 */
  HAL_TIM_MspPostInit(&htim1);


}


/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{


  /* USER CODE BEGIN TIM3_Init 0 */


  /* USER CODE END TIM3_Init 0 */


  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};


  /* USER CODE BEGIN TIM3_Init 1 */


  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 71;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */


  /* USER CODE END TIM3_Init 2 */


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
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();


  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);


  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_10|BUZZER_Pin|GPIO_PIN_9, GPIO_PIN_RESET);


  /*Configure GPIO pin : PA4 */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);


  /*Configure GPIO pins : PB0 PB10 BUZZER_Pin PB9 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_10|BUZZER_Pin|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);


  /*Configure GPIO pins : IR_OUT_Pin PB11 */
  GPIO_InitStruct.Pin = IR_OUT_Pin|GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);


  /* USER CODE BEGIN MX_GPIO_Init_2 */


  /* USER CODE END MX_GPIO_Init_2 */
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
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
        where the assert_param error has occurred.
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