#include "app.h"
#include <Preferences.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <time.h>

Settings g;
volatile bool gModeDirty = true;
volatile bool gSaveDirty = false;
volatile bool gTzDirty = true;
volatile bool gRotDirty = true;
volatile bool gWifiResetReq = false;
String gPendingDelete;

static SemaphoreHandle_t lock;
static Preferences prefs;

void stateInit() { lock = xSemaphoreCreateRecursiveMutex(); }
void stateLock() { xSemaphoreTakeRecursive(lock, portMAX_DELAY); }
void stateUnlock() { xSemaphoreGiveRecursive(lock); }

void stateLoad() {
  prefs.begin("rd", true);
  stateLock();
  g.mode       = (Mode)prefs.getUChar("mode", g.mode);
  g.prevMode   = (Mode)prefs.getUChar("prev", g.prevMode);
  g.face       = prefs.getString("face", g.face);
  g.anim       = prefs.getString("anim", g.anim);
  if (g.anim != "puck") g.anim = "puck";
  g.gif        = prefs.getString("gif", g.gif);
  g.shuffleSec = prefs.getUShort("shuf", g.shuffleSec);
  g.status     = prefs.getString("st", g.status);
  g.statusMsg  = prefs.getString("stmsg", g.statusMsg);
  g.tz         = prefs.getString("tz", g.tz);
  g.h24        = prefs.getBool("h24", g.h24);
  g.rotation   = prefs.getUChar("rot", g.rotation);
  g.giphyKey   = prefs.getString("giphy", g.giphyKey);
  g.rating     = prefs.getString("rating", g.rating);
  g.autoUpdate = prefs.getBool("autoupd", g.autoUpdate);
  if (g.mode > MODE_STATUS) g.mode = MODE_CLOCK;
  if (g.prevMode > MODE_STATUS || g.prevMode == MODE_STATUS) g.prevMode = MODE_CLOCK;
  stateUnlock();
  prefs.end();
}

void stateSave() {
  prefs.begin("rd", false);
  stateLock();
  prefs.putUChar("mode", g.mode);
  prefs.putUChar("prev", g.prevMode);
  prefs.putString("face", g.face);
  prefs.putString("anim", g.anim);
  prefs.putString("gif", g.gif);
  prefs.putUShort("shuf", g.shuffleSec);
  prefs.putString("st", g.status);
  prefs.putString("stmsg", g.statusMsg);
  prefs.putString("tz", g.tz);
  prefs.putBool("h24", g.h24);
  prefs.putUChar("rot", g.rotation);
  prefs.putString("giphy", g.giphyKey);
  prefs.putString("rating", g.rating);
  prefs.putBool("autoupd", g.autoUpdate);
  stateUnlock();
  prefs.end();
}

static const char *modeName(Mode m) {
  switch (m) {
    case MODE_ANIM: return "anim";
    case MODE_GIF: return "gif";
    case MODE_STATUS: return "status";
    default: return "clock";
  }
}

String stateJson() {
  JsonDocument d;
  stateLock();
  d["mode"] = modeName(g.mode);
  d["face"] = g.face;
  d["anim"] = g.anim;
  d["gif"] = g.gif;
  d["shuffleSec"] = g.shuffleSec;
  d["status"] = g.status;
  d["statusMsg"] = g.statusMsg;
  d["tz"] = g.tz;
  d["h24"] = g.h24;
  d["rotation"] = g.rotation;
  d["giphyKey"] = g.giphyKey;
  d["rating"] = g.rating;
  d["autoUpdate"] = g.autoUpdate;
  stateUnlock();
  d["fsTotal"] = LittleFS.totalBytes();
  d["fsUsed"] = LittleFS.usedBytes();
  d["maxGif"] = MAX_GIF_BYTES;
  d["online"] = wifiOnline();
  d["hotspot"] = wifiApActive();
  d["timeValid"] = time(nullptr) > 1700000000;
  d["ip"] = wifiOnline() ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["heap"] = ESP.getFreeHeap();
  d["version"] = FW_VERSION;
  OtaInfo o = otaInfo();
  JsonObject u = d["update"].to<JsonObject>();
  u["configured"] = o.configured;
  u["available"] = o.available;
  u["busy"] = o.busy;
  u["status"] = o.status;
  u["latest"] = o.latest;
  u["notes"] = o.notes;
  String out;
  serializeJson(d, out);
  return out;
}
