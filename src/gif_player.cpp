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
// GIF ids: "name.gif" = uploaded to this display (/gifs), "c/name.gif" = cached
// copy from the online library (/cache)
static void addDir(std::vector<String> &v, const char *dirPath, const char *prefix) {
  File dir = LittleFS.open(dirPath);
  if (!dir || !dir.isDirectory()) return;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name();
    int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (!f.isDirectory() && n.endsWith(".gif")) v.push_back(String(prefix) + n);
    f.close();
  }
}

static std::vector<String> listGifs() {
  std::vector<String> v;
  addDir(v, GIF_DIR, "");
  addDir(v, CACHE_DIR, "c/");
  std::sort(v.begin(), v.end());
  return v;
}

String gifPath(const String &id) {
  if (id.startsWith("c/")) return String(CACHE_DIR) + "/" + id.substring(2);
  return String(GIF_DIR) + "/" + id;
}

static String waitingFor;  // cloud GIF being downloaded before it can play

static void setCurrent(const String &id) { stateLock(); current = id; stateUnlock(); }

static void closeGif() {
  if (opened) { gif.close(); opened = false; }
  setCurrent("");
}

static bool openGif(const String &name) {
  closeGif();
  String path = gifPath(name);
  if (!gif.open(path.c_str(), gOpen, gClose, gRead, gSeek, gDraw)) {
    Serial.printf("GIF open failed: %s (err %d)\n", path.c_str(), gif.getLastError());
    return false;
  }
  opened = true;
  setCurrent(name);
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
  if (current.startsWith("c/")) libRotate();  // finished a library GIF: fetch a fresh one
  return openGif(v[shuffleIdx]);
}

// ---- public ---------------------------------------------------------------
void gifInit() { gif.begin(BIG_ENDIAN_PIXELS); }

void gifStart(const String &name, uint16_t shuffleSec) {
  shuffleSecs = shuffleSec < 5 ? 5 : shuffleSec;
  shuffleMode = name.length() == 0;
  waitingFor = "";
  if (shuffleMode) { openNextShuffle(); return; }
  if (name.startsWith("c/") && !libIsCached(name.substring(2))) {
    // Not downloaded yet: ask the library task for it and wait
    closeGif();
    waitingFor = name;
    libWant(name.substring(2));
    drawMessage("Downloading", "from your library...");
    return;
  }
  if (!openGif(name)) {  // file vanished: fall back to shuffling
    shuffleMode = true;
    openNextShuffle();
  }
}

void gifStop() { closeGif(); }

bool gifIsPlaying(const String &name) {
  stateLock();
  bool r = opened && current == name;
  stateUnlock();
  return r;
}

void gifTick() {
  if (!opened && waitingFor.length()) {
    static uint32_t lastWait = 0;
    if (millis() - lastWait > 500) {
      lastWait = millis();
      if (libIsCached(waitingFor.substring(2))) { String n = waitingFor; waitingFor = ""; openGif(n); }
      else if (libBlocked()) {
        static uint32_t shown = 0;
        if (millis() - shown > 20000) { shown = millis(); drawMessage("No room", "Free up space in the app:", "GIFs > Saved on this display"); }
      }
    }
    return;
  }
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
