#include <SoftwareSerial.h>

// Slave Node: Arduino Micro (ATmega32U4) + XBee S2C
// Framed Two-Way Test (Slave Listens to Master -> Replies with ACK)
//
// IMPORTANT for Arduino Micro:
//   Pin D2 does NOT support Pin Change Interrupts (PCINT) required by SoftwareSerial RX.
//   Set USE_HARDWARE_SERIAL1 to 1 (recommended) for Hardware Serial1 (Pins 0/1),
//   or set USE_HARDWARE_SERIAL1 to 0 for SoftwareSerial on D8 (PCINT4 RX) / D3 (TX).
//
// Wiring when USE_HARDWARE_SERIAL1 == 1 (recommended):
//   XBee Adapter TX (DOUT) -> Micro Pin 0 (RX1)
//   XBee Adapter RX (DIN)  -> Micro Pin 1 (TX1 - use 1k/2k divider if passive 3.3V XBee)
//
// Wiring when USE_HARDWARE_SERIAL1 == 0:
//   XBee Adapter TX (DOUT) -> Micro D8 (SoftwareSerial RX - PCINT4)
//   XBee Adapter RX (DIN)  -> Micro D3 (SoftwareSerial TX)
//
// Common Power & Sensor Wiring:
//   XBee Adapter VCC -> Micro 5V / VIN (if adapter has onboard 3.3V LDO) or external 3.3V
//   XBee Adapter GND -> Micro GND
//   LDR Divider      -> 5V -> LDR -> A0 -> 10k ohm -> GND
//   650nm Laser      -> 5V & GND

#define USE_HARDWARE_SERIAL1 1

#if USE_HARDWARE_SERIAL1
Stream &xbee = Serial1;
#else
SoftwareSerial xbeeSoft(8, 3); // RX = D8 (PCINT4), TX = D3
Stream &xbee = xbeeSoft;
#endif

const int LDR_PIN = A0;

const char START_CHAR = '<';
const char END_CHAR = '>';
const size_t MAX_FRAME_LEN = 64;
const size_t MAX_WARN_LEN = 48;
const unsigned long LED_PULSE_MS = 60;

bool ledActive = false;
unsigned long ledStartMs = 0;

char rxBuffer[MAX_FRAME_LEN];
size_t rxIndex = 0;
bool inFrame = false;

char warnBuffer[MAX_WARN_LEN];
size_t warnIndex = 0;

void triggerLed(unsigned long now) {
  ledActive = true;
  ledStartMs = now;
  digitalWrite(LED_BUILTIN, HIGH);
}

void serviceLed(unsigned long now) {
  if (ledActive && (now - ledStartMs >= LED_PULSE_MS)) {
    ledActive = false;
    digitalWrite(LED_BUILTIN, LOW);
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

void setup() {
  Serial.begin(9600);

#if USE_HARDWARE_SERIAL1
  Serial1.begin(9600);
#else
  xbeeSoft.begin(9600);
#endif

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  // Brief wait for native USB Serial if connected (does not block on external power)
  unsigned long start = millis();
  while (!Serial && millis() - start < 2000) {
    ;
  }

  Serial.println("\n=== SLAVE (Micro): Two-Way Framed Test ===");
#if USE_HARDWARE_SERIAL1
  Serial.println("XBee Hardware Serial1: RX=Pin 0, TX=Pin 1 @ 9600 baud");
#else
  Serial.println("XBee SoftwareSerial: RX=D8, TX=D3 @ 9600 baud");
#endif
  Serial.println("Listening for Master frames <REQ:id,LDR:val> ...");
  Serial.println("Tip: Type any text in Serial Monitor to test Slave -> Master TX.");
}

void loop() {
  unsigned long now = millis();
  serviceLed(now);

  // 1. Listen to Master; only reply after receiving a complete valid frame
  String rxPayload;
  if (readFramedPacket(rxPayload)) {
    Serial.println("[RX] <" + rxPayload + ">");
    triggerLed(now);

    int slaveLdr = analogRead(LDR_PIN);

    if (rxPayload.startsWith("REQ:")) {
      int commaIdx = rxPayload.indexOf(',', 4);
      String idStr = (commaIdx > 4) ? rxPayload.substring(4, commaIdx) : rxPayload.substring(4);
      idStr.trim();

      String reply = "ACK:" + idStr + ",LDR:" + String(slaveLdr);
      sendFramedPacket(reply);
    } else {
      String reply = "ACK:CMD,LDR:" + String(slaveLdr);
      sendFramedPacket(reply);
    }
  }

  // 2. Optional manual TX from Slave Serial Monitor for link debugging
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      sendFramedPacket("SLAVE:" + cmd);
    }
  }
}
