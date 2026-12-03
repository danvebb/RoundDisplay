// Online GIF library with a rotating local cache.
//
// The full library lives on a Cloudflare Worker (see worker/). The display keeps
// as many library GIFs in /cache as fit, plays them in the shuffle alongside GIFs
// uploaded directly, and each time a library GIF finishes it swaps the oldest
// cached one for the next one from the library. With no Wi-Fi it simply keeps
// playing what's cached.
//
// All downloads run in a background task so playback never stalls. HTTPS needs
// ~45 KB of RAM, so the task only works when the clock/animation frame buffer
// isn't using it (i.e. in GIF mode), and never at the same time as an update check.
#include "app.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <vector>

extern const uint8_t ca_bundle_start[] asm("_binary_certs_x509_crt_bundle_bin_start");

static SemaphoreHandle_t netMutex;
bool netTryLock(uint32_t ms) { return netMutex && xSemaphoreTake(netMutex, pdMS_TO_TICKS(ms)) == pdTRUE; }
void netUnlock() { if (netMutex) xSemaphoreGive(netMutex); }

struct Item { String name; uint32_t size; };
static std::vector<Item> items;          // the online list (guarded by stateLock)
static std::vector<String> cacheOrder;   // cached names, oldest first (guarded by stateLock)
static String status = "Not set up";     // guarded by stateLock
static String wanted;                    // guarded by stateLock
static volatile bool refreshReq = true, rotateReq = false;
static uint32_t lastSync = 0;
static uint32_t blockedUntil = 0;       // storage full: wait before trying again
static size_t blockedUsed = 0;
static volatile bool blocked = false;
static size_t rr = 0;                    // round-robin position in the library
static const uint32_t SYNC_EVERY_MS = 15UL * 60UL * 1000UL;
static const size_t RESERVE = 48 * 1024; // keep free for direct uploads + safety

static void setStatus(const String &s) { stateLock(); status = s; stateUnlock(); }

static bool configured(String &url, String &id, String &key) {
  stateLock();
  url = g.libUrl; id = g.libId; key = g.libKey;
  stateUnlock();
  while (url.endsWith("/")) url.remove(url.length() - 1);
  return url.startsWith("https://") && id.length() >= 16 && key.length() >= 16;
}

// Kept in RAM: checking the file system for a missing file makes the core log an error
static bool cached(const String &name) {
  stateLock();
  bool r = false;
  for (auto &c : cacheOrder) if (c == name) { r = true; break; }
  stateUnlock();
  return r;
}
bool libIsCached(const String &name) { return cached(name); }
bool libBlocked() { return blocked; }

static void scanCache() {
  stateLock();
  cacheOrder.clear();
  stateUnlock();
  File dir = LittleFS.open(CACHE_DIR);
  if (!dir || !dir.isDirectory()) return;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name();
    int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (n.endsWith(".gif")) { stateLock(); cacheOrder.push_back(n); stateUnlock(); }
    else if (!f.isDirectory()) { String p = String(CACHE_DIR) + "/" + n; f.close(); LittleFS.remove(p); continue; }
    f.close();
  }
}

static bool removeCached(const String &name) {
  if (gifIsPlaying("c/" + name)) return false;
  stateLock();
  for (size_t i = 0; i < cacheOrder.size(); i++)
    if (cacheOrder[i] == name) { cacheOrder.erase(cacheOrder.begin() + i); break; }
  stateUnlock();
  LittleFS.remove(String(CACHE_DIR) + "/" + name);
  return true;
}

static size_t freeSpace() {
  size_t t = LittleFS.totalBytes(), u = LittleFS.usedBytes();
  return t > u ? t - u : 0;
}

// Make room for `need` bytes by dropping the oldest cached GIFs (never the one on screen)
static bool makeRoom(size_t need, bool allowEvict) {
  while (freeSpace() < need + RESERVE) {
    stateLock();
    std::vector<String> order = cacheOrder;
    stateUnlock();
    if (!allowEvict || order.empty()) return false;
    bool dropped = false;
    for (size_t i = 0; i < order.size(); i++) {
      String n = order[i];
      stateLock(); bool isWanted = (n == wanted); stateUnlock();
      if (!isWanted && removeCached(n)) { dropped = true; break; }
    }
    if (!dropped) return false;
  }
  return true;
}

static bool sync(const String &url, const String &id, const String &key) {
  WiFiClientSecure cli;
  cli.setCACertBundle(ca_bundle_start);
  HTTPClient http;
  http.setTimeout(15000);
  if (!http.begin(cli, url + "/v1/lib/" + id)) { setStatus("Bad library address"); return false; }
  http.addHeader("X-Lib-Key", key);
  int code = http.GET();
  if (code != 200) {
    setStatus(code == 403 ? "Library key rejected" : "Can't reach library (" + (code < 0 ? http.errorToString(code) : "HTTP " + String(code)) + ")");
    http.end();
    return false;
  }
  JsonDocument d;
  DeserializationError e = deserializeJson(d, http.getString());
  http.end();
  if (e) { setStatus("Library list unreadable"); return false; }
  std::vector<Item> list;
  for (JsonObject o : d["items"].as<JsonArray>()) {
    String n = o["name"] | "";
    if (n.endsWith(".gif")) list.push_back({n, (uint32_t)(o["size"] | 0)});
  }
  stateLock(); items = list; stateUnlock();

  // Drop cached copies of GIFs deleted from the library
  std::vector<String> stale;
  stateLock();
  std::vector<String> order = cacheOrder;
  stateUnlock();
  for (auto &c : order) {
    bool found = false;
    for (auto &it : list) if (it.name == c) { found = true; break; }
    if (!found) stale.push_back(c);
  }
  for (auto &n : stale) removeCached(n);
  setStatus(String(list.size()) + " GIFs in your library");
  return true;
}

static bool download(const String &url, const String &id, const String &key, const String &name, uint32_t size, bool evict) {
  if (!makeRoom(size ? size : 300 * 1024, evict)) return false;
  WiFiClientSecure cli;
  cli.setCACertBundle(ca_bundle_start);
  HTTPClient http;
  http.setTimeout(20000);
  if (!http.begin(cli, url + "/v1/lib/" + id + "/gif/" + name)) return false;
  http.addHeader("X-Lib-Key", key);
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    String tmp = String(CACHE_DIR) + "/download.tmp";
    File f = LittleFS.open(tmp, "w");
    if (f) {
      int n = http.writeToStream(&f);
      f.close();
      int expect = http.getSize();
      if (n > 0 && (expect <= 0 || n == expect)) {
        String path = String(CACHE_DIR) + "/" + name;
        LittleFS.remove(path);
        ok = LittleFS.rename(tmp, path);
      }
      if (!ok) LittleFS.remove(tmp);
    }
  } else if (code == 404) {
    libRefresh();  // it was deleted: refresh the list
  }
  http.end();
  if (ok) {
    stateLock(); cacheOrder.push_back(name); stateUnlock();
    Serial.printf("Library: cached %s\n", name.c_str());
  }
  return ok;
}

// Pick the next library GIF that isn't cached yet (round-robin through the library)
static bool anyCached() { stateLock(); bool r = !cacheOrder.empty(); stateUnlock(); return r; }

static bool nextUncached(Item &out) {
  stateLock();
  std::vector<Item> list = items;
  stateUnlock();
  for (size_t k = 0; k < list.size(); k++) {
    Item &it = list[(rr + k) % list.size()];
    if (!cached(it.name)) { rr = (rr + k + 1) % list.size(); out = it; return true; }
  }
  return false;
}

static void libTask(void *) {
  LittleFS.mkdir(CACHE_DIR);
  scanCache();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1500));
    String url, id, key;
    if (!configured(url, id, key)) { setStatus("Not set up"); continue; }
    if (!wifiOnline()) { setStatus("Offline - playing cached GIFs"); continue; }
    if (ESP.getFreeHeap() < 70000 || ESP.getMaxAllocHeap() < 30000) continue;  // frame buffer in use (clock mode): wait
    if (!netTryLock(10)) continue;

    if (refreshReq || millis() - lastSync > SYNC_EVERY_MS || lastSync == 0) {
      refreshReq = false;
      if (sync(url, id, key)) lastSync = millis() | 1;
      else lastSync = millis() - SYNC_EVERY_MS + 60000;  // retry in a minute
    }

    // Storage full and nothing of ours to drop: wait until something changes
    if (blocked) {
      if (LittleFS.usedBytes() != blockedUsed || (int32_t)(millis() - blockedUntil) >= 0) blocked = false;
      else { netUnlock(); continue; }
    }
    auto noRoom = [&]() {
      blocked = true;
      blockedUsed = LittleFS.usedBytes();
      blockedUntil = millis() + 120000;
      setStatus("No room on the display - move or delete GIFs saved on it");
    };

    stateLock(); String want = wanted; stateUnlock();
    if (want.length()) {
      uint32_t size = 0;
      stateLock(); for (auto &it : items) if (it.name == want) size = it.size; stateUnlock();
      if (cached(want) || download(url, id, key, want, size, true)) {
        stateLock(); if (wanted == want) wanted = ""; stateUnlock();
      } else if (freeSpace() < (size ? size : 300 * 1024) + RESERVE) noRoom();
      netUnlock();
      continue;
    }

    // Fill free space first; once full, swap one GIF each time a library GIF finishes
    Item next;
    if (nextUncached(next)) {
      bool fits = freeSpace() >= next.size + RESERVE;
      if (fits) download(url, id, key, next.name, next.size, false);
      else if (rotateReq || !anyCached()) {
        rotateReq = false;
        if (!download(url, id, key, next.name, next.size, true) && !anyCached()) noRoom();
      }
    } else rotateReq = false;
    netUnlock();
  }
}

void libInit() {
  netMutex = xSemaphoreCreateMutex();
  xTaskCreate(libTask, "library", 10240, nullptr, 1, nullptr);
}

void libWant(const String &name) { stateLock(); wanted = name; stateUnlock(); }
void libRotate() { rotateReq = true; }
void libRefresh() { refreshReq = true; }

LibInfo libInfo() {
  LibInfo i;
  String url, id, key;
  i.configured = configured(url, id, key);
  stateLock();
  i.status = status;
  i.count = items.size();
  stateUnlock();
  int c = 0;
  File dir = LittleFS.open(CACHE_DIR);
  if (dir && dir.isDirectory())
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) { if (String(f.name()).endsWith(".gif")) c++; f.close(); }
  i.cached = c;
  return i;
}
