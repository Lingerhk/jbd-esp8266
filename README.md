# JBD BMS ESP8266

ESP8266 firmware for monitoring and controlling JBD BMS (Battery Management System) via UART, with MQTT publishing and HTTP REST API.

## Features

- **BMS Monitoring**: Read voltage, current, cell voltages, temperature, charge %, cycle count
- **MQTT Publishing**: JSON-formatted data to `jbd_bms_stats` and `jbd_bms_detail` topics
- **HTTP REST API**:
  - `/stats` - System statistics (RSSI, uptime)
  - `/detail` - Complete BMS data (voltage, cells, temps, etc.)
  - `/set_mosfet` - Control BMS charge/discharge MOSFETs
  - `/active_relay` - Manual relay control (optional)
- **OTA Updates**: Wireless firmware updates via ElegantOTA
- **Relay Control**: Optional automatic relay based on BMS conditions
- **Mock Mode**: Test without physical BMS hardware

## Quick Start

1. **Install PlatformIO**
   ```bash
   pip install platformio
   ```

2. **Configure**
   ```bash
   cp Config.h.sample include/Config.h
   # Edit include/Config.h with your WiFi/MQTT credentials
   ```

3. **Build & Upload**
   ```bash
   pio run -t build
   pio run -t upload
   pio run -t monitor  # View serial output
   ```

4. **Access**
   - OTA Updates: `http://<device-ip>/update`
   - API: `http://<device-ip>/detail`

## API Examples

**Get BMS data:**
```bash
curl http://<device-ip>/detail
```

**Control BMS output (enable both MOSFETs):**
```bash
curl "http://<device-ip>/set_mosfet?charge=1&discharge=1"
```

**Disable battery output:**
```bash
curl "http://<device-ip>/set_mosfet?charge=0&discharge=0"
```

**Activate relay for 5 minutes:**
```bash
curl "http://<device-ip>/active_relay?duration=300"
```

**Mock Mode Configuration**
```bash
# Edit in platformio.ini
build_flags =
   -D BMS_MOCK_MODE=0
```

## Hardware

- **Board**: ESP8266 D1 Mini
- **BMS**: JBD BMS AP21S001 (or compatible)
- **Connection**: UART at 9600 baud (RX=D2, TX=D1)
- **Optional**: Relay on D5 (GPIO14)

## Credits

- JBD BMS library forked from [@rahmaevao's JbdBms](https://github.com/rahmaevao/JbdBms)
- Base code inspired by [jbd-bms-mqtt](https://github.com/d4rken/jbd-bms-mqtt)

## Documentation

See [CLAUDE.md](CLAUDE.md) for detailed technical documentation.