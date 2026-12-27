# Plan: control the clock from Big Matrix

Written on 2026-12-27, from the code of both projects. **Steps 1 to 3 are done, step 4 except for a try with the real AI, and sharing a clock (step 5).** The others are not started.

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
| Clock | `{"cmd":"status", ...}` | Version, the clock's own time, alarm ringing, prayer times, memory, WiFi signal, time running. Every 10 seconds |
| Clock | `{"cmd":"answer","n":7,"ok":false,"text":"..."}` | How command number 7 went, in words for the user. Sent after the settings |
| Clock | binary: type `3`, then 32 bytes | What I show now, one byte per column. Only while somebody watches |
| Server | `{"type":"welcome","code":"K7F2QM"}` | You are known, start talking. With a code while nobody owns the clock: show it. Sent again without a code once it is added |
| Server | `{"type":"refused"}` | I do not know you: register again |
| Server | `{"type":"set","settings":{...}}` | Change these. The clock checks them and reports back |
| Server | `{"type":"message","text":"..."}` | Scroll this text now, Arabic included. A text that begins with `frames,` is an animation from the studio (see step 4), one that begins with `anim,` a small picture that crosses the matrix |
| Server | `{"type":"do","action":"stop"}` | `stop` the alarm or azan, `ring` to test the sound, show the next `prayer` |
| Server | `{"type":"look"}` | Somebody is watching: send what you show for the next 5 seconds. Repeat while they watch |
| Server | `{"type":"update", ...}` | A signed update is ready, as for panels |

`set`, `message` and `do` carry a number, `"n":7`, when the server wants an answer.

The clock says nothing after its first message until the welcome, because the server is not listening before that.

The settings are the fields of `Settings` in `src/settings/settings.h`. The clock's own setters check every value, so a
wrong one from the server does no harm.

## Steps

Each step ends in something that works, and can be committed on its own. Steps 1 to 7 need no device.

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

### Step 3: website (Big Matrix), done

- `web/m3/clock.js` is the page of a clock: live matrix, message, prayer times with azan, city and method, alarm, volume,
  night mode, brightness, name and state. It shows only what the clock has reported.
- The page exists in the newer version of the website, `/m3/`. The older one at `/` lists clocks and leads there.
- Store and Pictures say that they are for color panels when a clock is chosen.

To try it without a clock, run these in two terminals, open the website, and enter the code under **Panels**:

```bash
npm start                                                                    # in big_matrix
.pio/simulator/clock --server http://127.0.0.1:3000 --online                 # in this project
```

### Step 4: studio for the clock (both), built

A page on the website to draw animations for the whole 32x8 matrix, by hand first and then with AI. It is made from
scratch: nothing comes from Pixel Studio.

- **By hand:** draw and erase dots, frames with add, copy, move and delete, speed, live preview, undo, save to the account,
  show on the clock.
- **On the clock:** `src/display/framePlayer.*` plays `frames,<count>,<per second>,<base64>`: up to 24 frames of 32 bytes.
  That fits into a message the clock already accepts and keeps, so no limit had to grow.
- **AI:** the model does not draw frames. It draws each thing once and says how it moves, and our code makes the frames.
  Then it looks at a picture of the result and corrects it. Every version is kept, because a correction can be worse.

| Use | Model | Cost, measured on 2026-12-27 |
|---|---|---|
| Clock, best (normal) | `anthropic/claude-sonnet-5.6` | 1.5 cents for a drawing, about the same for a correction |
| Clock, quick | `moonshotai/kimi-k3.2-flash` | 0.1 cents |
| Color panels, later | `black-forest-labs/flux-3-image-klein` | 0.8 cents for a still picture |

- The key for OpenRouter is only on the server, in `OPENROUTER_API_KEY`. Without it the studio works by hand.
- Every person has a daily limit: 10 best and 50 quick drawings.
- Later, after a test of their own: AI pictures for color panels, and making those move.

In Big Matrix: `web/m3/studio.js` is the page, `server/studio.ts` keeps the drawings and counts the limits, and
`server/artist.ts` asks the model, reads its answer and makes the frames.

| Address | Meaning |
|---|---|
| `GET /api/studio` | Your drawings, and how many AI drawings are left today (`null` without a key) |
| `POST /api/drawings`, `PUT` and `DELETE /api/drawings/:id` | `{"name","fps","frames"}`, the frames as base64 |
| `POST /api/studio/draw` | `{"idea","quality"}`, or with `"plan"` and `"change"` to change a drawing. Returns every version |

**Not tried yet:** the real AI service, because that needs a key on the server. All tests use a pretend one that gives the
answers the real models gave before. Whether a model corrects itself well from a picture is therefore still open.

**Done when** a drawing made by hand (works) and one made by the real AI both play on the simulated clock.

### Step 5: invites (Big Matrix)

**Sharing a clock is done.** The owner makes a link on the clock's page, and whoever opens it first can use the clock from
their own account. The link works once, for 7 days. `server/share.ts` and `web/m3/share.js` hold it.

| | Owner | Guest, everything | Guest, only messages |
|---|---|---|---|
| Live matrix, messages, animations | yes | yes | yes |
| Alarm, prayer times, night mode, sounds | yes | yes | no, and the server does not send them the settings, which name the city |
| Rename, share, remove the clock | yes | no | no |

- The owner can change or end the access of a guest at any time, also while their page is open. A guest can leave.
- When a clock is removed and added by somebody else, its guests and open links are gone.

**Not started:** a link to join the server, so that only invited people can make an account. It matters once the server can
be reached from the internet, and more so with a paid AI key.

### Step 6: Android app (Big Matrix)

- `ClockScreen.kt` with the same controls, the studio and invites, chosen by `kind`. `Models.kt`, `Api.kt` and `AppModel.kt` learn the new calls.
- Pairing uses the 6-character code, which the app supports already. The clock does not use Bluetooth.
- Control without the server stays a feature of the big panels.

**Done when** the app's tests pass and it controls the simulated clock.

### Step 7: clock firmware (this project)

- In `src/server/`: a task that keeps the connection, tries again with growing waits, and never blocks clock, alarm or azan.
- The server address is a new field on the setup page. Empty means off, and then nothing changes for the clock.
  Check that adding the field keeps the saved WiFi and bot token. If it cannot, the clock needs its setup once more.
- An `https` address must have a valid certificate. The clock's secret must not go to a server it cannot check.
- The matrix scrolls the pairing code until the clock is added.

**Done when** the firmware builds, all earlier tests and simulations pass, and the memory it needs on paper is known.

### Step 8: test on a real clock

This decides whether the design holds, so do it before step 9. As soon as a clock is at hand, steps 7 and 8 come first.

- Install over USB and let it run for a day with WiFi, Telegram and the server connected.
- Read the `Health:` lines: free memory and largest free block must stay well above the restart limits.
- Check that azan and alarm ring on time while the server is stopped, and while WiFi is off.

**If memory is too small**, in this order: use plain `http` inside the home network, let the server fetch weather and
prayer times, or let the server talk to Telegram so the clock needs only one connection.

### Step 9: updates over WiFi (both)

- The clock gets versions such as `0.5.0`. Today it uses the git description, which cannot be compared.
- Releases for the clock live apart from those of the panels, and the signed text names the chip. So a panel refuses
  clock firmware, and a clock refuses panel firmware.
- New firmware is kept only after it has reached the server or Telegram. Otherwise the old one comes back after 5
  minutes, and the app says so. Today it is kept after 2 minutes, whatever happens.

**Done when** a good update installs, and three bad ones do not stay: wrong signature, crash at start, no connection.

## Risks

| Risk | What we do |
|---|---|
| Too little memory on the basic ESP32 for Telegram and the server | Measured in step 8, with three ways out |
| No device at the moment | Steps 1 to 7 run against the simulator, which uses the real display and message code |
| The simulator cannot show WiFi, memory, sound or brightness problems | Step 8 is a full day on a real clock |
| At home the connection is not encrypted, as for the panels today | Use it only in a network you trust, and `https` outside |

## Not in this plan

Several alarms, weekdays and snooze; Arabic pages for date and prayers; control over Bluetooth; Big Matrix apps on the
clock. The first two fit well afterwards, because the app is then the best place to set them.

## Open question

**Where will the server run?** At home, the app works on your WiFi, and Cloudflare Tunnel could open it to the outside.
On a rented server it works everywhere, but the clock then needs an encrypted connection, which uses more memory.
Steps 1 to 6 are the same either way, so this can wait until step 7.
