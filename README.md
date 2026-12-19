<div align="center">

# NSU LabMate

**An RFID smart lab-kit locker that knows who has the kit, locks itself safely, and watches the
storage climate.**

STM32F103C8T6 · RC522 RFID · HC-SR04 · IR · DHT11 · water probe · SG90 servo · OLED · Flask dashboard

![STM32](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B?logo=stmicroelectronics&logoColor=white)
![C](https://img.shields.io/badge/firmware-C%20%2B%20HAL-00599C?logo=c&logoColor=white)
![Python](https://img.shields.io/badge/dashboard-Python%20%2B%20Flask-3776AB?logo=python&logoColor=white)
![Course](https://img.shields.io/badge/NSU-CSE331L%20Section%2005-1f3a5f)
![License](https://img.shields.io/badge/license-MIT%20%2F%20GPL--3.0%20firmware-green)

<img src="docs/images/build-views.jpg" alt="NSU LabMate final build, front and top view" width="860">

[Website](https://YOUR-GITHUB-NAME.github.io/NSU-LabMate/) ·
[Final report (PDF)](docs/report/NSU_LabMate_Final_Report.pdf) ·
[Bangla guides](docs/bn/README.md) ·
[Step-by-step history](CHANGELOG.md)

</div>

---

## Contents

1. [What it does](#what-it-does)
2. [How it works](#how-it-works)
3. [Hardware](#hardware)
4. [Physical layout](#physical-layout)
5. [Firmware](#firmware)
6. [Dashboard](#dashboard)
7. [Serial protocol](#serial-protocol)
8. [Quick start (A to Z)](#quick-start-a-to-z)
9. [How we built it, step by step](#how-we-built-it-step-by-step)
10. [Troubleshooting](#troubleshooting)
11. [Limitations and future work](#limitations-and-future-work)
12. [Repository layout](#repository-layout)
13. [Team](#team)
14. [License](#license)

## What it does

Shared lab kits are usually lent with a paper logbook, so nobody knows for sure who has a kit or whether it
was stored somewhere damp. NSU LabMate solves this for one kit:

- **Card access.** A student taps an RFID card. The board asks the laptop dashboard, and the servo bolt
  opens only if the student may take or return the kit.
- **Borrowing rules.** Only the student who borrowed the kit can return it. Other students get `DENIED`,
  unknown cards show their ID on the OLED so they can be registered.
- **IR-confirmed loans.** Opening the door is not a loan. The dashboard waits up to 15 s for the IR sensor
  to see the kit actually leave or come back before it writes anything.
- **Safe relock.** The HC-SR04 watches the door. The bolt locks again only after 5 s **and** when the door
  reads CLOSED, so it never closes onto an open door.
- **Climate and leak alarm.** DHT11 temperature and humidity every 2 s (warning above 70%), and a water
  probe on the floor that sounds the buzzer.
- **Feedback on the box.** OLED status lines and beep codes (1 = open, 2 = refused, 3 = laptop not
  answering, long = water).
- **Live web dashboard.** Kit status, a top-down drawing of the box built from the sensor data, charts,
  registered cards ranked by on-time returns, system log, loan register with overdue marking, CSV export.
- **Fail-secure.** If the laptop is off, no card opens the locker.

## How it works

<img src="docs/images/block-diagram.png" alt="Block diagram" width="860">

The board does the real-time work (sensors, bolt, display); the laptop keeps the records and the rules.

| # | Where | What happens when a student takes the kit |
|---|---|---|
| 1 | RC522 → STM32 (SPI) | card UID read, e.g. `AA45CC06` |
| 2 | STM32 → laptop (UART) | `{"event":"CARD_SCANNED","uid":"AA45CC06","kit":"KIT-01","present":true}`, OLED `CHECKING...` |
| 3 | dashboard | card registered, no open loan, kit in slot → pending pickup for 15 s |
| 4 | laptop → STM32 | `{"cmd":"ALLOW_PICKUP","session":"L1","name":"Sayed"}` |
| 5 | STM32 | servo to 2000 µs (open), OLED `OPEN Sayed`, 1 beep |
| 6 | IR sensor | kit leaves the slot, next `STATUS` has `"present":false` → loan written |
| 7 | HC-SR04 | door closed (≤ 8 cm, 3 readings) and ≥ 5 s since opening → servo to 1000 µs (locked) |

| Firmware loop | Dashboard decision |
|---|---|
| <img src="docs/images/flowchart-firmware.png" width="420"> | <img src="docs/images/flowchart-dashboard.png" width="420"> |

## Hardware

| Module | Qty | Role | Approx. price (BDT) |
|---|---|---|---|
| STM32F103C8T6 Blue Pill | 1 | main controller, 72 MHz Cortex-M3 | 420 |
| ST-LINK V2 | 1 | programmer + 3.3 V / 5 V supply | ≈ 450 |
| RC522 RFID kit (reader, card, tag) | 1 | student cards, SPI | 215 |
| HC-SR04 ultrasonic | 1 | door open / closed | 90 |
| DHT11 | 1 | temperature, humidity | ≈ 150 |
| IR obstacle sensor (LM393) | 1 | kit in the slot | ≈ 70 |
| Water probe + module | 1 | floor leak, analog | ≈ 90 |
| 0.96" OLED SSD1306 (I2C) | 1 | status display | 340 |
| SG90 micro servo | 1 | bolt | 130 |
| Active buzzer | 1 | beep codes | ≈ 20 |
| FT232RL USB-UART adapter | 1 | link to the laptop (jumper on 3.3 V) | 348 |
| Breadboards, jumper wires, foam board, hinge | – | wiring and enclosure | ≈ 740 |
| **Total** | | | **≈ 3,063** |

Prices are typical Dhaka retail prices (December 2026); `≈` = approximate.

<img src="docs/images/modules.jpg" alt="Modules used" width="860">

### Pin map

| Module pin | Blue Pill pin | Peripheral |
|---|---|---|
| RC522 SDA (chip select) | PA4 | GPIO output |
| RC522 SCK / MISO / MOSI | PA5 / PA6 / PA7 | SPI1, 9 MHz |
| RC522 RST | PB0 | GPIO output |
| IR sensor OUT | PB1 | GPIO input (LOW = kit present) |
| HC-SR04 TRIG / ECHO | PB10 / PB11 | GPIO; ECHO timed with TIM3 (PB11 is 5 V tolerant) |
| DHT11 DATA | PB9 | GPIO, single wire |
| Water probe AO | PA1 | ADC1 channel 1 |
| OLED SCL / SDA | PB6 / PB7 | I2C1, 400 kHz, address 0x3C |
| Servo signal (orange) | PA8 | TIM1 CH1 PWM, 50 Hz |
| Buzzer + | PB12 | GPIO output |
| FT232 RX / TX | PA9 (TX) / PA10 (RX) | USART1, 115200 8-N-1 |
| ST-LINK V2 | SWDIO, SWCLK, GND, 3.3V, 5V | programming and power |

**Power:** the 5 V rail feeds only the servo and the HC-SR04; everything else is on the 3.3 V rail; all
grounds are common.

<img src="docs/images/wiring-diagram.png" alt="Wiring diagram" width="860">

Every module's own pins, explained (Bangla): [module-pins-bn.png](docs/images/module-pins-bn.png)

## Physical layout

The enclosure is a white foam-board box. The front wall has a fixed left half (user interface) and a hinged
door on the right.

<img src="docs/images/build-top-annotated.jpg" alt="Top view with numbered parts" width="560">

| No. | Part | Where |
|---|---|---|
| 1 | OLED | top edge of the fixed front panel, facing out |
| 2 | RC522 reader | outside of the fixed front panel; tap the card on it |
| 3 | Buzzer | outside of the fixed panel |
| 4 | Blue Pill on breadboard | inner front-left corner |
| 5 | DHT11 | on the breadboard, inside the box |
| 6 | Water probe | on the floor next to the partition |
| 7 | Partition wall | separates electronics and kit |
| 8 | IR sensor | small stand facing the kit area |
| 9 | Kit area | back right |
| 10 | HC-SR04 | stand facing the door |
| 11 | Servo bolt | inner front-right corner; its horn holds the door's free edge |
| 12 | Door | right half of the front wall, metal hinge |
| 13 | FT232RL | outside the left wall |
| 14 | ST-LINK V2 | outside on the base |

## Firmware

C with the STM32 HAL, configured in STM32CubeMX and built in Keil µVision 5. Everything is in
[`firmware/`](firmware/README.md): sources, drivers, ready-to-flash `.hex` files, a GCC `Makefile`, the
step-by-step snapshots and two test programs.

| Setting | Value |
|---|---|
| Clock | HSE 8 MHz × PLL 9 = **72 MHz**, APB1 36 MHz, ADC 12 MHz |
| TIM1 | prescaler 71, period 19999 → 50 Hz PWM; 1000 µs = locked, 2000 µs = open |
| TIM3 | prescaler 71, free-running 1 µs stopwatch (HC-SR04 echo, DHT11 bits) |
| Loop | non-blocking: door every 200 ms, climate + water + `STATUS` every 2 s, buzzer state machine |

Flash in 30 seconds: BOOT0 jumper to 1 → ST-LINK Utility → *Program & Verify*
`firmware/hex/NSU_LabMate.hex` → BOOT0 back to 0 → RESET. Details and CubeMX settings:
[firmware/README.md](firmware/README.md).

| Board view | Enabled peripherals |
|---|---|
| <img src="docs/images/cubemx-pinout.png" width="420"> | <img src="docs/images/cubemx-peripherals.png" width="420"> |

## Dashboard

Python 3 + Flask + pySerial + SQLite, in [`dashboard/`](dashboard/README.md). Offline, no CDN.

```
cd dashboard
python -m pip install -r requirements.txt
python app.py --port COM13        # real locker
python app.py --demo              # no hardware
```

Open http://127.0.0.1:5000. On Windows just double-click `run_dashboard.bat` or `run_demo.bat`.

<img src="docs/images/dashboard-live.png" alt="Live dashboard" width="860">
<img src="docs/images/dashboard-history-log.png" alt="Charts, operators and system log" width="860">

## Serial protocol

One JSON object per line, 115200 baud.

```text
board  -> {"event":"STATUS","present":true,"door":"CLOSED","door_cm":6,"temp_c":21.9,
           "humidity_pct":53,"water":3578,"leak":false,"locked":true}          (every 2 s)
board  -> {"event":"CARD_SCANNED","uid":"AA45CC06","kit":"KIT-01","present":true}
laptop -> {"cmd":"ALLOW_PICKUP","session":"L1","name":"Sayed"}
laptop -> {"cmd":"ALLOW_RETURN","session":"L2","name":"Sayed"}
laptop -> {"cmd":"DENY","reason":"UNKNOWN" | "BORROWED" | "CHECK_SLOT"}
```

| Locker shows | Meaning |
|---|---|
| `OPEN <name>`, 1 beep | allowed; bolt open |
| `ID:XXXXXXXX`, 2 beeps | unknown card; register it on the dashboard |
| `DENIED`, 2 beeps | kit is with someone else, or records and slot disagree |
| `NO SERVER`, 3 beeps | no reply in 1.5 s; is the dashboard running? |
| `WATER LEAK!`, long beeps | water on the floor |

## Quick start (A to Z)

1. **Wire** everything as in the [pin map](#pin-map). Servo and HC-SR04 on 5 V, the rest on 3.3 V,
   common ground. FT232 jumper on 3.3 V, TX↔RX crossed.
2. **Flash** `firmware/hex/NSU_LabMate.hex` with the ST-LINK (BOOT0 = 1 to write, 0 to run, then RESET).
   You hear a short chirp and the OLED shows three lines.
3. **Install** the dashboard: `python -m pip install -r dashboard/requirements.txt`.
4. **Find the COM port** of the FT232 in Device Manager → Ports (ours was COM13).
5. **Run** `python dashboard/app.py --port COM13` and open http://127.0.0.1:5000.
   The top bar must say **Locker online**.
6. **Register** your card: tap it, copy the ID into *Operators*, type an English name, *Register card*.
7. **Borrow:** tap, open the door, take the kit within 15 s, close the door. Status becomes DEPLOYED.
8. **Return:** tap, put the kit back within 15 s, close the door. Status becomes SECURED.

Full Bangla walk-throughs: [setup guide](docs/bn/01-setup-guide.md), [pin notebook](docs/bn/02-pin-notebook.md),
[guidebook with demo script](docs/bn/03-guidebook.md), [study guide with viva Q&A](docs/bn/04-study-guide.md).

## How we built it, step by step

We added one module at a time and tested it before moving on. Every stage is kept as a working snapshot in
[`firmware/steps/`](firmware/steps/README.md), and [CHANGELOG.md](CHANGELOG.md) lists what changed and
which problems we fixed at each step.

| Step | Added |
|---|---|
| 1 | DHT11 + OLED |
| 2 | IR kit sensor, non-blocking loop |
| 3 | RC522 card reader (clone-chip fix) |
| 4 | RFID self-test, servo PWM, 5 V rail |
| 5 | Card unlock, HC-SR04 door sensor, safe relock |
| 6 | Water leak sensor (ADC) |
| 7 | UART status messages to the laptop |
| 8 | Dashboard decides who may open; IR-confirmed loans |
| 9 | Buzzer beep codes, final dashboard → **v1.0** |

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| `NO SERVER` on every tap | dashboard not running, or COM port busy | close miniterm/Arduino IDE, run `app.py --port COMx` |
| Dashboard `Locker offline` | FT232 unplugged, TX/RX not crossed, wrong COM | Device Manager; PA9 → RX, PA10 ← TX, common GND |
| Card does nothing | RC522 wiring or solder joint | flash `LabMate_RFID_TEST.hex`: `VER 82/91/92` = OK, `00` = power/MISO, `FF` = MOSI/MISO swapped |
| `OPEN` shown but servo does not move | no 5 V on the servo, or clock not 72 MHz | 5 V rail + common GND; check CubeMX clock; flash `LabMate_SERVO_TEST.hex` |
| Bolt never re-locks | door not reading CLOSED | door distance must be ≤ 8 cm when closed; check HC-SR04 5 V and PB10/PB11 |
| `door_cm` = −1 | no echo | HC-SR04 VCC must be 5 V |
| OLED blank | I2C wiring | SCL PB6, SDA PB7, 3.3 V |
| `WATER LEAK!` when dry | wet probe or AO on wrong pin | dry the probe; AO → PA1 |
| Kit taken but no loan | IR did not change within 15 s | adjust the IR potentiometer until its LED follows the kit |
| Board keeps resetting | servo on 3.3 V or weak ground | move servo to 5 V rail, firm GND |
| ST-LINK Utility cannot connect | BOOT0 still at 0 | BOOT0 = 1, RESET, connect again |

## Limitations and future work

- Needs the laptop and USB cable → an ESP32 / Wi-Fi version with the dashboard on a server.
- No laptop = no borrowing → a small offline list of admin cards on the board.
- MIFARE UIDs can be copied and the UART messages are not authenticated → card + PIN or fingerprint,
  and a shared secret on each message.
- If the HC-SR04 fails the door never reads CLOSED → a reed switch as a second door sensor.
- One slot, one kit → an RFID tag on each kit and several slots.
- The servo holds only while powered → a solenoid lock with battery backup; ESP32-CAM photo of each user.

## Repository layout

```
NSU-LabMate/
├── firmware/           STM32 code, drivers, hex files, Makefile
│   ├── Core/           main.c + RFID and OLED drivers
│   ├── hex/            NSU_LabMate.hex, servo and RFID test hex
│   ├── steps/          9 stages of the project, each builds
│   └── tests/          servo and RFID test programs
├── dashboard/          Flask + SQLite web dashboard (run_dashboard.bat, run_demo.bat)
├── docs/
│   ├── index.html      project website (GitHub Pages)
│   ├── theme/          LabMate website theme (CSS + fonts + example card)
│   ├── images/         diagrams, photos, screenshots
│   ├── report/         final report (PDF and Word)
│   └── bn/             Bangla guides: setup, pin notebook, guidebook, study guide
├── .github/workflows/  builds the firmware and checks the dashboard on every push
├── CHANGELOG.md        step-by-step history
├── THIRD_PARTY_NOTICES.md
└── LICENSE
```

## Team

CSE331L (Microprocessor Interfacing and Embedded Systems Lab), Section 05, Group 1, Fall 2026,
North South University. Faculty: Mr. Acramul Haque Kabir (ACQ). Lab instructor: Jannat Sultana.

| Member | Role |
|---|---|
| Sayeed Mortuza | Software: STM32 firmware, CubeMX, serial link, dashboard back end |
| Khandakar Atikur Ahsan | Software: STM32 firmware, CubeMX, serial link, dashboard back end |
| MD Farhan | Hardware: circuit, soldering, power rails, sensor and servo mounting, enclosure |
| Mahtab Uddin Ahmed Bhuiyan | Hardware: circuit, soldering, power rails, sensor and servo mounting, enclosure |
| All four | Project idea, locking and loan logic, setup, testing, report and demo |

The visual design of the web dashboard and the project website was produced with Claude Code, an AI
coding assistant; the team chose the features, reviewed and tested the result, and connected it to the
firmware.

## License

- Dashboard, website theme and documentation: [MIT](LICENSE)
- Firmware (`firmware/`): [GPL-3.0-or-later](firmware/LICENSE), because it includes the GPL SSD1306 driver
- STM32 HAL / CMSIS, fonts and other third-party parts keep their own licenses:
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
