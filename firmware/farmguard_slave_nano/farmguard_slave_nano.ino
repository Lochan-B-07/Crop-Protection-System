#include <SoftwareSerial.h>

// ============================================================================
// FARMGUARD SLAVE NODE (Arduino Nano - NODE 1 or NODE 2)
// ============================================================================
// Set NODE_ID to 1 (senses B4) or 2 (senses B1); Master is NODE 4.
// Uses staggered heartbeat + 3x transition repeats so 1-way push never misses.
//
// Wiring:
//   XBee TXD -> Nano D2 (SoftwareSerial RX)
//   XBee RXD -> Nano D3 (SoftwareSerial TX; use 1k/2k divider if passive 3.3V XBee)
//   XBee VCC -> Nano 5V (regulated adapter) or 3.3V (if passive)
//   LDR      -> 5V -> LDR -> A0 -> 10k -> GND
//   Laser    -> 5V & GND

const uint8_t NODE_ID = 1; // 1 for Node 1, 2 for Node 2

SoftwareSerial XBee(2, 3); // RX = D2, TX = D3

const int LDR_PIN = A0;
const int THRESHOLD_TRIP = 450;
const int THRESHOLD_OK = 550;
const unsigned long DEBOUNCE_MS = 150;
const unsigned long SAMPLE_MS = 5;
const unsigned long HEARTBEAT_MS = (NODE_ID == 1) ? 2100UL : 2600UL;

bool intrusionDetected = false;
bool candidatePending = false;
unsigned long candidateSince = 0;
unsigned long lastSampleMs = 0;
unsigned long lastHeartbeatMs = 0;

uint16_t seqNum = 0;
uint8_t repeatsLeft = 0;
unsigned long nextRepeatMs = 0;
uint16_t lastSentAdc = 0;

void transmitFrame(uint16_t adcVal) {
  XBee.print("<NODE");
  XBee.print(NODE_ID);
  XBee.print(intrusionDetected ? ":T,ADC:" : ":O,ADC:");
  XBee.print(adcVal);
  XBee.print(",SEQ:");
  XBee.print(seqNum);
  XBee.println(">");
}

void setup() {
  Serial.begin(9600);
  XBee.begin(9600);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  Serial.print("FARMGUARD SLAVE NODE");
  Serial.print(NODE_ID);
  Serial.println(" (Nano) READY");
}

void loop() {
  unsigned long now = millis();

  // 1. Sample LDR every 5 ms with hysteresis + 150 ms debounce
  if (now - lastSampleMs >= SAMPLE_MS) {
    lastSampleMs = now;
    uint16_t ldrVal = (uint16_t)analogRead(LDR_PIN);
    bool desired = intrusionDetected;

    if (!intrusionDetected && ldrVal < THRESHOLD_TRIP) {
      desired = true;
    } else if (intrusionDetected && ldrVal > THRESHOLD_OK) {
      desired = false;
    }

    if (desired != intrusionDetected) {
      if (!candidatePending) {
        candidatePending = true;
        candidateSince = now;
      } else if (now - candidateSince >= DEBOUNCE_MS) {
        intrusionDetected = desired;
        candidatePending = false;
        digitalWrite(LED_BUILTIN, intrusionDetected ? HIGH : LOW);

        seqNum++;
        lastSentAdc = ldrVal;
        transmitFrame(lastSentAdc);
        repeatsLeft = 2; // Non-blocking 2 extra repeats (3 total)
        nextRepeatMs = now + 60;
        lastHeartbeatMs = now;

        Serial.print(intrusionDetected ? "[TRIP] " : "[OK] ");
        Serial.print("NODE"); Serial.print(NODE_ID);
        Serial.print(" ADC="); Serial.println(ldrVal);
      }
    } else {
      candidatePending = false;
    }
  }

  // 2. Non-blocking transition repeats
  if (repeatsLeft > 0 && (long)(now - nextRepeatMs) >= 0) {
    transmitFrame(lastSentAdc);
    repeatsLeft--;
    nextRepeatMs = now + 80;
  }

  // 3. Staggered heartbeat with live ADC for dashboard & online status
  if (now - lastHeartbeatMs >= HEARTBEAT_MS) {
    lastHeartbeatMs = now;
    seqNum++;
    lastSentAdc = (uint16_t)analogRead(LDR_PIN);
    transmitFrame(lastSentAdc);
  }
}
