#ifndef CONFIG_H
#define CONFIG_H

#define VERSION "1.0.0"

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
#define RELAY_CELL_LOW_THRESHOLD 2800.0    // Cell voltage < 2800mV
#define RELAY_VOLTAGE_THRESHOLD 48.0       // Pack voltage < 48V
#define RELAY_CHARGE_THRESHOLD 10.0        // Charge < 10%

// Mock Mode Configuration (for testing without physical BMS)
#define BMS_MOCK_MODE 1                    // Set to 1 to use mock data, 0 for real serial

#endif
