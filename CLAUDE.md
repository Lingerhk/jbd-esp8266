# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

ESP8266-based firmware that reads data from a JBD BMS (Battery Management System) via UART and publishes it to an MQTT broker. Built with PlatformIO for the D1 Mini board.

## Build and Development Commands

### PlatformIO Commands
- `pio run` - Build the project
- `pio run -t upload` - Upload firmware to the device (via USB)
- `pio run -t upload --upload-port /dev/cu.usbserial-10` - Upload to specific serial port
- `pio run -t monitor` - Open serial monitor (74880 baud)
- `pio run -t clean` - Clean build files

### Build Information
Latest successful build statistics (with async mode and HTTP APIs):
- **Platform**: Espressif 8266 (4.2.1)
- **Board**: WeMos D1 R2 and mini (D1 Mini)
- **Firmware Size**: 359,365 bytes (34.4% of 1,044,464 bytes flash)
- **RAM Usage**: 33,948 bytes (41.4% of 81,920 bytes)
- **Upload Speed**: 1,000,000 baud
- **Binary Location**: `.pio/build/d1_mini/firmware.bin`
- **Build Flags**: `ELEGANTOTA_USE_ASYNC_WEBSERVER=1`

### Dependencies
- `paulstoffregen/OneWire@^2.3.6` - OneWire communication protocol
- `adafruit/Adafruit BusIO@^1.9.8` - I2C/SPI abstraction layer
- `knolleary/PubSubClient@^2.8` - MQTT client
- `ayushsharma82/ElegantOTA@^3.1.5` - Over-the-air update functionality
- `ESPAsyncWebServer@^3.9.3` - Async HTTP web server (auto-installed)
- `ESPAsyncTCP@^2.0.0` - Async TCP library for ESP8266 (auto-installed)

### Configuration Setup
Before building, copy `Config.h.sample` to `Config.h` and fill in:

**Network & MQTT:**
- `WIFI_SSID` - WiFi network name
- `WIFI_PW` - WiFi password
- `MQTT_SERVER` - MQTT broker hostname
- `MQTT_SERVER_IP` - MQTT broker IP (fallback if DNS fails)
- `MQTT_USER` - MQTT username
- `MQTT_PASSWORD` - MQTT password
- `OTA_PASSWORD` - Optional password for OTA updates (leave empty to disable password protection)

**Relay Control (Optional):**
- `RELAY_ENABLED` - Set to `true` to enable relay control, `false` to disable
- `RELAY_PIN` - GPIO pin for relay control (default: D5/GPIO14)
- `RELAY_ACTIVE_HIGH` - Set to `true` if relay triggers on HIGH, `false` for LOW
- `RELAY_CURRENT_THRESHOLD` - Trigger relay if current < threshold (e.g., -50.0A for discharge)
- `RELAY_CELL_LOW_THRESHOLD` - Trigger relay if cell voltage < threshold (e.g., 2800mV)
- `RELAY_VOLTAGE_THRESHOLD` - Trigger relay if pack voltage < threshold (e.g., 48V)
- `RELAY_CHARGE_THRESHOLD` - Trigger relay if charge percentage < threshold (e.g., 10%)

**Testing:**
- `BMS_MOCK_MODE` - Set to `1` to use mock BMS data, `0` for real serial communication

**HTTP Update (Pull-based OTA):**
- `HTTP_UPDATE_ENABLED` - Set to `true` to enable HTTP update feature, `false` to disable
- `HTTP_UPDATE_URL` - URL to firmware.bin file (e.g., `http://server/firmware.bin`)

Note: `Config.h` is gitignored to prevent credential leaks.

## Architecture

### Hardware Communication
- **BMS Connection**: UART communication at 9600 baud via SoftwareSerial (RX=D2, TX=D1)
- **Protocol**: Custom JBD protocol (modified semi-Modbus) with CRC16 checksums
- **Message Format**: Fixed 45-byte responses with specific command codes (0x03 for basic data, 0x04 for cell data)

### Main Loop Flow
1. **WiFi Connection**: Attempts connection with retry logic (max 10 attempts), hostname set to "JBD-ESP8266"
2. **MQTT Connection**: Connects to broker with DNS fallback to IP if DNS fails after 2 retries
3. **Data Collection**: Two separate read operations with retry logic (max 4 attempts each):
   - `readBmsData()`: Voltage, current, charge %, protection state, cycle count, temperatures
   - `readPackData()`: Individual cell voltages, cell statistics (low/high/avg/diff)
4. **Relay Control** (if enabled): Check BMS conditions and update relay state with TTL tracking
5. **Publishing**: Publishes to MQTT topics `jbd_bms_stats` and `jbd_bms_detail` as JSON
6. **Web Server**: ESPAsyncWebServer handles HTTP API requests and OTA updates (non-blocking)
7. **Delay**: 3-second sleep between cycles

### OTA Updates
The firmware supports two OTA update methods:

#### ElegantOTA (Push-based - Web Interface)
- **Web Interface**: Access at `http://<device-ip>/update`
- **Authentication**: Optional password protection (username: "admin", password: set via `OTA_PASSWORD` in Config.h)
- **Root Page**: Simple status page at `http://<device-ip>/` shows "JBD BMS ESP8266 - OTA Ready"
- **Library**: Uses [ElegantOTA](https://github.com/ayushsharma82/ElegantOTA) v3.1.7+ in async mode
- **Web Server**: ESPAsyncWebServer for non-blocking HTTP handling
- **Security**: Enable password protection by setting `OTA_PASSWORD` in Config.h
- **Process**: Upload .bin file from PlatformIO build output (`.pio/build/d1_mini/firmware.bin`)
- **Async Mode Benefits**: Non-blocking web server allows OTA updates without interrupting BMS data collection

#### ESP8266httpUpdate (Pull-based - Remote Server)
The firmware also supports pull-based OTA updates where the device fetches firmware from an HTTP server:
- **Library**: Uses built-in [ESP8266httpUpdate](https://arduino-esp8266.readthedocs.io/en/latest/ota_updates/readme.html#http-server)
- **Use Case**: Remote fleet updates, automated deployments, centralized firmware management
- **Configuration**: Set `HTTP_UPDATE_URL` in Config.h to the firmware binary URL
- **Automatic Check**: Checks for updates every loop cycle when WiFi is connected
- **Version Comparison**: Passes current `VERSION` to server; server can return 304 if no update needed
- **LED Indicator**: LED blinks during update download
- **Auto-reboot**: Device automatically reboots after successful update

#### Firmware Release to Remote Server
To publish a new firmware version for pull-based OTA updates:

**Server Details:**
- **Host**: `s0nnet@192.168.8.95`
- **Web Root**: `/usr/share/nginx/web/jbd-esp8266/`
- **Nginx Config**: `/etc/nginx/conf.d/http.conf`

**Release Steps:**
1. Build the firmware:
   ```bash
   pio run
   ```

2. Copy firmware to server:
   ```bash
   scp .pio/build/d1_mini/firmware.bin s0nnet@192.168.8.95:/tmp/
   ```

3. Deploy firmware on server:
   ```bash
   ssh s0nnet@192.168.8.95 "sudo cp /tmp/firmware.bin /usr/share/nginx/web/jbd-esp8266/firmware.bin"
   ```

4. Calculate MD5 hash:
   ```bash
   ssh s0nnet@192.168.8.95 "md5sum /usr/share/nginx/web/jbd-esp8266/firmware.bin"
   ```

5. Update nginx config (`/etc/nginx/conf.d/http.conf`):
   - Update `$latest_version` to match the new `VERSION` in Config.h
   - Update `$firmware_md5` with the MD5 hash from step 4
   ```bash
   # Replace VERSION and MD5 with actual values
   ssh s0nnet@192.168.8.95 "sudo sed -i 's/\$latest_version \"[^\"]*\"/\$latest_version \"1.0.4\"/' /etc/nginx/conf.d/http.conf"
   ssh s0nnet@192.168.8.95 "sudo sed -i 's/\$firmware_md5 \"[^\"]*\"/\$firmware_md5 \"NEW_MD5_HASH\"/' /etc/nginx/conf.d/http.conf"
   ```

6. Reload nginx:
   ```bash
   ssh s0nnet@192.168.8.95 "sudo nginx -s reload"
   ```

**Nginx Configuration Reference** (`/etc/nginx/conf.d/http.conf`):
```nginx
server {
    listen       80;
    server_name 119.29.250.173;

    root /usr/share/nginx/web;

    location /jbd-esp8266/firmware.bin {
        auth_basic "Firmware Download";
        auth_basic_user_file /etc/nginx/.htpasswd;

        # OTA enable/disable switch
        set $ota_enabled "on";
        if ($ota_enabled = "off") {
            return 503 "OTA service temporarily disabled";
        }

        # Current latest version (UPDATE THIS)
        set $latest_version "1.0.3";
        set $firmware_md5 "f0abd8bb6eb5e01a7a1db3caa325c0e1";

        # Return 304 if device already has latest version
        if ($http_x_esp8266_version = $latest_version) {
            return 304 "No Available version update";
        }

        add_header x-MD5 $firmware_md5;
        try_files $uri =404;
    }
}
```

### HTTP API Endpoints
The firmware provides REST API endpoints for monitoring and control:

#### Status & Monitoring
- **GET `/`** - Root status page showing version, build date/time
- **GET `/config`** - Configuration info JSON
  ```json
  {
    "wifi_ssid": "MyNetwork",
    "wifi_ip": "192.168.1.100",
    "wifi_mac": "AA:BB:CC:DD:EE:FF",
    "mqtt_server": "mqtt.example.com",
    "ota_auth": true,
    "relay_enabled": true,
    "relay_active": false,
    "relay_current_threshold": -50.0,
    "relay_cell_low_threshold": 2.7,
    "relay_voltage_threshold": 46.0,
    "relay_charge_threshold": 8.0,
    "http_update_enabled": true,
    "http_update_url": "http://server/firmware.bin"
  }
  ```
- **GET `/stats`** - System statistics JSON (RSSI, uptime, version)
  ```json
  {"Rssi": -45, "Uptime": 123456, "Version": "1.0.0", "MqttOk": true}
  ```
- **GET `/detail`** - Detailed BMS data JSON (voltage, current, cells, temperatures, FET status, relay state, etc.)
  ```json
  {
    "Version": "1.0.0",
    "Voltage": 51.2,
    "Current": -12.5,
    "DesignCapacity": 100.0,
    "RemainingCapacity": 85.5,
    "PercentCapacity": 85.5,
    "CycleCount": 42,
    "Probes": 3,
    "Temps": [25.5, 24.8, 25.1],
    "Protect": "0",
    "FET": "Charge,Discharge",
    "Strings": 16,
    "Cells": [3.2, 3.21, ...],
    "CellTotal": 51.2,
    "CellMin": 3.19,
    "CellMax": 3.22,
    "CellDiff": 0.03,
    "CellAvg": 3.2,
    "Balance": "0000000000000000",
    "RelayActive": true,
    "RelayReason": "apicall_action",
    "RelayTTL": 245
  }
  ```

#### Relay Control (if `RELAY_ENABLED`)
- **GET `/active_relay?duration=<seconds>`** - Activate relay for specified duration
  - **Parameter**: `duration` (1-3600 seconds)
  - **Response**: `{"success":true,"duration":300,"reason":"apicall_action"}`
  - **Behavior**: Sets relay reason to "apicall_action", preventing automatic BMS condition checks from overriding until TTL expires
  - **Auto-resume**: After duration expires, relay reason clears and automatic BMS monitoring resumes

#### BMS MOSFET Control
- **GET `/set_mosfet?charge=<0|1>&discharge=<0|1>`** - Control BMS charge/discharge MOSFETs
  - **Parameters**:
    - `charge` - 0/1/false/true/off/on (optional, keeps current state if omitted)
    - `discharge` - 0/1/false/true/off/on (optional, keeps current state if omitted)
  - **Examples**:
    - `?charge=1&discharge=1` - Enable both MOSFETs (battery output ON)
    - `?charge=0&discharge=0` - Disable both MOSFETs (battery output OFF)
    - `?charge=1&discharge=0` - Allow charging only
    - `?discharge=0` - Disable discharge, keep charge state unchanged
  - **Response**: `{"success":true,"charge":true,"discharge":false}`
  - **Protocol**: Uses JBD BMS command 0xE1 with FET commands:
    - 0x00: Both MOSFETs ON
    - 0x01: Charge OFF, Discharge ON
    - 0x02: Discharge OFF, Charge ON
    - 0x03: Both MOSFETs OFF

### Relay Control System
Automatic relay control with Time-To-Live (TTL) mechanism:

**Features:**
- **Automatic Triggering**: Relay activates when ANY condition is met:
  - Current below threshold (default: < -50A discharge)
  - Cell voltage below threshold (default: < 2800mV)
  - Pack voltage below threshold (default: < 48V)
  - Charge percentage below threshold (default: < 10%)
- **TTL Extension**: Each trigger extends relay on-time by 120 seconds (configurable via `RELAY_EXTEND_MS`)
- **API Override Protection**: Manual API activations (via `/active_relay`) prevent automatic condition checks until TTL expires
- **Reason Tracking**: Global `relayReason` variable tracks activation source:
  - `"apicall_action"` - Manual API activation
  - `"current_low"` - Low current condition
  - `"cell_voltage_low"` - Low cell voltage
  - `"voltage_low"` - Low pack voltage
  - `"charge_low"` - Low charge percentage
- **State Persistence**: Relay state, reason, and TTL included in MQTT/HTTP JSON responses

### JbdBms Library (`lib/JbdBms/`)
Forked from rahmaevao's library, modified for JBD BMS AP21S001 model:
- **Response Length**: `BMS_LEN_RESPONCE` = 45 bytes (model-specific)
- **Key Modifications**: Adjusted message parsing for AP21S001 data format
- **Data Retrieval**: Request/response pattern with checksum validation
- **Protection States**: Bitmask flags for various BMS protection conditions (overvoltage, undervoltage, over-temperature, etc.)

**Enhanced Features:**
- **`setMosfetControl(bool chargeOn, bool dischargeOn)`** - Control BMS charge/discharge MOSFETs
  - Sends JBD command 0xE1 to enable/disable MOSFETs
  - Uses single FET_CMD byte (0x00-0x03) per protocol specification
  - Returns `true` if command sent successfully
  - Includes 100ms delay for BMS processing

- **`sendReqRawMessage(uint8_t* message, uint8_t length)`** - Send arbitrary raw messages to BMS
  - Low-level method for custom BMS commands
  - Validates input parameters (null check, length check)
  - Returns `true` if all bytes written successfully
  - Useful for debugging or advanced BMS features

**Protocol Reference:**
- JBD Protocol Documentation: https://github.com/syssi/esphome-jbd-bms/blob/main/docs/Jiabaida.communication.protocol.pdf
- Read Commands: 0x03 (basic data), 0x04 (cell data)
- Write Commands: 0xE1 (MOSFET control), and others via `sendReqRawMessage()`

### MQTT Topic Structure
The firmware publishes JSON-formatted messages to two main topics:

**`jbd_bms_stats`** - System statistics (published every cycle):
```json
{
  "Rssi": -45,
  "Uptime": 123456,
  "Version": "1.0.0"
}
```

**`jbd_bms_detail`** - Complete BMS data (published every cycle):
```json
{
  "Version": "1.0.0",
  "Voltage": 51.2,
  "Current": -12.5,
  "DesignCapacity": 100.0,
  "RemainingCapacity": 85.5,
  "PercentCapacity": 85.5,
  "CycleCount": 42,
  "Probes": 3,
  "Temps": [25.5, 24.8, 25.1],
  "Protect": "0",
  "FET": "Charge,Discharge",
  "Strings": 16,
  "Cells": [3.2, 3.21, 3.2, ...],
  "CellTotal": 51.2,
  "CellMin": 3.19,
  "CellMax": 3.22,
  "CellDiff": 0.03,
  "CellAvg": 3.2,
  "Balance": "0000000000000000",
  "RelayActive": true,
  "RelayReason": "apicall_action",
  "RelayTTL": 245
}
```

**Note:** Relay-related fields (`RelayActive`, `RelayReason`, `RelayTTL`) only appear when `RELAY_ENABLED` is true.

### Retry and Error Handling
- **BMS Communication**: Both `readBmsData()` and `readPackData()` retry up to 4 times with 300ms delays between attempts
- **MQTT Connection**: Falls back from hostname to IP address after 3 failed DNS attempts
- **WiFi Connection**: Retries up to 10 times before giving up
- **Serial Timeout**: 100ms timeout for BMS UART responses

### LED Indicator
- Blinks during WiFi/MQTT connection (0.6s interval via Ticker)
- Solid LOW during data collection
- HIGH during sleep period
- **Relay Active**: Fast flashing (0.2s interval) when relay is active (overrides normal behavior)

## Important Technical Details

### Temperature Conversion
BMS returns temperature in deciKelvin (K * 10), converted to Celsius: `((raw_value - 2731) / 10.0)`

### Current Representation
Current is stored as signed int16 and multiplied by 10 (unit: mA). Negative values indicate discharge, positive indicate charge.

### Cell Voltage Resolution
All cell voltages are in millivolts (mV) as uint16 values.
