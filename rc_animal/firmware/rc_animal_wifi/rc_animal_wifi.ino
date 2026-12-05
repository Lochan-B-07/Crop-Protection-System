#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// =====================================
// WIFI CONFIGURATION (Channel 11 avoids XBee Ch C @ 2410 MHz & Master Ch 1)
// =====================================

const char* ssid = "RC_CAR";
const char* password = "robot1234";
const int WIFI_CHANNEL = 11;

IPAddress apIP(192, 168, 5, 1);
IPAddress apGateway(192, 168, 5, 1);
IPAddress apSubnet(255, 255, 255, 0);

ESP8266WebServer server(80);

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

int speedLevel = 5;
int speed = 190;

char currentCommand = 'S';

unsigned long lastCommandTime = 0;
const unsigned long FAILSAFE_TIME = 850;

bool motorsMoving = false;

// =====================================
// STOP MOTORS
// =====================================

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

// =====================================
// MOTOR CHANNELS
// =====================================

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

void leftMotor(int value) {
  setChannel(LF, LB, l_pwm, value);
}

void rightMotor(int value) {
  setChannel(RF, RB, r_pwm, value);
}

// =====================================
// MOVEMENT CONTROL
// =====================================

void moveCar(char command) {
  int leftSpeed = 0;
  int rightSpeed = 0;

  switch (command) {
    case 'F': leftSpeed = speed;        rightSpeed = speed;        break;
    case 'B': leftSpeed = -speed;       rightSpeed = -speed;       break;
    case 'L': leftSpeed = -speed;       rightSpeed = speed;        break;
    case 'R': leftSpeed = speed;        rightSpeed = -speed;       break;
    case 'G': leftSpeed = speed * 0.55; rightSpeed = speed;        break;
    case 'I': leftSpeed = speed;        rightSpeed = speed * 0.55; break;
    case 'H': leftSpeed = -speed * 0.55; rightSpeed = -speed;      break;
    case 'J': leftSpeed = -speed;       rightSpeed = -speed * 0.55; break;
    case 'S':
      stopC();
      lastCommandTime = millis();
      return;
    default:
      stopC();
      return;
  }

  leftMotor(leftSpeed);
  rightMotor(rightSpeed);

  currentCommand = command;
  motorsMoving = true;
  lastCommandTime = millis();
}

// =====================================
// SPEED CONTROL
// =====================================

void setSpeed(char command) {
  switch (command) {
    case '1': speedLevel = 1; speed = 150; break;
    case '2': speedLevel = 2; speed = 160; break;
    case '3': speedLevel = 3; speed = 170; break;
    case '4': speedLevel = 4; speed = 180; break;
    case '5': speedLevel = 5; speed = 190; break;
    case '6': speedLevel = 6; speed = 200; break;
    case '7': speedLevel = 7; speed = 210; break;
    case '8': speedLevel = 8; speed = 220; break;
    case '9': speedLevel = 9; speed = 235; break;
    case 'q': speedLevel = 10; speed = 255; break;
    default: return;
  }

  if (motorsMoving) {
    moveCar(currentCommand);
  } else {
    lastCommandTime = millis();
  }
}

// =====================================
// RECEIVE COMMANDS
// =====================================

void handleCommand() {
  if (!server.hasArg("c")) {
    server.sendHeader("Connection", "close");
    server.send(400, "text/plain", "Missing command");
    return;
  }

  String received = server.arg("c");
  if (received.length() != 1) {
    server.sendHeader("Connection", "close");
    server.send(400, "text/plain", "Invalid command");
    return;
  }

  char command = received.charAt(0);
  if ((command >= '1' && command <= '9') || command == 'q') {
    setSpeed(command);
  } else {
    moveCar(command);
  }

  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", "OK");

  Serial.print("[CMD] ");
  Serial.print(command);
  Serial.print(" | spd=");
  Serial.print(speed);
  Serial.print(" | moving=");
  Serial.println(motorsMoving ? 1 : 0);
}

void handleState() {
  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", String(speedLevel));
}

// =====================================
// WEB REMOTE CONTROL
// =====================================

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no">
<meta name="theme-color" content="#10151f">
<title>RC Animal Controller</title>
<style>
* {
  box-sizing: border-box;
  -webkit-tap-highlight-color: transparent;
}
body {
  margin: 0;
  padding: 14px;
  background: #10151f;
  color: #f1f5f9;
  font-family: Arial, sans-serif;
  user-select: none;
  touch-action: none;
}
.app {
  max-width: 850px;
  margin: auto;
}
header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 20px;
}
.brand {
  font-size: 20px;
  font-weight: 800;
  letter-spacing: 1px;
}
.brand small {
  display: block;
  color: #64748b;
  font-size: 10px;
  margin-top: 5px;
  letter-spacing: 2px;
}
.connection {
  background: #12372e;
  color: #4ade80;
  padding: 9px 12px;
  border-radius: 20px;
  font-size: 11px;
}
.connection.offline {
  background: #451e24;
  color: #f87171;
}
.dashboard {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 14px;
}
.panel {
  background: #1b2534;
  border: 1px solid #29364a;
  border-radius: 20px;
  padding: 14px;
}
.panel-title {
  text-align: center;
  color: #94a3b8;
  font-size: 11px;
  font-weight: bold;
  letter-spacing: 2px;
  margin: 4px 0 18px;
}
.pad {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 8px;
  max-width: 260px;
  margin: auto;
}
.control {
  height: 65px;
  border: 1px solid #35445a;
  border-radius: 14px;
  background: #263449;
  color: white;
  font-size: 25px;
  font-weight: bold;
  touch-action: none;
}
.control:active,
.control.active {
  background: #087fbd;
  border-color: #38bdf8;
  transform: scale(.96);
}
.empty {
  visibility: hidden;
}
.stop {
  background: #b42332;
  border-color: #ef4444;
  font-size: 13px;
}
.stop:active {
  background: #ef4444;
}
.throttle {
  display: flex;
  flex-direction: column;
  gap: 12px;
}
.throttle .control {
  flex: 1;
  min-height: 80px;
  font-size: 17px;
}
.throttle .control span {
  display: block;
  font-size: 30px;
  margin-bottom: 6px;
}
.speed-panel {
  margin-top: 14px;
}
.speed-heading {
  display: flex;
  justify-content: space-between;
  align-items: center;
  font-size: 13px;
}
.speed-number {
  font-size: 23px;
  color: #38bdf8;
  font-weight: bold;
}
input[type=range] {
  width: 100%;
  margin: 22px 0 12px;
  accent-color: #0ea5e9;
}
.speed-labels {
  display: flex;
  justify-content: space-between;
  font-size: 10px;
  color: #64748b;
}
.quick {
  display: flex;
  gap: 8px;
  margin-top: 15px;
}
.quick button {
  flex: 1;
  background: #263449;
  color: #cbd5e1;
  border: 1px solid #35445a;
  border-radius: 10px;
  padding: 11px 4px;
  font-size: 11px;
}
.footer {
  text-align: center;
  color: #64748b;
  font-size: 10px;
  margin-top: 18px;
}
@media (max-width: 430px) {
  body { padding: 9px; }
  .dashboard { gap: 8px; }
  .panel { padding: 9px; }
  .control { height: 57px; }
  .throttle .control { min-height: 75px; }
  .brand { font-size: 17px; }
}
@media (orientation: landscape) and (max-height: 550px) {
  body { padding: 8px 15px; }
  header { margin-bottom: 8px; }
  .panel { padding: 8px 12px; }
  .panel-title { margin: 2px 0 7px; }
  .control { height: 48px; }
  .throttle .control { min-height: 55px; }
  .speed-panel { margin-top: 8px; }
  input[type=range] { margin: 10px 0; }
  .footer { margin-top: 8px; }
}
</style>
</head>
<body>
<div class="app">
<header>
  <div class="brand">
    RC ANIMAL
    <small>ESP8266 • FOUR WHEEL DRIVE (CH 11)</small>
  </div>
  <div class="connection" id="connection">● CONNECTED</div>
</header>

<div class="dashboard">
  <section class="panel">
    <div class="panel-title">STEERING</div>
    <div class="pad">
      <div class="empty"></div>
      <button class="control" data-cmd="F">&#9650;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="L">&#9664;</button>
      <button class="control stop" id="stop">STOP</button>
      <button class="control" data-cmd="R">&#9654;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="B">&#9660;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="G">&#8598;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="I">&#8599;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="H">&#8601;</button>
      <div class="empty"></div>
      <button class="control" data-cmd="J">&#8600;</button>
    </div>
  </section>

  <section class="panel">
    <div class="panel-title">THROTTLE</div>
    <div class="throttle">
      <button class="control" data-cmd="F"><span>&#9650;</span>FORWARD</button>
      <button class="control stop" id="stop2">EMERGENCY STOP</button>
      <button class="control" data-cmd="B"><span>&#9660;</span>REVERSE</button>
    </div>
  </section>
</div>

<section class="panel speed-panel">
  <div class="speed-heading">
    <span>ENGINE POWER</span>
    <span class="speed-number" id="speedValue">5 / 10</span>
  </div>
  <input type="range" id="speed" min="1" max="10" value="5" step="1">
  <div class="speed-labels">
    <span>MINIMUM</span>
    <span>MAXIMUM</span>
  </div>
  <div class="quick">
    <button onclick="setLevel(1)">SLOW</button>
    <button onclick="setLevel(5)">NORMAL</button>
    <button onclick="setLevel(10)">TURBO</button>
  </div>
</section>

<div class="footer">HOLD TO DRIVE • RELEASE TO STOP • 192.168.5.1</div>
</div>

<script>
const connection = document.getElementById("connection");
const speedSlider = document.getElementById("speed");
const speedValue = document.getElementById("speedValue");
const speedCommands = ["1","2","3","4","5","6","7","8","9","q"];

let activeCommand = null;
let repeatTimer = null;
let inFlight = false;
let pendingMove = null;
let pendingSpeed = null;
let activeController = null;
let lastSpeed = "5";

function dispatchNext() {
  if (inFlight) return;
  let cmd = null;
  if (pendingSpeed !== null) {
    cmd = pendingSpeed;
    pendingSpeed = null;
  } else if (pendingMove !== null) {
    cmd = pendingMove;
    pendingMove = null;
  }
  if (cmd === null) return;

  inFlight = true;
  activeController = (typeof AbortController !== "undefined") ? new AbortController() : null;
  const timeoutId = activeController ? setTimeout(() => activeController.abort(), 650) : null;
  const t0 = performance.now();

  fetch("/cmd?c=" + encodeURIComponent(cmd), {
    method: "GET",
    cache: "no-store",
    signal: activeController ? activeController.signal : undefined
  })
    .then(response => {
      if (!response.ok) throw new Error("Request failed");
      const rtt = Math.round(performance.now() - t0);
      connection.innerText = "● CONNECTED (" + rtt + " ms)";
      connection.classList.remove("offline");
    })
    .catch(() => {
      connection.innerText = "● CONNECTION ERROR";
      connection.classList.add("offline");
    })
    .finally(() => {
      if (timeoutId) clearTimeout(timeoutId);
      activeController = null;
      inFlight = false;
      dispatchNext();
    });
}

function sendCommand(command, isSpeed = false) {
  if (isSpeed) {
    pendingSpeed = command;
  } else {
    pendingMove = command;
    if (command === "S" && activeController) {
      activeController.abort();
    }
  }
  dispatchNext();
}

function startMoving(command) {
  if (activeCommand === command) return;
  clearInterval(repeatTimer);
  activeCommand = command;
  document.querySelectorAll("[data-cmd]").forEach(button => {
    button.classList.toggle("active", button.dataset.cmd === command);
  });
  sendCommand(command);
  repeatTimer = setInterval(() => {
    if (activeCommand !== null) sendCommand(activeCommand);
  }, 180);
}

function stopCar() {
  if (activeCommand === null) return;
  activeCommand = null;
  clearInterval(repeatTimer);
  repeatTimer = null;
  document.querySelectorAll(".control").forEach(button => button.classList.remove("active"));
  sendCommand("S");
}

document.querySelectorAll("[data-cmd]").forEach(button => {
  button.addEventListener("pointerdown", event => {
    event.preventDefault();
    if (button.setPointerCapture) button.setPointerCapture(event.pointerId);
    startMoving(button.dataset.cmd);
  });
  button.addEventListener("pointerup", stopCar);
  button.addEventListener("pointercancel", stopCar);
  button.addEventListener("lostpointercapture", stopCar);
});

document.getElementById("stop").addEventListener("pointerdown", event => {
  event.preventDefault();
  stopCar();
  sendCommand("S");
});
document.getElementById("stop2").addEventListener("pointerdown", event => {
  event.preventDefault();
  stopCar();
  sendCommand("S");
});

function setLevel(level) {
  speedSlider.value = level;
  const command = speedCommands[level - 1];
  speedValue.innerText = level + " / 10";
  if (lastSpeed !== command) {
    lastSpeed = command;
    sendCommand(command, true);
  }
}

speedSlider.addEventListener("input", () => setLevel(Number(speedSlider.value)));

fetch("/state", { cache: "no-store" })
  .then(r => r.ok ? r.text() : null)
  .then(txt => {
    const lvl = Number(txt);
    if (lvl >= 1 && lvl <= 10) {
      speedSlider.value = lvl;
      speedValue.innerText = lvl + " / 10";
      lastSpeed = speedCommands[lvl - 1];
    }
  })
  .catch(() => {});

const keys = {
  ArrowUp: "F", ArrowDown: "B", ArrowLeft: "L", ArrowRight: "R",
  w: "F", W: "F", s: "B", S: "B", a: "L", A: "L", d: "R", D: "R"
};

document.addEventListener("keydown", event => {
  if (event.key === " ") {
    event.preventDefault();
    stopCar();
    sendCommand("S");
    return;
  }
  const command = keys[event.key];
  if (command && activeCommand !== command) {
    event.preventDefault();
    startMoving(command);
  }
});

document.addEventListener("keyup", event => {
  if (keys[event.key] && keys[event.key] === activeCommand) {
    stopCar();
  }
});

window.addEventListener("blur", stopCar);
window.addEventListener("pagehide", stopCar);
document.addEventListener("visibilitychange", () => {
  if (document.hidden) stopCar();
});
</script>
</body>
</html>
)rawliteral";

// =====================================
// SETUP & LOOP
// =====================================

void setup() {
  Serial.begin(115200);

  pinMode(l_pwm, OUTPUT);
  pinMode(r_pwm, OUTPUT);
  pinMode(LF, OUTPUT);
  pinMode(LB, OUTPUT);
  pinMode(RF, OUTPUT);
  pinMode(RB, OUTPUT);

  analogWriteRange(255);
  analogWriteFreq(1000);
  stopC();

  WiFi.mode(WIFI_AP);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);
  WiFi.softAP(ssid, password, WIFI_CHANNEL);

  Serial.println();
  Serial.println("RC CAR STARTED (Ch 11)");
  Serial.print("IP ADDRESS: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Connection", "close");
    server.send_P(200, "text/html", webpage);
  });
  server.on("/favicon.ico", HTTP_GET, []() {
    server.sendHeader("Connection", "close");
    server.send(204, "text/plain", "");
  });
  server.on("/cmd", HTTP_GET, handleCommand);
  server.on("/state", HTTP_GET, handleState);
  server.begin();

  lastCommandTime = millis();
}

void loop() {
  server.handleClient();

  if (motorsMoving && millis() - lastCommandTime > FAILSAFE_TIME) {
    stopC();
    Serial.println("FAILSAFE STOP");
  }
}
