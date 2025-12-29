#ifndef CONFIG_H
#define CONFIG_H

#define VERSION "1.0.1"

#define WIFI_SSID "CokeZero"
#define WIFI_PW "zlczq666666"
#define MQTT_SERVER "119.29.250.173"
#define MQTT_SERVER_IP "119.29.250.173"
#define MQTT_USER "jbd"
#define MQTT_PASSWORD "67dw1kf"
#define OTA_PASSWORD ""  // Optional: Leave empty for no password protection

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
#define HTTP_UPDATE_URL "http://119.29.250.173/esp8266/firmware.bin"                 // URL to firmware.bin (e.g., "http://server/firmware.bin")

#endif
