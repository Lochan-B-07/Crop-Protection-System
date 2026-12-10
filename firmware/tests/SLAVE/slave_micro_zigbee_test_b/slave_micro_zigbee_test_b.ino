#include <SoftwareSerial.h>

// Slave Node: Arduino Micro + XBee S2C (Test B - Two-Way PING/ACK)
// Connections:
//   XBee Adapter TX  -> Micro D8 (SoftwareSerial RX - PCINT4 supported on Micro)
//   XBee Adapter RX  -> Micro D3 (SoftwareSerial TX - use 1k/2k divider if passive 3.3V XBee)
//   XBee Adapter VCC -> 5V / VIN (if adapter has onboard 3.3V LDO) or external 3.3V
//   XBee Adapter GND -> GND

SoftwareSerial xbee(8, 3); // RX = D8, TX = D3

const unsigned long PING_INTERVAL_MS = 2000;
const unsigned long LED_PULSE_MS = 50;

unsigned long packetCount = 0;
unsigned long lastPingSentMs = 0;
unsigned long pendingPingId = 0;
bool waitingForAck = false;

bool ledActive = false;
unsigned long ledStartMs = 0;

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

void setup() {
  Serial.begin(9600); // USB Serial Monitor
  xbee.begin(9600);   // XBee on D8 (RX), D3 (TX)
  xbee.setTimeout(100);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  // Brief wait for USB serial if connected (does not block if powered by charger)
  unsigned long start = millis();
  while (!Serial && millis() - start < 2000) {
    ;
  }

  Serial.println("SLAVE (Micro): Zigbee Test B (Two-Way) started");
}

void loop() {
  unsigned long now = millis();
  serviceLed(now);

  // 1. Send periodic PING without blocking RX
  if (now - lastPingSentMs >= PING_INTERVAL_MS) {
    lastPingSentMs = now;
    pendingPingId = packetCount++;
    waitingForAck = true;

    String msg = "PING " + String(pendingPingId);
    xbee.println(msg);
    Serial.println("[TX] " + msg);
  }

  // 2. Listen for ACK or commands from Master over XBee
  if (xbee.available()) {
    String reply = xbee.readStringUntil('\n');
    reply.trim();
    if (reply.length() > 0) {
      triggerLed(now);
      if (waitingForAck && reply == ("ACK " + String(pendingPingId))) {
        unsigned long rtt = millis() - lastPingSentMs;
        waitingForAck = false;
        Serial.println("[RX] " + reply + " (RTT: " + String(rtt) + " ms)");
      } else {
        Serial.println("[RX] " + reply);
      }
    }
  }

  // 3. Forward any manual message typed in Serial Monitor to Master
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      xbee.println(cmd);
      Serial.println("[TX] " + cmd);
    }
  }
}
