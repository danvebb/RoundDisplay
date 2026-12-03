// Wi-Fi: first-time setup hotspot with a captive setup page, home Wi-Fi, and an
// offline fallback where the display runs its own hotspot so the phone can still
// control it. (Replaces the WiFiManager library: ~40 KB smaller, and the setup page
// checks the password actually works before saving it.)
#include "app.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_wifi.h>
#include <sys/time.h>
#include <time.h>

static bool apActive = false;
static uint32_t lostAt = 0, lastRetry = 0;
static String ssid, pass;

static void loadCreds() {
  Preferences p;
  p.begin("wifi", true);
  ssid = p.getString("ssid", "");
  pass = p.getString("pass", "");
  p.end();
}
static void saveCreds(const String &s, const String &pw) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", s);
  p.putString("pass", pw);
  p.end();
}

bool wifiOnline() { return WiFi.status() == WL_CONNECTED; }
bool wifiApActive() { return apActive; }
String wifiSsid() { return ssid; }

static void lowPower() {
  // Many ESP32-C3 Super Mini boards have a poorly matched antenna and fail to
  // connect at full power. Lower TX power fixes it for most people.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
}

static bool connectSta(const String &s, const String &pw, uint32_t ms) {
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  lowPower();
  if (s.length()) WiFi.begin(s.c_str(), pw.c_str());
  else WiFi.begin();  // details saved by an older firmware version
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < ms) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

// ---------------------------------------------------------------- setup portal
static const char PORTAL_HTML[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>RoundDisplay setup</title>
<style>body{font:16px -apple-system,Segoe UI,Roboto,sans-serif;background:#0d1117;color:#e6edf3;margin:0;padding:24px;max-width:440px;margin:auto}
h1{font-size:22px}p{color:#8b96a5}button,input,select{font:inherit;width:100%;box-sizing:border-box;padding:12px;border-radius:10px;border:1px solid #2a313c;background:#161b22;color:#e6edf3;margin:6px 0}
button{background:#3fb950;color:#04110a;font-weight:700;border:0}.net{display:flex;justify-content:space-between;text-align:left;background:#161b22}
#msg{min-height:24px;font-weight:600}.err{color:#f85149}.ok{color:#3fb950}</style></head><body>
<h1>RoundDisplay Wi-Fi setup</h1><p>Pick your home Wi-Fi (2.4 GHz) and enter its password.</p>
<div id="nets"><p>Looking for networks…</p></div>
<input id="ssid" placeholder="Network name" autocomplete="off"><input id="pw" type="password" placeholder="Password">
<button id="go">Connect</button><div id="msg"></div>
<script>
const $=s=>document.querySelector(s);
async function scan(){try{const r=await(await fetch('/scan')).json();if(!r.length){setTimeout(scan,1500);return;}
$('#nets').innerHTML=r.map(n=>`<button class="net" data-s="${n.s.replace(/"/g,'&quot;')}"><span>${n.s.replace(/</g,'&lt;')}</span><span>${n.l?'🔒':''} ${n.q}</span></button>`).join('');
document.querySelectorAll('.net').forEach(b=>b.onclick=()=>{$('#ssid').value=b.dataset.s;$('#pw').focus();});}catch(e){setTimeout(scan,2000);}}
scan();
$('#go').onclick=async()=>{const s=$('#ssid').value.trim();if(!s){$('#msg').innerHTML='<span class="err">Choose a network first</span>';return;}
$('#msg').textContent='Connecting… (up to 20 seconds)';
await fetch('/save',{method:'POST',body:new URLSearchParams({s,p:$('#pw').value})});
const poll=async()=>{const r=await(await fetch('/result')).json();
if(r.state==='trying')return setTimeout(poll,1000);
if(r.state==='ok')$('#msg').innerHTML='<span class="ok">Connected! The display is restarting — rejoin your home Wi-Fi on this phone.</span>';
else $('#msg').innerHTML='<span class="err">Couldn’t connect — check the password and try again.</span>';};
setTimeout(poll,1500);};
</script></body></html>)HTML";

static void runPortal(uint32_t timeoutMs) {
  WiFi.mode(WIFI_AP_STA);
  lowPower();
  WiFi.softAP(AP_NAME);
  delay(200);
  IPAddress ip = WiFi.softAPIP();
  DNSServer dns;
  dns.start(53, "*", ip);  // captive portal: every web address leads to the setup page
  WiFi.scanNetworks(true);

  static volatile int state = 0;  // 0 idle, 1 connect requested, 2 trying, 3 ok, 4 failed
  static String newSsid, newPass;
  AsyncWebServer srv(80);
  srv.on("/", HTTP_GET, [](AsyncWebServerRequest *r) { r->send(200, "text/html", PORTAL_HTML); });
  srv.on("/scan", HTTP_GET, [](AsyncWebServerRequest *r) {
    int n = WiFi.scanComplete();
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    if (n > 0) {
      for (int i = 0; i < n && i < 20; i++) {
        String s = WiFi.SSID(i);
        if (!s.length()) continue;
        bool dup = false;
        for (JsonObject o : a) if (o["s"] == s) dup = true;
        if (dup) continue;
        JsonObject o = a.add<JsonObject>();
        o["s"] = s;
        int rssi = WiFi.RSSI(i);
        o["q"] = rssi > -60 ? "▂▄▆" : rssi > -75 ? "▂▄" : "▂";
        o["l"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      }
    }
    if (n != WIFI_SCAN_RUNNING && n <= 0) WiFi.scanNetworks(true);
    String out;
    serializeJson(d, out);
    r->send(200, "application/json", out);
  });
  srv.on("/save", HTTP_POST, [](AsyncWebServerRequest *r) {
    if (r->hasParam("s", true)) {
      newSsid = r->getParam("s", true)->value();
      newPass = r->hasParam("p", true) ? r->getParam("p", true)->value() : String();
      state = 1;
    }
    r->send(200, "application/json", "{\"ok\":true}");
  });
  srv.on("/result", HTTP_GET, [](AsyncWebServerRequest *r) {
    const char *s = state == 3 ? "ok" : state == 4 ? "fail" : "trying";
    r->send(200, "application/json", String("{\"state\":\"") + s + "\"}");
  });
  srv.onNotFound([](AsyncWebServerRequest *r) { r->redirect("http://192.168.4.1/"); });
  srv.begin();

  drawQrScreen("WIFI:T:nopass;S:" AP_NAME ";;", "Wi-Fi setup", "Scan, or join Wi-Fi:", AP_NAME);
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    dns.processNextRequest();
    if (state == 1) {
      state = 2;
      drawMessage("Connecting to", newSsid.c_str(), "...");
      WiFi.disconnect(false);
      bool ok = connectSta(newSsid, newPass, 20000);
      if (ok) {
        state = 3;
        saveCreds(newSsid, newPass);
        drawMessage("Connected!", "Restarting...");
        uint32_t t = millis();
        while (millis() - t < 3000) { dns.processNextRequest(); delay(10); }  // let the phone see "ok"
        ESP.restart();
      }
      state = 4;
      drawQrScreen("WIFI:T:nopass;S:" AP_NAME ";;", "Wrong password?", "Try again from:", AP_NAME);
      start = millis();  // give them another full timeout
    }
    delay(5);
  }
  srv.end();
  dns.stop();
  WiFi.softAPdisconnect(true);
}

// ---------------------------------------------------------------- offline hotspot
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

static bool credsKnown = false;
static bool checkCreds() {
  if (ssid.length()) return true;
  // Older firmware (WiFiManager) kept the details inside the Wi-Fi driver
  WiFi.mode(WIFI_STA);
  wifi_config_t conf;
  return esp_wifi_get_config(WIFI_IF_STA, &conf) == ESP_OK && conf.sta.ssid[0] != 0;
}
static bool haveCreds() { return credsKnown; }

bool wifiBegin() {
  loadCreds();
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  credsKnown = checkCreds();

  if (!haveCreds()) {
    runPortal(5UL * 60UL * 1000UL);  // restarts by itself once connected
  } else if (connectSta(ssid, pass, 20000)) {
    if (!ssid.length()) { ssid = WiFi.SSID(); pass = WiFi.psk(); saveCreds(ssid, pass); }  // migrate
    return true;
  }
  startAp();
  if (haveCreds()) {
    if (ssid.length()) WiFi.begin(ssid.c_str(), pass.c_str());
    else WiFi.begin();
  }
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
  if (apActive && haveCreds() && WiFi.softAPgetStationNum() == 0 && millis() - lastRetry > 300000) {
    lastRetry = millis();
    if (ssid.length()) WiFi.begin(ssid.c_str(), pass.c_str());
    else WiFi.begin();
  }
}

void wifiReset() {
  saveCreds("", "");
  WiFi.disconnect(true, true);  // also forget anything stored by older firmware
}

// Offline there's no internet time, so the phone app sends its clock
void setTimeFromPhone(uint32_t epochSec) {
  bool valid = time(nullptr) > 1700000000;
  if (wifiOnline() && valid) return;  // internet time wins
  if (epochSec < 1700000000UL) return;
  struct timeval tv = {(time_t)epochSec, 0};
  settimeofday(&tv, nullptr);
  Serial.println("Clock set from phone");
}
