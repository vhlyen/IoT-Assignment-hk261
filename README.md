# IoT Room Monitor and Fan Control

A course project for monitoring room temperature and controlling a fan with two ESP32-S3 YoloUNO boards and CoreIOT.

## System Overview

- **Board A** reads temperature and humidity from a DHT20 sensor, displays readings on an LCD, and sends telemetry to CoreIOT over MQTT.
- **Board B** controls the fan through CoreIOT RPC and a local web page. It also receives Board A readings over ESP-NOW and supports Manual and Auto modes.
- **CoreIOT** provides the dashboard, telemetry storage, alarms, and notifications.

In Auto mode, Board B turns the fan on at 32 °C or above, off at 30 °C or below, and keeps its previous state between those thresholds. Invalid or stale readings turn the fan off.

## Features

- MQTT telemetry and remote fan control
- ESP-NOW communication and automatic fan control
- Local web interface on Board B
- CoreIOT alarm scripts for high temperature
- MQTT firmware update support on Board B
- Optional Modbus RTU over RS485 input on Board A

The firmware and local logic are included in this repository. CoreIOT dashboards, RuleChains, notifications, and OTA packages require configuration on the class server. Modbus requires a compatible sensor and its datasheet. Build or logic checks do not replace testing with the actual boards and server.

## Quick Start

1. Install VS Code with PlatformIO, or install PlatformIO Core.
2. Open `Board_A_PlatformIO` or `Board_B_PlatformIO` as a separate project.
3. Copy the board's `include/*_secrets.example.h` to the corresponding local `*_secrets.h` and enter the required local settings. The private files are ignored by Git.
4. Build and upload the selected environment. Use the serial monitor at 115200 baud.

Example builds:

```sh
cd Board_A_PlatformIO
pio run -e yolo_uno
```

```sh
cd Board_B_PlatformIO
pio run -e yolo_uno
```

Board A environments: `yolo_uno` (DHT20), `yolo_uno_test` (fixed sample), `yolo_uno_sequence` (test sequence), and `yolo_uno_modbus` (RS485).

Board B environments: `yolo_uno` (normal operation), `yolo_uno_fan_test` (fan check), `yolo_uno_led_test` (external LED), and `yolo_uno_ota_v110` (build OTA demo firmware; do not USB-upload this version for an OTA demonstration).

## Documentation

- [Board A guide](Board_A_PlatformIO/README.md)
- [Board B guide](Board_B_PlatformIO/README.md)
- [CoreIOT setup and dashboard](coreiot/README.md)
- [Wiring](docs/WIRING.md)
- [Test checklist](docs/TEST_CHECKLIST.md)
- [Build and logic check results](TEST_RESULTS.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Code guide](docs/CODE_GUIDE.md)

Run local checks from the repository root:

```sh
python3 tools/run_checks.py
```

To also build all PlatformIO environments:

```sh
python3 tools/run_checks.py --build
```

These commands do not upload firmware or verify physical hardware/CoreIOT behavior. Record real test results and evidence in `docs/TEST_CHECKLIST.md`.
