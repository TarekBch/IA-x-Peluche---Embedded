#include <Arduino.h>
#include <WiFi.h>

#include "WiFiSupport.h"
#include "../status/StatusLed.h"

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

#ifndef WIFI_CONNECT_TIMEOUT_MS
#define WIFI_CONNECT_TIMEOUT_MS 20000
#endif

bool readWiFiConnectionInfo(WiFiConnectionInfo &info) {
    info.ssid = WIFI_SSID;
    info.status = WiFi.status();
    info.elapsedMs = 0;

    if (info.status == WL_CONNECTED) {
        info.ipAddress = WiFi.localIP().toString();
        info.rssi = WiFi.RSSI();
        return true;
    }

    info.ipAddress = "";
    info.rssi = 0;
    return false;
}

bool connectWiFi(WiFiConnectionInfo &info) {
    info.ssid = WIFI_SSID;
    info.ipAddress = "";
    info.rssi = 0;
    info.status = WL_IDLE_STATUS;
    info.elapsedMs = 0;
    
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t startTime = millis();
    uint32_t lastProgressTime = 0;
    uint32_t lastLedTime = 0;
    while (WiFi.status() != WL_CONNECTED && millis() - startTime < WIFI_CONNECT_TIMEOUT_MS) {
        if (millis() - lastLedTime >= 25) {
            lastLedTime = millis();
            setStatusLedConnecting();
        }

        if (millis() - lastProgressTime >= 200) {
            lastProgressTime = millis();
            Serial.print(".");
        }
        delay(20);
    }
    Serial.println();

    info.elapsedMs = millis() - startTime;
    bool connected = readWiFiConnectionInfo(info);
    info.elapsedMs = millis() - startTime;
    return connected;
}
