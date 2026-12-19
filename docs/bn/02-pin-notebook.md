# NSU LabMate: পিন নোটবুক

Dec 15, 2026 · NSU LabMate Team (CSE331L Section 05, Group 1)

সবকিছু হারিয়ে গেলেও এই নোটবুক দেখে লকারটা একদম শুরু থেকে আবার বানানো যাবে: কোন যন্ত্র STM32-এর কোন পিনে, পাওয়ার কোথা থেকে, CubeMX-এ কী সেটিং, আর কোন ফাইল কোথায়।

## এক নজরে: পিন ডায়াগ্রাম

![Blue Pill pin diagram](../images/pin-diagram-bn.png)

![Module pins](../images/module-pins-bn.png)

রঙিন গোল = ব্যবহৃত পিন, ফাঁপা গোল = খালি পিন। প্রতিটা রঙিন লাইন একটা পিন থেকে সেই যন্ত্রের নির্দিষ্ট পিনে যায়, যেমন B10 থেকে HC-SR04-এর TRIG।

## পিনের পুরো তালিকা (STM32 পিন ধরে)

১৬টা সিগন্যাল পিন ব্যবহার হয়েছে, সাথে পাওয়ার আর প্রোগ্রামিংয়ের সংযোগ। CubeMX-এর User Label আর কোডের নাম শেষ কলামে দেওয়া আছে, যাতে কোড আর তার দুটোই মেলানো যায়।

| STM32 পিন | যন্ত্র | যন্ত্রের পিন | CubeMX মোড | কোডে নাম |
| --- | --- | --- | --- | --- |
| PA1 | পানির প্রোব HW-103 | AO | ADC1\_IN1 | `Water_Read()` |
| PA4 | RC522 | SDA (CS) | GPIO\_Output | rc522.c |
| PA5 | RC522 | SCK | SPI1\_SCK | `hspi1` |
| PA6 | RC522 | MISO | SPI1\_MISO | `hspi1` |
| PA7 | RC522 | MOSI | SPI1\_MOSI | `hspi1` |
| PA8 | SG90 সার্ভো | কমলা (সিগন্যাল) | TIM1\_CH1 (PWM) | `htim1` |
| PA9 | FT232 লাল অ্যাডাপ্টার | RX | USART1\_TX | `huart1` |
| PA10 | FT232 লাল অ্যাডাপ্টার | TX | USART1\_RX | `huart1` |
| PB0 | RC522 | RST | GPIO\_Output | rc522.c |
| PB1 | IR সেন্সর | OUT | GPIO\_Input | `IR_OUT` |
| PB6 | OLED | SCL | I2C1\_SCL | `hi2c1` |
| PB7 | OLED | SDA | I2C1\_SDA | `hi2c1` |
| PB9 | DHT11 | DATA | GPIO\_Output | `DHT11_PIN` |
| PB10 | HC-SR04 | TRIG | GPIO\_Output | `TRIG_PIN` |
| PB11 | HC-SR04 | ECHO | GPIO\_Input | `ECHO_PIN` |
| PB12 | বাজার XC1212X | + (লম্বা পা) | GPIO\_Output, Low | `BUZZER` |
| 3.3 | 3.3V রেইল | ST-LINK 3.3V | — | — |
| G | GND রেইল | সব GND | — | — |
| SWDIO, SWCLK | ST-LINK V2 | SWDIO, SWCLK | SYS: Serial Wire | — |

PA9 থেকে অ্যাডাপ্টারের RX-এ, আর অ্যাডাপ্টারের TX থেকে PA10-এ: TX আর RX সবসময় উল্টো করে জোড়া লাগে।

## পাওয়ার: 3.3V, 5V আর GND রেইল

সব পাওয়ার আসে ST-LINK থেকে, বোর্ডের নিজের 5V পিন খালি থাকে। ব্রেডবোর্ডে তিনটা রেইল:

| রেইল | কোথা থেকে | কারা ব্যবহার করে |
| --- | --- | --- |
| 3.3V | ST-LINK-এর 3.3V পিন (বোর্ডের 3.3 পিনেও যায়) | STM32, OLED, RC522, IR, DHT11, পানির প্রোব |
| 5V | ST-LINK-এর 5V পিন, আলাদা রেইলে | শুধু সার্ভো (লাল তার) আর HC-SR04 (VCC) |
| GND | ST-LINK-এর GND | সবাই: বোর্ড, প্রতিটা যন্ত্র, FT232-এর GND |

- 5V রেইল কখনো 3.3V রেইল বা বোর্ডের 3.3 পিনে লাগবে না।
- IR অবশ্যই 3.3V-এ। এর OUT যায় PB1-এ, আর PB1 5V সহ্য করে না।
- HC-SR04-এর ECHO 5V দেয়, কিন্তু PB11 5V সহ্য করে, তাই সরাসরি লাগানো যায় (ভাগক রোধ লাগে না)।
- FT232 লাল অ্যাডাপ্টারের জাম্পার 3.3V-এ থাকবে, আর তার VCC পিন খালি থাকবে।
- সার্ভো ঘোরার সময় বোর্ড রিসেট হলে 5V আর GND-এর মাঝে 100–470 µF ক্যাপাসিটর দাও।

## যন্ত্র ধরে ধরে তার লাগানো

প্রতিটা যন্ত্রের সব পিন। যন্ত্রের গায়ে লেখা নাম দেখে মেলাও, কারণ একই যন্ত্রের আলাদা মডেলে পিনের ক্রম আলাদা হতে পারে। একটা একটা করে লাগাও, আর প্রতিটার পর পরীক্ষা করো।

| যন্ত্র | পিন → কোথায় | পরীক্ষা কীভাবে |
| --- | --- | --- |
| OLED 0.96" (I2C) | VCC → 3.3V, GND → GND, SCL → PB6, SDA → PB7 | চালু করলে তিন লাইন আসে |
| IR সেন্সর | VCC → 3.3V, GND → GND, OUT → PB1 | হাত সামনে ধরলে KIT PRESENT |
| DHT11 | VCC → 3.3V, DATA → PB9, GND → GND | দ্বিতীয় লাইনে তাপমাত্রা |
| RC522 | 3.3V → 3.3V, RST → PB0, GND → GND, IRQ খালি, MISO → PA6, MOSI → PA7, SCK → PA5, SDA → PA4 | লাল বাতি জ্বলে; কার্ড ছোঁয়ালে ID আসে |
| SG90 সার্ভো | বাদামি → GND, লাল → 5V রেইল, কমলা → PA8 | গ্রহণযোগ্য কার্ডে ঘোরে |
| HC-SR04 | VCC → 5V রেইল, TRIG → PB10, ECHO → PB11, GND → GND | তৃতীয় লাইনে cm |
| পানির প্রোব HW-103 | VCC → 3.3V, GND → GND, DO খালি, AO → PA1 | শুকনোতে প্রায় 4046, পানিতে প্রায় 2874 |
| বাজার XC1212X (Active) | + (লম্বা পা) → PB12, অন্য পা → GND | চালু হওয়ার সময় ছোট চিপ |
| FT232 লাল অ্যাডাপ্টার (HW-417B) | TX → PA10, RX → PA9, GND → G, VCC খালি, জাম্পার 3.3V | ল্যাপটপে COM13, ড্যাশবোর্ডে "Locker online" |
| ST-LINK V2 | SWDIO → SWDIO, SWCLK → SWCLK, GND → GND, 3.3V → 3.3V; 5V → শুধু 5V রেইল | ST-LINK Utility-তে Connect হয় |

**RC522 সম্পর্কে মনে রাখো:** এটা ক্লোন চিপ (VersionReg = 0x82)। সাধারণ rc522.c দিয়ে কার্ড পড়ে না। আমাদের ঠিক করা rc522.c লাগবে, যেটাতে `MFRC522_Init`-এ দুটো `HAL_Delay(50)` আর `RFCfgReg = 0x70` আছে।

## CubeMX একদম নতুন করে সেটআপ

.ioc ফাইল হারিয়ে গেলে এই ক্রমে নতুন প্রজেক্ট বানাও। শেষে আমাদের main.c পুরোটা বসাবে, তাই এখানকার সেটিং শুধু পিনগুলো ঠিক করার জন্য।

1. **New Project:** চিপ খুঁজে STM32F103C8Tx বেছে নাও।
2. **System Core → RCC:** High Speed Clock (HSE) = Crystal/Ceramic Resonator।
3. **System Core → SYS:** Debug = Serial Wire।
4. **Clock Configuration** ট্যাব: PLL Source Mux = HSE, PLLMul = ×9, System Clock Mux = PLLCLK, HCLK = **72 MHz**, APB1 ÷2, APB2 ÷1, ADC Prescaler ÷6।
5. **GPIO** (চিপের ছবিতে পিনে ক্লিক করে):
   - PA4 = GPIO\_Output (RC522 SDA)
   - PB0 = GPIO\_Output (RC522 RST)
   - PB1 = GPIO\_Input, User Label **IR\_OUT**
   - PB9 = GPIO\_Output (DHT11)
   - PB10 = GPIO\_Output (TRIG)
   - PB11 = GPIO\_Input (ECHO)
   - PB12 = GPIO\_Output, Output level **Low**, User Label **BUZZER**
6. **Connectivity → I2C1:** I2C, Speed Mode = Fast Mode (400 kHz)। পিন PB6/PB7 নিজে থেকে আসবে।
7. **Connectivity → SPI1:** Full-Duplex Master, Prescaler = 8, CPOL Low, CPHA 1 Edge, NSS = Disable (সফটওয়্যারে)।
8. **Timers → TIM1:** Clock Source = Internal Clock, Channel1 = PWM Generation CH1 (PA8), Prescaler = 71, Counter Period = 19999।
9. **Timers → TIM3:** Clock Source = Internal Clock, Prescaler = 71, Counter Period = 65535।
10. **Analog → ADC1:** IN1 টিক (PA1), Rank 1 এর Sampling Time = 239.5 Cycles।
11. **Connectivity → USART1:** Mode = Asynchronous, Baud Rate = 115200, 8 bit, None, 1 stop।
12. **Project Manager:** নাম দাও, Toolchain = **MDK-ARM**, তারপর **Generate Code**।

টাইমারের 71 আর 19999 সংখ্যা **72 MHz** ঘড়ি ধরে হিসাব করা: ১ তিক = ১ মাইক্রোসেকেন্ড। ঘড়ি ভুল হলে সার্ভো, DHT11 আর HC-SR04 তিনটাই ভুল কাজ করবে।

## কোড আর লাইব্রেরি ফাইল কোথায় যায়

ফার্মওয়্যারের জন্য ছয়টা ফাইল লাগে। main.c আর rc522.c আছে `NSU_LabMate_Full.zip`-এর `firmware` ফোল্ডারে; বাকিগুলো আসে MicroPeta-এর OLED আর RFID টিউটোরিয়াল থেকে।

| ফাইল | কোথায় রাখবে | কোথা থেকে |
| --- | --- | --- |
| main.c | Core/Src (পুরো লেখা বদলে পেস্ট) | zip-এর firmware/main.c |
| rc522.c | Core/Src | zip-এর firmware/rc522.c (ক্লোন চিপের জন্য ঠিক করা) |
| rc522.h | Core/Inc | MicroPeta RFID টিউটোরিয়াল |
| fonts.c, ssd1306.c | Core/Src | MicroPeta OLED টিউটোরিয়াল (Video 40) |
| fonts.h, ssd1306.h | Core/Inc | MicroPeta OLED টিউটোরিয়াল |

**Keil-এ**

1. বামে Application/User/Core গ্রুপে ডান-ক্লিক করে Add Existing Files: fonts.c, ssd1306.c, rc522.c। একই ফাইল দুবার যোগ হলে একটা সরাও।
2. Options for Target → Output → **Create HEX File** টিক দাও।
3. Build (F7), ০ Error।
4. হলুদ BOOT জাম্পার Write Mode → ST-LINK Utility দিয়ে hex ফ্ল্যাশ → Read Mode → RESET। একটা ছোট চিপ শোনা যাবে।

CubeMX প্রতিবার Generate করলে Keil প্রজেক্ট থেকে rc522.c বাদ পড়তে পারে (তখন Undefined symbol MFRC522\_ error আসে)। তখন ধাপ ১ আবার করো।

**main.c-এর ওপরে যে সংখ্যাগুলো বাক্স অনুযায়ী বদলাতে হতে পারে**

| নাম | এখন | কী |
| --- | --- | --- |
| `SERVO_LOCKED` | 1000 | ছিটকিনি বন্ধের পালস (µs) |
| `SERVO_OPEN` | 2000 | ছিটকিনি খোলার পালস (µs) |
| `OPEN_TIME_MS` | 5000 | খোলার পর অন্তত এত ms; তারপর দরজা CLOSED হলে তবেই লক |
| `DOOR_CLOSED_MAX` | 8 | এত cm বা কম = দরজা বন্ধ |
| `DOOR_OPEN_MIN` | 15 | এত cm বা বেশি = দরজা খোলা (মাঝে UNKNOWN) |
| `WATER_LIMIT` | 3500 | এর নিচে = পানি |
| `REPLY_TIMEOUT_MS` | 1500 | ল্যাপটপের উত্তরের জন্য অপেক্ষা; না এলে NO SERVER |

## ল্যাপটপের ড্যাশবোর্ড আবার চালানো

নতুন বা ফরম্যাট করা ল্যাপটপে পাঁচ ধাপে ড্যাশবোর্ড চালু হয়।

1. Python ইনস্টল করো (python.org, "Add to PATH" টিক দিয়ে)।
2. FT232 অ্যাডাপ্টার লাগিয়ে Device Manager → Ports-এ দেখো কোন COM নম্বর পেল (আগে ছিল COM13)। না দেখালে FTDI ড্রাইভার বসাও।
3. zip-এর `dashboard` ফোল্ডারে PowerShell খুলে: `python -m pip install flask pyserial`
4. পুরনো `labmate.db` থাকলে এই ফোল্ডারে রাখো। এতে কার্ড আর লোনের হিসাব ফিরে আসবে।
5. `python app.py --port COM13` (তোমার COM নম্বর দিয়ে), তারপর ব্রাউজারে `http://127.0.0.1:5000`।

বোর্ড আর ল্যাপটপ একে অপরের সাথে এক লাইনের JSON-এ কথা বলে, 115200 baud-এ:

- বোর্ড প্রতি ২ সেকেন্ডে পাঠায় `{"event":"STATUS", ...}`, আর কার্ড ছোঁয়ালে `{"event":"CARD_SCANNED","uid":"..."}`
- ল্যাপটপ উত্তর দেয় `{"cmd":"ALLOW_PICKUP"|"ALLOW_RETURN"|"DENY", ...}`; ১.৫ সেকেন্ডে উত্তর না এলে OLED-এ NO SERVER

## খালি পিন, ভবিষ্যতের জন্য

নতুন কিছু যোগ করতে চাইলে (যেমন ESP32-CAM, কিপ্যাড, ফিঙ্গারপ্রিন্ট) এই পিনগুলো এখনো খালি।

| পিন | কী কাজে ভালো |
| --- | --- |
| PA2, PA3 | USART2 (TX/RX): ESP32-CAM বা ফিঙ্গারপ্রিন্ট সেন্সরের জন্য সবচেয়ে ভালো |
| PA0 | আরেকটা ADC সেন্সর, বা একটা বোতাম |
| PB13, PB14, PB15, PB5, PB8, PB4, PB3, PA15 | সাধারণ GPIO; ৮টা মিলে ৪×৪ কিপ্যাড লাগানো যায় |
| PC13 | বোর্ডের নিজের LED; বাইরের কিছু চালানোর জন্য দুর্বল |

এগুলো ছুঁয়ো না: PA13 আর PA14 (ST-LINK-এর SWDIO/SWCLK), PA11 আর PA12 (বোর্ডের USB), PC14 আর PC15 (ঘড়ির ক্রিস্টালের পিন)। PB10/PB11 দিয়ে USART3 হয়, কিন্তু ওগুলো এখন HC-SR04-এর কাছে।

## আবার বানানোর চেকলিস্ট আর ব্যাকআপ

শুরু থেকে বানাতে হলে এই ক্রম ধরো। একেকটা যন্ত্র লাগিয়ে পরীক্ষা করলে ভুল কোথায়, সেটা সহজে ধরা পড়ে।

- [ ] CubeMX প্রজেক্ট, Generate, ছয়টা ফাইল জায়গামতো, Build ০ Error
- [ ] ST-LINK লাগিয়ে ফ্ল্যাশ; RESET-এ চিপ (বাজার লাগানোর পর)
- [ ] ব্রেডবোর্ডে তিন রেইল: 3.3V, আলাদা 5V, একটাই GND
- [ ] OLED (PB6, PB7): তিন লাইন আসে
- [ ] IR (PB1): KIT PRESENT / SLOT EMPTY বদলায়
- [ ] DHT11 (PB9): তাপমাত্রা আর আর্দ্রতা
- [ ] RC522 (PA4–PA7, PB0): কার্ডের ID
- [ ] সার্ভো (PA8, 5V রেইল): ঘোরে
- [ ] HC-SR04 (PB10, PB11, 5V রেইল): cm দেখায়
- [ ] পানির প্রোব (PA1): শুকনোতে প্রায় 4046, পানিতে WATER LEAK!
- [ ] বাজার (PB12): চালুর চিপ, কার্ডে বিপ
- [ ] FT232 (PA9, PA10): ড্যাশবোর্ডে "Locker online"
- [ ] নিবন্ধিত কার্ডে কিট নেওয়া আর ফেরত দেওয়া, দুটোই লগে ওঠে

**ব্যাকআপ রাখো (Google Drive-এ একটা ফোল্ডারে)**

- `NSU_LabMate_Full.zip` (main.c, rc522.c, ড্যাশবোর্ড)
- তোমাদের পুরো Keil/CubeMX প্রজেক্ট ফোল্ডার (.ioc, rc522.h, fonts, ssd1306 সহ)
- `labmate.db`: সপ্তাহে একবার কপি; এতেই সব কার্ড আর লোনের হিসাব
- তার লাগানো অবস্থায় ব্রেডবোর্ডের ওপর আর পাশ থেকে দুটো স্পষ্ট ছবি
- প্রতিটা তারের দুই মাথায় মাস্কিং টেপে পিনের নাম (যেমন "PB10 TRIG")
