#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <FS.h>
using fs::File;

// ---------------------------------------------------------------------------
// Device identity
// ---------------------------------------------------------------------------
#ifndef FW_VERSION
#define FW_VERSION   "0.2.0-dev"   // release builds get the version from the GitHub tag
#endif
#ifndef LIBRARY_URL
#define LIBRARY_URL  ""   // Cloudflare Worker address, e.g. https://rounddisplay-library.you.workers.dev
#endif
#ifndef LIBRARY_TOKEN
#define LIBRARY_TOKEN ""  // only if the Worker has CREATE_TOKEN set
#endif
#ifndef OTA_REPO
#define OTA_REPO     ""
#endif
#define DEVICE_NAME  "RoundDisplay"
#define AP_NAME      "RoundDisplay-Setup"   // Wi-Fi hotspot for first-time setup
#define HOSTNAME     "rounddisplay"         // -> http://rounddisplay.local
#define OFFLINE_AP   "RoundDisplay"         // own hotspot when the home Wi-Fi isn't there
#define OFFLINE_PASS "rounddisplay"
#define PIN_BOOT_BTN 9                      // BOOT button on the Super Mini
#define GIF_DIR      "/gifs"
#define CACHE_DIR    "/cache"                // copies of online-library GIFs
#define MAX_GIF_BYTES (400UL * 1024UL)

#define SCR 240
#define CX  120
#define CY  120

// ---------------------------------------------------------------------------
// Settings / state (shared between the web server task and the main loop)
// ---------------------------------------------------------------------------
enum Mode : uint8_t { MODE_CLOCK = 0, MODE_ANIM, MODE_GIF, MODE_STATUS };

struct Settings {
  Mode     mode       = MODE_CLOCK;
  Mode     prevMode   = MODE_CLOCK;     // where to return when status is cleared
  String   face       = "golf_green";   // golf_green | golf_tee | hockey_rink | hockey_board
  String   anim       = "puck";
  String   gif        = "";             // file name in /gifs, "" = shuffle all
  uint16_t shuffleSec = 20;
  String   status     = "available";    // available | busy | dnd | away
  String   statusMsg  = "";
  String   tz         = "GMT0BST,M3.5.0/1,M10.5.0";  // UK
  bool     h24        = true;
  uint8_t  rotation   = 0;
  String   giphyKey   = "";
  String   rating     = "pg-13";
  bool     autoUpdate = true;
  String   libUrl     = LIBRARY_URL;   // online GIF library (Cloudflare Worker)
  String   libId, libKey;              // generated on first start
  bool     toured     = false;         // first-start tour shown
  bool     cycle      = false;         // play the cycle playlist instead of one thing
  String   cycleSeq   = "g15,c15,g15,a5";  // steps: g/c/a/s + minutes [+ ":" item]
  String   sched      = "[]";          // status schedule (JSON, see schedule.cpp)
  bool     schedOwned = false;         // the status on screen was put there by the schedule
};

extern Settings g;                 // guarded by stateLock()/stateUnlock()
extern volatile bool gModeDirty;   // main loop must re-enter the current mode
extern volatile bool gSaveDirty;   // settings should be saved to flash
extern volatile bool gTzDirty;
extern volatile bool gRotDirty;
extern volatile bool gWifiResetReq;
extern volatile bool gTourReq;
extern volatile bool gCycleDirty;  // cycle playlist changed: re-read it
extern volatile bool gSchedDirty;  // status schedule changed: re-read it
extern String gPendingDelete;      // GIF to delete from the main loop (guarded)

void stateInit();
void stateLock();
void stateUnlock();
void stateLoad();
void stateSave();
String stateJson();

// ---------------------------------------------------------------------------
// Graphics helpers (gfx.cpp)
// ---------------------------------------------------------------------------
extern TFT_eSPI tft;
extern TFT_eSprite spr;

bool     canvasBegin();             // allocate the full-screen frame buffer
void     canvasEnd();               // free it (GIF mode needs the RAM)
void     canvasPush();
uint16_t rgb(uint8_t r, uint8_t g, uint8_t b);
uint16_t mix(uint16_t a, uint16_t b, float t);      // 0 = a, 1 = b
void     polar(float r, float deg, float &x, float &y, float cx = CX, float cy = CY);
void     arc12(int r, int ir, float fromDeg, float toDeg, uint16_t col, uint16_t bg);
void     drawMessage(const char *l1, const char *l2 = nullptr, const char *l3 = nullptr);

struct ClockTime {
  bool  valid;
  int   h, m, s, wday, mday, mon;
  float sf;   // fraction of the current second, for smooth sweeps
};
ClockTime   getClock();
String      hhmm(const ClockTime &c, bool h24);
const char *dayShort(int wday);
const char *monShort(int mon);

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
void drawFace(const String &id, const ClockTime &ct, bool h24);   // faces.cpp
void animStart(const String &id);                                 // anims.cpp
void animFrame(const String &id);
void drawStatus(const String &st, const String &msg, const String &until, const ClockTime &ct, bool h24);  // status.cpp
void runTour();                                                    // tour.cpp

// Cycle playlist + status schedule (schedule.cpp) - main loop only
#define MAX_CYCLE_STEPS 8
#define MAX_SCHED       12
bool   isFaceId(const String &id);
bool   isAnimId(const String &id);
String cycleClean(const String &seq);   // validated, canonical form ("" = invalid)
bool   cycleOverride(Mode &m, String &face, String &anim, String &gif);  // call with stateLock held
void   cycleTick();
int    cycleStep();                     // -1 = not running
int    cycleLeftSec();
void   schedTick();
String schedClean(const String &json, String &err);
String schedUntilText(bool h24);        // "until 11:00" while a scheduled status shows
int    schedActive();                   // index of the entry in force, -1 = none

// GIF player (gif_player.cpp)
void gifInit();
void gifStart(const String &name, uint16_t shuffleSec);
void gifStop();
void gifTick();
bool gifIsPlaying(const String &name);
String gifPath(const String &id);       // "x.gif" -> /gifs/x.gif, "c/x.gif" -> /cache/x.gif

// Online GIF library + rotating cache (library.cpp)
void libInit();
void libWant(const String &name);       // download this one next
void libRotate();                       // a library GIF finished: swap one in
void libRefresh();                      // re-read the online list soon
bool libIsCached(const String &name);   // library GIF already on the display
bool libBlocked();                      // display storage full
bool netTryLock(uint32_t ms);           // one HTTPS connection at a time
void netUnlock();
struct LibInfo { bool configured; String status; int count, cached; };
LibInfo libInfo();

// Wi-Fi + web (wifi_setup.cpp / web.cpp)
bool wifiBegin();      // false = running offline with its own hotspot
void wifiLoop();
void wifiReset();
bool wifiOnline();     // connected to the home Wi-Fi
bool wifiApActive();   // own hotspot is on
String wifiSsid();
void drawQrScreen(const char *qrText, const char *l1, const char *l2 = nullptr, const char *l3 = nullptr);
void setTimeFromPhone(uint32_t epochSec);

// Over-the-air updates from GitHub Releases (ota.cpp)
extern volatile bool gOtaCheckReq, gOtaInstallReq;
void otaLoop();
struct OtaInfo { bool configured, available, busy; String status, latest, notes; };
OtaInfo otaInfo();
void webBegin();
String safeGifName(const String &in);
