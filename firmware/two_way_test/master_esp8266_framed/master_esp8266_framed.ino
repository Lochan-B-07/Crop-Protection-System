#include <SoftwareSerial.h>

// Master Node: ESP8266 (NodeMCU / Wemos D1 Mini) + XBee S2C
// Framed Two-Way Test (Master-Initiated Request -> Slave Reply)
//
// Protocol:
//   Master -> Slave : <REQ:<id>,LDR:<adc>>
//   Slave  -> Master: <ACK:<id>,LDR:<adc>>
//   Manual CMD      : <CMD:<text>> -> Slave replies <ACK:CMD,LDR:<adc>>
//
// Wiring:
//   XBee Adapter TX (DOUT) -> ESP D2 (GPIO4, SoftwareSerial RX)
//   XBee Adapter RX (DIN)  -> ESP D1 (GPIO5, SoftwareSerial TX)
//   XBee Adapter VCC       -> 5V / VIN (if adapter has onboard 3.3V LDO) or regulated 3.3V
//   XBee Adapter GND       -> ESP GND
//   LDR Divider            -> ESP 3V3 -> LDR -> A0 -> 10k ohm -> GND (NEVER 5V on ESP A0)
//   650nm Laser            -> 5V / VIN & GND (do not load ESP 3V3 rail)
//   Buzzer                 -> ESP D5 (GPIO14) via MOSFET/transistor driver & GND

SoftwareSerial xbee(D2, D1); // RX = D2 (GPIO4), TX = D1 (GPIO5)

const int LDR_PIN = A0;
const int BUZZER_PIN = D5;

const char START_CHAR = '<';
const char END_CHAR = '>';
const size_t MAX_FRAME_LEN = 64;
const size_t MAX_WARN_LEN = 48;

const unsigned long TX_INTERVAL_MS = 2500;
const unsigned long RX_TIMEOUT_MS = 1500;
const unsigned long FEEDBACK_PULSE_MS = 60;

unsigned long packetId = 0;
unsigned long lastTxMs = 0;
unsigned long pendingId = 0;
unsigned long consecutiveTimeouts = 0;
bool waitingForReply = false;

bool feedbackActive = false;
unsigned long feedbackStartMs = 0;

char rxBuffer[MAX_FRAME_LEN];
size_t rxIndex = 0;
bool inFrame = false;

char warnBuffer[MAX_WARN_LEN];
size_t warnIndex = 0;

void triggerFeedback(unsigned long now) {
  feedbackActive = true;
  feedbackStartMs = now;
  digitalWrite(LED_BUILTIN, LOW); // ESP8266 LED_BUILTIN is active-LOW
  digitalWrite(BUZZER_PIN, HIGH);
}

void serviceFeedback(unsigned long now) {
  if (feedbackActive && (now - feedbackStartMs >= FEEDBACK_PULSE_MS)) {
    feedbackActive = false;
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_BUILTIN, HIGH);
  }
}

void flushUnframedWarning() {
  if (warnIndex > 0) {
    warnBuffer[warnIndex] = '\0';
    Serial.print("[WARN] Unframed RX ignored: ");
    Serial.println(warnBuffer);
    warnIndex = 0;
  }
}

void sendFramedPacket(const String &payload) {
  xbee.print(START_CHAR);
  xbee.print(payload);
  xbee.print(END_CHAR);
  xbee.println();

  Serial.print("[TX] <");
  Serial.print(payload);
  Serial.println(">");
}

// Non-blocking framed receiver: captures bytes strictly between '<' and '>'
bool readFramedPacket(String &outPayload) {
  while (xbee.available() > 0) {
    char c = (char)xbee.read();

    if (c == START_CHAR) {
      flushUnframedWarning();
      inFrame = true;
      rxIndex = 0;
    } else if (inFrame) {
      if (c == END_CHAR) {
        rxBuffer[rxIndex] = '\0';
        outPayload = String(rxBuffer);
        inFrame = false;
        rxIndex = 0;
        return true;
      } else if (rxIndex < MAX_FRAME_LEN - 1) {
        rxBuffer[rxIndex++] = c;
      } else {
        Serial.println("[WARN] RX frame overflow, discarding");
        inFrame = false;
        rxIndex = 0;
      }
    } else {
      // Diagnostic capture for unframed bytes (e.g., wrong Slave sketch or baud mismatch)
      if (c == '\n' || c == '\r') {
        flushUnframedWarning();
      } else if (warnIndex < MAX_WARN_LEN - 1) {
        warnBuffer[warnIndex++] = (c >= 32 && c <= 126) ? c : '?';
      } else {
        flushUnframedWarning();
      }
    }
  }
  return false;
}

bool parseAckId(const String &payload, String &outId) {
  if (!payload.startsWith("ACK:")) {
    return false;
  }
  int commaIdx = payload.indexOf(',', 4);
  outId = (commaIdx > 4) ? payload.substring(4, commaIdx) : payload.substring(4);
  outId.trim();
  return outId.length() > 0;
}

void setup() {
  Serial.begin(115200);
  xbee.begin(9600);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH); // active-LOW

  Serial.println("\n=== MASTER (ESP8266): Two-Way Framed Test ===");
  Serial.println("XBee SoftwareSerial: RX=D2 (GPIO4), TX=D1 (GPIO5) @ 9600 baud");
  Serial.println("Protocol: Master sends <REQ:id,LDR:val>, Slave replies <ACK:id,LDR:val>");
  Serial.println("Tip: Type any text in Serial Monitor to send <CMD:text> to Slave.");
}

void loop() {
  unsigned long now = millis();
  serviceFeedback(now);

  // 1. Master initiates request periodically
  if (!waitingForReply && (now - lastTxMs >= TX_INTERVAL_MS)) {
    lastTxMs = now;
    pendingId = packetId++;
    int masterLdr = analogRead(LDR_PIN);

    String payload = "REQ:" + String(pendingId) + ",LDR:" + String(masterLdr);
    sendFramedPacket(payload);
    waitingForReply = true;
  }

  // 2. Non-blocking listen for Slave's framed reply
  String rxPayload;
  if (readFramedPacket(rxPayload)) {
    String ackId;
    if (parseAckId(rxPayload, ackId) && ackId == String(pendingId)) {
      if (waitingForReply) {
        unsigned long rtt = millis() - lastTxMs;
        waitingForReply = false;
        consecutiveTimeouts = 0;
        Serial.println("[RX] <" + rxPayload + "> (RTT: " + String(rtt) + " ms)");
      } else {
        Serial.println("[RX-LATE] <" + rxPayload + ">");
      }
    } else {
      Serial.println("[RX] <" + rxPayload + ">");
    }
    triggerFeedback(now);
  }

  // 3. Check reply timeout so Master moves on cleanly
  if (waitingForReply && (now - lastTxMs >= RX_TIMEOUT_MS)) {
    waitingForReply = false;
    consecutiveTimeouts++;
    Serial.println("[TIMEOUT] No framed reply from Slave for ID " + String(pendingId));

    if (consecutiveTimeouts % 3 == 0) {
      Serial.println("[HINT] Check: (1) Master XBee DL=FFFF or Slave MAC, (2) Slave flashed with framed test, (3) D1/D2 not swapped, (4) Slave Serial Monitor.");
    }
  }

  // 4. Forward manual Serial Monitor commands as framed packets
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      if (cmd.startsWith("<") && cmd.endsWith(">") && cmd.length() > 2) {
        sendFramedPacket(cmd.substring(1, cmd.length() - 1));
      } else {
        sendFramedPacket("CMD:" + cmd);
      }
    }
  }
}
