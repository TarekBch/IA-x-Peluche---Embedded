#ifndef __wifi_support_h__
#define __wifi_support_h__

#include <Arduino.h>

struct WiFiConnectionInfo {
    const char *ssid = "";
    String ipAddress = "";
    int32_t rssi = 0;
    int status = 0;
    uint32_t elapsedMs = 0;
};

bool connectWiFi(WiFiConnectionInfo &info);
bool readWiFiConnectionInfo(WiFiConnectionInfo &info);

#endif
