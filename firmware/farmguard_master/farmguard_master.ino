#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>
#include <EEPROM.h>
#include <stdlib.h>
#include "index_html_gz.h"

// ============================================================================
// FARMGUARD MASTER (NODE 4) - ESP8266 + XBee + LDR + Siren + Offline Web App
// ============================================================================
// Hardware Mapping (Master = N4, Slaves = N1, N2, N3):
//   N1 (Nano)   -> senses B4 (N4->N1), emits to N2
//   N2 (Nano)   -> senses B1 (N1->N2), emits to N3
//   N3 (Micro)  -> senses B2 (N2->N3), emits to N4
//   N4 (Master) -> senses B3 (N3->N4), emits to N1
//
// Wiring (NodeMCU v2 / ESP8266):
//   XBee TXD -> D2 (GPIO4, SoftwareSerial RX)
//   XBee RXD -> D1 (GPIO5, SoftwareSerial TX)
//   XBee VCC -> VIN (5V for regulated XBee adapter), GND -> GND
//   LDR      -> 3V3 -> LDR -> A0 -> 10k -> GND (NEVER 5V on ESP A0)
//   Laser    -> VIN (5V) & GND
//   Siren    -> D5 (GPIO14) via MOSFET (IRLZ44N) / opto-relay + 1N4007 flyback

// ---------------- Configuration ----------------
const char* AP_SSID       = "FarmGuard_Expo";
const char* AP_PASS       = "farmguard123";
const int   AP_CHANNEL    = 6; // Ch 6 (2437 MHz) avoids XBee Ch C (2410 MHz) & RC Car Ch 11 (2462 MHz)
const char* FG_PIN        = "1234";
const char* FW_VERSION    = "1.0.0";
const char* HW_REV        = "1.0";

const int   LDR_PIN       = A0;
const int   SIREN_PIN     = D5;
const bool  SIREN_ACTIVE_HIGH = true; // Set false for active-LOW relay module

const uint16_t DEFAULT_TRIP     = 450;
const uint16_t DEFAULT_OK       = 550;
const uint16_t MIN_CONTRAST     = 150;
const unsigned long SAMPLE_MS   = 25; // >=25ms avoids ESP8266 system_adc_read() starving Wi-Fi RF
const unsigned long DEBOUNCE_MS = 150;
const unsigned long OFFLINE_MS  = 15000;
const unsigned long MIN_SIREN_MS = 3000;
const unsigned long MAX_SIREN_MS = 30000;
const unsigned long ALIGN_TIMEOUT_MS = 120000;

IPAddress apIP(192, 168, 4, 1);
IPAddress apGateway(192, 168, 4, 1);
IPAddress apSubnet(255, 255, 255, 0);

SoftwareSerial XBee(D2, D1); // RX = D2, TX = D1
ESP8266WebServer server(80);

// ---------------- Persistent Calibration & Settings ----------------
const uint32_t EE_MAGIC = 0x46473031UL; // "FG01"

struct PersistData {
  uint32_t magic;
  uint16_t trip[4];   // index 0..3 -> N1..N4
  uint16_t ok[4];
  uint8_t  armed;
  uint8_t  beamMask;  // bit 0..3 -> B1..B4 enabled
  uint16_t crc;
};

// ---------------- Runtime State ----------------
enum SystemMode { SYS_DISARMED = 0, SYS_ARMED = 1, SYS_ALARM = 2 };

struct NodeState {
  bool     online;
  uint32_t lastSeenMs;
  uint16_t adc;
  uint16_t trip;
  uint16_t ok;
  uint16_t lastSeq;
  bool     hasSeq;
  bool     rawTripped;
};

struct BeamState {
  bool     enabled;
  bool     tripped;
  bool     obstructed;
  uint32_t trippedAtMs;
};

struct CalState {
  uint8_t  node;       // 1..4 (0 = idle)
  char     step[12];
  char     status[14]; // idle | aligned_ok | done | error
  char     message[64];
  uint16_t alignedAvg;
  uint16_t blockedAvg;
  uint16_t trip;
  uint16_t ok;
};

struct EventEntry {
  uint32_t id;
  uint64_t tsMs;
  uint32_t uptimeMs;
  char     type[16];
  char     beam[4];
  uint8_t  node;
  uint32_t durationMs;
  char     detail[44];
};

const size_t MAX_EVENTS = 64;
EventEntry evRing[MAX_EVENTS];
size_t     evHead = 0;
size_t     evCount = 0;
uint32_t   nextEvId = 1;

SystemMode sysMode = SYS_DISARMED;
uint32_t   stateSeq = 1;
uint32_t   intrusionCount = 0;

NodeState  nodes[4]; // 0->N1, 1->N2, 2->N3, 3->N4 (Master)
BeamState  beams[4]; // 0->B1, 1->B2, 2->B3, 3->B4
CalState   calState = {0, "idle", "idle", "", 0, 0, 0, 0};

// Master local LDR debounce state (N4 -> B3)
bool     localCandidate = false;
uint32_t localCandSince = 0;
uint32_t lastLocalSampleMs = 0;

// Siren state
bool     sirenActive = false;
bool     sirenMuted = false;
bool     sirenTestMode = false;
uint32_t sirenStartMs = 0;
uint32_t sirenTestEndMs = 0;
uint32_t alarmClearedAtMs = 0;
bool     alarmPendingClear = false;

// Alignment & Time sync
uint8_t  alignNode = 0;
uint32_t alignStartedMs = 0;
int64_t  epochOffsetMs = 0;
bool     hasEpochSync = false;

// Diagnostics
uint32_t minFreeHeap = 0xFFFFFFFFUL;
uint32_t rxPackets = 0;
uint32_t txPackets = 0;
uint32_t dedupDrops = 0;
uint32_t crcErrors = 0;
uint32_t unknownFrames = 0;

char     rxBuf[64];
size_t   rxIdx = 0;

// ---------------- Helpers ----------------
// Hardware ring: N1 senses B4, N2 senses B1, N3 senses B2, N4(Master) senses B3
int nodeToBeamIdx(int nid) {
  switch (nid) {
    case 1: return 3; // B4
    case 2: return 0; // B1
    case 3: return 1; // B2
    case 4: return 2; // B3
    default: return -1;
  }
}

const char* beamName(int bIdx) {
  static const char* names[4] = {"B1", "B2", "B3", "B4"};
  return (bIdx >= 0 && bIdx < 4) ? names[bIdx] : "";
}

int beamIdToIdx(const String& bid) {
  if (bid == "B1") return 0;
  if (bid == "B2") return 1;
  if (bid == "B3") return 2;
  if (bid == "B4") return 3;
  return -1;
}

const char* sysModeStr() {
  if (sysMode == SYS_ARMED) return "ARMED";
  if (sysMode == SYS_ALARM) return "ALARM";
  return "DISARMED";
}

uint64_t currentEpochMs() {
  return hasEpochSync ? (uint64_t)((int64_t)millis() + epochOffsetMs) : 0ULL;
}

uint16_t calcPersistCrc(const PersistData& d) {
  const uint8_t* p = (const uint8_t*)&d;
  size_t n = sizeof(PersistData) - sizeof(uint16_t);
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int b = 0; b < 8; b++) {
      c = (c & 1) ? ((c >> 1) ^ 0xA001) : (c >> 1);
    }
  }
  return c;
}

void savePersist() {
  PersistData d;
  d.magic = EE_MAGIC;
  for (int i = 0; i < 4; i++) {
    d.trip[i] = nodes[i].trip;
    d.ok[i]   = nodes[i].ok;
  }
  d.armed = (sysMode == SYS_ARMED || sysMode == SYS_ALARM) ? 1 : 0;
  d.beamMask = 0;
  for (int i = 0; i < 4; i++) {
    if (beams[i].enabled) d.beamMask |= (1 << i);
  }
  d.crc = calcPersistCrc(d);
  EEPROM.put(0, d);
  EEPROM.commit();
}

void loadPersist() {
  PersistData d;
  EEPROM.get(0, d);
  if (d.magic == EE_MAGIC && d.crc == calcPersistCrc(d)) {
    for (int i = 0; i < 4; i++) {
      nodes[i].trip = (d.trip[i] < 1023) ? d.trip[i] : DEFAULT_TRIP;
      nodes[i].ok   = (d.ok[i] <= 1023 && d.ok[i] > nodes[i].trip) ? d.ok[i] : DEFAULT_OK;
      beams[i].enabled = ((d.beamMask >> i) & 1) != 0;
    }
    sysMode = d.armed ? SYS_ARMED : SYS_DISARMED;
  } else {
    for (int i = 0; i < 4; i++) {
      nodes[i].trip = DEFAULT_TRIP;
      nodes[i].ok   = DEFAULT_OK;
      beams[i].enabled = true;
    }
    sysMode = SYS_DISARMED;
    savePersist();
  }
}

void pushEvent(const char* type, const char* beam, uint8_t node, uint32_t durMs, const char* detail) {
  EventEntry& e = evRing[evHead];
  e.id = nextEvId++;
  e.tsMs = currentEpochMs();
  e.uptimeMs = millis();
  strlcpy(e.type, type, sizeof(e.type));
  strlcpy(e.beam, beam ? beam : "", sizeof(e.beam));
  e.node = node;
  e.durationMs = durMs;
  strlcpy(e.detail, detail ? detail : "", sizeof(e.detail));

  evHead = (evHead + 1) % MAX_EVENTS;
  if (evCount < MAX_EVENTS) evCount++;
  stateSeq++;
}

void writeSirenPin(bool on) {
  sirenActive = on;
  digitalWrite(SIREN_PIN, (on == SIREN_ACTIVE_HIGH) ? HIGH : LOW);
}

void startAlarmSiren(uint32_t now) {
  sirenTestMode = false;
  if (!sirenMuted) {
    writeSirenPin(true);
    sirenStartMs = now;
  }
}

void stopAllSiren() {
  sirenTestMode = false;
  writeSirenPin(false);
}

// ---------------- Beam & Alarm State Machine ----------------
void applyNodeState(int nid, bool tripped, uint16_t adcVal, uint32_t now) {
  if (nid < 1 || nid > 4) return;
  int nIdx = nid - 1;
  int bIdx = nodeToBeamIdx(nid);
  if (bIdx < 0) return;

  if (!nodes[nIdx].online) {
    nodes[nIdx].online = true;
    pushEvent("NODE_ONLINE", beamName(bIdx), nid, 0, "Node online");
  }
  nodes[nIdx].lastSeenMs = now;
  nodes[nIdx].adc = adcVal;
  nodes[nIdx].rawTripped = tripped;

  BeamState& b = beams[bIdx];
  if (b.tripped == tripped) return;

  b.tripped = tripped;
  stateSeq++;

  if (tripped) {
    b.trippedAtMs = now;
    if (b.enabled && !b.obstructed && (sysMode == SYS_ARMED || sysMode == SYS_ALARM)) {
      if (sysMode == SYS_ARMED) {
        sysMode = SYS_ALARM;
      }
      sirenMuted = false;
      alarmPendingClear = false;
      intrusionCount++;
      startAlarmSiren(now);

      char msg[44];
      snprintf(msg, sizeof(msg), "Beam %s tripped (N%d)", beamName(bIdx), nid);
      pushEvent("INTRUSION", beamName(bIdx), nid, 0, msg);
      Serial.println(msg);
    }
  } else {
    uint32_t dur = (b.trippedAtMs > 0) ? (now - b.trippedAtMs) : 0;
    if (b.obstructed) {
      b.obstructed = false;
    }
    if (b.enabled && (sysMode == SYS_ARMED || sysMode == SYS_ALARM)) {
      char msg[44];
      snprintf(msg, sizeof(msg), "Beam %s restored", beamName(bIdx));
      pushEvent("RESTORED", beamName(bIdx), nid, dur, msg);
      Serial.println(msg);
    }
  }
}

void checkMasterLocalLdr(uint32_t now) {
  if (now - lastLocalSampleMs < SAMPLE_MS) return;
  lastLocalSampleMs = now;

  uint16_t adcVal = (uint16_t)analogRead(LDR_PIN);
  NodeState& n4 = nodes[3];
  n4.adc = adcVal;
  n4.lastSeenMs = now;
  n4.online = true;

  bool desired = n4.rawTripped;
  if (!desired && adcVal < n4.trip) {
    desired = true;
  } else if (desired && adcVal > n4.ok) {
    desired = false;
  }

  if (desired != n4.rawTripped) {
    if (!localCandidate) {
      localCandidate = true;
      localCandSince = now;
    } else if (now - localCandSince >= DEBOUNCE_MS) {
      localCandidate = false;
      applyNodeState(4, desired, adcVal, now);
    }
  } else {
    localCandidate = false;
  }
}

void parseXBeeLine(const char* raw, uint32_t now) {
  rxPackets++;
  String s(raw);
  s.trim();
  if (s.length() == 0) return;

  // Strip optional <...> framing
  if (s.startsWith("<") && s.endsWith(">")) {
    s = s.substring(1, s.length() - 1);
  }

  // Supported formats:
  //   1) Rich: NODE1:T,ADC:320,SEQ:14  or  NODE1:O,ADC:810,SEQ:15
  //   2) Standalone fallback: NODE1:INTRUSION  or  NODE1:CLEAR
  if (!s.startsWith("NODE") || s.length() < 7 || s.charAt(4) < '1' || s.charAt(4) > '3' || s.charAt(5) != ':') {
    unknownFrames++;
    return;
  }

  int nid = s.charAt(4) - '0';
  NodeState& ns = nodes[nid - 1];
  String rest = s.substring(6);

  int seqIdx = rest.indexOf("SEQ:");
  if (seqIdx >= 0) {
    uint16_t seqVal = (uint16_t)rest.substring(seqIdx + 4).toInt();
    if (ns.hasSeq && seqVal == ns.lastSeq) {
      dedupDrops++;
      ns.lastSeenMs = now; // Refresh liveness even on duplicate packet
      return;
    }
    ns.hasSeq = true;
    ns.lastSeq = seqVal;
  }

  bool hasAdc = false;
  uint16_t adcVal = ns.adc;
  int adcIdx = rest.indexOf("ADC:");
  if (adcIdx >= 0) {
    hasAdc = true;
    int comma = rest.indexOf(',', adcIdx);
    String adcStr = (comma > adcIdx) ? rest.substring(adcIdx + 4, comma) : rest.substring(adcIdx + 4);
    int v = adcStr.toInt();
    adcVal = (uint16_t)constrain(v, 0, 1023);
  }

  bool tripped = ns.rawTripped;
  bool customCal = (ns.trip != DEFAULT_TRIP || ns.ok != DEFAULT_OK);
  if (hasAdc && customCal) {
    if (adcVal < ns.trip) tripped = true;
    else if (adcVal > ns.ok) tripped = false;
  } else if (rest.startsWith("T") || rest.startsWith("INTRUSION")) {
    tripped = true;
  } else if (rest.startsWith("O") || rest.startsWith("CLEAR")) {
    tripped = false;
  } else {
    unknownFrames++;
    return;
  }

  if (!hasAdc) {
    adcVal = tripped ? 200 : 800;
  }

  applyNodeState(nid, tripped, adcVal, now);
}

void checkXBee(uint32_t now) {
  int budget = 128;
  while (XBee.available() && budget-- > 0) {
    char c = XBee.read();
    if (c == '\n') {
      rxBuf[rxIdx] = '\0';
      if (rxIdx > 0) {
        parseXBeeLine(rxBuf, now);
      }
      rxIdx = 0;
    } else if (c != '\r' && rxIdx < sizeof(rxBuf) - 1) {
      rxBuf[rxIdx++] = c;
    }
  }
}

void updateHealthAndAlarm(uint32_t now) {
  // 1. Offline detection (N1..N3)
  for (int i = 0; i < 3; i++) {
    if (nodes[i].online && (now - nodes[i].lastSeenMs > OFFLINE_MS)) {
      nodes[i].online = false;
      int bIdx = nodeToBeamIdx(i + 1);
      char msg[44];
      snprintf(msg, sizeof(msg), "Node N%d offline (timeout)", i + 1);
      pushEvent("NODE_OFFLINE", beamName(bIdx), i + 1, 0, msg);
    }
  }

  // 2. Alignment auto-timeout
  if (alignNode != 0 && (now - alignStartedMs >= ALIGN_TIMEOUT_MS)) {
    alignNode = 0;
    stateSeq++;
  }

  // 3. Siren timing
  if (sirenTestMode) {
    if ((int32_t)(now - sirenTestEndMs) >= 0) {
      stopAllSiren();
    }
    return;
  }

  if (sysMode == SYS_ALARM) {
    bool anyEnabledTripped = false;
    for (int i = 0; i < 4; i++) {
      if (beams[i].enabled && beams[i].tripped && !beams[i].obstructed) {
        anyEnabledTripped = true;
      }
    }

    if (sirenActive) {
      bool maxElapsed = (now - sirenStartMs >= MAX_SIREN_MS);
      bool minElapsed = (now - sirenStartMs >= MIN_SIREN_MS);
      if (maxElapsed || (!anyEnabledTripped && minElapsed)) {
        writeSirenPin(false);
        stateSeq++;
      }
    }

    // Auto-acknowledge 10s after all enabled beams are restored
    if (!anyEnabledTripped) {
      if (!alarmPendingClear) {
        alarmPendingClear = true;
        alarmClearedAtMs = now;
      } else if (!sirenActive && (now - alarmClearedAtMs >= 10000)) {
        sysMode = SYS_ARMED;
        sirenMuted = false;
        alarmPendingClear = false;
        pushEvent("ACK", "", 4, 0, "Auto-acknowledged after restore");
      }
    } else {
      alarmPendingClear = false;
    }
  }
}

// ---------------- HTTP / JSON Helpers ----------------
void sendJson(int code, const String& body) {
  server.sendHeader("Connection", "close");
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void sendError(int code, const char* errCode, const char* msg) {
  String j = "{\"error\":\"";
  j += errCode;
  j += "\",\"message\":\"";
  j += msg;
  j += "\"}";
  sendJson(code, j);
}

bool requirePin() {
  if (!server.hasHeader("X-FG-PIN") || server.header("X-FG-PIN") != FG_PIN) {
    sendError(401, "unauthorized", "Invalid or missing X-FG-PIN");
    return false;
  }
  return true;
}

int parseJsonInt(const String& body, const char* key, int fallback) {
  String pat = String("\"") + key + "\"";
  int p = body.indexOf(pat);
  if (p < 0) return fallback;
  int colon = body.indexOf(':', p + pat.length());
  if (colon < 0) return fallback;
  String tail = body.substring(colon + 1);
  tail.trim();
  return tail.toInt();
}

uint64_t parseJsonUint64(const String& body, const char* key) {
  String pat = String("\"") + key + "\"";
  int p = body.indexOf(pat);
  if (p < 0) return 0ULL;
  int colon = body.indexOf(':', p + pat.length());
  if (colon < 0) return 0ULL;
  const char* start = body.c_str() + colon + 1;
  while (*start == ' ' || *start == '\t') start++;
  return strtoull(start, nullptr, 10);
}

String jsonEscape(const char* s) {
  String out;
  while (*s) {
    if (*s == '"' || *s == '\\') out += '\\';
    out += *s++;
  }
  return out;
}

String eventToJson(const EventEntry& e) {
  String j = "{\"id\":";
  j += e.id;
  j += ",\"tsMs\":";
  if (e.tsMs == 0) {
    j += "0";
  } else {
    char buf[24];
    snprintf(buf, sizeof(buf), "%llu", (unsigned long long)e.tsMs);
    j += buf;
  }
  j += ",\"uptimeMs\":"; j += e.uptimeMs;
  j += ",\"type\":\"";   j += e.type;
  j += "\",\"beam\":\""; j += e.beam;
  j += "\",\"node\":";   j += e.node;
  j += ",\"durationMs\":"; j += e.durationMs;
  j += ",\"detail\":\""; j += jsonEscape(e.detail);
  j += "\"}";
  return j;
}

const char* beamStateStr(int bIdx) {
  // Beam bIdx is sensed by node: B1->N2, B2->N3, B3->N4, B4->N1
  static const int beamToNodeIdx[4] = {1, 2, 3, 0};
  if (!beams[bIdx].enabled) return "BYPASSED";
  if (!nodes[beamToNodeIdx[bIdx]].online) return "OFFLINE";
  if (beams[bIdx].tripped) return "TRIPPED";
  return "OK";
}

// ---------------- REST Endpoints ----------------
void handleRoot() {
  server.sendHeader("Connection", "close");
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html; charset=utf-8", (const char*)INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
}

void handleConfig() {
  String j;
  j.reserve(1024);
  j = "{\"hardwareRev\":\""; j += HW_REV;
  j += "\",\"firmwareVersion\":\""; j += FW_VERSION;
  j += "\",\"protocolVersion\":1,\"arena\":{\"widthM\":6.0,\"depthM\":3.8},";
  j += "\"sensing\":{\"defaultTrip\":"; j += DEFAULT_TRIP;
  j += ",\"defaultOk\":"; j += DEFAULT_OK;
  j += ",\"minContrast\":"; j += MIN_CONTRAST;
  j += "},\"nodes\":[";
  j += "{\"id\":1,\"name\":\"N1\",\"role\":\"node\",\"board\":\"Arduino Nano\",\"senses\":\"B4\",\"emitsTo\":2,\"x\":0.0,\"y\":0.0},";
  j += "{\"id\":2,\"name\":\"N2\",\"role\":\"node\",\"board\":\"Arduino Nano\",\"senses\":\"B1\",\"emitsTo\":3,\"x\":6.0,\"y\":0.0},";
  j += "{\"id\":3,\"name\":\"N3\",\"role\":\"node\",\"board\":\"Arduino Micro\",\"senses\":\"B2\",\"emitsTo\":4,\"x\":6.0,\"y\":3.8},";
  j += "{\"id\":4,\"name\":\"N4\",\"role\":\"master\",\"board\":\"NodeMCU v2 (ESP8266)\",\"senses\":\"B3\",\"emitsTo\":1,\"x\":0.0,\"y\":3.8}";
  j += "],\"beams\":[";
  j += "{\"id\":\"B1\",\"from\":1,\"to\":2,\"sensedBy\":2},";
  j += "{\"id\":\"B2\",\"from\":2,\"to\":3,\"sensedBy\":3},";
  j += "{\"id\":\"B3\",\"from\":3,\"to\":4,\"sensedBy\":4},";
  j += "{\"id\":\"B4\",\"from\":4,\"to\":1,\"sensedBy\":1}";
  j += "]}";
  sendJson(200, j);
}

void handleState() {
  uint32_t now = millis();
  int offlineCnt = 0, bypassedCnt = 0;
  for (int i = 0; i < 4; i++) {
    if (!nodes[i].online) offlineCnt++;
    if (!beams[i].enabled) bypassedCnt++;
  }

  String j;
  j.reserve(2048);
  j = "{\"seq\":"; j += stateSeq;
  j += ",\"system\":\""; j += sysModeStr();
  j += "\",\"siren\":"; j += (sirenActive ? "true" : "false");
  j += ",\"muted\":"; j += (sirenMuted ? "true" : "false");
  j += ",\"uptimeMs\":"; j += now;
  j += ",\"epochMs\":";
  uint64_t ep = currentEpochMs();
  if (ep == 0) {
    j += "0";
  } else {
    char buf[24];
    snprintf(buf, sizeof(buf), "%llu", (unsigned long long)ep);
    j += buf;
  }
  j += ",\"alignNode\":"; j += alignNode;
  j += ",\"cal\":{\"node\":"; j += calState.node;
  j += ",\"step\":\""; j += calState.step;
  j += "\",\"status\":\""; j += calState.status;
  j += "\",\"message\":\""; j += jsonEscape(calState.message);
  j += "\",\"alignedAvg\":"; j += calState.alignedAvg;
  j += ",\"blockedAvg\":"; j += calState.blockedAvg;
  j += ",\"trip\":"; j += calState.trip;
  j += ",\"ok\":"; j += calState.ok;
  j += "},\"nodes\":[";

  for (int i = 0; i < 4; i++) {
    if (i > 0) j += ",";
    uint32_t age = nodes[i].online ? (now - nodes[i].lastSeenMs) : (now - nodes[i].lastSeenMs);
    j += "{\"id\":"; j += (i + 1);
    j += ",\"online\":"; j += (nodes[i].online ? "true" : "false");
    j += ",\"ageMs\":"; j += age;
    j += ",\"adc\":"; j += nodes[i].adc;
    j += ",\"trip\":"; j += nodes[i].trip;
    j += ",\"ok\":"; j += nodes[i].ok;
    j += "}";
  }

  j += "],\"beams\":[";
  for (int i = 0; i < 4; i++) {
    if (i > 0) j += ",";
    j += "{\"id\":\""; j += beamName(i);
    j += "\",\"state\":\""; j += beamStateStr(i);
    j += "\",\"enabled\":"; j += (beams[i].enabled ? "true" : "false");
    j += ",\"obstructed\":"; j += (beams[i].obstructed ? "true" : "false");
    j += "}";
  }

  j += "],\"counts\":{\"intrusions\":"; j += intrusionCount;
  j += ",\"offlineNodes\":"; j += offlineCnt;
  j += ",\"bypassedBeams\":"; j += bypassedCnt;
  j += "},\"recentEvents\":[";

  size_t show = (evCount < 5) ? evCount : 5;
  size_t startIdx = (evHead + MAX_EVENTS - show) % MAX_EVENTS;
  for (size_t k = 0; k < show; k++) {
    if (k > 0) j += ",";
    j += eventToJson(evRing[(startIdx + k) % MAX_EVENTS]);
  }
  j += "]}";
  sendJson(200, j);
}

void handleEvents() {
  uint32_t since = server.hasArg("since") ? (uint32_t)server.arg("since").toInt() : 0;
  uint32_t latest = (evCount > 0) ? evRing[(evHead + MAX_EVENTS - 1) % MAX_EVENTS].id : 0;

  String j;
  j.reserve(2400);
  j = "{\"latestId\":"; j += latest;
  j += ",\"total\":"; j += evCount;
  j += ",\"events\":[";

  size_t oldest = (evHead + MAX_EVENTS - evCount) % MAX_EVENTS;
  bool first = true;
  for (size_t k = 0; k < evCount; k++) {
    const EventEntry& e = evRing[(oldest + k) % MAX_EVENTS];
    if (e.id > since) {
      if (!first) j += ",";
      j += eventToJson(e);
      first = false;
    }
  }
  j += "]}";
  sendJson(200, j);
}

void handleDiag() {
  uint32_t freeH = ESP.getFreeHeap();
  if (freeH < minFreeHeap) minFreeHeap = freeH;

  String j = "{\"firmwareVersion\":\""; j += FW_VERSION;
  j += "\",\"hardwareRev\":\""; j += HW_REV;
  j += "\",\"protocolVersion\":1,\"uptimeMs\":"; j += millis();
  j += ",\"freeHeap\":"; j += freeH;
  j += ",\"minFreeHeap\":"; j += minFreeHeap;
  j += ",\"heapFragPct\":"; j += ESP.getHeapFragmentation();
  j += ",\"resetReason\":\""; j += jsonEscape(ESP.getResetReason().c_str());
  j += "\",\"crcErrors\":"; j += crcErrors;
  j += ",\"rxPackets\":"; j += rxPackets;
  j += ",\"txPackets\":"; j += txPackets;
  j += ",\"dedupDrops\":"; j += dedupDrops;
  j += ",\"unknownFrames\":"; j += unknownFrames;
  j += ",\"sirenActive\":"; j += (sirenActive ? "true" : "false");
  j += ",\"wifiClients\":"; j += WiFi.softAPgetStationNum();
  j += "}";
  sendJson(200, j);
}

void handleArm() {
  if (!requirePin()) return;
  sysMode = SYS_ARMED;
  sirenMuted = false;
  alarmPendingClear = false;
  for (int i = 0; i < 4; i++) {
    beams[i].obstructed = (beams[i].enabled && beams[i].tripped);
  }
  savePersist();
  pushEvent("ARMED", "", 4, 0, "System armed");
  sendJson(200, "{\"ok\":true,\"system\":\"ARMED\"}");
}

void handleDisarm() {
  if (!requirePin()) return;
  sysMode = SYS_DISARMED;
  sirenMuted = false;
  alarmPendingClear = false;
  stopAllSiren();
  for (int i = 0; i < 4; i++) beams[i].obstructed = false;
  savePersist();
  pushEvent("DISARMED", "", 4, 0, "System disarmed");
  sendJson(200, "{\"ok\":true,\"system\":\"DISARMED\"}");
}

void handleMute() {
  if (!requirePin()) return;
  if (sysMode != SYS_ALARM) {
    sendError(409, "conflict", "Not in ALARM state");
    return;
  }
  sirenMuted = true;
  stopAllSiren();
  pushEvent("MUTED", "", 4, 0, "Siren muted");
  sendJson(200, "{\"ok\":true,\"muted\":true}");
}

void handleAck() {
  if (!requirePin()) return;
  for (int i = 0; i < 4; i++) {
    if (beams[i].enabled && beams[i].tripped && !beams[i].obstructed) {
      sendError(409, "conflict", "Enabled beam still tripped");
      return;
    }
  }
  sysMode = SYS_ARMED;
  sirenMuted = false;
  alarmPendingClear = false;
  stopAllSiren();
  pushEvent("ACK", "", 4, 0, "Alarm acknowledged");
  sendJson(200, "{\"ok\":true,\"system\":\"ARMED\"}");
}

void handleSirenTest() {
  if (!requirePin()) return;
  sirenTestMode = true;
  writeSirenPin(true);
  sirenTestEndMs = millis() + 1000;
  pushEvent("SIREN_TEST", "", 4, 1000, "Manual 1 s siren test");
  sendJson(200, "{\"ok\":true,\"durationMs\":1000}");
}

void handleBeamToggle(int bIdx) {
  if (!requirePin()) return;
  String body = server.arg("plain");
  bool en = (body.indexOf("false") < 0);
  beams[bIdx].enabled = en;
  if (!en) beams[bIdx].obstructed = false;
  savePersist();

  char msg[44];
  snprintf(msg, sizeof(msg), "Beam %s %s", beamName(bIdx), en ? "enabled" : "bypassed");
  pushEvent("BYPASS", beamName(bIdx), 4, 0, msg);

  String j = "{\"ok\":true,\"id\":\"";
  j += beamName(bIdx);
  j += "\",\"enabled\":";
  j += (en ? "true" : "false");
  j += "}";
  sendJson(200, j);
}

void handleAlign() {
  if (!requirePin()) return;
  String body = server.arg("plain");
  int nid = parseJsonInt(body, "node", 0);
  bool on = (body.indexOf("false") < 0);
  if (nid < 1 || nid > 4) {
    sendError(400, "bad_request", "Invalid node ID");
    return;
  }
  alignNode = on ? nid : 0;
  alignStartedMs = millis();
  stateSeq++;

  String j = "{\"ok\":true,\"alignNode\":";
  j += alignNode;
  j += "}";
  sendJson(200, j);
}

uint16_t sampleMasterAdcAvg() {
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(LDR_PIN);
    delay(2);
  }
  return (uint16_t)(sum / 16);
}

void handleCalibrate() {
  if (!requirePin()) return;
  String body = server.arg("plain");
  int nid = parseJsonInt(body, "node", 0);
  bool isBlocked = (body.indexOf("blocked") >= 0);

  if (nid < 1 || nid > 4) {
    sendError(400, "bad_request", "Invalid node ID");
    return;
  }
  NodeState& ns = nodes[nid - 1];
  if (!ns.online) {
    sendError(409, "conflict", "Target node is offline");
    return;
  }

  uint16_t reading = (nid == 4) ? sampleMasterAdcAvg() : ns.adc;

  if (!isBlocked) {
    calState.node = nid;
    strlcpy(calState.step, "aligned", sizeof(calState.step));
    strlcpy(calState.status, "aligned_ok", sizeof(calState.status));
    calState.alignedAvg = reading;
    calState.blockedAvg = 0;
    calState.trip = 0;
    calState.ok = 0;
    snprintf(calState.message, sizeof(calState.message), "Aligned captured (%u). Now cover LDR.", reading);
    stateSeq++;
    String j = "{\"ok\":true,\"node\":"; j += nid; j += ",\"step\":\"aligned\",\"status\":\"aligned_ok\"}";
    sendJson(200, j);
    return;
  }

  if (calState.node != nid || strcmp(calState.status, "aligned_ok") != 0) {
    sendError(409, "conflict", "Capture aligned step first");
    return;
  }

  calState.blockedAvg = reading;
  int contrast = (int)calState.alignedAvg - (int)calState.blockedAvg;
  if (contrast < (int)MIN_CONTRAST) {
    strlcpy(calState.step, "blocked", sizeof(calState.step));
    strlcpy(calState.status, "error", sizeof(calState.status));
    snprintf(calState.message, sizeof(calState.message), "Low contrast (%d < %d)", contrast, MIN_CONTRAST);
    stateSeq++;
    sendError(409, "conflict", calState.message);
    return;
  }

  uint16_t newTrip = (uint16_t)(calState.blockedAvg + (contrast * 4) / 10);
  uint16_t newOk   = (uint16_t)(calState.blockedAvg + (contrast * 6) / 10);
  ns.trip = newTrip;
  ns.ok   = newOk;
  calState.trip = newTrip;
  calState.ok   = newOk;
  strlcpy(calState.step, "blocked", sizeof(calState.step));
  strlcpy(calState.status, "done", sizeof(calState.status));
  snprintf(calState.message, sizeof(calState.message), "Saved Trip=%u, OK=%u", newTrip, newOk);
  savePersist();

  int bIdx = nodeToBeamIdx(nid);
  char msg[44];
  snprintf(msg, sizeof(msg), "Calibrated N%d (%u/%u)", nid, newTrip, newOk);
  pushEvent("CALIBRATED", beamName(bIdx), nid, 0, msg);

  String j = "{\"ok\":true,\"node\":"; j += nid; j += ",\"step\":\"blocked\",\"status\":\"done\"}";
  sendJson(200, j);
}

void handleTimeSync() {
  if (!requirePin()) return;
  String body = server.arg("plain");
  uint64_t ep = parseJsonUint64(body, "epochMs");
  if (ep < 1700000000000ULL) {
    sendError(400, "bad_request", "Invalid epochMs");
    return;
  }
  epochOffsetMs = (int64_t)ep - (int64_t)millis();
  hasEpochSync = true;
  stateSeq++;

  char buf[24];
  snprintf(buf, sizeof(buf), "%llu", (unsigned long long)ep);
  String j = "{\"ok\":true,\"epochMs\":";
  j += buf;
  j += "}";
  sendJson(200, j);
}

void handleDeleteEvents() {
  if (!requirePin()) return;
  evHead = 0;
  evCount = 0;
  stateSeq++;
  sendJson(200, "{\"ok\":true,\"cleared\":true}");
}

// ---------------- Setup & Loop ----------------
void setup() {
  Serial.begin(115200);
  XBee.begin(9600);
  EEPROM.begin(128);

  pinMode(SIREN_PIN, OUTPUT);
  writeSirenPin(false);

  memset(nodes, 0, sizeof(nodes));
  memset(beams, 0, sizeof(beams));
  loadPersist();

  nodes[3].online = true;
  nodes[3].lastSeenMs = millis();
  nodes[3].adc = (uint16_t)analogRead(LDR_PIN);

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, false, 4);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);

  server.collectHeaders("X-FG-PIN");

  server.on("/", HTTP_GET, handleRoot);
  server.on("/favicon.ico", HTTP_GET, []() {
    server.sendHeader("Connection", "close");
    server.send(204, "text/plain", "");
  });
  server.on("/api/v1/config", HTTP_GET, handleConfig);
  server.on("/api/v1/state", HTTP_GET, handleState);
  server.on("/api/v1/events", HTTP_GET, handleEvents);
  server.on("/api/v1/diag", HTTP_GET, handleDiag);
  server.on("/api/v1/arm", HTTP_POST, handleArm);
  server.on("/api/v1/disarm", HTTP_POST, handleDisarm);
  server.on("/api/v1/mute", HTTP_POST, handleMute);
  server.on("/api/v1/ack", HTTP_POST, handleAck);
  server.on("/api/v1/siren/test", HTTP_POST, handleSirenTest);
  server.on("/api/v1/beams/B1", HTTP_POST, []() { handleBeamToggle(0); });
  server.on("/api/v1/beams/B2", HTTP_POST, []() { handleBeamToggle(1); });
  server.on("/api/v1/beams/B3", HTTP_POST, []() { handleBeamToggle(2); });
  server.on("/api/v1/beams/B4", HTTP_POST, []() { handleBeamToggle(3); });
  server.on("/api/v1/align", HTTP_POST, handleAlign);
  server.on("/api/v1/calibrate", HTTP_POST, handleCalibrate);
  server.on("/api/v1/time", HTTP_POST, handleTimeSync);
  server.on("/api/v1/events", HTTP_DELETE, handleDeleteEvents);
  server.onNotFound([]() { sendError(404, "not_found", "Unknown endpoint"); });

  server.begin();
  pushEvent("BOOT", "", 4, 0, "Master booted");

  Serial.println("\n=== FARMGUARD MASTER (NODE 4) READY ===");
  Serial.print("AP SSID: "); Serial.print(AP_SSID);
  Serial.print(" | IP: "); Serial.println(WiFi.softAPIP());
}

void loop() {
  uint32_t now = millis();
  checkXBee(now);
  checkMasterLocalLdr(now);
  updateHealthAndAlarm(now);
  server.handleClient();
  yield();

  uint32_t freeH = ESP.getFreeHeap();
  if (freeH < minFreeHeap) minFreeHeap = freeH;
}
