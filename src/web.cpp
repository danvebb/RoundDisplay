// Local web server: serves the phone app from LittleFS and a small JSON API
#include "app.h"
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "web_assets.h"

static AsyncWebServer server(80);

static String arg(AsyncWebServerRequest *r, const char *n) {
  if (r->hasParam(n, true)) return r->getParam(n, true)->value();
  if (r->hasParam(n)) return r->getParam(n)->value();
  return String();
}

static void ok(AsyncWebServerRequest *r) { r->send(200, "application/json", "{\"ok\":true}"); }
static void fail(AsyncWebServerRequest *r, int code, const String &msg) {
  JsonDocument d;
  d["ok"] = false;
  d["error"] = msg;
  String s;
  serializeJson(d, s);
  r->send(code, "application/json", s);
}

static bool oneOf(const String &v, std::initializer_list<const char *> opts) {
  for (auto o : opts) if (v == o) return true;
  return false;
}

String safeGifName(const String &in) {
  String n = in;
  n.toLowerCase();
  if (n.endsWith(".gif")) n = n.substring(0, n.length() - 4);
  String out;
  for (size_t i = 0; i < n.length() && out.length() < 24; i++) {
    char c = n[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') out += c;
    else if (c == ' ' || c == '.') out += '-';
  }
  if (out.length() == 0) out = "gif-" + String(millis() % 100000);
  return out + ".gif";
}

// ---- upload state (one upload at a time) -----------------------------------
static File upFile;
static String upName, upErr;
static size_t upBytes = 0;
static const char *UP_TMP = GIF_DIR "/upload.tmp";

static void onUpload(AsyncWebServerRequest *r, const String &filename, size_t index,
                     uint8_t *data, size_t len, bool final) {
  if (index == 0) {
    if (upFile) upFile.close();
    upErr = "";
    upBytes = 0;
    String wanted = arg(r, "name");
    upName = safeGifName(wanted.length() ? wanted : filename);
    size_t total = r->contentLength();
    size_t freeB = LittleFS.totalBytes() - LittleFS.usedBytes();
    if (total > MAX_GIF_BYTES) upErr = "GIF too large (max " + String(MAX_GIF_BYTES / 1024) + " KB)";
    else if (total + 16384 > freeB) upErr = "Not enough space - delete some GIFs first";
    else if (len < 6 || memcmp(data, "GIF8", 4) != 0) upErr = "Not a GIF file";
    if (upErr.length()) return;
    upFile = LittleFS.open(UP_TMP, "w");
    if (!upFile) { upErr = "Could not write to storage"; return; }
  }
  if (upErr.length() || !upFile) return;
  if (upFile.write(data, len) != len) { upErr = "Storage write failed"; upFile.close(); LittleFS.remove(UP_TMP); return; }
  upBytes += len;
  if (final) {
    upFile.close();
    // Never overwrite: the existing file might be on screen right now
    String base = upName.substring(0, upName.length() - 4);
    String path = String(GIF_DIR) + "/" + upName;
    for (int i = 2; LittleFS.exists(path) && i < 100; i++) {
      upName = base + "-" + String(i) + ".gif";
      path = String(GIF_DIR) + "/" + upName;
    }
    if (!LittleFS.rename(UP_TMP, path)) upErr = "Could not save file";
  }
}

static void onUploadDone(AsyncWebServerRequest *r) {
  if (upErr.length()) { fail(r, 400, upErr); LittleFS.remove(UP_TMP); return; }
  bool play = arg(r, "play") == "1";
  if (play) {
    stateLock();
    if (g.mode == MODE_STATUS) g.prevMode = MODE_GIF; else g.mode = MODE_GIF;
    g.gif = upName;
    gModeDirty = true; gSaveDirty = true;
    stateUnlock();
  }
  JsonDocument d;
  d["ok"] = true;
  d["name"] = upName;
  d["size"] = upBytes;
  String s;
  serializeJson(d, s);
  r->send(200, "application/json", s);
}

void webBegin() {
  server.on("/api/state", HTTP_GET, [](AsyncWebServerRequest *r) {
    r->send(200, "application/json", stateJson());
  });

  // mode=clock|anim|gif  id=<face / anim / gif file, "" = shuffle>
  server.on("/api/mode", HTTP_POST, [](AsyncWebServerRequest *r) {
    String m = arg(r, "mode"), id = arg(r, "id");
    stateLock();
    if (arg(r, "keep") == "1")  // home page: switch to the last face / animation / GIF choice
      id = (m == "clock") ? g.face : (m == "anim") ? g.anim : g.gif;
    Mode nm;
    if (m == "clock" && isFaceId(id)) { nm = MODE_CLOCK; g.face = id; }
    else if (m == "anim" && isAnimId(id)) { nm = MODE_ANIM; g.anim = id; }
    else if (m == "gif") {
      nm = MODE_GIF;
      if (id.startsWith("c/")) g.gif = "c/" + safeGifName(id.substring(2));  // online-library GIF
      else g.gif = id.length() ? safeGifName(id) : String();
    }
    else { stateUnlock(); fail(r, 400, "Unknown mode"); return; }
    g.mode = nm;  // picking content also clears any work status from the screen
    g.cycle = false;  // ...and stops the cycle: show what was picked
    gModeDirty = true; gSaveDirty = true;
    stateUnlock();
    ok(r);
  });

  // s=available|busy|dnd|away|clear  msg=<optional text>
  server.on("/api/status", HTTP_POST, [](AsyncWebServerRequest *r) {
    String s = arg(r, "s"), msg = arg(r, "msg");
    msg.trim();
    if (msg.length() > 40) msg = msg.substring(0, 40);
    stateLock();
    if (s == "clear") {
      if (g.mode == MODE_STATUS) g.mode = g.prevMode;
    } else if (oneOf(s, {"available", "busy", "dnd", "away"})) {
      if (g.mode != MODE_STATUS) g.prevMode = g.mode;
      g.mode = MODE_STATUS;
      g.status = s;
      g.statusMsg = msg;
    } else { stateUnlock(); fail(r, 400, "Unknown status"); return; }
    g.schedOwned = false;  // set by hand: the schedule won't undo it
    gModeDirty = true; gSaveDirty = true;
    stateUnlock();
    ok(r);
  });

  // Cycle playlist: on=1|0  seq="g15,c15:morph,g15,a5"
  server.on("/api/cycle", HTTP_POST, [](AsyncWebServerRequest *r) {
    String seq;
    if (r->hasParam("seq", true)) {
      seq = cycleClean(arg(r, "seq"));
      if (!seq.length()) { fail(r, 400, "Check the cycle steps (1-240 minutes, up to 8 steps)"); return; }
    }
    stateLock();
    if (seq.length()) g.cycleSeq = seq;
    if (r->hasParam("on", true)) {
      g.cycle = arg(r, "on") == "1";
      if (g.cycle && g.mode == MODE_STATUS && g.status == "available") g.mode = g.prevMode;
    }
    gCycleDirty = true; gModeDirty = true; gSaveDirty = true;
    stateUnlock();
    ok(r);
  });

  // Status schedule: json=[{...}] (see schedule.cpp)
  server.on("/api/schedule", HTTP_POST, [](AsyncWebServerRequest *r) {
    String err, json = schedClean(arg(r, "json"), err);
    if (!json.length()) { fail(r, 400, err); return; }
    if (json.length() > 1800) { fail(r, 400, "Schedule too long"); return; }
    stateLock();
    g.sched = json;
    gSchedDirty = true; gSaveDirty = true;
    stateUnlock();
    ok(r);
  });

  server.on("/api/settings", HTTP_POST, [](AsyncWebServerRequest *r) {
    stateLock();
    if (r->hasParam("tz", true)) {
      String tz = arg(r, "tz");
      if (tz.length() > 0 && tz.length() < 60) { g.tz = tz; gTzDirty = true; }
    }
    if (r->hasParam("h24", true)) g.h24 = arg(r, "h24") == "1";
    if (r->hasParam("rotation", true)) { g.rotation = arg(r, "rotation").toInt() & 3; gRotDirty = true; }
    if (r->hasParam("shuffleSec", true)) g.shuffleSec = constrain(arg(r, "shuffleSec").toInt(), 5, 600);
    if (r->hasParam("giphyKey", true)) g.giphyKey = arg(r, "giphyKey").substring(0, 64);
    if (r->hasParam("autoUpdate", true)) g.autoUpdate = arg(r, "autoUpdate") == "1";
    if (r->hasParam("libUrl", true)) {
      String u = arg(r, "libUrl");
      u.trim();
      if (u.length() == 0 || (u.startsWith("https://") && u.length() < 120)) { g.libUrl = u; libRefresh(); }
    }
    if (r->hasParam("rating", true)) {
      String rt = arg(r, "rating");
      if (oneOf(rt, {"g", "pg", "pg-13", "r"})) g.rating = rt;
    }
    gSaveDirty = true;
    gModeDirty = true;  // redraw with new settings
    stateUnlock();
    ok(r);
  });

  server.on("/api/gifs", HTTP_GET, [](AsyncWebServerRequest *r) {
    JsonDocument d;
    JsonArray a = d["gifs"].to<JsonArray>();
    File dir = LittleFS.open(GIF_DIR);
    if (dir && dir.isDirectory()) {
      for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        String n = f.name();
        int slash = n.lastIndexOf('/');
        if (slash >= 0) n = n.substring(slash + 1);
        if (!f.isDirectory() && n.endsWith(".gif")) {
          JsonObject o = a.add<JsonObject>();
          o["name"] = n;
          o["size"] = f.size();
        }
        f.close();
      }
    }
    JsonArray c = d["cached"].to<JsonArray>();
    File cdir = LittleFS.open(CACHE_DIR);
    if (cdir && cdir.isDirectory()) {
      for (File f = cdir.openNextFile(); f; f = cdir.openNextFile()) {
        String n = f.name();
        int slash = n.lastIndexOf('/');
        if (slash >= 0) n = n.substring(slash + 1);
        if (n.endsWith(".gif")) c.add(n);
        f.close();
      }
    }
    d["fsTotal"] = LittleFS.totalBytes();
    d["fsUsed"] = LittleFS.usedBytes();
    String s;
    serializeJson(d, s);
    r->send(200, "application/json", s);
  });

  server.on("/api/library-refresh", HTTP_POST, [](AsyncWebServerRequest *r) {
    libRefresh();
    ok(r);
  });

  server.on("/api/gifs", HTTP_POST, onUploadDone, onUpload);

  server.on("/api/gif-delete", HTTP_POST, [](AsyncWebServerRequest *r) {
    String n = safeGifName(arg(r, "name"));
    if (!LittleFS.exists(String(GIF_DIR) + "/" + n)) { fail(r, 404, "No such GIF"); return; }
    stateLock();
    gPendingDelete = n;  // the main loop closes it if it's playing, then deletes
    stateUnlock();
    ok(r);
  });

  // Phone sends its clock (seconds since 1970) - used when there's no internet time
  server.on("/api/time", HTTP_POST, [](AsyncWebServerRequest *r) {
    setTimeFromPhone((uint32_t)strtoul(arg(r, "t").c_str(), nullptr, 10));
    ok(r);
  });

  server.on("/api/update-check", HTTP_POST, [](AsyncWebServerRequest *r) {
    gOtaCheckReq = true;
    ok(r);
  });
  server.on("/api/update-install", HTTP_POST, [](AsyncWebServerRequest *r) {
    gOtaInstallReq = true;
    ok(r);
  });

  server.on("/api/tour", HTTP_POST, [](AsyncWebServerRequest *r) {
    gTourReq = true;
    ok(r);
  });

  // Before wrapping it up: forget this Wi-Fi and show setup + tour to the next owner.
  // Clocks, settings, GIFs and the online library are kept.
  server.on("/api/gift-prep", HTTP_POST, [](AsyncWebServerRequest *r) {
    stateLock();
    g.toured = false;
    if (g.mode == MODE_STATUS) g.mode = g.prevMode;
    g.statusMsg = "";
    stateUnlock();
    gWifiResetReq = true;
    ok(r);
  });

  server.on("/api/wifi/reset", HTTP_POST, [](AsyncWebServerRequest *r) {
    gWifiResetReq = true;
    ok(r);
  });

  server.serveStatic("/g/", LittleFS, GIF_DIR "/").setCacheControl("max-age=86400");
  server.serveStatic("/c/", LittleFS, CACHE_DIR "/").setCacheControl("max-age=86400");
  // The phone app, built into the firmware (see tools/build_prep.py)
  for (const WebAsset &a : WEB_ASSETS) {
    const WebAsset *ap = &a;
    server.on(a.path, HTTP_GET, [ap](AsyncWebServerRequest *r) {
      AsyncWebServerResponse *res = r->beginResponse(200, ap->mime, ap->data, ap->len);
      res->addHeader("Content-Encoding", "gzip");
      res->addHeader("Cache-Control", "no-cache");
      r->send(res);
    });
  }
  server.onNotFound([](AsyncWebServerRequest *r) { r->send(404, "text/plain", "Not found"); });

  server.begin();
}
