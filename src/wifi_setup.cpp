// Wi-Fi: first-time setup hotspot (WiFiManager), normal home Wi-Fi, and an
// offline fallback where the display runs its own hotspot so the phone can still
// control it. Kept in its own file: WiFiManager's WebServer and ESPAsyncWebServer
// must not be included in the same translation unit.
#include "app.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <sys/time.h>
#include <time.h>

static WiFiManager wm;
static bool apActive = false;
static uint32_t lostAt = 0, lastRetry = 0;
static bool portalSaved = false;

bool wifiOnline() { return WiFi.status() == WL_CONNECTED; }
bool wifiApActive() { return apActive; }

static void startAp() {
  if (apActive) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(OFFLINE_AP, OFFLINE_PASS);
  apActive = true;
  Serial.printf("Offline hotspot on: %s (%s)\n", OFFLINE_AP, WiFi.softAPIP().toString().c_str());
}

static void stopAp() {
  if (!apActive) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apActive = false;
  Serial.println("Home Wi-Fi back: offline hotspot off");
}

bool wifiBegin() {
  WiFi.mode(WIFI_STA);
  // Many ESP32-C3 Super Mini boards have a poorly matched antenna and fail to
  // connect at full power. Lower TX power fixes it for most people.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  wm.setHostname(HOSTNAME);
  wm.setTitle(DEVICE_NAME);
  wm.setDarkMode(true);
  wm.setConnectTimeout(20);
  // The setup portal's own web server keeps port 80 busy until restart, which stops
  // the main web server from starting. So after new Wi-Fi details are saved, restart.
  wm.setSaveConfigCallback([]() { portalSaved = true; });
  wm.setAPCallback([](WiFiManager *) {
    drawMessage("Wi-Fi setup", "On your phone, join:", AP_NAME);
  });

  if (wm.getWiFiIsSaved()) {
    // Known network: try it, but never sit in the setup portal if it's missing
    wm.setEnableConfigPortal(false);
  } else {
    // Brand new: offer the setup hotspot for 5 minutes, then run offline
    wm.setConfigPortalTimeout(300);
  }

  bool ok = wm.autoConnect(AP_NAME);
  if (ok && portalSaved) {
    drawMessage("Wi-Fi saved", "Restarting...");
    delay(1500);
    ESP.restart();
  }
  if (ok) {
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.setAutoReconnect(true);
    return true;
  }
  startAp();
  if (wm.getWiFiIsSaved()) WiFi.begin();  // keep trying the home network in the background
  lastRetry = millis();
  return false;
}

void wifiLoop() {
  if (wifiOnline()) {
    lostAt = 0;
    if (apActive) {
      stopAp();
      gTzDirty = true;  // re-sync the clock from the internet
    }
    return;
  }
  if (!lostAt) lostAt = millis();
  // Home Wi-Fi gone for 2 minutes: switch the hotspot on so the phone can still connect
  if (!apActive && millis() - lostAt > 120000) startAp();
  // Retry the home network every 5 minutes, but not while a phone is connected to
  // the hotspot (a retry briefly drops it)
  if (apActive && wm.getWiFiIsSaved() && WiFi.softAPgetStationNum() == 0 && millis() - lastRetry > 300000) {
    lastRetry = millis();
    WiFi.begin();
  }
}

void wifiReset() { wm.resetSettings(); }

// Offline there's no internet time, so the phone app sends its clock
void setTimeFromPhone(uint32_t epochSec) {
  bool valid = time(nullptr) > 1700000000;
  if (wifiOnline() && valid) return;  // internet time wins
  if (epochSec < 1700000000UL) return;
  struct timeval tv = {(time_t)epochSec, 0};
  settimeofday(&tv, nullptr);
  Serial.println("Clock set from phone");
}
