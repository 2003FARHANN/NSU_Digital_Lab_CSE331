# Firmware (STM32F103C8T6 "Blue Pill")

C code for the locker board, written with the STM32 HAL library. It reads the five sensors, drives the
OLED, servo and buzzer, and talks to the laptop dashboard over UART.

```
firmware/
├── Core/
│   ├── Inc/        main.h, rc522.h, ssd1306.h, fonts.h, stm32f1xx_hal_conf.h, stm32f1xx_it.h
│   └── Src/        main.c  <- all project logic
│                   rc522.c (RFID driver, clone-chip fix), ssd1306.c + fonts.c (OLED driver)
│                   stm32f1xx_hal_msp.c (pin set-up), stm32f1xx_it.c, system_stm32f1xx.c
├── Drivers/        STM32F1 HAL + CMSIS (from STMicroelectronics, unchanged)
├── hex/            ready-to-flash files
│   ├── NSU_LabMate.hex          final firmware
│   ├── LabMate_SERVO_TEST.hex   servo only: opens / locks every 1.5 s
│   └── LabMate_RFID_TEST.hex    RC522 only: chip version + card ID on the OLED
├── steps/          the project as it grew, one working snapshot per step (see steps/README.md)
├── tests/          source of the two test programs
├── startup_stm32f103xb.s, STM32F103C8Tx_FLASH.ld
└── Makefile        GCC build (optional, Keil users can ignore it)
```

## Flash the ready-made hex (no compiling)

1. Connect the ST-LINK V2 to the Blue Pill SWD header (SWDIO, SWCLK, GND, 3.3V).
2. Move the yellow **BOOT0 jumper to 1** (write mode) and press **RESET**.
3. Open **ST-LINK Utility** → *Target* → *Connect*.
4. *Target* → *Program & Verify* → choose `hex/NSU_LabMate.hex` → *Start*.
5. Move the **BOOT0 jumper back to 0** (run mode) and press **RESET**. A short chirp means the board started.

If something does not move or read, flash `LabMate_SERVO_TEST.hex` or `LabMate_RFID_TEST.hex` to test that
one part alone, then flash the final hex again.

| RFID test shows | Meaning |
|---|---|
| `VER 82 OK` (or 91 / 92) | Reader wired correctly (0x82 = clone chip, works with our driver) |
| `VER 00 BAD` | No answer: check 3.3V, GND and MISO (PA6) |
| `VER FF BAD` | MISO stuck high: MOSI/MISO swapped or SDA (PA4) not connected |

## Build with Keil µVision (what we used in the lab)

1. In **STM32CubeMX** create (or open) the project for **STM32F103C8Tx** with the settings below and
   *Generate Code* for **MDK-ARM V5**.
2. Copy `Core/Src/main.c`, `rc522.c`, `ssd1306.c`, `fonts.c` and `Core/Inc/rc522.h`, `ssd1306.h`, `fonts.h`
   into the generated project (replace `main.c`).
3. In Keil, add `rc522.c`, `ssd1306.c`, `fonts.c` to the *Application/User/Core* group, then **Build (F7)**.
   The project is set to create a `.hex` (*Options → Output → Create HEX File*).

Our own code is always inside `/* USER CODE BEGIN */ … /* USER CODE END */`, so regenerating from
CubeMX keeps it. After *Generate Code*, check that `rc522.c`, `ssd1306.c` and `fonts.c` are still in the
Keil project (CubeMX sometimes drops files it did not create).

### CubeMX settings

| Item | Setting |
|---|---|
| RCC | HSE = Crystal/Ceramic Resonator |
| SYS | Debug = Serial Wire |
| Clock | HSE 8 MHz → PLL **×9** → SYSCLK / HCLK **72 MHz**, APB1 ÷2 (36 MHz), APB2 ÷1 (72 MHz), ADC ÷6 (12 MHz) |
| ADC1 | IN1 (PA1), sampling time 239.5 cycles |
| I2C1 | Fast mode 400 kHz (PB6 SCL, PB7 SDA) |
| SPI1 | Full-duplex master, prescaler 8, CPOL low, CPHA 1 edge (PA5 SCK, PA6 MISO, PA7 MOSI) |
| TIM1 | Channel 1 PWM (PA8), prescaler 71, period 19999 (50 Hz, 1 µs per tick) |
| TIM3 | Internal clock, prescaler 71, period 65535 (1 µs stopwatch) |
| USART1 | Asynchronous, 115200 baud, 8-N-1 (PA9 TX, PA10 RX) |
| GPIO output | PA4 (RC522 SDA/CS), PB0 (RC522 RST), PB9 (DHT11), PB10 (HC-SR04 TRIG), PB12 label **BUZZER** |
| GPIO input | PB1 label **IR_OUT**, PB11 (HC-SR04 ECHO) |

> **Check the clock before every Generate.** If CubeMX shows 16 MHz (PLL ×2), the servo moves to the wrong
> angle and all timing is wrong. It must show 72 MHz.

## Build with GCC (optional)

Needs `arm-none-eabi-gcc` and `make`.

```
make                                                   # -> build/NSU_LabMate.hex
make MAIN=steps/05_card_unlock_door_sensor/main.c TARGET=step05
make MAIN=tests/servo_test.c TARGET=servo_test
```

## Numbers you may need to change

All at the top of `main.c`:

| Name | Value | Meaning |
|---|---|---|
| `SERVO_LOCKED` / `SERVO_OPEN` | 1000 / 2000 | servo pulse in µs |
| `OPEN_TIME_MS` | 5000 | bolt stays open at least this long |
| `DOOR_CLOSED_MAX` / `DOOR_OPEN_MIN` | 8 / 15 | door distance limits in cm (in between = UNKNOWN) |
| `WATER_LIMIT` | 3500 | ADC value below this = water |
| `REPLY_TIMEOUT_MS` | 1500 | wait for the dashboard's answer, then show NO SERVER |
