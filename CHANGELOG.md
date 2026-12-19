# Changelog

How NSU LabMate was built, step by step. The firmware snapshot of every step is in
[`firmware/steps/`](firmware/steps/README.md).

## v1.0 — Final version (CSE331L demo, 19 December 2026)

- Active buzzer on PB12 with beep codes: 1 beep = door opened, 2 = card refused, 3 quick = laptop not
  answering, long beep every second = water, short chirp at power-on. Runs without blocking the loop.
- Climate text buffer enlarged from 15 to 20 bytes (fixed a possible overflow).
- Cyberpunk-style web dashboard: live top-down drawing of the box, copy of the OLED screen,
  temperature/humidity charts, operators ranked by on-time returns (XP), system log, loan register with
  overdue marking, CSV export, optional admin PIN and phone access (`--pin`, `--host`).
- Final report, Bangla guides, project website and theme.

## v0.8 — The dashboard decides (step 8)

- The board sends `CARD_SCANNED` and waits up to 1.5 s for the answer:
  `ALLOW_PICKUP` / `ALLOW_RETURN` open the bolt, `DENY` shows `DENIED` or the card ID,
  no answer shows `NO SERVER` (the locker stays locked: fail-secure).
- Rules in the dashboard: only the borrower can return the kit, others get `BORROWED`,
  records that disagree with the slot give `CHECK_SLOT`.
- A loan is written only when the IR sensor confirms the kit left or came back within 15 s.
- Fixed: the "check slot" rule was tested before the "borrowed" rule, so the wrong reason was shown.

## v0.7 — Talking to the laptop (step 7)

- USART1 at 115200 baud through an FT232RL adapter.
- JSON `STATUS` line every 2 s (kit, door, distance, temperature, humidity, water, lock).
- First Flask + SQLite dashboard that only listened.
- Fixed: TX and RX were not crossed (tested with a loopback first); pySerial was missing on the laptop;
  the COM port was held by a terminal program; the dashboard had been started in demo mode.

## v0.6 — Water leak sensor (step 6)

- Water probe on ADC1 (PA1), calibrated at start, 239.5-cycle sampling. Below 3500 = `WATER LEAK!`.
- OLED line 2 alternates between temperature/humidity and the water value.

## v0.5 — Card unlock and door sensor (step 5)

- One fixed card opens the SG90 servo bolt (PWM 1000 µs locked, 2000 µs open).
- HC-SR04 door sensor: ≤ 8 cm CLOSED, ≥ 15 cm OPEN, state changes after 3 equal readings.
- Bolt re-locks after 5 s, and only when the door is CLOSED.
- DHT11 microsecond delay moved from TIM1 to TIM3 (TIM1 now drives the servo).

## v0.4 — RFID self-test and servo PWM (step 4)

- RC522 self-test at start-up (chip version and antenna register on the OLED).
- TIM1 set to 50 Hz PWM on PA8 for the servo; TIM3 added.
- Fixed: the servo had no 5 V supply. Added a separate 5 V rail for the servo and HC-SR04, common ground.

## v0.3 — RFID reader (step 3)

- RC522 on SPI1 shows the 4-byte card ID once per tap.
- Fixed: our module is a clone (VersionReg 0x82). It read cards only after two 50 ms waits after reset
  and maximum antenna gain (RFCfgReg = 0x70).
- Fixed: `rc522.h` was in the wrong folder; `rc522.c` disappeared from the Keil project after
  *Generate Code*; `fonts.c` was added twice.

## v0.2 — IR kit sensor (step 2)

- IR obstacle sensor on PB1: `KIT PRESENT` / `SLOT EMPTY` on the OLED.
- DHT11 read every 2 s by the system tick instead of `HAL_Delay(2000)`, so the loop never stops.
- SPI1 configured for the RFID reader.
- Fixed: PB1 was configured as an output, so the IR value never changed.

## v0.1 — DHT11 and OLED (step 1)

- STM32F103C8T6 at 72 MHz, DHT11 on PB9, SSD1306 OLED on I2C1.
- Temperature in °C and °F and humidity every 2 s.

## Hardware fixes during assembly

- Loose solder joints on the RC522 and servo headers made both stop working at once.
  Re-soldered and checked each part with `LabMate_RFID_TEST.hex` and `LabMate_SERVO_TEST.hex`.
- CubeMX once regenerated the clock as 16 MHz (PLL ×2); the servo and timing went wrong until it was
  set back to 72 MHz (PLL ×9).
