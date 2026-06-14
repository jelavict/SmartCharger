# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Arduino sketch for an ESP32-based BLE client that reads battery percentage and temperature from a BLE peripheral (Battery Service `0000180f`, Thermal/Environmental Sensing Service `0000181a`), runs charging/fan logic, and sends commands to a "MobileStandCooler" device over ESP-NOW. Status is displayed on an SSD1306 128x64 OLED (I2C) via the U8G2 library.

## Project Structure

A flat Arduino sketch folder (no subdirectories). Files are concatenated alphabetically by the Arduino build system.

| File | Purpose |
|---|---|
| `SmartCharger.ino` | Entry point — `setup()` and `loop()`. Main BLE client for battery + thermal services from phone. |
| `CoolerControl.ino` | ESP-NOW communication + charging/fan logic (`processLogic()`). Sends commands to MobileStandCooler. |
| `display.ino` | SSD1306 OLED rendering — battery %, thermal dots, F/C status boxes, connection status. |

### Key Architecture

- **BLE scanning** in `SmartCharger.ino` — matches standard Battery Service on phone.
- **Control logic** in `CoolerControl.ino` — `processLogic()` runs the same fan/charging decision tree that was previously in MobileStandCooler/logic.ino. Sends `CMD_FAN_ON/OFF` and `CMD_CHARGER_ON/OFF` via ESP-NOW broadcast.
- **Button handling** — MobileStandCooler's physical button sends `MSG_BUTTON_PRESSED` via ESP-NOW; SmartCharger receives it and starts a charging cycle.
- **Display** in `display.ino` — `setupDisplay()` renders battery %, thermal status dots, commanded F/C boxes, and connection status.

### ESP-NOW Protocol

| Direction | Command | Value |
|---|---|---|
| SmartCharger → Cooler | `CMD_FAN_ON` | 0x01 |
| SmartCharger → Cooler | `CMD_FAN_OFF` | 0x02 |
| SmartCharger → Cooler | `CMD_CHARGER_ON` | 0x03 |
| SmartCharger → Cooler | `CMD_CHARGER_OFF` | 0x04 |
| Cooler → SmartCharger | `MSG_BUTTON_PRESSED` | 0x10 |

Both devices use ESP-NOW broadcast (`0xFF:FF:FF:FF:FF:FF`). Packet is a single byte: `{ uint8_t command }`.

### Data Flow

```
loop() ──> connectToServer()         (BLE connect to phone)
       ──> pRemoteCharacteristic->readValue()  (battery %)
       ──> pThermalCharacteristic->readValue() (thermal value)
       ──> processLogic(battery, thermal)      (decision tree)
       ──> sendCoolerCommands()                (ESP-NOW to MobileStandCooler)
       ──> setupDisplay(...)                   (OLED render)
```

## Building & Flashing

**Board:** ESP32 (generic) using `esp32:esp32` core (Espressif).
**Partition scheme:** `no_ota` (2MB APP / 2MB SPIFFS) — required because BLE + WiFi + U8g2 exceed the default 1.2MB app partition.

### Prerequisites

```
arduino-cli core install esp32:esp32
```

Required libraries:
- `BLE` (ESP32 BLE library)
- `U8g2` (OLED driver)
- `Wire` (I2C)
- `WiFi` (ESP-NOW transport)

### Build

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32:PartitionScheme=no_ota" .
```

### Upload

```bash
arduino-cli upload --fqbn "esp32:esp32:esp32:PartitionScheme=no_ota" -p /dev/ttyUSB0 .
```

### Monitor

```bash
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

## Hardware

- **MCU:** ESP32 (any variant with BLE)
- **Display:** SSD1306 128x64 OLED, I2C (address 0x3C typical), driven via U8G2 library
- **BLE:** Standard Battery Service + Environmental Sensing Service (phone side)
- **ESP-NOW:** Broadcast to MobileStandCooler (both devices must be on the same WiFi channel)
- **Serial:** 115200 baud
