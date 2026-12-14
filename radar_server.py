import json
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer

import serial
import serial.tools.list_ports

# Agar fix COM port dena ho to None ki jagah "COM11" likhein,
# warna script khud ESP32 ka COM port detect kar legi.
PORT = sys.argv[1] if len(sys.argv) > 1 else None
BAUD = 115200
SERVER_HOST = "localhost"
SERVER_PORT = 8080

data_lock = threading.Lock()
latest_data = {"angle": 0, "distance": 0, "connected": False, "port": ""}


def find_esp_port():
    ports = list(serial.tools.list_ports.comports())
    if not ports:
        return None

    keywords = ("cp210", "ch340", "ch910", "ftdi", "esp32", "silicon labs", "usb")
    for p in ports:
        desc = f"{p.description} {p.manufacturer or ''}".lower()
        if any(k in desc for k in keywords):
            return p.device
    return ports[0].device


def read_serial():
    global latest_data
    while True:
        target_port = PORT or find_esp_port()
        if not target_port:
            with data_lock:
                latest_data["connected"] = False
                latest_data["port"] = "No COM port found"
            time.sleep(1.5)
            continue

        try:
            print(f"Connecting to {target_port} at {BAUD} baud...")
            with serial.Serial(target_port, BAUD, timeout=1) as ser:
                print(f"Connected to {target_port}!")
                with data_lock:
                    latest_data["connected"] = True
                    latest_data["port"] = target_port

                while True:
                    raw = ser.readline()
                    if not raw:
                        continue
                    line = raw.decode("utf-8", errors="ignore").strip()
                    if line.endswith("."):
                        line = line[:-1]
                    if "," in line:
                        parts = line.split(",", 1)
                        if parts[0].isdigit() and parts[1].isdigit():
                            angle = int(parts[0])
                            distance = int(parts[1])
                            with data_lock:
                                latest_data["angle"] = angle
                                latest_data["distance"] = distance
                                latest_data["connected"] = True
                                latest_data["port"] = target_port
        except Exception as e:
            print(f"Serial Error ({target_port}): {e}")
            with data_lock:
                latest_data["connected"] = False
                latest_data["port"] = target_port
            time.sleep(2)


HTML_PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 Radar (USB)</title>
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
    overflow: hidden;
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
    font-size: clamp(18px, 2.5vw, 24px);
    display: flex;
    justify-content: space-around;
    padding: 12px;
    background: #000;
    border-top: 1px solid #1a4d1a;
  }
</style>
</head>
<body>
<div class="header">
  <span>ESP32 ULTRASONIC RADAR (USB)</span>
  <span id="conn">Waiting for ESP32...</span>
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
    const connEl = document.getElementById('conn');
    if (d.connected) {
      connEl.innerText = `Connected (${d.port})`;
      connEl.style.color = '#39ff14';
    } else {
      connEl.innerText = `Waiting (${d.port || 'No COM'})`;
      connEl.style.color = '#ff3b3b';
    }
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
  } finally {
    fetching = false;
  }
}, 35);
</script>
</body>
</html>"""


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/data":
            with data_lock:
                payload = json.dumps(latest_data).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-type", "application/json")
            self.end_headers()
            self.wfile.write(payload)
        else:
            self.send_response(200)
            self.send_header("Content-type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(HTML_PAGE.encode("utf-8"))

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    threading.Thread(target=read_serial, daemon=True).start()
    url = f"http://{SERVER_HOST}:{SERVER_PORT}"
    print(f"Radar Dashboard running at {url}")
    webbrowser.open(url)
    try:
        HTTPServer((SERVER_HOST, SERVER_PORT), Handler).serve_forever()
    except KeyboardInterrupt:
        print("\nStopped.")
