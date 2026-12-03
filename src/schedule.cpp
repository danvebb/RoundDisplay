// Cycle playlist and work-status schedule.
//
// Cycle: a list of up to 8 steps, e.g. "g15,c15:morph,g15,a5"
//   g = GIFs, c = clock, a = animation, s = status screen; then minutes (1-240);
//   optional ":item" picks a face / animation / GIF, otherwise the one chosen in its tab.
//   A Busy / Do not disturb / Away status pauses the cycle until it's cleared.
//
// Schedule: up to 12 entries, stored as JSON:
//   {"d":62,"s":600,"e":660,"st":"busy","m":"In a meeting"}           repeats (d = days, bit 0 = Sunday)
//   {"o":20261203,"s":600,"e":840,"st":"busy","m":""}                 one day only, removed afterwards
//   s / e = minutes after midnight. e < s runs past midnight (repeating entries only).
//
// Everything here runs on the main loop, apart from the clean-up helpers the web server calls.
#include "app.h"
#include <ArduinoJson.h>
#include <time.h>

// ============================================================================ helpers
static const char *const FACE_IDS[] = {"golf_green", "golf_tee", "golf_ball", "golf_leaders", "hockey_rink",
                                       "hockey_board", "hockey_faceoff", "hockey_net", "minimal", "morph"};
static const char *const ANIM_IDS[] = {"puck", "drive", "icefresh"};
static const char *const STATUS_IDS[] = {"available", "busy", "dnd", "away"};

template <size_t N> static bool inList(const String &v, const char *const (&l)[N]) {
  for (auto s : l) if (v == s) return true;
  return false;
}
bool isFaceId(const String &id) { return inList(id, FACE_IDS); }
bool isAnimId(const String &id) { return inList(id, ANIM_IDS); }

// ============================================================================ cycle
struct Step { Mode m; uint16_t min; String id; };
static Step steps[MAX_CYCLE_STEPS];
static int nSteps = 0;
static volatile int stepIdx = -1;     // -1 = not running
static uint32_t stepStart = 0;
static volatile int leftSec = 0;

// Parses (and if out != nullptr fills) a playlist. Returns the canonical text, "" if invalid.
static String parseCycle(const String &seq, Step *out, int &n) {
  n = 0;
  String canon;
  int start = 0;
  while (start < (int)seq.length()) {
    int comma = seq.indexOf(',', start);
    if (comma < 0) comma = seq.length();
    String tok = seq.substring(start, comma);
    tok.trim();
    start = comma + 1;
    if (!tok.length()) continue;
    if (n >= MAX_CYCLE_STEPS) return "";
    char k = tok[0];
    int colon = tok.indexOf(':');
    long mins = tok.substring(1, colon < 0 ? tok.length() : colon).toInt();
    if (mins < 1 || mins > 240) return "";
    String id = colon < 0 ? String() : tok.substring(colon + 1);
    Mode m;
    if (k == 'c') { m = MODE_CLOCK; if (id.length() && !isFaceId(id)) return ""; }
    else if (k == 'a') { m = MODE_ANIM; if (id.length() && !isAnimId(id)) return ""; }
    else if (k == 's') { m = MODE_STATUS; id = ""; }
    else if (k == 'g') {
      m = MODE_GIF;
      if (id.length()) id = id.startsWith("c/") ? "c/" + safeGifName(id.substring(2)) : safeGifName(id);
    } else return "";
    if (out) { out[n].m = m; out[n].min = mins; out[n].id = id; }
    n++;
    if (canon.length()) canon += ',';
    canon += k;
    canon += String(mins);
    if (id.length()) { canon += ':'; canon += id; }
  }
  return n ? canon : String();
}

String cycleClean(const String &seq) {
  int n;
  return parseCycle(seq, nullptr, n);
}

static bool cycleWanted() {  // call with stateLock held
  if (!g.cycle || nSteps == 0) return false;
  return !(g.mode == MODE_STATUS && g.status != "available");  // a real status stays on screen
}

bool cycleOverride(Mode &m, String &face, String &anim, String &gif) {
  if (stepIdx < 0 || stepIdx >= nSteps || !cycleWanted()) return false;
  const Step &s = steps[stepIdx];
  m = s.m;
  if (s.id.length()) {
    if (m == MODE_CLOCK) face = s.id;
    else if (m == MODE_ANIM) anim = s.id;
    else if (m == MODE_GIF) gif = s.id;
  }
  return true;
}

void cycleTick() {
  stateLock();
  bool dirty = gCycleDirty;
  if (dirty) {
    gCycleDirty = false;
    String seq = g.cycleSeq;
    parseCycle(seq, steps, nSteps);
  }
  bool want = cycleWanted();
  stateUnlock();

  uint32_t now = millis();
  if (!want) {
    if (stepIdx >= 0) { stepIdx = -1; gModeDirty = true; }
    leftSec = 0;
    return;
  }
  if (dirty || stepIdx < 0 || stepIdx >= nSteps) {  // (re)start from the first step
    stepIdx = 0;
    stepStart = now;
    gModeDirty = true;
  }
  uint32_t len = (uint32_t)steps[stepIdx].min * 60000UL;
  uint32_t el = now - stepStart;
  if (el >= len) {
    stepIdx = (stepIdx + 1) % nSteps;
    stepStart = now;
    el = 0;
    len = (uint32_t)steps[stepIdx].min * 60000UL;
    if (nSteps > 1) gModeDirty = true;
  }
  leftSec = (len - el) / 1000;
}

int cycleStep() { return stepIdx; }
int cycleLeftSec() { return leftSec; }

// ============================================================================ schedule
struct Entry { uint8_t days; uint32_t once; uint16_t s, e; String st, msg; };
static Entry ent[MAX_SCHED];
static int nEnt = 0;
static int activeIdx = -1;
static String activeKey;
static uint16_t activeEnd = 0;
static bool booted = false;

static String keyOf(const Entry &x) {
  return String(x.days) + "|" + String(x.once) + "|" + String(x.s) + "|" + String(x.e) + "|" + x.st + "|" + x.msg;
}

// Parses + validates; fills out (if given). Returns canonical JSON, "" + err on failure.
static String parseSched(const String &json, Entry *out, int &n, String &err) {
  n = 0;
  JsonDocument in;
  if (deserializeJson(in, json) || !in.is<JsonArray>()) { err = "Bad schedule"; return ""; }
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (JsonObject o : in.as<JsonArray>()) {
    if (n >= MAX_SCHED) { err = "Up to " + String(MAX_SCHED) + " schedule entries"; return ""; }
    int s = o["s"] | -1, e = o["e"] | -1;
    uint32_t once = o["o"] | 0;
    int days = o["d"] | 0;
    String st = o["st"] | "busy";
    String msg = o["m"] | "";
    msg.trim();
    if (msg.length() > 40) msg = msg.substring(0, 40);
    if (s < 0 || s > 1439 || e < 1 || e > 1440 || s == e) { err = "Check the start and end times"; return ""; }
    if (!inList(st, STATUS_IDS)) { err = "Unknown status"; return ""; }
    if (once) {
      if (once < 20240101 || once > 21001231) { err = "Bad date"; return ""; }
      if (e < s) { err = "A one-off can't run past midnight"; return ""; }
      days = 0;
    } else {
      days &= 0x7f;
      if (!days) { err = "Pick at least one day"; return ""; }
      if (e == 1440) e = 0;  // midnight
    }
    JsonObject w = a.add<JsonObject>();
    if (once) w["o"] = once; else w["d"] = days;
    w["s"] = s; w["e"] = e; w["st"] = st; w["m"] = msg;
    if (out) { out[n] = {(uint8_t)days, once, (uint16_t)s, (uint16_t)e, st, msg}; }
    n++;
  }
  String canon;
  serializeJson(d, canon);
  return canon;
}

String schedClean(const String &json, String &err) {
  int n;
  return parseSched(json, nullptr, n, err);
}

static bool isActive(const Entry &x, int wday, int ywday, int nowMin, uint32_t today) {
  if (x.once) return x.once == today && nowMin >= x.s && nowMin < x.e;
  if (x.s < x.e || x.e == 0) {
    int e = x.e == 0 ? 1440 : x.e;
    return ((x.days >> wday) & 1) && nowMin >= x.s && nowMin < e;
  }
  // runs past midnight: tonight's part, or the morning part of yesterday's entry
  return (((x.days >> wday) & 1) && nowMin >= x.s) || (((x.days >> ywday) & 1) && nowMin < x.e);
}

static void releaseStatus() {  // stateLock held
  if (!g.schedOwned) return;
  g.schedOwned = false;
  if (g.mode == MODE_STATUS) g.mode = (g.prevMode == MODE_STATUS) ? MODE_CLOCK : g.prevMode;
  g.status = "available";
  g.statusMsg = "";
  gModeDirty = true;
  gSaveDirty = true;
}

void schedTick() {
  static uint32_t last = 0;
  if (!gSchedDirty && last && millis() - last < 1000) return;
  last = millis();

  stateLock();
  if (gSchedDirty) {
    gSchedDirty = false;
    String err, json = g.sched;
    if (!parseSched(json, ent, nEnt, err).length()) nEnt = 0;
  }
  stateUnlock();

  time_t now = time(nullptr);
  if (now < 1700000000) return;  // no clock yet: nothing to go by
  struct tm t;
  localtime_r(&now, &t);
  int nowMin = t.tm_hour * 60 + t.tm_min;
  uint32_t today = (t.tm_year + 1900) * 10000UL + (t.tm_mon + 1) * 100UL + t.tm_mday;
  int wday = t.tm_wday, ywday = (wday + 6) % 7;

  // One-off entries that are over: remove them
  bool pruned = false;
  for (int i = 0; i < nEnt;) {
    const Entry &x = ent[i];
    if (x.once && (x.once < today || (x.once == today && nowMin >= x.e))) {
      for (int j = i; j < nEnt - 1; j++) ent[j] = ent[j + 1];
      nEnt--;
      pruned = true;
    } else i++;
  }
  if (pruned) {
    JsonDocument d;
    JsonArray a = d.to<JsonArray>();
    for (int i = 0; i < nEnt; i++) {
      JsonObject w = a.add<JsonObject>();
      if (ent[i].once) w["o"] = ent[i].once; else w["d"] = ent[i].days;
      w["s"] = ent[i].s; w["e"] = ent[i].e; w["st"] = ent[i].st; w["m"] = ent[i].msg;
    }
    String out;
    serializeJson(d, out);
    stateLock(); g.sched = out; gSaveDirty = true; stateUnlock();
  }

  int idx = -1;
  for (int i = 0; i < nEnt; i++)
    if (isActive(ent[i], wday, ywday, nowMin, today)) { idx = i; break; }
  String key = idx >= 0 ? keyOf(ent[idx]) : String();
  activeIdx = idx;
  activeEnd = idx >= 0 ? ent[idx].e : 0;

  if (!booted) {  // after a restart: carry on with whatever the schedule had put up
    booted = true;
    stateLock();
    if (g.schedOwned) activeKey = (idx >= 0 && g.mode == MODE_STATUS) ? key : String("#ended");
    stateUnlock();
  }
  if (key == activeKey) return;

  stateLock();
  releaseStatus();  // the entry that was in force has ended (or was changed / deleted)
  if (idx >= 0) {
    if (g.mode != MODE_STATUS) g.prevMode = g.mode;
    g.mode = MODE_STATUS;
    g.status = ent[idx].st;
    g.statusMsg = ent[idx].msg;
    g.schedOwned = true;
    gModeDirty = true;
    gSaveDirty = true;
  }
  stateUnlock();
  activeKey = key;
}

int schedActive() { return activeIdx; }

String schedUntilText(bool h24) {
  stateLock();
  bool own = g.schedOwned;
  stateUnlock();
  if (!own || activeIdx < 0) return String();
  int e = activeEnd % 1440, h = e / 60, m = e % 60;
  char b[16];
  if (h24) snprintf(b, sizeof b, "%02d:%02d", h, m);
  else snprintf(b, sizeof b, "%d:%02d%s", (h % 12) ? h % 12 : 12, m, h < 12 ? "am" : "pm");
  return String("until ") + b;
}
