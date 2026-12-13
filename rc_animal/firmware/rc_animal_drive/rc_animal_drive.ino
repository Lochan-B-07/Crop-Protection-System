#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// =====================================
// RC ANIMAL - CAR-STYLE DRIVE (Steering + Accelerator + Brake)
// Wi-Fi AP: RC_CAR / robot1234 @ http://192.168.5.1 (Ch 11)
// =====================================

const char* ssid = "RC_CAR";
const char* password = "robot1234";
const int WIFI_CHANNEL = 11;

IPAddress apIP(192, 168, 5, 1);
IPAddress apGateway(192, 168, 5, 1);
IPAddress apSubnet(255, 255, 255, 0);

ESP8266WebServer server(80);

// L298N Pins (same wiring as rc_animal_wifi)
#define l_pwm D1
#define LF    D5
#define LB    D6

#define r_pwm D2
#define RF    D7
#define RB    D0

unsigned long lastCommandTime = 0;
const unsigned long FAILSAFE_TIME = 850;

int curGas = 0;      // 0..100
int curSteer = 0;    // -100..100
bool curBrake = false;
bool curRev = false;
bool motorsMoving = false;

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

void stopMotors(bool activeBrake) {
  if (activeBrake) {
    // Short-brake both L298N channels
    digitalWrite(LF, HIGH); digitalWrite(LB, HIGH);
    digitalWrite(RF, HIGH); digitalWrite(RB, HIGH);
    analogWrite(l_pwm, 255);
    analogWrite(r_pwm, 255);
  } else {
    analogWrite(l_pwm, 0);
    analogWrite(r_pwm, 0);
    digitalWrite(LF, LOW); digitalWrite(LB, LOW);
    digitalWrite(RF, LOW); digitalWrite(RB, LOW);
  }
  motorsMoving = false;
}

void applyDrive(int gas, int steer, bool brake, bool rev) {
  curGas = constrain(gas, 0, 100);
  curSteer = constrain(steer, -100, 100);
  curBrake = brake;
  curRev = rev;

  if (curBrake || (curGas == 0 && abs(curSteer) < 10)) {
    stopMotors(curBrake);
    return;
  }

  int throttle = (curGas == 0) ? 0 : map(curGas, 1, 100, 90, 255);
  if (curRev) throttle = -throttle;

  int turn = (abs(curSteer) < 10) ? 0 : map(curSteer, -100, 100, -220, 220);

  // When reversing, invert steering feel like a real car
  if (curRev && throttle < 0) turn = -turn;

  int leftVal  = constrain(throttle - turn, -255, 255);
  int rightVal = constrain(throttle + turn, -255, 255);

  setChannel(LF, LB, l_pwm, leftVal);
  setChannel(RF, RB, r_pwm, rightVal);
  motorsMoving = (leftVal != 0 || rightVal != 0);
}

void handleDrive() {
  int g = server.hasArg("g") ? server.arg("g").toInt() : 0;
  int s = server.hasArg("s") ? server.arg("s").toInt() : 0;
  bool b = server.hasArg("b") && server.arg("b").toInt() == 1;
  bool r = server.hasArg("r") && server.arg("r").toInt() == 1;

  lastCommandTime = millis();
  applyDrive(g, s, b, r);

  server.sendHeader("Connection", "close");
  server.send(200, "text/plain", "OK");
}

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>RC Animal Drive</title>
<style>
  *{box-sizing:border-box;user-select:none;-webkit-user-select:none;touch-action:none}
  body{margin:0;background:#0b1220;color:#e2e8f0;font-family:system-ui,sans-serif;display:flex;flex-direction:column;height:100dvh;overflow:hidden}
  header{display:flex;justify-content:space-between;align-items:center;padding:10px 16px;background:#111a2e;border-bottom:1px solid #1e293b}
  .title{font-weight:700;font-size:16px}
  .gear{display:flex;gap:6px}
  .gear button{padding:8px 14px;border:1px solid #334155;border-radius:8px;background:#1e293b;color:#94a3b8;font-weight:700;font-size:14px}
  .gear button.active-d{background:#16a34a;color:#fff;border-color:#22c55e}
  .gear button.active-r{background:#ea580c;color:#fff;border-color:#f97316}
  .cockpit{flex:1;display:grid;grid-template-columns:1.2fr 1fr;gap:14px;padding:14px;align-items:center}
  .panel{background:#111a2e;border:1px solid #1e293b;border-radius:16px;padding:14px;height:100%;display:flex;flex-direction:column;justify-content:center;align-items:center;gap:12px}
  .lbl{font-size:12px;letter-spacing:1px;color:#94a3b8;text-transform:uppercase}
  .val{font-size:20px;font-weight:700;font-variant-numeric:tabular-nums}
  .wheel-wrap{position:relative;width:190px;height:190px;display:flex;align-items:center;justify-content:center}
  #wheel{width:100%;height:100%;cursor:grab;transition:transform .08s ease-out}
  #wheel.dragging{cursor:grabbing;transition:none}
  .pedals{display:grid;grid-template-columns:1fr 1fr;gap:12px;width:100%;height:100%}
  .pedal{border:none;border-radius:16px;font-size:18px;font-weight:800;color:#fff;display:flex;flex-direction:column;justify-content:center;align-items:center;gap:6px;cursor:pointer}
  .brake{background:#991b1b;border:2px solid #ef4444}
  .brake.on{background:#dc2626;transform:scale(0.97)}
  .gas{background:#166534;border:2px solid #22c55e}
  .gas.on{background:#16a34a;transform:scale(0.97)}
  @media (max-width:640px){.cockpit{grid-template-columns:1fr;grid-template-rows:1fr 1.2fr}}
</style>
</head>
<body>
<header>
  <div class="title">RC Animal &middot; Drive</div>
  <div class="gear">
    <button id="btnD" class="active-d" onclick="setGear(0)">D</button>
    <button id="btnR" onclick="setGear(1)">R</button>
  </div>
</header>

<div class="cockpit">
  <div class="panel">
    <div class="lbl">Steering Wheel</div>
    <div class="val" id="steerVal">0%</div>
    <div class="wheel-wrap">
      <svg id="wheel" viewBox="0 0 200 200">
        <circle cx="100" cy="100" r="82" fill="none" stroke="#334155" stroke-width="18"/>
        <circle cx="100" cy="100" r="82" fill="none" stroke="#38bdf8" stroke-width="4" stroke-dasharray="28 488" stroke-dashoffset="14" transform="rotate(-90 100 100)"/>
        <line x1="22" y1="100" x2="178" y2="100" stroke="#475569" stroke-width="14" stroke-linecap="round"/>
        <line x1="100" y1="100" x2="100" y2="178" stroke="#475569" stroke-width="14" stroke-linecap="round"/>
        <circle cx="100" cy="100" r="26" fill="#1e293b" stroke="#38bdf8" stroke-width="4"/>
      </svg>
    </div>
  </div>

  <div class="panel">
    <div class="pedals">
      <button id="brakeBtn" class="pedal brake">BRAKE<span style="font-size:12px;font-weight:500">Hold</span></button>
      <button id="gasBtn" class="pedal gas">GAS<span id="gasVal" style="font-size:12px;font-weight:500">0%</span></button>
    </div>
  </div>
</div>

<script>
let steer = 0, gas = 0, brake = 0, rev = 0;
let gasTimer = null, sendTimer = null;
const wheelEl = document.getElementById('wheel');
const steerVal = document.getElementById('steerVal');
const gasVal = document.getElementById('gasVal');
const gasBtn = document.getElementById('gasBtn');
const brakeBtn = document.getElementById('brakeBtn');
let wheelDrag = false, dragStartX = 0, startSteer = 0;

function setGear(r) {
  rev = r;
  document.getElementById('btnD').className = r ? '' : 'active-d';
  document.getElementById('btnR').className = r ? 'active-r' : '';
  sendNow();
}

function sendNow() {
  fetch(`/drive?g=${gas}&s=${steer}&b=${brake}&r=${rev}`).catch(()=>{});
}

function ensureLoop() {
  if (!sendTimer && (gas > 0 || brake || Math.abs(steer) >= 10)) {
    sendTimer = setInterval(sendNow, 120);
  } else if (sendTimer && gas === 0 && !brake && Math.abs(steer) < 10) {
    clearInterval(sendTimer); sendTimer = null;
  }
}

function setSteer(v) {
  steer = Math.max(-100, Math.min(100, Math.round(v)));
  wheelEl.style.transform = `rotate(${steer * 0.9}deg)`;
  steerVal.textContent = (steer > 0 ? '+' : '') + steer + '%';
  sendNow(); ensureLoop();
}
const centerSteer = () => {
  wheelDrag = false;
  wheelEl.classList.remove('dragging');
  setSteer(0);
};
wheelEl.addEventListener('pointerdown', e => {
  e.preventDefault();
  wheelEl.setPointerCapture(e.pointerId);
  wheelDrag = true;
  dragStartX = e.clientX;
  startSteer = steer;
  wheelEl.classList.add('dragging');
});
wheelEl.addEventListener('pointermove', e => {
  if (!wheelDrag) return;
  setSteer(startSteer + (e.clientX - dragStartX) * 1.2);
});
wheelEl.addEventListener('pointerup', centerSteer);
wheelEl.addEventListener('pointercancel', centerSteer);

function startGas(e) {
  e.preventDefault();
  gasBtn.classList.add('on');
  if (gas < 40) gas = 40;
  clearInterval(gasTimer);
  gasTimer = setInterval(() => {
    gas = Math.min(100, gas + 12);
    gasVal.textContent = gas + '%';
    sendNow();
  }, 80);
  gasVal.textContent = gas + '%';
  sendNow(); ensureLoop();
}
function stopGas() {
  gasBtn.classList.remove('on');
  clearInterval(gasTimer); gasTimer = null;
  gas = 0; gasVal.textContent = '0%';
  sendNow(); ensureLoop();
}
gasBtn.addEventListener('pointerdown', startGas);
gasBtn.addEventListener('pointerup', stopGas);
gasBtn.addEventListener('pointercancel', stopGas);
gasBtn.addEventListener('pointerleave', stopGas);

function startBrake(e) {
  e.preventDefault();
  brake = 1; brakeBtn.classList.add('on');
  stopGas();
}
function stopBrake() {
  brake = 0; brakeBtn.classList.remove('on');
  sendNow(); ensureLoop();
}
brakeBtn.addEventListener('pointerdown', startBrake);
brakeBtn.addEventListener('pointerup', stopBrake);
brakeBtn.addEventListener('pointercancel', stopBrake);
brakeBtn.addEventListener('pointerleave', stopBrake);

document.addEventListener('keydown', e => {
  if (e.repeat) return;
  if (e.key === 'ArrowUp' || e.key === 'w' || e.key === 'W') startGas(e);
  if (e.key === ' ' || e.key === 'ArrowDown' || e.key === 's' || e.key === 'S') startBrake(e);
  if (e.key === 'ArrowLeft' || e.key === 'a' || e.key === 'A') setSteer(-85);
  if (e.key === 'ArrowRight' || e.key === 'd' || e.key === 'D') setSteer(85);
  if (e.key === 'r' || e.key === 'R') setGear(rev ? 0 : 1);
});
document.addEventListener('keyup', e => {
  if (e.key === 'ArrowUp' || e.key === 'w' || e.key === 'W') stopGas();
  if (e.key === ' ' || e.key === 'ArrowDown' || e.key === 's' || e.key === 'S') stopBrake();
  if (['ArrowLeft','a','A','ArrowRight','d','D'].includes(e.key)) centerSteer();
});
window.addEventListener('blur', () => { stopGas(); stopBrake(); centerSteer(); });
</script>
</body>
</html>
)rawliteral";

void setup() {
  Serial.begin(115200);
  pinMode(l_pwm, OUTPUT); pinMode(r_pwm, OUTPUT);
  pinMode(LF, OUTPUT);    pinMode(LB, OUTPUT);
  pinMode(RF, OUTPUT);    pinMode(RB, OUTPUT);

  analogWriteRange(255);
  analogWriteFreq(1000);
  stopMotors(false);

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.softAP(ssid, password, WIFI_CHANNEL);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);

  server.on("/", HTTP_GET, []() {
    server.sendHeader("Connection", "close");
    server.send_P(200, "text/html", webpage);
  });
  server.on("/drive", HTTP_GET, handleDrive);
  server.begin();

  lastCommandTime = millis();
  Serial.println("RC ANIMAL DRIVE READY @ 192.168.5.1");
}

void loop() {
  server.handleClient();
  if (motorsMoving && millis() - lastCommandTime > FAILSAFE_TIME) {
    stopMotors(false);
  }
  yield();
}
