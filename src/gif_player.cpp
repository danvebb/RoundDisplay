// Plays GIFs from LittleFS straight to the display, line by line (no frame buffer)
#include "app.h"
#include <AnimatedGIF.h>
#include <LittleFS.h>
#include <vector>
#include <algorithm>

static AnimatedGIF gif;
static File gfile;
static bool opened = false;
static String current;            // file name currently playing
static bool shuffleMode = false;
static uint16_t shuffleSecs = 20;
static uint32_t startedAt = 0, nextFrameAt = 0;
static int offX = 0, offY = 0;
static uint16_t lineBuf[SCR];
static size_t shuffleIdx = 0;

// ---- file callbacks -------------------------------------------------------
static void *gOpen(const char *name, int32_t *size) {
  gfile = LittleFS.open(name, "r");
  if (!gfile) return nullptr;
  *size = gfile.size();
  return &gfile;
}
static void gClose(void *h) {
  File *f = static_cast<File *>(h);
  if (f && *f) f->close();
}
static int32_t gRead(GIFFILE *p, uint8_t *buf, int32_t len) {
  File *f = static_cast<File *>(p->fHandle);
  int32_t n = len;
  if ((p->iSize - p->iPos) < len) n = p->iSize - p->iPos - 1;  // library work-around
  if (n <= 0) return 0;
  n = (int32_t)f->read(buf, n);
  p->iPos = f->position();
  return n;
}
static int32_t gSeek(GIFFILE *p, int32_t pos) {
  File *f = static_cast<File *>(p->fHandle);
  f->seek(pos);
  p->iPos = (int32_t)f->position();
  return p->iPos;
}

// ---- draw one line --------------------------------------------------------
static void gDraw(GIFDRAW *d) {
  int y = d->iY + d->y + offY;
  int x0 = d->iX + offX;
  int w = d->iWidth;
  if (y < 0 || y >= SCR || x0 >= SCR) return;
  if (x0 + w > SCR) w = SCR - x0;
  if (w < 1) return;

  uint8_t *s = d->pPixels;
  uint16_t *pal = d->pPalette;

  if (d->ucDisposalMethod == 2) {
    for (int i = 0; i < w; i++) if (s[i] == d->ucTransparent) s[i] = d->ucBackground;
    d->ucHasTransparency = 0;
  }

  if (d->ucHasTransparency) {
    uint8_t tr = d->ucTransparent;
    int x = 0;
    while (x < w) {
      while (x < w && s[x] == tr) x++;                       // skip transparent run
      int start = x, n = 0;
      while (x < w && s[x] != tr) lineBuf[n++] = pal[s[x++]];  // opaque run
      if (n) {
        tft.setAddrWindow(x0 + start, y, n, 1);
        tft.pushPixels(lineBuf, n);
      }
    }
  } else {
    for (int i = 0; i < w; i++) lineBuf[i] = pal[s[i]];
    tft.setAddrWindow(x0, y, w, 1);
    tft.pushPixels(lineBuf, w);
  }
}

// ---- helpers --------------------------------------------------------------
static std::vector<String> listGifs() {
  std::vector<String> v;
  File dir = LittleFS.open(GIF_DIR);
  if (!dir || !dir.isDirectory()) return v;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name();
    int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (!f.isDirectory() && n.endsWith(".gif")) v.push_back(n);
    f.close();
  }
  std::sort(v.begin(), v.end());
  return v;
}

static void closeGif() {
  if (opened) { gif.close(); opened = false; }
  current = "";
}

static bool openGif(const String &name) {
  closeGif();
  String path = String(GIF_DIR) + "/" + name;
  if (!gif.open(path.c_str(), gOpen, gClose, gRead, gSeek, gDraw)) {
    Serial.printf("GIF open failed: %s (err %d)\n", path.c_str(), gif.getLastError());
    return false;
  }
  opened = true;
  current = name;
  offX = (SCR - gif.getCanvasWidth()) / 2;
  offY = (SCR - gif.getCanvasHeight()) / 2;
  tft.fillScreen(TFT_BLACK);
  startedAt = millis();
  nextFrameAt = millis();
  return true;
}

static void showEmpty() {
  drawMessage("No GIFs yet", "Add some from your phone:", HOSTNAME ".local");
}

static bool openNextShuffle() {
  auto v = listGifs();
  if (v.empty()) { closeGif(); showEmpty(); return false; }
  shuffleIdx = (shuffleIdx + 1) % v.size();
  if (v.size() > 2) shuffleIdx = (shuffleIdx + random(0, v.size() - 1)) % v.size();
  if (v.size() > 1 && v[shuffleIdx] == current) shuffleIdx = (shuffleIdx + 1) % v.size();
  return openGif(v[shuffleIdx]);
}

// ---- public ---------------------------------------------------------------
void gifInit() { gif.begin(BIG_ENDIAN_PIXELS); }

void gifStart(const String &name, uint16_t shuffleSec) {
  shuffleSecs = shuffleSec < 5 ? 5 : shuffleSec;
  shuffleMode = name.length() == 0;
  if (shuffleMode) { openNextShuffle(); return; }
  if (!openGif(name)) {  // file vanished: fall back to shuffling
    shuffleMode = true;
    openNextShuffle();
  }
}

void gifStop() { closeGif(); }

bool gifIsPlaying(const String &name) { return opened && current == name; }

void gifTick() {
  if (!opened) {
    // Library was empty: check again every few seconds in case something was uploaded
    static uint32_t lastCheck = 0;
    if (millis() - lastCheck > 3000) {
      lastCheck = millis();
      if (!listGifs().empty()) openNextShuffle();
    }
    return;
  }
  uint32_t now = millis();
  if ((int32_t)(now - nextFrameAt) < 0) return;

  int delayMs = 0;
  tft.startWrite();
  int rc = gif.playFrame(false, &delayMs);
  tft.endWrite();
  if (rc < 0) {  // corrupt file: move on
    if (shuffleMode) openNextShuffle(); else closeGif();
    return;
  }
  if (delayMs < 20) delayMs = 100;  // 0-delay GIFs: browsers treat as ~100 ms
  nextFrameAt = now + delayMs;

  bool loopEnded = (rc == 0);
  if (shuffleMode) {
    uint32_t el = now - startedAt;
    if ((loopEnded && el > shuffleSecs * 1000UL) || el > shuffleSecs * 2000UL) openNextShuffle();
  }
}
