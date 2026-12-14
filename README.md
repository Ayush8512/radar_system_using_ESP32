# ESP32 Ultrasonic Radar System

An interactive **Ultrasonic Radar System** built with **ESP32**, **HC-SR04**, and a **Servo motor (SG90/MG90S)** featuring a real-time HTML5 Canvas web dashboard.

Includes **two ready-to-use modes**:
1. **USB Serial Mode (Recommended):** ESP32 streams `angle,distance.` over USB Serial (`115200` baud) to a lightweight Python web server (`radar_server.py`) with automatic COM port detection and a browser dashboard at `http://localhost:8080`.
2. **Standalone Wi-Fi Mode:** ESP32 hosts the web dashboard directly over Wi-Fi (connects to your router/hotspot with `http://radar.local`, or falls back to its own `ESP32-Radar` hotspot at `http://192.168.4.1`).

---

## Features

- **Real-Time 180° Radar Sweep** (`0°` to `180°` in `2°` increments)
- **Live Target Highlighting** — Green phosphor sweep with fade trail; detected objects within `100 cm` highlight in red with live angle and distance readout
- **Dual Connectivity** — Run via **USB Cable + Python** or **Standalone ESP32 Wi-Fi**
- **Auto COM Port Detection & Reconnect** — `radar_server.py` automatically detects common ESP32 USB-UART bridges (`CP210x`, `CH340`, `FTDI`, etc.) and reconnects if unplugged
- **Safe ESP32 GPIO Mapping** — Avoids internal SPI flash pins (`GPIO 6–11`)

---

## Project Structure

```text
radar_system_using_ESP32/
├── esp32_radar_serial/
│   └── esp32_radar_serial.ino   # ESP32 firmware for USB Serial + Python mode
├── esp32_radar/
│   └── esp32_radar.ino          # ESP32 standalone Wi-Fi web server firmware
├── radar_server.py              # Python Serial-to-Web dashboard server
├── requirements.txt             # Python dependencies (pyserial)
└── README.md
```

---

## Hardware Requirements

- **ESP32 DevKit v1** (or compatible ESP32 board)
- **HC-SR04** Ultrasonic Distance Sensor
- **SG90 / MG90S** Micro Servo Motor
- **1kΩ and 2kΩ Resistors** (recommended for HC-SR04 `ECHO` 5V → 3.3V voltage divider)
- Breadboard & Jumper Wires
- Micro-USB / USB-C Data Cable

---

## Wiring & Pinout (ESP32 DevKit v1)

> **Important:** Do **NOT** use `GPIO 6–11` on ESP32 (they are connected to internal SPI flash and can cause boot loops/crashes).

| Component | Pin | ESP32 Pin | Constant in Code |
|---|---|---|---|
| **Servo (SG90/MG90S)** | Signal (Orange/Yellow) | `GPIO 13` (`D13`) | `SERVO_PIN = 13` |
| **Servo** | VCC (Red) | `VIN` (5V) | — |
| **Servo** | GND (Brown/Black) | `GND` | — |
| **HC-SR04** | VCC | `VIN` (5V) | — |
| **HC-SR04** | TRIG | `GPIO 14` (`D14`) | `TRIG_PIN = 14` |
| **HC-SR04** | ECHO | `GPIO 27` (`D27`) | `ECHO_PIN = 27` |
| **HC-SR04** | GND | `GND` | — |

### HC-SR04 `ECHO` Pin Protection (5V → 3.3V)
Standard HC-SR04 modules output **5V** on `ECHO`, while ESP32 GPIOs are **3.3V**. Use a simple resistor voltage divider to protect the ESP32 pin:

```text
HC-SR04 ECHO ──[ 1kΩ ]──┬──> ESP32 GPIO 27 (D27)
                        │
                     [ 2kΩ ]
                        │
                       GND
```

*(If you are using a 3.3V-compatible `HC-SR04P`, you can power it from `3V3` and connect `ECHO` directly.)*

---

## Setup & Usage

### Prerequisites (Arduino IDE)
1. Install the **ESP32 Board Package** via **Boards Manager** (`esp32` by Espressif Systems).
2. Install the **`ESP32Servo`** library via **Library Manager** (by Kevin Harrington / John K. Bennett).
3. Select **ESP32 Dev Module** (or your specific ESP32 board) and the correct COM port.

---

### Option 1: USB Cable Mode (Recommended)

1. **Upload the Firmware:**
   - Open [`esp32_radar_serial/esp32_radar_serial.ino`](esp32_radar_serial/esp32_radar_serial.ino) in Arduino IDE and click **Upload**.
   - **Close the Arduino Serial Monitor** after uploading so the COM port is free for Python.

2. **Install Python Dependency:**
   ```bash
   pip install -r requirements.txt
   ```

3. **Run the Radar Server:**
   ```bash
   python radar_server.py
   ```
   *(Or specify your COM port explicitly, e.g. `python radar_server.py COM11`)*

4. Your browser will automatically open **`http://localhost:8080`**.

---

### Option 2: Standalone Wi-Fi Mode (No PC Server Needed)

1. Open [`esp32_radar/esp32_radar.ino`](esp32_radar/esp32_radar.ino) in Arduino IDE.
2. *(Optional)* Update `WIFI_SSID` and `WIFI_PASS` with your **2.4 GHz** Wi-Fi/hotspot credentials.
3. Upload the sketch to your ESP32.
4. **Access the Dashboard:**
   - **If connected to your Wi-Fi:** Open **`http://radar.local`** or check the Serial Monitor (`115200` baud) for the assigned IP address.
   - **If using fallback Hotspot (AP Mode):** Connect your phone or laptop to Wi-Fi **`ESP32-Radar`** (password: **`12345678`**) and open **`http://192.168.4.1`**.

---

## Troubleshooting

- **Python says `Access is denied` or `could not open port`:** Close the Arduino IDE Serial Monitor (only one program can use a COM port at a time).
- **ESP32 resets / Wi-Fi drops when servo moves:** USB power may be sagging under servo load. Power the servo from an external 5V supply and connect its **GND** to the ESP32 **GND**.
- **ESP32 won't connect to phone hotspot in Wi-Fi mode:** ESP32 only supports **2.4 GHz** Wi-Fi. Enable 2.4 GHz compatibility in your phone hotspot settings.
- **No distance readings (`---`):** Check `TRIG`/`ECHO` wiring (`GPIO 14` / `GPIO 27`) and ensure HC-SR04 `VCC` is connected to `VIN` (5V).
