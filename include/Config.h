#ifndef CONFIG_H
#define CONFIG_H

#define VERSION "1.0.1"

#define WIFI_SSID "[WIFI_SSID]"
#define WIFI_PW "[WIFI_PASSWORD]"
#define MQTT_SERVER "[MQTT_SERVER_IP]"
#define MQTT_SERVER_IP "[MQTT_SERVER_IP]"
#define MQTT_USER "[MQTT_USER]"
#define MQTT_PASSWORD "[MQTT_PASSWORD]"
#define OTA_PASSWORD "[OTA_PASSWORD]"  // Optional: Leave empty for no password protection

// Relay Control Configuration
#define RELAY_ENABLED true            // Set to false to disable relay control
#define RELAY_PIN D5                  // GPIO14 (D5) - Change to your relay GPIO pin
#define RELAY_ACTIVE_HIGH true        // true if relay triggers on HIGH, false for LOW

// Relay trigger thresholds (relay activates if ANY condition is met)
#define RELAY_CURRENT_THRESHOLD -50.0      // Current < -50A (discharge)
#define RELAY_CELL_LOW_THRESHOLD 2.7       // Cell voltage < 2.7V
#define RELAY_VOLTAGE_THRESHOLD 46.0       // Pack voltage < 46V
#define RELAY_CHARGE_THRESHOLD 8.0        // Charge < 10%

// Mock Mode Configuration (for testing without physical BMS)
#define BMS_MOCK_MODE 1                    // Set to 1 to use mock data, 0 for real serial

// HTTP Update Configuration (ESP8266httpUpdate - pull-based OTA)
#define HTTP_UPDATE_ENABLED true           // Set to false to disable HTTP update feature
#define HTTP_UPDATE_URL "http://[OTA_SERVER]/jbd-esp8266/firmware.bin"                 // URL to firmware.bin (e.g., "http://server/firmware.bin")

#endif
