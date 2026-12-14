#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>

// ===================== CONFIGURATION =====================
// Option 1: Apne ghar/office ka Wi-Fi daalein (optional)
// Agar default chhod denge ya connect nahi hoga, to ESP32 khud Hotspot bana lega.
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

// Option 2: Fallback Wi-Fi Hotspot (AP Mode)
const char* AP_SSID = "ESP32-Radar";
const char* AP_PASS = "12345678";

// ESP32 DevKit v1 GPIO Pins (DO NOT use GPIO 6-11 on ESP32!)
const int SERVO_PIN = 13;
const int TRIG_PIN  = 14;
const int ECHO_PIN  = 27;

// Radar Sweep Settings
const int MIN_ANGLE = 0;
const int MAX_ANGLE = 180;
const int ANGLE_STEP = 2;
const unsigned long SERVO_SETTLE_MS = 80;
const unsigned long END_PAUSE_MS    = 200;
// =========================================================

Servo myServo;
WebServer server(80);

int currentAngle = 0;
int angleDir = ANGLE_STEP;
int latestAngle = 0;
int latestDistance = 0;

unsigned long stateTimer = 0;
enum SweepState { STATE_SETTLING, STATE_PAUSING };
SweepState sweepState = STATE_SETTLING;

const char HTML_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 Radar</title>
<style>
  * { box-sizing: border-box; }
  body {
    background: #050a05;
    color: #39ff14;
    font-family: monospace;
    text-align: center;
    margin: 0;
    min-height: 100vh;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    overflow-x: hidden;
  }
  .header {
    padding: 8px 16px;
    font-size: 14px;
    color: #25b80c;
    display: flex;
    justify-content: space-between;
    align-items: center;
    border-bottom: 1px solid #1a4d1a;
    background: #020502;
  }
  canvas {
    display: block;
    margin: auto;
    width: 100%;
    max-width: 1100px;
    height: auto;
    max-height: calc(100vh - 110px);
  }
  .info {
    font-size: clamp(16px, 2.5vw, 24px);
    display: flex;
    flex-wrap: wrap;
    gap: 12px;
    justify-content: space-around;
    padding: 12px;
    background: #000;
    border-top: 1px solid #1a4d1a;
  }
</style>
</head>
<body>
<div class="header">
  <span>ESP32 ULTRASONIC RADAR</span>
  <span id="conn">Connecting...</span>
</div>
<canvas id="radar" width="1100" height="600"></canvas>
<div class="info">
  <div id="status">Object: Out of Range</div>
  <div id="angle">Angle: 0°</div>
  <div id="dist">Distance: ---</div>
</div>
<script>
const canvas = document.getElementById('radar');
const ctx = canvas.getContext('2d');
const cx = canvas.width / 2, cy = canvas.height - 30, maxR = 520;
const MAX_RANGE = 100; // 100 cm tak object detect karega
let curAngle = 0, curDist = 0;

function draw() {
  ctx.fillStyle = 'rgba(0, 15, 0, 0.08)';
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  ctx.strokeStyle = '#39ff14';
  ctx.lineWidth = 2;
  ctx.font = '14px monospace';
  ctx.fillStyle = '#39ff14';

  for (let i = 1; i <= 4; i++) {
    const r = (maxR / 4) * i;
    ctx.beginPath();
    ctx.arc(cx, cy, r, Math.PI, 2 * Math.PI);
    ctx.stroke();
    ctx.fillText(`${(MAX_RANGE / 4) * i}cm`, cx + r - 38, cy - 6);
  }

  for (let a = 0; a <= 180; a += 30) {
    let rad = a * Math.PI / 180;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + maxR * Math.cos(rad), cy - maxR * Math.sin(rad));
    ctx.stroke();
  }

  let rad = curAngle * Math.PI / 180;
  ctx.strokeStyle = '#39ff14';
  ctx.lineWidth = 5;
  ctx.beginPath();
  ctx.moveTo(cx, cy);
  ctx.lineTo(cx + maxR * Math.cos(rad), cy - maxR * Math.sin(rad));
  ctx.stroke();

  if (curDist > 0 && curDist <= MAX_RANGE) {
    let dPix = (curDist / MAX_RANGE) * maxR;
    ctx.strokeStyle = '#ff1e1e';
    ctx.lineWidth = 8;
    ctx.beginPath();
    ctx.moveTo(cx + dPix * Math.cos(rad), cy - dPix * Math.sin(rad));
    ctx.lineTo(cx + maxR * Math.cos(rad), cy - maxR * Math.sin(rad));
    ctx.stroke();
  }
  requestAnimationFrame(draw);
}
draw();

let fetching = false;
setInterval(async () => {
  if (fetching) return;
  fetching = true;
  try {
    let res = await fetch('/data');
    let d = await res.json();
    curAngle = d.angle;
    curDist = d.distance;
    document.getElementById('conn').innerText = 'Live (Wi-Fi)';
    document.getElementById('conn').style.color = '#39ff14';
    document.getElementById('angle').innerText = `Angle: ${curAngle}°`;
    if (curDist > 0 && curDist <= MAX_RANGE) {
      document.getElementById('status').innerText = 'Object: In Range';
      document.getElementById('status').style.color = '#ff3b3b';
      document.getElementById('dist').innerText = `Distance: ${curDist} cm`;
    } else {
      document.getElementById('status').innerText = 'Object: Out of Range';
      document.getElementById('status').style.color = '#39ff14';
      document.getElementById('dist').innerText = 'Distance: ---';
    }
  } catch (e) {
    document.getElementById('conn').innerText = 'Reconnecting...';
    document.getElementById('conn').style.color = '#ff3b3b';
  } finally {
    fetching = false;
  }
}, 40);
</script>
</body>
</html>)rawliteral";

int getDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 15000UL);
  if (duration == 0) return 0;
  return (int)(duration * 0.0343 / 2.0);
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", HTML_PAGE);
}

void handleData() {
  char json[48];
  snprintf(json, sizeof(json), "{\"angle\":%d,\"distance\":%d}", latestAngle, latestDistance);
  server.send(200, "application/json", json);
}

void setupWiFi() {
  bool connected = false;

  if (String(WIFI_SSID) != "YOUR_WIFI_SSID" && strlen(WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("Connecting to Wi-Fi");

    unsigned long startAttempt = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 10000) {
      delay(300);
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      connected = true;
      Serial.print("Connected! Open in browser: http://");
      Serial.println(WiFi.localIP());
      if (MDNS.begin("radar")) {
        Serial.println("mDNS ready: http://radar.local");
      }
    } else {
      Serial.println("Wi-Fi connect failed, starting Hotspot (AP mode)...");
    }
  }

  if (!connected) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.println("Hotspot Started!");
    Serial.print("SSID: ");
    Serial.println(AP_SSID);
    Serial.print("Password: ");
    Serial.println(AP_PASS);
    Serial.print("Open in browser: http://");
    Serial.println(WiFi.softAPIP());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  myServo.setPeriodHertz(50);
  myServo.attach(SERVO_PIN, 500, 2400);
  myServo.write(currentAngle);
  delay(500);

  setupWiFi();

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("Radar Web Server started!");

  stateTimer = millis();
}

void loop() {
  server.handleClient();

  unsigned long now = millis();

  if (sweepState == STATE_PAUSING) {
    if (now - stateTimer >= END_PAUSE_MS) {
      myServo.write(currentAngle);
      sweepState = STATE_SETTLING;
      stateTimer = now;
    }
    return;
  }

  if (now - stateTimer >= SERVO_SETTLE_MS) {
    latestAngle = currentAngle;
    latestDistance = getDistance();

    // Optional serial debug output
    Serial.print(latestAngle);
    Serial.print(",");
    Serial.print(latestDistance);
    Serial.println(".");

    int nextAngle = currentAngle + angleDir;
    if (nextAngle > MAX_ANGLE) {
      currentAngle = MAX_ANGLE;
      angleDir = -ANGLE_STEP;
      sweepState = STATE_PAUSING;
      stateTimer = now;
    } else if (nextAngle < MIN_ANGLE) {
      currentAngle = MIN_ANGLE;
      angleDir = ANGLE_STEP;
      sweepState = STATE_PAUSING;
      stateTimer = now;
    } else {
      currentAngle = nextAngle;
      myServo.write(currentAngle);
      stateTimer = now;
    }
  }
}
