# JBD BMS ESP8266

ESP8266 firmware for monitoring and controlling JBD BMS (Battery Management System) via UART, with MQTT publishing and HTTP REST API.

## Features

- **BMS Monitoring**: Read voltage, current, cell voltages, temperature, charge %, cycle count
- **MQTT Publishing**: JSON-formatted data to `jbd_bms_stats` and `jbd_bms_detail` topics
- **HTTP REST API**:
  - `/config` - Configuration info (WiFi, MQTT, relay thresholds)
  - `/stats` - System statistics (RSSI, uptime)
  - `/detail` - Complete BMS data (voltage, cells, temps, etc.)
  - `/set_mosfet` - Control BMS charge/discharge MOSFETs
  - `/active_relay` - Manual relay control (optional)
- **OTA Updates**:
  - Push-based: Web interface via ElegantOTA (`/update`)
  - Pull-based: Automatic HTTP updates from remote server
- **Relay Control**: Optional automatic relay based on BMS conditions
- **LED Indicator**: Fast flashing when relay active, normal during operation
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

**Get device info:**
```bash
curl http://<device-ip>/
```

**Get configuration:**
```bash
curl http://<device-ip>/config
```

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

## MQTT Topics

### Publish Topics

| Topic | Description |
|-------|-------------|
| `jbd_bms_stats` | System stats: RSSI, uptime, version, MQTT status |
| `jbd_bms_detail` | BMS data: voltage, current, cells, temps, relay state |

**Example data from `jbd_bms_stats`:**
```bash
# cmd: mosquitto_sub -d -h <mqtt-server> -t 'jbd_bms_stats' -u "<user>" -P "<password>" -i jbd0003 -v

# data sample:
{"Rssi":-81,"Uptime":364612,"Version":"1.0.5","MqttOk":true}
```

**Example data from `jbd_bms_detail`:**
```bash
# cmd: mosquitto_sub -d -h <mqtt-server> -t 'jbd_bms_detail' -u "<user>" -P "<password>" -i jbd0003 -v

# data sample:
{"Voltage":53.71,"Current":-1.42,"DesignCapacity":130,"RemainingCapacity":124.04,"PercentCapacity":99,"CycleCount":233,"Probes":3,"Temps":[15.2,10.7,12.4],"Protect":"0","FET":"Charge,Discharge","Strings":16,"Cells":[3.405,3.319,3.333,3.327,3.374,3.324,3.329,3.339,3.34,3.405,3.356,3.321,3.384,3.401,3.414,3.319],"CellTotal":53.69,"CellMin":3.319,"CellMax":3.414,"CellDiff":0.095,"CellAvg":3.357,"Balance":"0000000000000000","RelayActive":false,"RelayReason":"","RelayTTL":0}
```


### Subscribe Topics

| Topic | Payload | Description |
|-------|---------|-------------|
| `jbd_bms_relay` | Duration in seconds (1-3600) | Activate relay for specified duration |

**Example - Activate relay via MQTT:**
```bash
mosquitto_pub -h <mqtt-server> -t 'jbd_bms_relay' -u "<user>" -P "<password>" -m "300"
```

## Hardware

- **Board**: ESP8266 D1 Mini
- **BMS**: JBD BMS AP21S001 (or compatible)
- **Connection**: UART at 9600 baud (RX=D2, TX=D1)
- **Optional**: Relay on D5 (GPIO14)

## Credits

- JBD BMS library forked from [@rahmaevao's JbdBms](https://github.com/rahmaevao/JbdBms)
- Base code inspired by [jbd-bms-mqtt](https://github.com/d4rken/jbd-bms-mqtt)
- Mock data in `mock/` captured with [sshoecraft/jbdtool](https://github.com/sshoecraft/jbdtool)

## Documentation

See [CLAUDE.md](CLAUDE.md) for detailed technical documentation.