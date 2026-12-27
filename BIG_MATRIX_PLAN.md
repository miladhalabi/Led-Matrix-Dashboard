# Plan: control the clock from Big Matrix

Written on 2026-12-27, from the code of both projects. **Steps 1 and 2 are done**, the others are not started.

## Goal

The clock appears in the Big Matrix website and Android app next to the other panels, with a screen made for it:
send a message, set the alarm, azan, city, night mode, volume and brightness, and see what the matrix shows.

Three things stay true:

- **The clock works alone.** Time, alarm, azan, the knob and Arabic text need no server.
- **Telegram keeps working**, as a second way in.
- **Other panels are not affected.** They keep their server code, messages and firmware.

## Main decisions

**1. The clock is its own kind of device, not a small panel.**
For a normal panel the server draws every picture and streams it in color, 64x32 or larger. The clock has 32x8 dots in
one color and already draws its own pages. So the server sends it settings and messages, not pictures. It gets
`kind = 'clock'` and its own server class, `server/clock.ts`, instead of `Panel`.

**2. The clock owns its settings.**
They can also change through the knob and Telegram. The clock reports its settings when it connects and after every
change, and the server keeps the last report. While the clock is away, the app shows those values but does not let you
change them. That way two sides never disagree. Changes that wait for the clock can come later.

**3. The simulated clock is the real firmware code.**
The display code already runs on a PC, which is how the Arabic font was checked. That simulator moves into this
repository and connects to the server like a real clock. The clock also sends the 32 bytes it shows, so the website and
the app only draw dots, and what you see comes from the clock's own code.

**4. No Cloudflare Workers.**
The Big Matrix server is a Node program that keeps running and stores its data in a SQLite file. It already does what a
Worker would do here.

## How they talk

The clock opens one WebSocket to `/ws/device`, the address the panels use. The first message says who it is, as today.

| From | Message | Meaning |
|---|---|---|
| Clock | `{"id","secret","version"}` | Who I am |
| Clock | `{"cmd":"settings", ...}` | All my settings, after connecting and after each change |
| Clock | `{"cmd":"status", ...}` | Version, alarm ringing, prayer times, memory, WiFi signal, time running. Every 10 seconds |
| Clock | `{"cmd":"answer","n":7,"ok":false,"text":"..."}` | How command number 7 went, in words for the user. Sent after the settings |
| Clock | binary: type `3`, then 32 bytes | What I show now, one byte per column. Only while somebody watches |
| Server | `{"type":"welcome","code":"K7F2QM"}` | You are known, start talking. With a code while nobody owns the clock: show it. Sent again without a code once it is added |
| Server | `{"type":"refused"}` | I do not know you: register again |
| Server | `{"type":"set","settings":{...}}` | Change these. The clock checks them and reports back |
| Server | `{"type":"message","text":"..."}` | Scroll this text now, Arabic included. A text that begins with `anim,` is an animation from Pixel Studio |
| Server | `{"type":"do","action":"stop"}` | `stop` the alarm or azan, `ring` to test the sound, show the next `prayer` |
| Server | `{"type":"look"}` | Somebody is watching: send what you show for the next 5 seconds. Repeat while they watch |
| Server | `{"type":"update", ...}` | A signed update is ready, as for panels |

`set`, `message` and `do` carry a number, `"n":7`, when the server wants an answer.

The clock says nothing after its first message until the welcome, because the server is not listening before that.

The settings are the fields of `Settings` in `src/settings/settings.h`. The clock's own setters check every value, so a
wrong one from the server does no harm.

## Steps

Each step ends in something that works, and can be committed on its own. Steps 1 to 5 need no device.

### Step 1: simulated clock (this project), done

- `test/simulator/` runs the real display, alarm, azan, settings, weather and city code on a PC.
- `src/server/protocol.{h,cpp}` holds the messages above and `src/server/session.{h,cpp}` carries them out. Neither knows
  about WiFi, so the simulator, the tests and the firmware share them.
- `.pio/simulator/clock --server http://127.0.0.1:3000` registers, connects, shows the code and obeys commands.

Unit tests cover every message, including damaged ones, and `make -C test/simulator check` tests the whole conversation
against a small test server.

### Step 2: server (Big Matrix), done

- `server/clock.ts` is the server's side of one clock: connection, last settings, viewers, pairing code.
- `server/db.ts` has one new column on `panels`, `clock`, with the last settings. Nothing is kept of a clock without an owner.
- A change waits until the clock has carried it out, and returns what the clock made of it, or the clock's own words when
  it did not work.

| Address | Meaning |
|---|---|
| `GET /api/panels?clocks=1` | The list, with clocks |
| `GET /api/clocks/:id` | Name, connected, settings, message, status |
| `PATCH /api/clocks/:id` | `{"name":"...","settings":{...}}`, one or both |
| `POST /api/clocks/:id/message` | `{"text":"..."}` |
| `POST /api/clocks/:id/do` | `{"action":"stop"}`, `ring` or `prayer` |
| `DELETE /api/clocks/:id` | Take it out of the account. It then shows a new code |
| `/ws/view/:id` | Live: the same answer as `GET` after every change, and the 33 bytes of what the matrix shows |

Traps that were in the code, each with a test now:

- **Wrong firmware.** Every panel that is not virtual is offered the ESP32-S3 update. A clock is not.
- **Older phone apps** open every panel the same way, and a clock could stop them from loading. So `GET /api/panels` leaves
  clocks out unless it is asked for them, and the addresses for panels answer "not found" for a clock.
- **Pairing codes** are made while a panel's picture is drawn. A clock has no such picture, so it gets its own.
- **New clocks without an owner** are deleted after a day, unless they are connected.
- **Apps** such as Weather and Life are added to every new panel, but not to a clock.

`test/clock.test.ts` also runs the simulated clock of this project against the server, if it is built.

### Step 3: website (Big Matrix)

- A clock page in `web/m3/` (list the panels with `?clocks=1`): live matrix, message box, alarm, azan and city, night mode, brightness, volume, status.
- The live matrix draws red dots from the 32 bytes.
- Store and Pictures explain that they are for color panels when a clock is chosen.

**Done when** you can control the simulated clock from a phone browser. This is the first version you can try yourself.

### Step 4: Android app (Big Matrix)

- `ClockScreen.kt` with the same controls, chosen by `kind`. `Models.kt`, `Api.kt` and `AppModel.kt` learn the new calls.
- Pairing uses the 6-character code, which the app supports already. The clock does not use Bluetooth.
- Control without the server stays a feature of the big panels.

**Done when** the app's tests pass and it controls the simulated clock.

### Step 5: clock firmware (this project)

- In `src/server/`: a task that keeps the connection, tries again with growing waits, and never blocks clock, alarm or azan.
- The server address is a new field on the setup page. Empty means off, and then nothing changes for the clock.
  Check that adding the field keeps the saved WiFi and bot token. If it cannot, the clock needs its setup once more.
- An `https` address must have a valid certificate. The clock's secret must not go to a server it cannot check.
- The matrix scrolls the pairing code until the clock is added.

**Done when** the firmware builds, all earlier tests and simulations pass, and the memory it needs on paper is known.

### Step 6: test on a real clock

This decides whether the design holds, so do it before step 7.

- Install over USB and let it run for a day with WiFi, Telegram and the server connected.
- Read the `Health:` lines: free memory and largest free block must stay well above the restart limits.
- Check that azan and alarm ring on time while the server is stopped, and while WiFi is off.

**If memory is too small**, in this order: use plain `http` inside the home network, let the server fetch weather and
prayer times, or let the server talk to Telegram so the clock needs only one connection.

### Step 7: updates over WiFi (both)

- The clock gets versions such as `0.5.0`. Today it uses the git description, which cannot be compared.
- Releases for the clock live apart from those of the panels, and the signed text names the chip. So a panel refuses
  clock firmware, and a clock refuses panel firmware.
- New firmware is kept only after it has reached the server or Telegram. Otherwise the old one comes back after 5
  minutes, and the app says so. Today it is kept after 2 minutes, whatever happens.

**Done when** a good update installs, and three bad ones do not stay: wrong signature, crash at start, no connection.

## Risks

| Risk | What we do |
|---|---|
| Too little memory on the basic ESP32 for Telegram and the server | Measured in step 6, with three ways out |
| No device at the moment | Steps 1 to 5 run against the simulator, which uses the real display and message code |
| The simulator cannot show WiFi, memory, sound or brightness problems | Step 6 is a full day on a real clock |
| At home the connection is not encrypted, as for the panels today | Use it only in a network you trust, and `https` outside |

## Not in this plan

Several alarms, weekdays and snooze; Arabic pages for date and prayers; control over Bluetooth; Big Matrix apps on the
clock. The first two fit well afterwards, because the app is then the best place to set them.

## Open question

**Where will the server run?** At home, the app works on your WiFi, and Cloudflare Tunnel could open it to the outside.
On a rented server it works everywhere, but the clock then needs an encrypted connection, which uses more memory.
Steps 1 to 4 are the same either way, so this can wait until step 5.
