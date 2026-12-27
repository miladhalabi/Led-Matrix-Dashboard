# Architecture guide

How the firmware is put together, and the rules to follow when you add to it. For wiring, setup and daily use see the [README](README.md).

## Tasks

Everything runs as FreeRTOS tasks started from one table, `TASKS` in `src/main.cpp`.

| Task | Core | Watchdog | Does |
| :--- | :--- | :--- | :--- |
| Display | 1 | yes | Renders the clock, rotating pages, alarm screen, OTA status. Opens the encoder menu. |
| Time | 1 | yes | Builds the clock and date text once a second. |
| Encoder | 1 | yes | Prints knob movement. |
| AlarmRing | 1 | no | Plays and stops the alarm / azan sound. |
| Bot | 0 | no | Telegram long polling, commands, buttons, firmware updates. |
| Prayer | 0 | no | Triggers the azan, corrects the clock, fetches the weather hourly and the prayer times daily. |
| Health | 0 | no | Logs memory, restarts only when needed, confirms new firmware. |

Network work is on core 0 so a TLS handshake cannot stall the display on core 1. The Arduino `loop()` only serves the WiFi config page and feeds the watchdog.

## Rules for shared data

Tasks run at the same time, so state that more than one task touches needs care:

- **Saved settings** go through `src/settings`: read with `settings::get()` (a copy), change with `settings::setX()`, which validates, updates memory and writes flash. Never keep your own copy of a setting in a global.
- **Text shared between tasks** (clock, date, scrolling message, weather) is a `SharedString`: `get()` returns a copy, `set()` replaces it, both under a mutex. A plain global `String` is not safe here.
- **The clock chip** is on the I2C bus: use `rtcNow()` / `rtcAdjust()` from `src/rtcClock`, never the RTC object directly.
- **Prayer times**: use `prayerTimes()`, which returns a copy.
- **Downloads**: hold a `NetworkTurn` (`src/shared/network_turn.h`) while downloading, so only one runs at a time. The bot pauses its polling meanwhile.
- **Text given to the LED library** must outlive the call, because it keeps the pointer while it animates. Copy it into a static buffer first (see `hold()` in `src/display/pages.cpp`).
- **Never block a task that feeds the watchdog** for more than a few seconds, and never loop without a delay.

## Adding things

| To add | Do |
| :--- | :--- |
| Telegram command | Handler + one line in `COMMANDS` (`src/telegram/commands.cpp`). Set `ownerOnly` for anything that changes access or firmware. |
| Telegram button | Handler + one line in `CALLBACKS` (`src/telegram/menus.cpp`). |
| Rotating screen | Show function + one line in `PAGES` (`src/display/pages.cpp`). A page can skip itself with `enabled()`. |
| Saved setting | Field in `Settings`, load in `settings::load()`, setter in `settings.cpp`. Keep existing flash keys unchanged. |
| Background task | Task function + one line in `TASKS`. Pick the core and stack size; the Health log shows how much stack is left. |

Put logic that does not need the hardware in its own file and cover it with a test in `test/test_logic/`; those tests run on the PC under AddressSanitizer (`pio test -e native`). Add the folder to `build_src_filter` in the `[env:native]` section.

## Place and time

The city search (Open-Meteo geocoding) turns a name into coordinates, and those are used for both the weather and the prayer times. The weather reply also carries the city's UTC offset, which is saved as `utcOffset`. `clockSyncUpdate()` adds it to the internet time (UTC) and corrects the clock chip when it is off by two seconds or more. After the city changes the offset is unknown, and the clock is left alone until the next weather reply, a few seconds later.

The Aladhan API only answers over HTTPS. The other two are used over plain HTTP to save memory.

## Simulated clock

`test/simulator/` runs the clock on a PC: the real display, alarm, azan, settings and server code, with a stand-in for the hardware. It draws the matrix in the terminal. It needs `make`, `g++` and the libraries of the firmware build.

```bash
pio pkg install -e esp32dev        # once
make -C test/simulator -j8
.pio/simulator/clock --help
```

`--server http://127.0.0.1:3000` connects it to a Big Matrix server, and `--online` gets the real weather, prayer times and cities. Its settings stay in `.pio/simulator/state.txt`; delete that file for a new clock. It leaves out Telegram, the knob, WiFi setup and firmware updates, and it cannot show problems with memory, brightness or sound.

`make -C test/simulator check` tests it against a small server that behaves as Big Matrix will. The messages are listed in [BIG_MATRIX_PLAN.md](BIG_MATRIX_PLAN.md).

## Arabic text

The LED library only knows left-to-right text, so a message with Arabic in it takes its own path:

1. `arabicText` reads the UTF-8, picks the form of each letter from its neighbours, and puts the right-to-left parts in display order (the Unicode bidirectional algorithm, without embeddings).
2. `arabicFont` holds the letters as drawings made of `#`. To change a letter, edit its drawing; joined sides must reach the edge on row 5, which a unit test checks. Dots are added from a list, so letters like ب ت ث share one drawing.
3. `arabicBanner` turns the message into one long row of columns. Latin letters come from the LED library's font.
4. `display/arabicScroll` moves it across the matrix: to the right if the message starts with Arabic, otherwise to the left.

## Firmware updates

1. The owner sends a `.bin` and then `update <sha256>`.
2. The device streams the file into the inactive firmware slot and hashes it as it goes. A different hash, a stalled download or a failed flash write aborts the update.
3. The device restarts into the new slot, which stays *pending* for two minutes. `healthTask` confirms it after that. A crash or power cut before then makes the bootloader return to the previous slot.
4. The owner gets a Telegram message with the outcome.

The checksum guards against a wrong or corrupted file. It does not stop someone who controls the owner's Telegram account, since they could send a matching hash; that would need signed firmware.

## Settings storage

All values live in the `store` flash namespace under the keys `alarmHour`, `alarmMins`, `almState`, `prayState`, `AlarmVolume`, `AlarmMusic`, `br` and `LastMessge` (these names date from the first version and are kept so updated devices keep their settings). Newer keys are `clockSync`, `nightState`, `nightStart`, `nightEnd`, `nightBr`, `city`, `latitude`, `longitude`, `utcOffset` and `prayMethod`. Prayer times and extra Telegram users are stored as string arrays in the same namespace. The bot token and owner chat ID are stored by the WiFi portal library. Health data (last restart reason, last update result) is in the `health` namespace.
