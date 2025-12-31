#include <Config.h>
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESP8266httpUpdate.h>

// Enable async mode for ElegantOTA
#define ELEGANTOTA_USE_ASYNC_WEBSERVER 1

#include <ElegantOTA.h>

#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <SoftwareSerial.h>
#include <Ticker.h>
#include <Wire.h>

#include "JbdBms.h"

Ticker ticker;

const char *SSID = WIFI_SSID;
const char *PSK = WIFI_PW;
const char *MQTT_BROKER = MQTT_SERVER;
const char *MQTT_BROKER_IP = MQTT_SERVER_IP;
const char *MQTT_USERNAME = MQTT_USER;
const char *MQTT_PASS = MQTT_PASSWORD;
const char *OTA_PASS = OTA_PASSWORD;

WiFiClient espClient;
PubSubClient client(espClient);
AsyncWebServer server(80);

SoftwareSerial mySerial(D2, D1);
JbdBms myBms(&mySerial);

// Store latest JSON data for HTTP API
String lastStatsJson = "{}";
String lastDetailJson = "{}";

// Global connection status
bool mqttConnected = false;
bool bmsConnected = false;

// Relay control with TTL
#if RELAY_ENABLED
unsigned long relayOffTime = 0;  // Timestamp when relay should turn off (0 = off)
bool relayActive = false;
String relayReason = "";  // Global variable to track relay activation reason
bool relayLedFlashing = false;  // Track if LED is currently flashing for relay

// Forward declarations
void activateRelay(unsigned long durationMs, String reason);
void updateLedForRelayState();

// MQTT callback for relay control
void mqttCallback(char* topic, byte* payload, unsigned int length) {
    String topicStr = String(topic);
    String message = "";
    for (unsigned int i = 0; i < length; i++) {
        message += (char)payload[i];
    }
    Serial.println("MQTT received: " + topicStr + " = " + message);

    if (topicStr == "jbd_bms_relay") {
        unsigned long durationSeconds = message.toInt();
        if (durationSeconds > 0 && durationSeconds <= 3600) {
            unsigned long durationMs = durationSeconds * 1000;
            relayReason = "mqtt_action";
            activateRelay(durationMs, relayReason);
            Serial.println("Relay activated via MQTT for " + String(durationSeconds) + "s");
        } else {
            Serial.println("Invalid MQTT relay duration (1-3600 seconds)");
        }
    }
}
#endif

void tick() {
    // toggle state
    int state = digitalRead(LED_BUILTIN);  // get the current state of GPIO1 pin
    digitalWrite(LED_BUILTIN, !state);     // set pin to the opposite state
}

#if HTTP_UPDATE_ENABLED
unsigned long lastHttpUpdateCheck = 0;  // Last HTTP update check timestamp

// Check and perform HTTP update from configured URL
void checkHttpUpdate() {
    if (strlen(HTTP_UPDATE_URL) == 0) {
        return;
    }

    // Check interval - skip if not enough time has passed (5 minutes)
    unsigned long now = millis();
    if (lastHttpUpdateCheck != 0 && (now - lastHttpUpdateCheck) < 300000) {
        return;
    }
    lastHttpUpdateCheck = now;

    Serial.println("Checking for HTTP update from: " + String(HTTP_UPDATE_URL));

    WiFiClient updateClient;
    ESPhttpUpdate.setLedPin(LED_BUILTIN, LOW);
    ESPhttpUpdate.rebootOnUpdate(true);

    // Set authentication if OTA_PASSWORD is configured
    if (strlen(OTA_PASSWORD) > 0) {
        ESPhttpUpdate.setAuthorization("admin", OTA_PASSWORD);
    }

    t_httpUpdate_return ret = ESPhttpUpdate.update(updateClient, HTTP_UPDATE_URL, VERSION);

    switch (ret) {
        case HTTP_UPDATE_FAILED:
            Serial.println("HTTP Update failed: " + String(ESPhttpUpdate.getLastError()) + " - " + ESPhttpUpdate.getLastErrorString());
            break;
        case HTTP_UPDATE_NO_UPDATES:
            Serial.println("HTTP Update: No update available (current version: " + String(VERSION) + ")");
            break;
        case HTTP_UPDATE_OK:
            Serial.println("HTTP Update successful, rebooting...");
            break;
    }
}
#endif

void setup() {
    Serial.begin(74880);
    Serial.println("Setup...");

    pinMode(LED_BUILTIN, OUTPUT);
    ticker.attach(0.6, tick);

    Serial.println("Setting up WIFI:" + String(SSID));
    WiFi.setAutoReconnect(true);
    WiFi.hostname("JBD-ESP8266");
    WiFi.begin(SSID, PSK);

    client.setServer(MQTT_BROKER, 1883);
    #if RELAY_ENABLED
    client.setCallback(mqttCallback);
    #endif

    // Initialize ElegantOTA (Async Mode)
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        String response = "JBD BMS ESP8266\n";
        response += "Version: " + String(VERSION) + "\n";
        response += "Build Date: " + String(__DATE__) + "\n";
        response += "Build Time: " + String(__TIME__) + "\n";
        request->send(200, "text/plain", response);
    });

    // HTTP API endpoint for configuration info
    server.on("/config", HTTP_GET, [](AsyncWebServerRequest *request) {
        JsonDocument doc;
        doc["wifi_ssid"] = String(SSID);
        doc["wifi_ip"] = WiFi.localIP().toString();
        doc["wifi_mac"] = WiFi.macAddress();
        doc["mqtt_server"] = String(MQTT_BROKER);
        doc["ota_auth"] = strlen(OTA_PASS) > 0;
        #if RELAY_ENABLED
        doc["relay_enabled"] = true;
        doc["relay_active"] = relayActive;
	#else
        doc["relay_enabled"] = false;
        doc["relay_active"] = false;
        #endif
	doc["relay_current_threshold"] = RELAY_CURRENT_THRESHOLD;
        doc["relay_cell_low_threshold"] = RELAY_CELL_LOW_THRESHOLD;
        doc["relay_voltage_threshold"] = RELAY_VOLTAGE_THRESHOLD;
        doc["relay_charge_threshold"] = RELAY_CHARGE_THRESHOLD;
        #if HTTP_UPDATE_ENABLED
        doc["http_update_enabled"] = true;
        #else
	doc["http_update_enabled"] = false;
	#endif
	doc["http_update_url"] = String(HTTP_UPDATE_URL);

        char jsonBuffer[512];
        serializeJson(doc, jsonBuffer);
        request->send(200, "application/json", jsonBuffer);
    });

    // HTTP API endpoints for stats and detail
    server.on("/stats", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(200, "application/json", lastStatsJson);
    });

    server.on("/detail", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(200, "application/json", lastDetailJson);
    });

    // HTTP API endpoint for relay activation
    #if RELAY_ENABLED
    server.on("/active_relay", HTTP_GET, [](AsyncWebServerRequest *request) {
        if (request->hasParam("duration")) {
            String durationStr = request->getParam("duration")->value();
            unsigned long durationSeconds = durationStr.toInt();

            if (durationSeconds > 0 && durationSeconds <= 3600) {  // Max 1 hour
                unsigned long durationMs = durationSeconds * 1000;
                relayReason = "apicall_action";
                activateRelay(durationMs, relayReason);

                String response = "{\"success\":true,\"duration\":" + String(durationSeconds) + ",\"reason\":\"" + relayReason + "\"}";
                request->send(200, "application/json", response);
            } else {
                request->send(400, "application/json", "{\"success\":false,\"error\":\"Invalid duration (1-3600 seconds)\"}");
            }
        } else {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"Missing duration parameter\"}");
        }
    });
    #endif

    // HTTP API endpoint for BMS MOSFET control
    server.on("/set_mosfet", HTTP_GET, [](AsyncWebServerRequest *request) {
        bool hasCharge = request->hasParam("charge");
        bool hasDischarge = request->hasParam("discharge");

        if (!hasCharge && !hasDischarge) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"Missing parameters. Use 'charge' and/or 'discharge' (0 or 1)\"}");
            return;
        }

        // Get current FET status to preserve unspecified values
        uint8_t currentFetStatus = myBms.getFetStatus();
        bool chargeOn = (currentFetStatus & 0x01) != 0;    // bit 0 = charge FET
        bool dischargeOn = (currentFetStatus & 0x02) != 0; // bit 1 = discharge FET

        // Update based on parameters
        if (hasCharge) {
            String chargeStr = request->getParam("charge")->value();
            chargeOn = (chargeStr == "1" || chargeStr == "true" || chargeStr == "on");
        }
        if (hasDischarge) {
            String dischargeStr = request->getParam("discharge")->value();
            dischargeOn = (dischargeStr == "1" || dischargeStr == "true" || dischargeStr == "on");
        }

        // Send MOSFET control command
        if (myBms.setMosfetControl(chargeOn, dischargeOn)) {
            String response = "{\"success\":true,\"charge\":" + String(chargeOn ? "true" : "false") +
                            ",\"discharge\":" + String(dischargeOn ? "true" : "false") + "}";
            request->send(200, "application/json", response);
            Serial.println("MOSFET control: charge=" + String(chargeOn) + ", discharge=" + String(dischargeOn));
        } else {
            request->send(500, "application/json", "{\"success\":false,\"error\":\"Failed to send command to BMS\"}");
            Serial.println("Failed to send MOSFET control command");
        }
    });

    if (strlen(OTA_PASS) > 0) {
        ElegantOTA.begin(&server, "admin", OTA_PASS);
        Serial.println("OTA password protection enabled");
    } else {
        ElegantOTA.begin(&server);
        Serial.println("OTA password protection disabled");
    }
    server.begin();
    Serial.println("HTTP async server started on port 80");

    pinMode(A0, INPUT);

    // Initialize relay pin
    #if RELAY_ENABLED
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, RELAY_ACTIVE_HIGH ? LOW : HIGH);  // Start with relay OFF
    Serial.println("Relay control initialized on pin " + String(RELAY_PIN));
    #endif
}

char itoaBuf[64];
char dtostrfBuf[64];

#if RELAY_ENABLED
// Set relay GPIO pin state
void setRelayState(bool active) {
    digitalWrite(RELAY_PIN, active ? (RELAY_ACTIVE_HIGH ? HIGH : LOW) : (RELAY_ACTIVE_HIGH ? LOW : HIGH));
    relayActive = active;
}

// Activate relay and extend its on-time by specified duration
void activateRelay(unsigned long durationMs, String reason) {
    unsigned long newOffTime = millis() + durationMs;

    relayOffTime = newOffTime;
    Serial.println("Relay activated for " + String(durationMs / 1000) + "s (Reason: " + reason + ")");

    // Turn on relay if not already active
    if (!relayActive) {
        setRelayState(true);
    }
}

// Check relay TTL and turn off if expired
void updateRelayState() {
    if (relayOffTime > 0) {
        if (millis() >= relayOffTime) {
            // TTL expired, turn off relay
            setRelayState(false);
            relayOffTime = 0;
            relayReason = "";  // Clear reason to allow automatic checks to resume
            Serial.println("Relay TTL expired, turned off");
        } else {
            // Still active, show remaining time
            unsigned long remainingMs = relayOffTime - millis();
            if (relayActive) {
                Serial.println("Relay active, TTL remaining: " + String(remainingMs / 1000) + "s (Reason: " + relayReason + ")");
            }
        }
    }
}

// Update LED flashing state based on relay status
void updateLedForRelayState() {
    if (relayActive && !relayLedFlashing) {
        // Relay just became active - start fast flashing (0.2s interval)
        ticker.attach(0.2, tick);
        relayLedFlashing = true;
        Serial.println("LED flashing enabled for relay active");
    } else if (!relayActive && relayLedFlashing) {
        // Relay just became inactive - stop flashing
        ticker.detach();
        digitalWrite(LED_BUILTIN, HIGH);  // Turn off LED
        relayLedFlashing = false;
        Serial.println("LED flashing disabled");
    }
}
#endif

void updateSystemStats() {
    JsonDocument doc;

    long rssi = WiFi.RSSI();
    Serial.println("RSSI: " + String(rssi));
    doc["Rssi"] = rssi;

    unsigned long uptime = millis();
    Serial.println("Uptime: " + String(uptime));
    doc["Uptime"] = uptime;

    doc["Version"] = VERSION;
    doc["MqttOk"] = mqttConnected;
    doc["BmsOk"] = bmsConnected;

    char jsonBuffer[128];
    serializeJson(doc, jsonBuffer);
    lastStatsJson = String(jsonBuffer);
    client.publish("jbd_bms_stats", jsonBuffer);
    Serial.println("Published stats: " + String(jsonBuffer));
}

void updateBMSData() {
    JsonDocument doc;

    int attempts = 0;

    bool hasBmsData = false;
    while (!hasBmsData) {
        if (attempts > 3) break;
        Serial.println("Trying for bms data");
        hasBmsData = myBms.readBmsData();
        delay(300);
        attempts++;
    }

    if (hasBmsData) {
        Serial.println("### START: Basic BMS data ###");

        float voltage = myBms.getVoltage();
        Serial.println("Voltage: " + String(voltage));
        doc["Voltage"] = voltage;

        float current = myBms.getCurrent();
        Serial.println("Current: " + String(current));
        doc["Current"] = current;

        float nominalCapacity = myBms.getNominalCapacity();
        Serial.println("Design capacity: " + String(nominalCapacity) + " Ah");
        doc["DesignCapacity"] = nominalCapacity;

        float residualCapacity = myBms.getResidualCapacity();
        Serial.println("Remaining capacity: " + String(residualCapacity) + " Ah");
        doc["RemainingCapacity"] = residualCapacity;

        float chargePercentage = myBms.getChargePercentage();
        Serial.println("Percent capacity: " + String(chargePercentage));
        doc["PercentCapacity"] = chargePercentage;

        uint16_t cycleCount = myBms.getCycle();
        Serial.println("Cycle count: " + String(cycleCount));
        doc["CycleCount"] = cycleCount;

        // Temperature probes (count and array)
        doc["Probes"] = 3;
        JsonArray temps = doc["Temps"].to<JsonArray>();
        float tempProbe1 = myBms.getTemp1();
        float tempProbe2 = myBms.getTemp2();
        float tempProbe3 = myBms.getTemp3();
        Serial.println("Temps: " + String(tempProbe1) + ", " + String(tempProbe2) + ", " + String(tempProbe3));
        temps.add(tempProbe1);
        temps.add(tempProbe2);
        temps.add(tempProbe3);

        uint16_t protectionState = myBms.getProtectionState();
        Serial.println("Protection state: " + String(protectionState));
        doc["Protect"] = String(protectionState);

        uint8_t fetStatus = myBms.getFetStatus();
        Serial.println("FET status: " + String(fetStatus));
        String fetString = "";
        if (fetStatus & 0x01) fetString += "Charge";
        if (fetStatus & 0x02) {
            if (fetString.length() > 0) fetString += ",";
            fetString += "Discharge";
        }
        doc["FET"] = fetString;

        Serial.println("### END: Basic BMS data ###");
    } else {
        Serial.println("Communication error while getting basic BMS data");
    }

    attempts = 0;

    bool hasPackData = false;
    while (!hasPackData) {
        if (attempts > 3) break;
        Serial.println("Trying for pack data");
        hasPackData = myBms.readPackData();
        delay(300);
        attempts++;
    }

    if (hasPackData) {
        Serial.println("### START: Battery cell data ###");

        packCellInfoStruct packInfo = myBms.getPackCellInfo();

        Serial.println("Number of cells (Strings): " + String(packInfo.NumOfCells));
        doc["Strings"] = packInfo.NumOfCells;

        // Cell voltages array (convert mV to V)
        JsonArray cells = doc["Cells"].to<JsonArray>();
        float cellTotal = 0;
        for (byte i = 0; i < packInfo.NumOfCells; i++) {
            float cellVoltage = packInfo.CellVoltage[i] / 1000.0;
            Serial.println("Cell #" + String(i + 1) + ": " + String(cellVoltage) + " V");
            cells.add(cellVoltage);
            cellTotal += cellVoltage;
        }

        // Cell statistics (convert mV to V)
        doc["CellTotal"] = cellTotal;
        doc["CellMin"] = packInfo.CellLow / 1000.0;
        doc["CellMax"] = packInfo.CellHigh / 1000.0;
        doc["CellDiff"] = packInfo.CellDiff / 1000.0;
        doc["CellAvg"] = packInfo.CellAvg / 1000.0;

        Serial.println("CellMin: " + String(packInfo.CellLow / 1000.0));
        Serial.println("CellMax: " + String(packInfo.CellHigh / 1000.0));
        Serial.println("CellDiff: " + String(packInfo.CellDiff / 1000.0));
        Serial.println("CellAvg: " + String(packInfo.CellAvg / 1000.0));

        // Balance status (placeholder - would need to read from BMS if available)
        String balanceStr = "";
        for (byte i = 0; i < packInfo.NumOfCells; i++) {
            balanceStr += "0";
        }
        doc["Balance"] = balanceStr;

        Serial.println("### END: Battery cell data ###");
    } else {
        Serial.println("Communication error while getting cell data");
    }

    // Relay control logic with TTL
    #if RELAY_ENABLED
    // Only run automatic condition checks if relay is not manually activated via API/MQTT
    if (relayReason != "apicall_action" && relayReason != "mqtt_action") {
        bool relayTriggered = false;
        unsigned long extendMs = 0;

        // Check conditions (any one triggers relay) with different TTL per reason
        if (doc["Current"].is<float>() && doc["Current"].as<float>() < RELAY_CURRENT_THRESHOLD &&
            doc["Voltage"].is<float>() && doc["Voltage"].as<float>() < 52.5) {
            relayTriggered = true;
            relayReason = "current_low";
            extendMs = 20000;  // 20 seconds
        } else if (doc["CellMin"].is<float>() && doc["CellMin"].as<float>() < RELAY_CELL_LOW_THRESHOLD) {
            relayTriggered = true;
            relayReason = "cell_voltage_low";
            extendMs = 400000;  // 400 seconds
        } else if (doc["Voltage"].is<float>() && doc["Voltage"].as<float>() < RELAY_VOLTAGE_THRESHOLD) {
            relayTriggered = true;
            relayReason = "voltage_low";
            extendMs = 400000;  // 400 seconds
        } else if (doc["PercentCapacity"].is<float>() && doc["PercentCapacity"].as<float>() < RELAY_CHARGE_THRESHOLD) {
            relayTriggered = true;
            relayReason = "charge_low";
            extendMs = 240000;  // 240 seconds
        }

        // Activate relay with TTL if triggered
        if (relayTriggered) {
            activateRelay(extendMs, relayReason);
        }
    }

    // Add relay state to JSON
    doc["RelayActive"] = relayActive;
    doc["RelayReason"] = relayReason;
    if (relayOffTime > 0 && relayOffTime > millis()) {
        doc["RelayTTL"] = (relayOffTime - millis()) / 1000;  // Remaining seconds
    } else {
        doc["RelayTTL"] = 0;
    }
    #endif

    // Update global BMS connection status
    bmsConnected = hasBmsData && hasPackData;

    // Publish single JSON message
    char jsonBuffer[1024];
    serializeJson(doc, jsonBuffer);
    lastDetailJson = String(jsonBuffer);
    client.publish("jbd_bms_detail", jsonBuffer);
    Serial.println("Published detail: " + String(jsonBuffer));
}

void loop() {
    Serial.println("Loop start");
    #if RELAY_ENABLED
    if (!relayLedFlashing) {
        digitalWrite(LED_BUILTIN, LOW);
    }
    #else
    digitalWrite(LED_BUILTIN, LOW);
    #endif

    bool wifiConnected = true;
    int retryWifi = 0;
    while (WiFi.status() != WL_CONNECTED) {
        Serial.println("Connecting to WiFi...");
        if (retryWifi > 10) {
            wifiConnected = false;
            break;
        } else {
            retryWifi++;
        }
        delay(1000);
    }

    if (wifiConnected) {
        Serial.println("Connected, my IP is: " + WiFi.localIP().toString());
        Serial.println("OTA update available at http://" + WiFi.localIP().toString() + "/update");
    } else {
        Serial.println("Failed to connect to WiFi");
    }

    if (wifiConnected) {
        // Handle OTA updates (async web server handles requests automatically)
        ElegantOTA.loop();

        // Check for HTTP updates (pull-based OTA)
        #if HTTP_UPDATE_ENABLED
        checkHttpUpdate();
        #endif
    }

    mqttConnected = wifiConnected;
    int retryMqtt = 0;
    while (wifiConnected && !client.connected()) {
        Serial.println("Connecting to MQTT broker...");
        client.connect("jbd-esp8266", MQTT_USERNAME, MQTT_PASS);
        if (retryMqtt > 3) {
            mqttConnected = false;
            break;
        } else {
            if (retryMqtt == 2) {
                Serial.println("MQTT DNS not resolved, trying IP...");
                client.disconnect();
                client.setServer(MQTT_BROKER_IP, 1883);
            }
            retryMqtt++;
        }
        delay(500);
    }

    if (mqttConnected) {
        Serial.println("Connected to MQTT Broker");
        #if RELAY_ENABLED
        client.subscribe("jbd_bms_relay");
        Serial.println("Subscribed to jbd_bms_relay");
        #endif
    } else {
        Serial.println("Failed to connect to MQTT broker");
    }

    #if RELAY_ENABLED
    if (!relayLedFlashing) {
        ticker.detach();
        digitalWrite(LED_BUILTIN, LOW);
    }
    #else
    ticker.detach();
    digitalWrite(LED_BUILTIN, LOW);
    #endif

    Serial.println("Wifi and MQTT ready");

    delay(1000);

    updateBMSData();

    updateSystemStats();

    client.loop();

    // Update relay state (check TTL and turn off if expired)
    #if RELAY_ENABLED
    updateRelayState();
    updateLedForRelayState();
    #endif

    #if RELAY_ENABLED
    if (!relayLedFlashing) {
        digitalWrite(LED_BUILTIN, HIGH);
    }
    #else
    digitalWrite(LED_BUILTIN, HIGH);
    #endif
    Serial.println("Loop end");

    delay(2000);
}
