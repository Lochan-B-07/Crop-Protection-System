#include <SoftwareSerial.h>

// ============================================================================
// FARMGUARD SLAVE NODE 3 (Arduino Micro - 1-Way TX on D3)
// ============================================================================
// Master is NODE 4. Node 3 senses Beam B2 (N2 -> N3).
// D2 lacks PCINT on ATmega32U4, so this uses 1-way TX on D3 cleanly.
//
// Wiring:
//   XBee TXD -> Micro D2 (unused in 1-way TX; move to Pin 0 / D8 if RX needed)
//   XBee RXD -> Micro D3 (SoftwareSerial TX)
//   LDR      -> 5V -> LDR -> A0 -> 10k -> GND
//   Laser    -> 5V & GND

const uint8_t NODE_ID = 3;

SoftwareSerial XBee(2, 3); // TX = D3 -> XBee RXD

const int LDR_PIN = A0;
const int THRESHOLD_TRIP = 450;
const int THRESHOLD_OK = 550;
const unsigned long DEBOUNCE_MS = 150;
const unsigned long SAMPLE_MS = 5;
const unsigned long HEARTBEAT_MS = 3100UL; // Staggered vs Node 1 (2100) & Node 2 (2600)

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

  Serial.println("FARMGUARD SLAVE NODE3 (Micro) READY");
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
