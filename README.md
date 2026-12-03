# RoundDisplay

Firmware and phone web app for an **ESP32-C3 Super Mini** with a **GC9A01 1.28" round display (240×240)**.

- **10 clock faces**: The Green, Tee Time, Golf Ball (club hands), Leaderboard · Centre Ice (stick hands), Scoreboard, Faceoff (puck hands), Goal Net · Minimal (comet seconds), Morph (hour on the edge, melting minute digits)
- **3 animations**: Puck, Drive (tee shot), Fresh Ice (resurfacing the rink)
- **Home tab** in the app: one tap to switch between your clock, animation, GIFs and status
- **GIFs**: upload from the phone or search GIPHY. The phone resizes each GIF for the round screen before sending it.
- **Work status**: Available, Busy, Do not disturb or Away, with an optional message
- **Updates over Wi-Fi** from GitHub Releases, so a display given as a gift keeps getting new versions
- **Works offline**: if the home Wi-Fi isn't there, the display runs its own hotspot

---

## 1. Wiring

| Display pin | Super Mini pin |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SCL | GPIO 4 |
| SDA | GPIO 6 |
| DC  | GPIO 3 |
| CS  | GPIO 7 |
| RST | GPIO 10 |

Leave GPIO 2, 8 and 9 free: the board checks them at start-up, and 8 also drives the onboard LED.

## 2. First flash (USB, once)

1. Install **VS Code** and the **PlatformIO** extension, then open this folder.
2. In `platformio.ini`, set your GitHub repo on the `OTA_REPO` line, e.g. `-D OTA_REPO=\"dan-smith/RoundDisplay\"`. You can leave it until you set up GitHub (step 5); the display just won't check for updates.
3. Plug the board in with a **data** USB-C cable, then click PlatformIO → *supermini* → **Upload**.

The phone web app (`web/`) is built into the firmware, so there's no separate filesystem upload.

**If the board isn't detected:** hold **BOOT**, tap **RESET**, release BOOT, then upload again.

> The storage layout (`partitions.csv`) can only change over USB. Every display must be flashed this way once, before you give it away.

## 3. Wi-Fi

**First start:** the screen shows *Wi-Fi setup* and a QR code. Scan it with the phone camera (or join **RoundDisplay-Setup** in Wi-Fi settings); the setup page opens by itself (otherwise go to `192.168.4.1`). Pick the home Wi-Fi (2.4 GHz only) and enter the password. The display tests the password before saving it, so a typo just asks you to try again. Once connected it restarts and shows **another QR code: scan it to open the app**.

**Finding the app later:** press the **BOOT** button briefly and the display shows the QR code and address for 15 seconds. `http://rounddisplay.local` also works on most phones.

**Offline:** if the home Wi-Fi isn't available at start-up, or drops out for 2 minutes, the display keeps running and turns on its own hotspot:

- Wi-Fi name **RoundDisplay**, password **rounddisplay**
- Then open **http://192.168.4.1**

Everything works offline except GIPHY search and updates. With no internet time, the clock takes the time from the phone when you open the app. It then keeps time until it's unplugged. The display tries the home Wi-Fi again every 5 minutes, and switches back automatically when it finds it.

**Change network:** Settings → *Forget Wi-Fi*, or hold **BOOT** for 5 seconds while the display is running.

Offline, the display's screen also shows a QR code that joins its own hotspot directly.

## 4. GIPHY search (optional)

Get a free API key at https://developers.giphy.com/dashboard/ (Create an API Key → API), then paste it in the app under Settings → GIPHY. The free tier is for personal use; selling these would need GIPHY's commercial terms.

## 5. Updates over Wi-Fi (GitHub)

### One-time setup
1. Create a **public** repository on GitHub, e.g. `RoundDisplay`. It must be public so the displays can download releases without a password.
2. Put `OTA_REPO` in `platformio.ini` (step 2 above) and push this folder to the repo:
   ```
   git init && git add . && git commit -m "RoundDisplay 0.2.0"
   git branch -M main
   git remote add origin https://github.com/YOUR_USER/RoundDisplay.git
   git push -u origin main
   ```
3. The workflow in `.github/workflows/release.yml` is already included. Nothing to configure.

### Releasing an update
```
git commit -am "Describe the change"
git tag -a v0.3.0 -m "New hockey face"      # this message is shown in the app as "What's new"
git push && git push origin v0.3.0
```
GitHub Actions builds the firmware (about 3 minutes) and publishes a release containing `firmware.bin` and `version.json`. Check progress in the repo's **Actions** tab.

### What the displays do
- They check for a new release 90 seconds after power-on, then every 6 hours.
- If there's a newer version, they install it **straight after power-on** or **overnight (02:00–05:00)**, so it never interrupts someone mid-day. *Settings → Updates* in the app shows the version and has **Check now** and **Install** buttons, plus an automatic-updates switch.
- Downloads use HTTPS and check GitHub's security certificate.
- **Safety net:** a new version must run for 60 seconds before it's kept. If it crashes or restarts before then, the board automatically goes back to the previous version.
- Builds you flash over USB report `0.2.0-dev`, and are never replaced automatically. You can still install a release from the app.
- Updates never touch the GIF library.

**Version numbers:** always tag higher than the last release (`v0.3.0`, `v0.3.1`, `v1.0.0`…). Displays only install a version newer than the one they're running.

## 6. Online GIF library (Cloudflare, free)

Without this, GIFs are stored on the display itself (about 1 MB). With it, each display gets its own **private online library**, so GIF storage is effectively unlimited. The display keeps as many as fit and swaps one each time a library GIF finishes playing. Offline, it plays whatever it has saved. Anyone using the phone app on the display's Wi-Fi can add or delete GIFs.

### One-time setup (about 10 minutes, no card needed)
1. Sign in at https://dash.cloudflare.com (a free account is fine).
2. **Storage & Databases → KV → Create** a namespace called `rounddisplay-gifs`.
3. **Compute (Workers) → Workers & Pages → Create → Start with Hello World**. Name it `rounddisplay-library` and **Deploy**.
4. Click **Edit code**, replace everything with the contents of `worker/src/index.js`, then **Deploy**.
5. In the Worker's **Settings → Bindings → Add → KV namespace**: set the variable name to `GIFS` and choose `rounddisplay-gifs`. Save, and deploy again if asked.
6. Copy the Worker's address, e.g. `https://rounddisplay-library.danvebb.workers.dev`.
7. Put it in the display:
   - Either in the phone app: **Settings → Online GIF library → Save**.
   - Or for gifts, build it in: set `-D LIBRARY_URL=\"https://…workers.dev\"` in `platformio.ini`, so new displays are set up out of the box.

Every display creates its own library id and key on first start, so each owner's GIFs stay separate.

**Optional lock-down:** anyone who discovered your Worker's address could create libraries on it. To stop that, add a variable to the Worker (**Settings → Variables and Secrets → Add**, type *Secret*, name `CREATE_TOKEN`, any long random text), and put the same text in `platformio.ini` as `-D LIBRARY_TOKEN=\"...\"`. Existing libraries keep working; new ones need a display built with the token.

**Free-tier limits:** 100,000 requests a day, 1 GB of storage, and 1,000 uploads a day across all displays. That's far more than a handful of displays need. Each library is capped at 100 GIFs / 30 MB.

**Testing the Worker on your computer:** `cd worker && node test.mjs`

## 7. Good to know

- **Storage:** about 1 MB is kept for GIFs (the rest of the 4 MB chip holds two copies of the firmware for safe updates). GIFs are capped at 400 KB each, so expect roughly 3–8.
- **Firmware size:** each app slot is 1.44 MB. If a build ever fails with "too big", tell me: there are easy savings, such as dropping unused fonts.
- **GIF speed:** about 10–15 fps. Setting `SPI_FREQUENCY=80000000` makes them faster if your screen copes.
- **Brightness:** this display module has no backlight pin, so brightness is fixed.

## 8. Troubleshooting

| Problem | Fix |
|---|---|
| Blank screen | Check the wiring; try `SPI_FREQUENCY=27000000` |
| Won't join Wi-Fi | It must be 2.4 GHz. Transmit power is already lowered for Super Mini boards; try moving it closer to the router. |
| "Check failed" in Updates | Check `OTA_REPO`, that the repo is public, and that a release exists |
| "No releases published yet" | Push a version tag (section 5) |
| Serial logs | PlatformIO **Monitor**, 115200 baud |

## 9. Local API

All POSTs are form-encoded and all responses are JSON.

| Method | Path | Fields |
|---|---|---|
| GET | `/api/state` | |
| POST | `/api/mode` | `mode=clock\|anim\|gif`, `id=` (or `keep=1` to reuse the last choice) |
| POST | `/api/status` | `s=available\|busy\|dnd\|away\|clear`, `msg=` |
| POST | `/api/settings` | `tz`, `h24`, `rotation`, `shuffleSec`, `giphyKey`, `rating`, `autoUpdate` |
| POST | `/api/time` | `t=` (Unix seconds; only used when offline) |
| GET | `/api/gifs` | |
| POST | `/api/gifs?name=x&play=1` | multipart `file` (a 240×240 GIF) |
| POST | `/api/gif-delete` | `name=` |
| POST | `/api/update-check`, `/api/update-install` | |
| POST | `/api/library-refresh` | re-read the online library now |
| POST | `/api/wifi/reset` | |

## 10. Project layout

```
platformio.ini            board, pins, libraries, OTA_REPO
partitions.csv            2 × 1.44 MB app slots + 1 MB GIF storage
certs/x509_crt_bundle.bin root certificates for HTTPS (from Mozilla's list)
tools/build_prep.py       packs web/ into the firmware, sets the version from the git tag
.github/workflows/        builds + publishes releases when you push a tag
src/main.cpp              start-up, mode switching, main loop
src/ota.cpp               update check, download, install, rollback safety
src/library.cpp           online GIF library: background sync + rotating cache
worker/                   Cloudflare Worker for the online library (+ test.mjs)
src/wifi_setup.cpp        Wi-Fi setup page (captive portal), home Wi-Fi, offline hotspot
src/rdqr.c / rdqr.h       QR codes on screen (Nayuki QR generator, MIT licence)
src/faces.cpp, faces2.cpp golf + hockey clock faces
src/anims.cpp             animations
src/status.cpp            work status screen
src/gif_player.cpp        GIF playback
src/web.cpp               web server + API
src/state.cpp             settings saved in flash
web/                      phone app (index.html, app.js, convert.js, style.css, giflib.js)
```
