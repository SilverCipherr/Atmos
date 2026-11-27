<p align="center">
  <img src="docs/showcase.png" alt="ATMOS — IoT Weather Monitoring System" width="720" />
</p>

<p align="center">
  <img src="docs/logo.png" alt="ATMOS Logo" width="120" />
</p>

<h1 align="center">ATMOS</h1>
<p align="center"><b>IoT Weather Monitoring System</b></p>
<p align="center">
  An ESP32-based environmental monitoring station that tracks outdoor weather, air quality,<br>
  and indoor conditions — with a live web dashboard powered by ThingSpeak and Vercel.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/ESP32-DevKit_V1-0b7dda?style=flat-square&logo=espressif&logoColor=white" alt="ESP32" />
  <img src="https://img.shields.io/badge/PlatformIO-6.9.0-ff6600?style=flat-square&logo=platformio&logoColor=white" alt="PlatformIO" />
  <img src="https://img.shields.io/badge/Framework-Arduino-00979D?style=flat-square&logo=arduino&logoColor=white" alt="Arduino" />
  <img src="https://img.shields.io/badge/IoT-ThingSpeak-2196F3?style=flat-square" alt="IoT" />
  <img src="https://img.shields.io/badge/Dashboard-Vercel-000000?style=flat-square&logo=vercel&logoColor=white" alt="Vercel" />
  <img src="https://img.shields.io/badge/License-Apache_2.0-blue?style=flat-square" alt="License" />
</p>

---

## Project Overview

ATMOS is a complete IoT weather monitoring system built around the **ESP32 DevKit V1** microcontroller and the **BME280** environmental sensor. The system operates across three tiers:

1. **ESP32 Hardware** — Reads indoor temperature, humidity, and atmospheric pressure from the BME280. Independently fetches outdoor weather and air-quality data from the Open-Meteo APIs. Displays seven information screens on a 0.96″ OLED. Controls an RGB LED and buzzer based on indoor temperature.

2. **ThingSpeak Cloud** — Receives indoor BME280 readings uploaded by the ESP32 every ~16 seconds. Acts as the communication bridge between the physical device and the web dashboard.

3. **Vercel Web Dashboard** — A responsive web application that independently fetches outdoor weather from Open-Meteo and retrieves indoor sensor readings from ThingSpeak. Displays real-time conditions, a 5-day forecast, indoor environment data, and ESP32 connection status.

> **Important architectural distinction:** The ESP32 and the web dashboard each fetch outdoor weather independently from Open-Meteo. ThingSpeak is used exclusively to transfer the ESP32's indoor BME280 readings to the dashboard. ThingSpeak is not the source of weather data.

---

## System Architecture

<p align="center">
  <img src="docs/project-architecture.jpg" alt="ATMOS System Architecture" width="700" />
</p>

The editable Mermaid source is available at [`docs/project-architecture.mmd`](docs/project-architecture.mmd).

```
                    ┌─────────────────────────────────────────────────────┐
                    │                 ESP32 DevKit V1                     │
                    │                                                     │
   ┌──────────┐    │  ┌──────────┐  ┌───────────┐  ┌──────┐  ┌───────┐  │
   │ BME280   │◄──►│  │  Wi-Fi   │  │ 0.96″     │  │ RGB  │  │Buzzer │  │
   │ Temp     │I²C │  │ 802.11   │  │ OLED      │  │ LED  │  │       │  │
   │ Humidity │    │  └────┬─────┘  │ 7 screens  │  └──────┘  └───────┘  │
   │ Pressure │    │       │        └───────────┘               [BTN]    │
   └──────────┘    └───────┼─────────────────────────────────────────────┘
                           │
              ┌────────────┼─────────────────┐
              │            │                 │
              ▼            ▼                 ▼
     ┌────────────┐  ┌───────────┐  ┌──────────────┐
     │ Open-Meteo │  │ Open-Meteo│  │  ThingSpeak   │
     │ Weather    │  │ Air       │  │  Channel      │
     │ API        │  │ Quality   │  │  3600030      │
     └─────┬──────┘  └───────────┘  └───────┬──────┘
           │              ▲                  │
           │   (independent fetch)           │
           ▼                                 ▼
     ┌───────────────────────────────────────────────┐
     │        Vercel Web Dashboard                    │
     │        atmos-azure-three.vercel.app            │
     │                                                │
     │  Weather + Forecast ◄── Open-Meteo             │
     │  Indoor Sensors     ◄── ThingSpeak             │
     │  Device Status      ◄── Data freshness check   │
     └───────────────────────────────────────────────┘
```

**Data flow summary:**

| Path | Source | Destination | Protocol | Interval |
|------|--------|-------------|----------|----------|
| Outdoor weather | Open-Meteo Weather API | ESP32 | HTTPS GET | 15 min |
| Air quality | Open-Meteo Air Quality API | ESP32 | HTTPS GET | 15 min |
| Indoor sensor upload | ESP32 (BME280) | ThingSpeak | HTTPS POST | 16 s |
| Weather for dashboard | Open-Meteo Weather API | Vercel dashboard | HTTPS GET | 2.5 min |
| Indoor readings for dashboard | ThingSpeak | Vercel dashboard | HTTPS GET | 15 s |

---

## Feature Overview

### ESP32 OLED Display — Seven Screens

A physical push button (GPIO 19) cycles through seven information screens on the 0.96″ SSD1306 OLED (128×64, I²C address `0x3C`):

| # | Screen | Information Displayed |
|---|--------|---------------------|
| 1 | **Current Weather** | Temperature, feels-like temperature, humidity, wind speed |
| 2 | **Current Air Quality** | US AQI, AQI category, PM2.5 (µg/m³), PM10 (µg/m³) |
| 3 | **Tomorrow's Weather** | Min/max temperature, rain chance (%), weather condition |
| 4 | **Tomorrow's Air Quality** | Peak AQI, average AQI, AQI category, average PM2.5 |
| 5 | **Weather Alerts** | Next-24-hour forecast-based alerts: thunderstorm, heavy rain risk (≥70% precip.), strong wind (≥60 km/h gusts), extreme heat (≥38 °C), extreme cold (≤5 °C) |
| 6 | **Indoor Monitor** | BME280 temperature, humidity, atmospheric pressure, room status (COOL / NORMAL / HOT) |
| 7 | **Dashboard QR Code** | QR code linking to the ATMOS web dashboard — scan to open |

### Web Dashboard Features

The Vercel-hosted web application displays:

- **Current outdoor weather** — temperature, feels-like, wind speed, humidity, precipitation, weather condition with emoji icon.
- **Today's conditions** — UV index, sea-level pressure, visibility, wind speed.
- **5-day forecast** — daily high/low temperatures, weather icons, precipitation totals.
- **Indoor sensor readings** — temperature, humidity, atmospheric pressure from the ESP32's BME280 via ThingSpeak.
- **ESP32 device status** — connection badge ("DEVICE CONNECTED" / "WAITING FOR DEVICE"), status indicator, and descriptive message.
- **Last received timestamp** — displays the timestamp of the most recent ThingSpeak entry to help identify offline devices.

The dashboard determines whether the ESP32 is active by checking both the ThingSpeak entry timestamp freshness and whether the entry ID has changed within a configurable timeout (default: 45 seconds).

---

## Live Dashboard

<p align="center">
  <a href="https://atmos-azure-three.vercel.app">
    <img src="docs/webapp_qr.png" alt="ATMOS Dashboard QR Code" width="200" />
  </a>
</p>

<p align="center">
  <b><a href="https://atmos-azure-three.vercel.app">atmos-azure-three.vercel.app</a></b>
</p>

**Open the dashboard:** Scan the QR code above or tap the link. The dashboard loads live weather data immediately. Indoor sensor readings appear when the ESP32 is powered on and connected.

> The same QR code is embedded in the ESP32 firmware and displayed on OLED screen 7, allowing anyone near the device to scan and open the dashboard.

---

## Hardware Components

| Component | Qty | Purpose |
|-----------|:---:|---------|
| ESP32 DevKit V1 | 1 | Main microcontroller, Wi-Fi connectivity |
| BME280 sensor module | 1 | Indoor temperature, humidity, atmospheric pressure (I²C) |
| 0.96″ SSD1306 OLED display | 1 | 128×64 pixel display for seven information screens (I²C) |
| Common-cathode RGB LED | 1 | Temperature status indication (blue / green / red) |
| 220 Ω resistors | 3 | Current limiting for each RGB LED channel |
| Passive buzzer module | 1 | Audible high-temperature alert (PWM-driven, 2200 Hz) |
| 4-pin tactile push button | 1 | OLED screen navigation (INPUT_PULLUP, no external resistor) |
| Breadboard + jumper wires | — | Prototyping connections |
| USB cable (Micro-B) | 1 | Power supply and firmware upload |

### Pin Assignment

| ESP32 GPIO | Connected To | Function |
|:----------:|-------------|----------|
| GPIO 21 | OLED SDA, BME280 SDA | I²C data line |
| GPIO 22 | OLED SCL, BME280 SCL | I²C clock line |
| GPIO 25 | RGB LED — Red (via 220 Ω) | Red channel |
| GPIO 26 | RGB LED — Green (via 220 Ω) | Green channel |
| GPIO 27 | RGB LED — Blue (via 220 Ω) | Blue channel |
| GPIO 18 | Buzzer I/O | PWM tone output |
| GPIO 19 | Push button (one side) | Screen cycle (other side to GND) |
| 3V3 | OLED VCC, BME280 VIN, Buzzer VCC | 3.3 V power rail |
| GND | All component grounds | Common ground |

---

## Circuit Diagram

<p align="center">
  <img src="docs/wiring_diagram.png" alt="ATMOS Wiring Diagram" width="700" />
</p>

<p align="center">
  <a href="docs/wiring_diagram.svg">View scalable SVG version</a>
</p>

> The OLED and BME280 share the same I²C bus (GPIO 21 / GPIO 22). The BME280 is probed at addresses `0x76` and `0x77` during initialization.

---

## OLED Screen Gallery

| Screen 1 — Current Weather | Screen 2 — Air Quality | Screen 3 — Tomorrow's Weather |
|:--:|:--:|:--:|
| ![Current Weather](docs/screenshots/01-current-weather.jpg) | ![Air Quality](docs/screenshots/02-air-quality.jpg) | ![Tomorrow Weather](docs/screenshots/03-tomorrow-weather.jpg) |

| Screen 4 — Tomorrow's Air Quality | Screen 5 — Weather Alerts | Screen 6 — Indoor Monitor |
|:--:|:--:|:--:|
| ![Tomorrow Air Quality](docs/screenshots/04-tomorrow-air-quality.jpg) | ![Weather Alerts](docs/screenshots/05-weather-alerts.jpg) | ![Indoor Environment](docs/screenshots/06-indoor-environment.jpg) |

| Screen 7 — Dashboard QR Code |
|:--:|
| ![Dashboard QR](docs/screenshots/07-dashboard-qr.jpg) |

---

## Web Dashboard Preview

<p align="center">
  <img src="docs/webapp/dashboard.png" alt="ATMOS Web Dashboard" width="700" />
</p>

> Frontend designed and built by [@oyon8](https://github.com/oyon8) — see the [ATMOS-Weather-Dashboard](https://github.com/oyon8/ATMOS-Weather-Dashboard) repository.

The dashboard sections:

- **Weather hero** — Large current-temperature display with weather condition, feels-like, wind, humidity, and precipitation.
- **Today's conditions** — UV index, barometric pressure, visibility, wind speed.
- **5-day forecast** — Compact row of daily forecasts with weather icons and temperature ranges.
- **IoT sensor cards** — Three cards for temperature, humidity, and air pressure received from the ESP32 via ThingSpeak.
- **Device status card** — Connection state, descriptive message, and the timestamp of the last received sensor reading.

---

## ThingSpeak Integration

**Why ThingSpeak?** ThingSpeak provides a simple REST API for the ESP32 to upload sensor data and for the web dashboard to retrieve it, acting as the communication bridge between the embedded device and the browser-based frontend.

### ESP32 → ThingSpeak (upload)

The ESP32 sends an HTTPS POST to `https://api.thingspeak.com/update` every **16 seconds** with:

| ThingSpeak Field | Data | Unit |
|:---:|------|:----:|
| Field 1 | Indoor temperature | °C |
| Field 2 | Indoor humidity | % |
| Field 3 | Atmospheric pressure | hPa |

Upload only occurs when:
- Wi-Fi is connected
- BME280 is detected and returning valid readings
- The ThingSpeak Write API key is configured in the firmware

### ThingSpeak → Web Dashboard (retrieval)

The dashboard fetches the latest ThingSpeak feed entry every **15 seconds** using:

```
GET https://api.thingspeak.com/channels/{channelId}/feeds/last.json?api_key={readKey}
```

### Device Status Detection

The dashboard determines whether the ESP32 is online using two checks:

1. **Timestamp freshness** — If the ThingSpeak entry's `created_at` timestamp is older than the configured timeout (default: **45 seconds**), the device is considered offline.
2. **Entry ID staleness** — If the `entry_id` has not changed within the timeout window, the device is considered inactive even if the timestamp appears recent.

When the device is offline, the dashboard displays "WAITING FOR DEVICE" with the last-received timestamp and a descriptive message.

---

## API Documentation

### Open-Meteo Weather API

The ESP32 and web dashboard independently query the Open-Meteo weather API.

**ESP32 request parameters:**

| Parameter | Value |
|-----------|-------|
| `current` | `temperature_2m`, `relative_humidity_2m`, `apparent_temperature`, `weather_code`, `wind_speed_10m` |
| `daily` | `weather_code`, `temperature_2m_max`, `temperature_2m_min`, `precipitation_probability_max`, `wind_speed_10m_max` |
| `hourly` | `temperature_2m`, `precipitation_probability`, `weather_code`, `wind_gusts_10m` |
| `forecast_days` | `2` |

**Web dashboard request parameters:**

| Parameter | Value |
|-----------|-------|
| `current` | `temperature_2m`, `relative_humidity_2m`, `apparent_temperature`, `is_day`, `precipitation`, `weather_code`, `pressure_msl`, `wind_speed_10m` |
| `daily` | `weather_code`, `temperature_2m_max`, `temperature_2m_min`, `precipitation_sum`, `uv_index_max` |
| `hourly` | `visibility` |
| `forecast_days` | `5` |

> Official documentation: [https://open-meteo.com/en/docs](https://open-meteo.com/en/docs)

### Open-Meteo Air Quality API

Fetched by the ESP32 only (not by the web dashboard).

| Parameter | Value |
|-----------|-------|
| `current` | `us_aqi`, `pm2_5`, `pm10`, `ozone` |
| `hourly` | `us_aqi`, `pm2_5`, `pm10` |
| `forecast_days` | `3` |

> Official documentation: [https://open-meteo.com/en/docs/air-quality-api](https://open-meteo.com/en/docs/air-quality-api)

### ThingSpeak API

| Operation | Endpoint | Used By |
|-----------|----------|---------|
| Upload sensor data | `POST https://api.thingspeak.com/update` | ESP32 firmware |
| Read latest feed | `GET https://api.thingspeak.com/channels/{id}/feeds/last.json` | Web dashboard |

> Official documentation: [https://www.mathworks.com/help/thingspeak/](https://www.mathworks.com/help/thingspeak/)

---

## Hardware Features

### RGB LED Temperature Indication

The RGB LED (common cathode, GPIOs 25/26/27) reflects the current indoor BME280 temperature:

| Color | Condition | Threshold |
|:-----:|-----------|:---------:|
| Blue | Cool | Below 25 °C |
| Green | Normal | 25 °C to below 30 °C |
| Red | Hot | 30 °C or above |

The LED turns off when the BME280 is not detected or returns invalid readings.

### Buzzer Alert

The passive buzzer (GPIO 18) activates when indoor temperature reaches **30 °C** (`HOT_TEMP`):

- **Tone frequency:** 2200 Hz (PWM via `ledcWriteTone`)
- **Beep duration:** 180 ms per pulse
- **Beep interval:** 700 ms between pulses
- **Behavior:** Beeps immediately upon crossing the threshold, then repeats every 700 ms as long as the temperature remains at or above 30 °C
- **Deactivation:** Stops immediately when temperature drops below 30 °C or the sensor becomes unavailable

### Boot Animation

On startup, the OLED displays a continuously animated loading screen with:
- A spinning sun icon with rotating rays
- A gently bobbing cloud
- Animated status text with trailing dots
- A rounded progress bar tracking initialization progress

The animation runs on a dedicated FreeRTOS task (Core 0) at ~14 FPS, independent of the main initialization sequence.

### Wi-Fi and Reconnection

- Initial connection attempt with a 15-second timeout during setup
- Non-blocking reconnection attempts every **15 seconds** in the main loop if the connection drops
- NTP clock synchronization on first connection using `pool.ntp.org`, `time.google.com`, and `time.cloudflare.com`
- Timezone: Asia/Dhaka (UTC+6)

---

## Installation Guide

### Prerequisites

- [Visual Studio Code](https://code.visualstudio.com/) (or another PlatformIO-compatible editor)
- [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode)
- USB driver for your ESP32 board (CP2102 or CH340, depending on board variant)

### Step-by-step setup

**1. Clone the repository**

```bash
git clone https://github.com/SilverCipherr/Atmos.git
cd Atmos
```

**2. Configure Wi-Fi credentials**

Open `src/main.cpp` and update the Wi-Fi settings in the **USER CONFIGURATION** section:

```cpp
const char *WIFI_SSID = "YOUR_WIFI_SSID";
const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

**3. Configure ThingSpeak**

Set your ThingSpeak Write API key:

```cpp
const char *THINGSPEAK_WRITE_API_KEY = "YOUR_WRITE_API_KEY";
```

Create a ThingSpeak channel with three fields:
- Field 1: Temperature (°C)
- Field 2: Humidity (%)
- Field 3: Pressure (hPa)

**4. Configure location**

Set your geographic coordinates and timezone:

```cpp
#define LATITUDE 23.8103
#define LONGITUDE 90.4125

const char *TIMEZONE = "Asia/Dhaka";
const char *POSIX_TIMEZONE = "<+06>-6";
```

**5. Connect the hardware**

Wire all components according to the [circuit diagram](#circuit-diagram). Ensure:
- OLED and BME280 share the I²C bus (GPIO 21 SDA, GPIO 22 SCL)
- RGB LED channels connect through 220 Ω resistors
- Button wires to GPIO 19 and GND (no external resistor needed)
- All components powered from the 3V3 rail

**6. Build and upload**

```bash
pio run --target upload
```

Or use the PlatformIO sidebar in VS Code: click **Upload** (→ icon).

**7. Open Serial Monitor**

```bash
pio device monitor --baud 115200
```

You should see:

```
==============================
ATMOS
==============================
OLED initialized.
I2C scan: 0x3C 0x76
BME280 initialized!
Connecting to WiFi...
WiFi connected!
Clock synchronized!
Weather updated!
Air quality updated!
ThingSpeak updated! Entry ID: ...
Setup completed!
```

### PlatformIO Configuration

The project uses `platformio.ini`:

```ini
[env:esp32dev]
platform = espressif32@6.9.0
board = esp32dev
framework = arduino
monitor_speed = 115200
upload_speed = 921600

lib_deps =
    bblanchon/ArduinoJson@^6.21.5
    adafruit/Adafruit BME280 Library@^2.2.4
    adafruit/Adafruit Unified Sensor@^1.1.14
    adafruit/Adafruit SSD1306@^2.5.13
    adafruit/Adafruit GFX Library@^1.11.11
    adafruit/Adafruit BusIO@^1.16.2
```

---

## Web Dashboard Deployment

The ATMOS web dashboard is deployed at **[atmos-azure-three.vercel.app](https://atmos-azure-three.vercel.app)**.

### Project structure

```
atmos-weather-dashboard/
├── index.html      Main HTML document
├── styles.css      Complete stylesheet (responsive, sidebar layout)
├── app.js          Weather fetching, ThingSpeak polling, navigation
├── config.js       ThingSpeak channel configuration
└── logo.png        ATMOS brand icon
```

### Configuration

All ThingSpeak settings are in `config.js`:

```js
window.ATMOS_CONFIG = {
  thingspeakChannelId: "YOUR_CHANNEL_ID",
  thingspeakReadApiKey: "YOUR_READ_API_KEY",   // only needed for private channels
  refreshIntervalMs: 15000,                     // sensor poll interval
  weatherRefreshIntervalMs: 150000,             // weather refresh interval (2.5 min)
  sensorTimeoutMs: 45000,                       // device offline threshold
};
```

### Adapting for a different ThingSpeak channel

1. Create a new ThingSpeak channel with Fields 1–3 as Temperature, Humidity, and Pressure.
2. Update `config.js` with your channel ID and (if the channel is private) the Read API key.
3. Update the ESP32 firmware with the corresponding Write API key.
4. Deploy the web files to Vercel (or any static hosting provider).

### Deployment to Vercel

1. Push the dashboard files to a GitHub repository.
2. Import the repository in [Vercel](https://vercel.com).
3. Vercel auto-detects the static site. No build command is needed.
4. The dashboard is live at the assigned Vercel URL.

> **Note:** The ThingSpeak Read API key in `config.js` is visible to anyone who views the page source. This is acceptable for read-only access to a public or semi-public channel. If you need the read key to remain private, implement a server-side proxy to fetch ThingSpeak data.

---

## Demo

<p align="center">
  <img src="docs/demo.gif" alt="ATMOS Demo" width="600" />
</p>

The demo shows the ESP32 booting with the animated loading screen, cycling through all seven OLED screens, RGB LED color changes in response to temperature, buzzer activation, ThingSpeak data upload, and the web dashboard receiving live indoor readings.

---

## Future Improvements

These features are **not currently implemented** but are realistic next steps:

- **MQTT protocol** — Replace ThingSpeak HTTP polling with MQTT for lower-latency bidirectional communication.
- **Historical data charts** — Add time-series graphs to the web dashboard for indoor sensor data trends.
- **Multi-room monitoring** — Support multiple BME280 nodes reporting to the same dashboard.
- **OTA firmware updates** — Enable over-the-air ESP32 firmware updates via Wi-Fi.
- **Battery operation** — Add deep-sleep power management for battery-powered deployment.
- **Enclosure design** — 3D-printable enclosure for the sensor station.
- **Air quality on dashboard** — Display air-quality data on the web dashboard (currently shown only on the ESP32 OLED).
- **Configuration portal** — Captive portal for Wi-Fi and ThingSpeak credential setup without recompiling firmware.
- **Data logging** — SD card or SPIFFS-based local data logging for offline operation.
- **Weather alerts on dashboard** — Bring the ESP32's forecast-based weather alert system to the web interface.

---

## Credits

### Contributors

| Contributor | Role | Repository |
|-------------|------|------------|
| [@oyon8](https://github.com/oyon8) | Web dashboard frontend design & development | [ATMOS-Weather-Dashboard](https://github.com/oyon8/ATMOS-Weather-Dashboard) |

### Libraries & Services

| Resource | Description |
|----------|-------------|
| [Open-Meteo](https://open-meteo.com/) | Free weather and air-quality APIs |
| [ThingSpeak](https://thingspeak.com/) | IoT cloud platform for sensor data |
| [PlatformIO](https://platformio.org/) | Build system and library manager |
| [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306) | OLED display driver library |
| [Adafruit BME280](https://github.com/adafruit/Adafruit_BME280_Library) | BME280 sensor library |
| [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) | Graphics primitives library |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | I²C/SPI abstraction library |
| [Adafruit Unified Sensor](https://github.com/adafruit/Adafruit_Sensor) | Sensor abstraction layer |
| [ArduinoJson](https://arduinojson.org/) | JSON parsing for API responses |
| [Vercel](https://vercel.com/) | Static site hosting for the web dashboard |

---

## License

This project is licensed under the **Apache License 2.0** — see the [LICENSE](LICENSE) file for details.

---

<p align="center">
  <b>ATMOS</b> — IoT Weather Monitoring System<br>
  <sub>ESP32 · BME280 · Open-Meteo · ThingSpeak · Vercel</sub>
</p>
