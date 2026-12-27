# 🚀 ESP32 LED Matrix Smart Dashboard

A professional, feature-rich IoT dashboard built on ESP32 that integrates Time, Weather, Prayer Times, and Telegram control into a sleek 8x32 LED Matrix.

![Dashboard Preview](photo.jpg)

## 🌟 Key Features

*   **Dynamic Display**: Rotates between Time, Date (with Weather), the next prayer ("Asr 15:40 in 1h 20m"), and custom Telegram messages.
*   **Interactive Telegram Control**: Full "Control Panel" via Telegram Inline Keyboards. No need to type commands—just tap buttons!
*   **Live Weather Integration**: Real-time temperature and weather glyphs (☀️, ☁️, 🌧️, 🌙) for your city (Open-Meteo API).
*   **Arabic Messages**: Joined letters, right-to-left, scrolling the way Arabic is read. Numbers and English words inside the text stay readable.
*   **Automatic Clock**: Sets itself from the internet, in your city's time zone, daylight saving included.
*   **Night Mode**: Dims the matrix between the hours you choose.
*   **Automated Prayer Times (Azan)**: Fetches daily timings for your city via Aladhan API, with a choice of calculation methods and automatic audio support (Athan) using a DFPlayer Mini.
*   **Remote OTA Updates**: Update the device firmware anywhere in the world by sending a `.bin` file directly to the Telegram bot.
*   **Local Menu System**: Full on-device configuration using a Rotary Encoder.
*   **Smart Connectivity**: Automatic WiFi configuration portal (Captive Portal) and robust internet recovery logic.
*   **Watchdog Protected**: Industrial-grade safety logic that prevents freezes and ensures 24/7 uptime.

---

## 🛠 Hardware Requirements

| Component | Description |
| :--- | :--- |
| **ESP32 DevKit V1** | The brain of the project. |
| **MAX7219 LED Matrix** | 4-in-1 Module (8x32 pixels), FC-16 Hardware type. |
| **DS3231 RTC Module** | High-precision Real-Time Clock with battery backup. |
| **Rotary Encoder** | EC11 with push-button for local menu navigation. |
| **DFPlayer Mini** | MP3 module for Azan and Alarm audio. |
| **8 Ohm Speaker** | Small speaker for audio output. |
| **Micro SD Card** | For storing MP3 files for the DFPlayer. |

---

## 🔌 Wiring & Pinout

### 1. LED Matrix (SPI)
| ESP32 Pin | Matrix Pin |
| :--- | :--- |
| **5V / VCC** | VCC |
| **GND** | GND |
| **GPIO 23 (MOSI)** | DIN |
| **GPIO 18 (SCK)** | CLK |
| **GPIO 5 (CS)** | CS |

### 2. DS3231 RTC (I2C)
| ESP32 Pin | RTC Pin |
| :--- | :--- |
| **3.3V** | VCC |
| **GND** | GND |
| **GPIO 21 (SDA)** | SDA |
| **GPIO 22 (SCL)** | SCL |

### 3. Rotary Encoder
| ESP32 Pin | Encoder Pin |
| :--- | :--- |
| **GPIO 33** | Output A (CLK) |
| **GPIO 25** | Output B (DT) |
| **GPIO 32** | Push Button (SW) |
| **GND** | GND |

### 4. DFPlayer Mini (Serial2)
| ESP32 Pin | DFPlayer Pin |
| :--- | :--- |
| **5V / VCC** | VCC (Pin 1) |
| **GND** | GND (Pin 7) |
| **GPIO 17 (TX2)** | RX (Pin 2) - *Use 1k resistor if noisy* |
| **GPIO 16 (RX2)** | TX (Pin 3) |

---

## 💻 Software Setup

### 1. Requirements
*   **PlatformIO** (VS Code Extension recommended).
*   **Micro SD Card**: Format as FAT32. Create a folder named `01` and put your Azan/Alarm MP3s inside.

### 2. Library Dependencies
The project automatically manages dependencies via `platformio.ini`:
*   `MD_Parola` & `MD_MAX72XX` (Display)
*   `AsyncTelegram2` (Bot API)
*   `ArduinoJson` v6.21+ (Data Parsing)
*   `IotWebConf` (WiFi Config)
*   `RTClib` (RTC Control)
*   `DFRobotDFPlayerMini` (Audio)

### 3. Telegram Bot Configuration
The bot token and your chat ID are **not stored in the code**. You enter them in the device's config page:
1. Message [@BotFather](https://t.me/botfather), create a bot, and copy its **API Token**.
2. Message [@IDBot](https://t.me/myidbot) to get your personal **Chat ID**.
3. Flash the firmware, join the device's WiFi (see *Initial WiFi Setup* below) and fill in **Bot token** and **Owner chat ID** on the same page as the WiFi settings. Leave the token field empty later to keep the saved one.

The owner can add other users with `add,<chat id>`. Only the owner can add or remove users and update the firmware.

---

## 📲 Usage

### Initial WiFi Setup
1. On first boot the matrix scrolls the setup instructions: the device's own hotspot name (`LedMatrix-XXXX`) and its **setup password**. The password is random, different for every device, and also printed on the serial monitor.
2. Join that hotspot from your phone. A setup page opens (or go to `192.168.4.1`).
3. Enter your home WiFi, choose **your own hotspot password** (this is also the password for the config page later, user `admin`), and fill in the Telegram **bot token** and **owner chat ID**.
4. Save. The device restarts and connects. To change anything later, open `http://<device name or IP>/config`.

The blue LED on the board shows the state: rapid blinks = setup mode, normal blinks = connecting to WiFi, mostly off with a rare quick blink = online.

**Forgot the hotspot password you chose?** Hold the encoder button while you plug the device in. It starts the setup hotspot again with its own setup password, which the matrix scrolls (and the serial monitor prints). Your saved settings stay until you change them.

### Telegram Dashboard
Send `/start` to your bot to open the **Live Dashboard**.
*   **📝 Msg**: Send a text message to scroll it on the matrix, in English or Arabic. Vowel marks (tashkeel) and emoji are left out.
*   **🔔 Ring**: Test the alarm speaker.
*   **🕒 Time**: Interactive menu to set system time.
*   **🔊 Vol**: Quick volume presets.
*   **⏰ Set**: Interactive menu to adjust hours, minutes, and AM/PM for the alarm.
*   **⏰ ON/OFF**: Instant toggle for the alarm.
*   **🕋 Azan**: Toggle the automated prayer call.
*   **🌙 Night**: Turn night mode on or off.
*   **📍 City**: Change the city and how prayer times are calculated.
*   **🌤 Weather**: Manually force a refresh of the weather data.

These can also be sent as text:

| Command | What it does |
| :--- | :--- |
| `city Tripoli, Lebanon` | Sets the city for prayer times, weather and time zone. The part after the comma is only needed when several places share a name. Use English letters. |
| `method 5` | Chooses the prayer time calculation. `method` alone shows the list. |
| `night 22:00-06:00 1` | Dims the matrix between these hours. The last number is the brightness, 0 (dimmest) to 8, and can be left out. `night on` and `night off` switch it. |
| `sync off` | Stops the clock from setting itself, so `time` and `date` work by hand. `sync on` turns it back on. |

A new device starts with Damascus, method 8 (Gulf Region), the automatic clock on and night mode off.

### Animations
Send a message that is exactly `heart` or `pacman` to play the built-in animations. To play your own, send:

```
anim,<frames>,<width>,<bytes>
```

A frame is `<width>` bytes, one per column from left to right; in each byte the lowest bit is the top row. Frames follow each other, so there are `frames × width` bytes (at most 512, width at most 32), written as two hex digits each, with optional spaces or commas between them. The word `anim` must be in lower case. The sprite crosses the display from left to right, changing frame at every step.

Animations that use the whole matrix have another form, and stay in place instead of crossing the display:

```
frames,<count>,<per second>,<base64>
```

Each of the 1 to 24 frames is 32 bytes in the same column format, all of them together written as base64. They play 1 to 20 times a second, and repeat for at least 6 seconds. The **studio** on the Big Matrix website makes them for you.

### Local Control (Rotary Encoder)
The device features a complete on-device menu system for offline configuration.
1.  **Enter Menu**: Long-press the encoder button for 1 second.
2.  **Navigate**: Rotate the knob to cycle through the options below.
3.  **Select**: Long-press to enter a sub-menu or confirm a setting.

Each value starts at its current setting. The menu closes by itself after a minute without input, or when the alarm goes off; anything not confirmed is dropped.

**Available Local Menus:**
*   `Time`: Set Hour, AM/PM, Minute, Day, Month, and Year. While the automatic clock is working it corrects this again; send `sync off` to the bot first.
*   `Alarm`: Set Alarm Hour, AM/PM, and Minute.
*   `Bright`: Adjust LED intensity (1-8).
*   `AlStat`: Toggle Alarm status (ON/OFF).
*   `Volume`: Adjust speaker volume (0-30).
*   `Music`: Cycle through and preview alarm sounds on the SD card.
*   `PrStat`: Toggle Prayer/Azan status (ON/OFF).
*   `Exit`: Return to the main display.

### Remote OTA Update
Only the owner can do this.
1. Build your project (`pio run`) and compute the checksum of `.pio/build/esp32dev/firmware.bin`: `sha256sum firmware.bin`.
2. Send the `.bin` to the bot as a **Document**.
3. Send `update <sha256>` with the checksum from step 1. The device refuses the file if the checksum differs.
4. The matrix scrolls **"UPDATING..."** and the device restarts. The bot then tells you how the update ended.
5. The new firmware is on trial for 2 minutes. If it crashes or loses power in that time, the device goes back to the previous firmware by itself.

Tagged releases (`v*`) on GitHub publish `firmware.bin` together with its `firmware.bin.sha256`.

> The partition layout in `platformio.ini` (two 1.875 MB firmware slots) only takes effect after **one wired upload** (`pio run -t upload`); saved settings are kept.

---

## 📂 Project Structure

| Folder | What it does |
| :--- | :--- |
| `src/settings/` | Every saved setting (alarm, volume, brightness, ...). One struct, thread-safe getters and validated setters. |
| `src/telegram/` | `telegram.cpp` (bot task, who may talk to it), `commands.cpp` (text commands), `menus.cpp` (inline keyboards), `ota.cpp` (firmware update). |
| `src/display/` | `display.cpp` (render loop) and `pages.cpp` (the screens that rotate: message, next prayer, date). |
| `src/time/`, `src/rtcClock/` | Clock text and alarm; locked access to the RTC chip, and setting it from the internet. |
| `src/prayerTime/`, `src/weather/` | Aladhan and Open-Meteo fetchers. |
| `src/location/`, `src/nightMode/` | City search; night hours. |
| `src/encoder/` | The local menu. |
| `src/health/` | Memory and stack logging, safe restarts, firmware rollback confirmation. |
| `src/wifi/` | WiFi portal and the Telegram fields in it. |
| `src/arabic/` | Arabic text: joining, direction and the 8-pixel font. |
| `src/shared/`, `src/textUtils/` | Small helpers. |
| `src/server/` | Messages to and from a Big Matrix server. Not connected yet, see [the plan](BIG_MATRIX_PLAN.md). |
| `test/` | Unit tests that run on the PC, and [a simulated clock](DOCUMENTATION.md#simulated-clock). |

---

## 🧪 Development

```bash
pio test -e native     # unit tests on the PC (with AddressSanitizer), no hardware needed
pio run                # build the firmware
pio run -t upload      # flash over USB
pio device monitor     # serial log
```

GitHub Actions runs the tests and the build on every push and pull request.

**Adding a feature**
- *A Telegram command:* write a handler in `src/telegram/commands.cpp` and add a line to `COMMANDS`.
- *A Telegram button:* add a handler in `src/telegram/menus.cpp` and a line to `CALLBACKS`.
- *A rotating screen:* write a show function in `src/display/pages.cpp` and add a line to `PAGES`.
- *A saved setting:* add a field to `Settings` and a setter in `src/settings/`.
- *A background task:* write the task function and add a line to `TASKS` in `src/main.cpp`.

**Reading the serial log**
The `Health:` lines show free memory, the largest free block and, every 5 minutes, the lowest free stack of each task. The first lines after boot say why the device last restarted. Memory that keeps shrinking means a leak; a stack that gets close to 0 needs a bigger size in `TASKS`.

---

## 📜 License
This project is open-source. Feel free to modify and share!
