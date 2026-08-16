readme_en = """# Soul of Fiona 🚗💨

**A living dashboard for your car — because a vehicle can be more than just metal.**

Soul of Fiona is a custom in-car dashboard system built around the **ESP32-P4** microchip and a 7" touch display. It transforms your vehicle into a living companion with a voice, memory, and a personality.

---

## 🌟 Overview

Fiona is a **Ford Focus** with a soul.  
This project is a complete vehicle telemetry, climate control, and multimedia system that:

- Reads real-time data from OBD-II via a custom **Gateway** on ESP32 (TCP streams)
- Displays a futuristic neon dashboard with a speedometer, tachometer, fuel level, and vital stats
- Provides manual and automatic **climate control** (temperature, fan speed, air distribution flaps)
- Features **event-driven voice feedback** (audio tracks and synthesized speech)
- Includes a **Wi-Fi manager** with internet mode, NTP time sync, and a built-in FTP server
- Tracks **trips and driving statistics** (fuel consumption, distance, average speed)
- Displays **animated character states** reflecting current driving dynamics: green (normal), yellow (city), cyan (highway), red (alarm)

---

## 🛠️ Hardware Specifications

| Component | Description |
|-----------|-------------|
| **Main Board** | `JC1060P470C` – ESP32-P4 with 7" MIPI-DSI touch display (1024×600) |
| **Gateway** | ESP32-C6 with OBD-II interface, Wi-Fi AP, and dedicated TCP servers |
| **Actuators** | Climate control module (fan, servos, sensors), optional Arduino/ESP8266 slaves |
| **Audio** | ES8311 codec + NS4150B power amplifier |
| **Storage** | MicroSD card slot for audio assets, configurations, and system logs |
| **RTC** | RX8025 real-time clock for persistent timekeeping |

---

## 📡 Communication Architecture

The dashboard connects to the vehicle **Gateway** via Wi-Fi:

| Port | Protocol | Purpose |
|------|----------|---------|
| **5555** | TCP stream | Real-time OBD data stream (`0xAA` packets, 20 Hz refresh rate) |
| **5557** | TCP commands | Control commands and module subscription requests (`0xBB` packets) |
| **5558** | TCP telemetry | Incoming data from subscribed modules (`0xAD` packets: climate, cooling, GPS) |

The gateway aggregates telemetry from the OBD-II bus, climate sensors, and peripheral modules, streaming unified data directly to the dashboard display.

---

## ✨ Features

### 1. Neon Dashboard Interface
- Dual dynamic color arcs (Speed / RPM) with flying LED animations
- Digital speedometer, tachometer, and fuel gauge
- Real-time coolant temperature and battery voltage monitoring
- Instantaneous fuel consumption readout (L/h and L/100 km)
- Odometer and daily trip metrics
- Dual side panels for engine cycles, trip details, and climate status

### 2. Climate Control Management
- Target temperature adjustment (15–25 °C)
- Manual and automatic fan speed control
- Air distribution and mixing flap positioning
- Recirculation and fresh air intake controls
- Automatic climate modes with presets (Comfort, Defrost, Ventilation)

### 3. Voice & Sound System
- Event-driven audio notifications (MP3 playback from MicroSD)
- Critical system alarms take priority over standard notifications
- Interactive volume control arc accessed via avatar tap with auto-hide
- Volume level persistence saved directly to NVS

### 4. Wi-Fi & Internet Connectivity
- Manual Internet mode toggle via status bar icon
- Automatic fallback to Gateway AP connection
- NTP time synchronization
- On-board FTP server for remote file management
- Live connectivity status on the primary display

### 5. Trip Analytics & Logging
- Automatic trip initialization and engine cycle detection via RPM threshold
- Forced manual trip mode
- Engine run cycle tracking
- GPS-free average and maximum speed calculation
- Real-time fuel consumption estimation using Gateway MAF telemetry

### 6. Visual Companion Indicators
- Dynamic avatar animations reflecting driving style and system status
- Automatic highway mode visual overlay at elevated speeds
- Adaptive colored glow shadows on speedometer and tachometer arcs
- Four-segment system connectivity status indicator

---

## 📁 Project Structure


```

dashboard/
├── main/
│   ├── main.c                 # System entry point, GUI tasks, Wi-Fi initialization
│   └── CMakeLists.txt
├── components/
│   ├── car_data/              # Thread-safe central data store (mutex-protected)
│   ├── stream_receiver/       # TCP stream client (Ports 5555/5557/5558)
│   ├── trip_manager/          # Trip logging and engine cycle state machine
│   ├── drive_mode_detector/   # Driving dynamic analysis engine
│   ├── climate_pullup_panel/  # Climate control UI layer
│   ├── fuel_pullup_panel/     # Fuel monitoring UI layer
│   ├── sound_player/          # Audio playback pipeline (I2S + hardware codec)
│   ├── event_sound/           # Event-to-audio mapping engine
│   ├── wifi_manager/          # Wi-Fi stack connection manager
│   ├── ntp_sync/              # NTP client implementation
│   ├── ftp_server/            # Lightweight onboard FTP server
│   ├── rtc_driver/            # Hardware driver for RX8025 RTC
│   ├── brightness_controller/ # Automatic display brightness control via ADC
│   ├── view_model/            # Dashboard ViewModel abstraction layer
│   └── gui/                   # LVGL assets, fonts, layouts, and rendering logic
└── README.md

```

---

## 🚀 Getting Started

### Prerequisites
- **ESP-IDF v5.4+**
- **LVGL v9.2**
- **SquareLine Studio** (optional, for asset modifications)

### Building & Flashing
```bash
idf.py build
idf.py flash monitor

```

The dashboard will automatically search for and connect to the default Gateway AP (SSID: `Gateway`, Password: `Ford-Fiona`). Wireless credentials can be configured in `CarData.c` or edited via the config file on the MicroSD card.

---

## 🧪 Testing

You can run the system using a software gateway emulator to simulate OBD packets or connect directly to a live vehicle equipped with the Gateway hardware module.

### Audio Setup

Store `.mp3` audio files on the MicroSD card under the `/sdcard/SOUNDS/` directory:

* `BOOT.WAV` – System startup chime
* `01.MP3`…`99.MP3` – Event notification tracks

---

## ⚠️ Known Issues & Technical Notes

* Data packet dropouts under heavy bus loads are mitigated using the dedicated subscription port (5558).
* The drive mode detection algorithm uses strict thresholds; parameter adjustments may be required depending on urban driving conditions.
* Deprecated legacy components (such as standalone GPS parsers) remain in the tree for potential future integration.

---

## 🤝 Contributing

Contributions, bug reports, and feature requests are welcome. Feel free to open an issue or submit a pull request.

---

## 📜 License

Distributed under the MIT License. See [LICENSE](LICENSE) for more details.

---

## 💖 Acknowledgements

* SquareLine Studio for the UI designer framework
* Espressif Systems for ESP-IDF and board support packages
* LVGL ecosystem for the embedded graphics library
* Open-source automotive telemetry communities

---

**Drive with soul. 🚗❤️**
"""

