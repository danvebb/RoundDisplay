// Over-the-air updates from GitHub Releases.
// Checks https://github.com/<OTA_REPO>/releases/latest/download/version.json and, if
// it's newer, installs firmware.bin from the same release. TLS is verified against
// the standard root certificates (certs/x509_crt_bundle.bin).
// A new version must run for 60 s before it's marked good; if it crashes or
// reboots before then, the board automatically goes back to the previous version.
#include "app.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <ArduinoJson.h>
#include <esp_ota_ops.h>

extern const uint8_t ca_bundle_start[] asm("_binary_certs_x509_crt_bundle_bin_start");

volatile bool gOtaCheckReq = false, gOtaInstallReq = false;

static String status = "Not checked yet", latest, notes;   // guarded by stateLock
static bool available = false, busy = false;
static bool validMarked = false, bootCheckDone = false;
static uint32_t lastCheck = 0;
static const uint32_t CHECK_EVERY_MS = 6UL * 3600UL * 1000UL;

// Tell the Arduino core we'll confirm the new version ourselves (after 60 s)
extern "C" bool verifyRollbackLater() { return true; }

static bool configured() {
  return strlen(OTA_REPO) > 2 && strchr(OTA_REPO, '/') && !strstr(OTA_REPO, "YOUR_GITHUB_USER");
}
static bool isDevBuild() { return strchr(FW_VERSION, '-') != nullptr; }
static String url(const char *file) {
  return String("https://github.com/") + OTA_REPO + "/releases/latest/download/" + file;
}
static void setStatus(const String &s) {
  stateLock(); status = s; stateUnlock();
  Serial.println("Update: " + s);
}

// Compares "1.2.3" style versions (a leading "v" and any "-suffix" ignored)
static int cmpVer(String a, String b) {
  if (a.startsWith("v")) a = a.substring(1);
  if (b.startsWith("v")) b = b.substring(1);
  int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
  sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
  return 0;
}

OtaInfo otaInfo() {
  OtaInfo o;
  stateLock();
  o.configured = configured();
  o.available = available;
  o.busy = busy;
  o.status = status;
  o.latest = latest;
  o.notes = notes;
  stateUnlock();
  return o;
}

static bool check() {
  if (!netTryLock(8000)) { setStatus("Busy downloading GIFs - will check again soon"); lastCheck = millis() - CHECK_EVERY_MS + 300000; return false; }
  setStatus("Checking...");
  canvasEnd();  // TLS needs the RAM the frame buffer uses; the screen keeps its last image
  WiFiClientSecure cli;
  cli.setCACertBundle(ca_bundle_start);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  bool ok = false;
  if (http.begin(cli, url("version.json"))) {
    int code = http.GET();
    if (code == 200) {
      JsonDocument d;
      if (!deserializeJson(d, http.getString())) {
        String v = d["version"] | "";
        String n = d["notes"] | "";
        bool newer = v.length() && cmpVer(v, FW_VERSION) > 0;
        stateLock(); latest = v; notes = n; available = newer; stateUnlock();
        setStatus(newer ? "Version " + v + " available" : "Up to date");
        ok = true;
      } else setStatus("Check failed (bad version.json)");
    } else if (code == 404) {
      setStatus("No releases published yet");
    } else {
      setStatus("Check failed (" + (code < 0 ? http.errorToString(code) : "HTTP " + String(code)) + ")");
    }
    http.end();
  } else setStatus("Check failed (bad repo address)");
  netUnlock();
  gModeDirty = true;  // redraw the screen
  return ok;
}

static void progress(int pct) {
  tft.drawArc(CX, CY, 118, 110, 0, 360, rgb(40, 50, 60), TFT_BLACK, false);
  if (pct >= 100) tft.drawArc(CX, CY, 118, 110, 0, 360, rgb(63, 185, 80), TFT_BLACK, false);
  else if (pct > 0) tft.drawArc(CX, CY, 118, 110, 180, (180 + pct * 36 / 10) % 360, rgb(63, 185, 80), TFT_BLACK, false);
  char b[8];
  snprintf(b, sizeof b, " %d%% ", pct);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(b, CX, 160, 4);
}

static void install() {
  if (!netTryLock(20000)) { setStatus("Busy downloading GIFs - try again in a minute"); return; }
  stateLock(); busy = true; String v = latest; stateUnlock();
  setStatus("Installing " + v + "...");
  gifStop();
  canvasEnd();
  drawMessage("Updating", ("to version " + v).c_str(), "Please don't unplug");
  progress(0);

  WiFiClientSecure cli;
  cli.setCACertBundle(ca_bundle_start);
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  String err;
  if (!http.begin(cli, url("firmware.bin"))) err = "bad address";
  else {
    int code = http.GET();
    int len = http.getSize();
    if (code != 200) err = "HTTP " + String(code);
    else if (len <= 0) err = "unknown size";
    else if (!Update.begin(len, U_FLASH)) err = "too big for this board";
    else {
      WiFiClient *s = http.getStreamPtr();
      static uint8_t buf[2048];
      int done = 0, lastPct = -1;
      uint32_t lastData = millis();
      while (done < len) {
        size_t avail = s->available();
        if (avail) {
          int n = s->readBytes(buf, min(avail, sizeof buf));
          if (n > 0 && Update.write(buf, n) != (size_t)n) { err = "write failed"; break; }
          done += n;
          lastData = millis();
          int pct = (int)(100LL * done / len);
          if (pct != lastPct && pct % 2 == 0) { progress(pct); lastPct = pct; }
        } else if (!http.connected() || millis() - lastData > 20000) {
          err = "download stopped"; break;
        } else delay(2);
      }
      if (err.length()) Update.abort();
      else if (!Update.end(true)) err = "check failed";
    }
    http.end();
  }

  if (err.length()) {
    netUnlock();
    stateLock(); busy = false; stateUnlock();
    setStatus("Update failed: " + err);
    drawMessage("Update failed", err.c_str(), "Still on the old version");
    delay(3000);
    gModeDirty = true;
    return;
  }
  setStatus("Installed " + v + ", restarting");
  drawMessage("Update installed", "Restarting...");
  delay(1200);
  ESP.restart();
}

void otaLoop() {
  uint32_t now = millis();

  // Mark a freshly installed version as good once it has run for a minute
  if (!validMarked && now > 60000) {
    esp_ota_mark_app_valid_cancel_rollback();
    validMarked = true;
  }

  if (!configured()) {
    if (gOtaCheckReq || gOtaInstallReq) setStatus("Updates not set up (OTA_REPO in platformio.ini)");
    gOtaCheckReq = gOtaInstallReq = false;
    return;
  }
  if (!wifiOnline()) {
    if (gOtaCheckReq || gOtaInstallReq) setStatus("Offline - connect to home Wi-Fi to update");
    gOtaCheckReq = gOtaInstallReq = false;
    return;
  }

  bool due = (!bootCheckDone && now > 90000) || (lastCheck && now - lastCheck > CHECK_EVERY_MS);
  bool firstCheck = !bootCheckDone && due;
  if (gOtaCheckReq || due) {
    gOtaCheckReq = false;
    bootCheckDone = true;
    lastCheck = now | 1;
    check();
  }

  stateLock();
  bool avail = available, autoUpd = g.autoUpdate;
  stateUnlock();
  if (!avail) { gOtaInstallReq = false; return; }

  if (gOtaInstallReq) { gOtaInstallReq = false; install(); return; }

  // Automatic installs: never on your own development builds. Otherwise straight
  // after power-on, or in the quiet hours (02:00-05:00) so it doesn't interrupt anyone.
  if (!autoUpd || isDevBuild()) return;
  time_t t = time(nullptr);
  struct tm lt;
  localtime_r(&t, &lt);
  bool quiet = t > 1700000000 && lt.tm_hour >= 2 && lt.tm_hour < 5;
  if (firstCheck || quiet) install();
}
