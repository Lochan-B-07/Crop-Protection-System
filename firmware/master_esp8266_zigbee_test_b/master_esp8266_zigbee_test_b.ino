#include <SoftwareSerial.h>

// Master Node: ESP8266 + XBee S2C (Test B - Two-Way PING/ACK, Slave-Initiated)
// Connections:
//   XBee Adapter TX  -> ESP D2 (GPIO4, SoftwareSerial RX)
//   XBee Adapter RX  -> ESP D1 (GPIO5, SoftwareSerial TX)
//   XBee Adapter VCC -> 5V / VIN (if regulated adapter) or regulated 3.3V
//   XBee Adapter GND -> ESP GND
//   Buzzer           -> ESP D5 (GPIO14) via MOSFET/transistor driver & GND

SoftwareSerial xbee(D2, D1); // RX = D2, TX = D1

const int BUZZER_PIN = D5;
const unsigned long PULSE_MS = 50;

bool pulseActive = false;
unsigned long pulseStartMs = 0;

void triggerFeedback(unsigned long now) {
  pulseActive = true;
  pulseStartMs = now;
  digitalWrite(LED_BUILTIN, LOW);
  digitalWrite(BUZZER_PIN, HIGH);
}

void serviceFeedback(unsigned long now) {
  if (pulseActive && (now - pulseStartMs >= PULSE_MS)) {
    pulseActive = false;
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_BUILTIN, HIGH);
  }
}

void setup() {
  Serial.begin(115200);
  xbee.begin(9600);
  xbee.setTimeout(100);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH); // ESP8266 LED_BUILTIN is active-LOW

  Serial.println("\nMASTER: Zigbee Test B (Two-Way) started");
}

void loop() {
  unsigned long now = millis();
  serviceFeedback(now);

  // 1. Handle incoming packets from Slave over XBee
  if (xbee.available()) {
    String msg = xbee.readStringUntil('\n');
    msg.trim();
    if (msg.length() > 0) {
      Serial.println("[RX] " + msg);
      triggerFeedback(now);

      if (msg.startsWith("PING ")) {
        String id = msg.substring(5);
        id.trim();
        String ack = "ACK " + id;
        xbee.println(ack);
        Serial.println("[TX] " + ack);
      }
    }
  }

  // 2. Forward any manual message typed in Serial Monitor to Slave
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      xbee.println(cmd);
      Serial.println("[TX] " + cmd);
    }
  }
}
