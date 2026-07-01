# ESP32 Spotify Controller

A Wi-Fi Spotify remote built on an **ESP32** + a **2.8" SPI touchscreen**. It
shows the currently playing track with album art and lets you control playback
(play/pause, next, previous, volume, shuffle) via the Spotify Web API.

> Spotify's Web API only allows playback control on **Premium** accounts.

## Stack

- **PlatformIO** + Arduino framework (`board = esp32dev`)
- **TFT_eSPI** – display driver (ILI9341, configured via build flags)
- **XPT2046_Touchscreen** – resistive touch
- **SpotifyArduino** (witnessmenow) + **ArduinoJson** – Spotify Web API
- **TJpg_Decoder** – album-art JPEG decoding

## Hardware / Wiring

A standard standalone 2.8" 320x240 module with an **ILI9341** display and an
**XPT2046** resistive touch controller. Display and touch share the ESP32
hardware SPI (VSPI) bus. Wire it like this:

| Module pin            | ESP32 GPIO |
| --------------------- | ---------- |
| VCC                   | 3V3        |
| GND                   | GND        |
| SCLK / SCK (both)     | 18         |
| MOSI / SDI (both)     | 23         |
| MISO / SDO (both)     | 19         |
| TFT_CS                | 15         |
| TFT_DC / RS           | 2          |
| TFT_RST               | 4          |
| LED / BL (backlight)  | 21 (or tie to 3V3) |
| T_CS (touch CS)       | 5          |
| T_IRQ (touch IRQ)     | 27 (optional) |

Pins are defined in [`platformio.ini`](platformio.ini) as build flags. If your
module's silkscreen differs, change only the `-D` pin values there.

> GPIO 2 and 15 are ESP32 strapping pins (TFT_eSPI defaults). They work fine for
> this wiring; just don't hold the touch/display lines in odd states at boot.

## Setup

### 1. Install PlatformIO

Use the PlatformIO VS Code extension, or the CLI:

```bash
pip install platformio
```

### 2. Create your `secrets.h`

```bash
cp include/secrets.h.example include/secrets.h
```

Fill in your Wi-Fi credentials and Spotify app credentials. Create a Spotify app
at <https://developer.spotify.com/dashboard> to get the Client ID and Secret.
Leave `SPOTIFY_REFRESH_TOKEN` blank for now.

### 3. Get a Spotify refresh token (one time)

Spotify's OAuth flow needs a browser once to mint a long-lived refresh token.

> **Spotify requires HTTPS redirect URIs**, with one exception: loopback
> addresses (`http://127.0.0.1:PORT/...`). Because the ESP32 is on your LAN it
> can't receive a loopback redirect, so the token is minted on your computer
> (or via manual paste) instead of by an ESP-hosted webserver.

In your Spotify app dashboard, add this **exact** Redirect URI:

```
http://127.0.0.1:8888/callback
```

**Recommended: computer-side Python helper (automatic, no pip installs)**

```bash
python3 tools/get_refresh_token.py
```

It reads your Client ID/Secret from `include/secrets.h` (or prompts), opens your
browser, captures the redirect on `127.0.0.1:8888`, and prints the refresh
token. Paste it into `SPOTIFY_REFRESH_TOKEN` in `include/secrets.h`.

**Alternative: on-device manual paste**

```bash
pio run -e get_refresh_token -t upload -t monitor
```

1. Open the authorize URL printed on the serial monitor, log in, approve.
2. Your browser redirects to `http://127.0.0.1:8888/callback?code=...` and fails
   to load (expected). Copy the `code` value from the address bar.
3. Paste it into the serial monitor and press Enter; the refresh token is
   printed.

The requested scopes are `user-read-playback-state`,
`user-read-currently-playing`, and `user-modify-playback-state`.

### 4. Flash the main firmware

```bash
pio run -e esp32 -t upload -t monitor
```

## Touch calibration

Resistive panels vary, so the touch mapping may need tuning. Defaults live in
[`src/touch.h`](src/touch.h).

1. Temporarily build with touch debug:

```bash
pio run -e esp32 -t upload -t monitor --build-flag="-DTOUCH_DEBUG=1"
```

2. Touch each corner and note the raw `x`/`y` values on the serial monitor.
3. Update `TS_MIN_X / TS_MAX_X / TS_MIN_Y / TS_MAX_Y` in `src/touch.h`.
4. If an axis is mirrored, set `TS_FLIP_X` and/or `TS_FLIP_Y` to `1`.

## UI / controls

- Top: album art, track title, artist, album, and a progress bar with times.
- Row 1 buttons: **Prev**, **Play/Pause**, **Next**.
- Row 2 buttons: **Vol −**, **Shuffle**, **Vol +**.

Controls act on your currently **active** Spotify Connect device, so playback
must already be running somewhere (phone, desktop, speaker) for commands to take
effect. Volume control is reliable on desktop/speaker clients but is limited by
Spotify on some mobile clients. Volume is tracked locally (best effort) since the
"currently playing" response doesn't include device volume.

## Configuration knobs

- Disable album art (saves RAM/flash): add `-DENABLE_ALBUM_ART=0` to
  `build_flags` in `platformio.ini`.
- Poll interval / debounce: constants at the top of [`src/main.cpp`](src/main.cpp).

## Project layout

```
platformio.ini                 build config + all display/touch pins
include/secrets.h.example       credentials template (copy to secrets.h)
src/main.cpp                    boot, WiFi, poll loop, touch -> action
src/spotify_client.{h,cpp}      SpotifyArduino wrapper (now playing + controls)
src/ui.{h,cpp}                  TFT layout, album art, progress, buttons
src/touch.{h,cpp}               XPT2046 reading + calibration
tools/get_refresh_token.py      one-time OAuth helper (run on your computer)
tools/get_refresh_token/        one-time OAuth helper firmware (manual paste)
```

## Troubleshooting

- **Blank/garbled screen** – recheck the display SPI wiring and that the driver
  build flags match your panel (some 2.8" modules use ST7789 instead of ILI9341;
  swap `-DILI9341_DRIVER=1` for the right driver).
- **Touch in the wrong place** – run the calibration steps above.
- **"Auth failed"** – verify Client ID/Secret and that the refresh token was
  copied completely.
- **"Nothing playing"** – start playback on any Spotify device first.
```
