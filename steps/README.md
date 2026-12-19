# Step by step: how the firmware grew

We did not write the locker in one go. We added one module at a time, tested it on the breadboard, and
only then moved on. Each folder here is the complete `main.c` at the end of that step, so you can flash
any stage and see the project as it was. Every snapshot builds:

```
make MAIN=steps/03_rfid_reader/main.c TARGET=step03
```

All steps use the same `Core/` drivers and the same wiring as the final build; a step simply ignores the
parts it does not use yet.

| Step | Folder | What was added | What we learned / fixed |
|---|---|---|---|
| 1 | `01_dht11_oled` | DHT11 temperature + humidity on the OLED (°C, °F, %), read every 2 s. Started from a DHT11 + OLED lab tutorial. | TIM1 used as a 1 µs timer for the DHT11 bit timing. |
| 2 | `02_ir_sensor` | IR sensor on PB1: OLED top line shows `KIT PRESENT` / `SLOT EMPTY`. DHT11 read without blocking (every 2 s by the tick). SPI1 configured for the RFID reader. | PB1 was first set as an **output** in CubeMX, so the IR value never changed. Fixed to GPIO input. |
| 3 | `03_rfid_reader` | RC522 on SPI1: the card ID is shown on the OLED, once per tap. | The reader is a **clone** (VersionReg 0x82); it only read cards after extra reset delays and maximum antenna gain (in `rc522.c`). |
| 4 | `04_rfid_test_servo_pwm` | RC522 self-test on start (shows chip version and antenna register), TIM1 changed to 50 Hz PWM for the servo, TIM3 added. | The servo did not move on 3.3 V; it needs its own 5 V supply with a common ground. |
| 5 | `05_card_unlock_door_sensor` | One fixed card opens the servo bolt; HC-SR04 measures the door (CLOSED ≤ 8 cm, OPEN ≥ 15 cm, 3 equal readings); the bolt re-locks after 5 s only when the door is closed. | The bolt locks only when the door reads CLOSED, so it never closes onto an open door. The DHT11 microsecond delay moved to TIM3 because TIM1 now drives the servo. |
| 6 | `06_water_leak_sensor` | Water probe on ADC1 (PA1): `WATER LEAK!` below 3500; OLED line 2 alternates climate / water value. | ADC needs calibration once at start; long sampling time gives stable readings. |
| 7 | `07_uart_status_to_laptop` | USART1 115200 to the FT232: a JSON `STATUS` line every 2 s and a `CARD_SCANNED` line on every tap. The laptop only listens. | TX and RX must be crossed; tested with a loopback first. |
| 8 | `08_dashboard_decides` | The board asks the dashboard and waits up to 1.5 s: `ALLOW_PICKUP` / `ALLOW_RETURN` opens, `DENY` shows `DENIED` or the card ID, no reply shows `NO SERVER`. The fixed card in the code is gone. | The rules (who may borrow, IR-confirmed loans) now live in the dashboard. |
| 9 | `../Core/Src/main.c` | **Final.** Active buzzer on PB12 with beep codes (1 = open, 2 = refused, 3 = no server, long = water), non-blocking. | The climate text buffer was 15 bytes and could overflow (compiler warning in steps 5–8); enlarged to 20. |

Steps 1–4 are the code from our Keil project as it was at each stage; steps 5–8 are the versions we
merged on the way to the final firmware. Only the comment header and characters lost while copying the
code through chat were repaired.
