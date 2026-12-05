#include <SoftwareSerial.h>

// =====================================
// BLUETOOTH CONFIGURATION (ESP8266 + HC-05 SPP)
// =====================================
// Wiring:
//   HC-05 TXD -> ESP D4 (GPIO2, SoftwareSerial RX - idles 3.3V HIGH, safe for boot)
//   HC-05 RXD -> ESP D3 (GPIO0, SoftwareSerial TX - idles HIGH, safe for boot)
//   HC-05 VCC -> 5V / VIN (HC-05 boards with onboard 3.3V LDO expect 3.6V-6V)
//   HC-05 GND -> ESP GND
// Note: Do not hold D3 or D4 LOW while powering on/resetting the ESP8266.

#define BT_RX D4
#define BT_TX D3
const unsigned long BT_BAUD = 9600;

SoftwareSerial btSerial(BT_RX, BT_TX);

// =====================================
// L298N PIN CONFIGURATION
// =====================================

// Left motor channel
#define l_pwm D1
#define LF D5
#define LB D6

// Right motor channel
#define r_pwm D2
#define RF D7
#define RB D0

// =====================================
// MOTOR VARIABLES
// =====================================

int speed = 190;
char currentCommand = 'S';
bool motorsMoving = false;

unsigned long lastCommandTime = 0;
// Set to 850 if your Bluetooth RC app repeats commands continuously while held.
// Keep 0 if your app sends a single character on press and 'S' on release.
const unsigned long FAILSAFE_TIME = 0;

void stopC() {
  analogWrite(l_pwm, 0);
  analogWrite(r_pwm, 0);

  digitalWrite(LF, LOW);
  digitalWrite(LB, LOW);
  digitalWrite(RF, LOW);
  digitalWrite(RB, LOW);

  motorsMoving = false;
  currentCommand = 'S';
}

void setChannel(uint8_t fwdPin, uint8_t revPin, uint8_t pwmPin, int value) {
  value = constrain(value, -255, 255);
  if (value > 0) {
    digitalWrite(fwdPin, HIGH);
    digitalWrite(revPin, LOW);
  } else if (value < 0) {
    digitalWrite(fwdPin, LOW);
    digitalWrite(revPin, HIGH);
  } else {
    digitalWrite(fwdPin, LOW);
    digitalWrite(revPin, LOW);
  }
  analogWrite(pwmPin, abs(value));
}

void moveCar(char command) {
  int leftSpeed = 0;
  int rightSpeed = 0;

  switch (command) {
    case 'F': leftSpeed = speed;         rightSpeed = speed;         break;
    case 'B': leftSpeed = -speed;        rightSpeed = -speed;        break;
    case 'L': leftSpeed = -speed;        rightSpeed = speed;         break;
    case 'R': leftSpeed = speed;         rightSpeed = -speed;        break;
    case 'G': leftSpeed = speed * 0.55;  rightSpeed = speed;         break;
    case 'I': leftSpeed = speed;         rightSpeed = speed * 0.55;  break;
    case 'H': leftSpeed = -speed * 0.55; rightSpeed = -speed;        break;
    case 'J': leftSpeed = -speed;        rightSpeed = -speed * 0.55; break;
    case 'S':
      stopC();
      lastCommandTime = millis();
      return;
    default:
      stopC();
      return;
  }

  setChannel(LF, LB, l_pwm, leftSpeed);
  setChannel(RF, RB, r_pwm, rightSpeed);

  currentCommand = command;
  motorsMoving = true;
  lastCommandTime = millis();
}

void setSpeed(char command) {
  switch (command) {
    case '0': speed = 0;   break;
    case '1': speed = 150; break;
    case '2': speed = 160; break;
    case '3': speed = 170; break;
    case '4': speed = 180; break;
    case '5': speed = 190; break;
    case '6': speed = 200; break;
    case '7': speed = 210; break;
    case '8': speed = 220; break;
    case '9': speed = 235; break;
    case 'q': speed = 255; break;
    default: return;
  }

  if (motorsMoving) {
    moveCar(currentCommand);
  } else {
    lastCommandTime = millis();
  }
}

void processChar(char command) {
  if (command == '\r' || command == '\n' || command == ' ') {
    return;
  }

  if ((command >= '0' && command <= '9') || command == 'q') {
    setSpeed(command);
  } else {
    moveCar(command);
  }

  Serial.print("[BT CMD] ");
  Serial.print(command);
  Serial.print(" | spd=");
  Serial.print(speed);
  Serial.print(" | moving=");
  Serial.println(motorsMoving ? 1 : 0);
}

void setup() {
  Serial.begin(115200);
  btSerial.begin(BT_BAUD);

  pinMode(l_pwm, OUTPUT);
  pinMode(r_pwm, OUTPUT);
  pinMode(LF, OUTPUT);
  pinMode(LB, OUTPUT);
  pinMode(RF, OUTPUT);
  pinMode(RB, OUTPUT);

  analogWriteRange(255);
  analogWriteFreq(1000);
  stopC();

  lastCommandTime = millis();
  Serial.println("\nRC ANIMAL READY (Bluetooth SPP @ 9600)");
}

void loop() {
  while (btSerial.available()) {
    processChar((char)btSerial.read());
  }

  // Also allow testing directly from USB Serial Monitor
  while (Serial.available()) {
    processChar((char)Serial.read());
  }

  if (FAILSAFE_TIME > 0 && motorsMoving && millis() - lastCommandTime > FAILSAFE_TIME) {
    stopC();
    Serial.println("FAILSAFE STOP");
  }
}
