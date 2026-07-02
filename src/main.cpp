#include <Arduino.h>
#include "audio/AudioManager.h"
#include "connectivity/WiFiSupport.h"
#include "status/StatusLed.h"

#ifdef MICROPHONE_SPEAKER_TEST_MODE
#include "tests/MicrophoneSpeakerTest.h"
#endif

#ifndef WIFI_HEALTH_CHECK_INTERVAL_MS
#define WIFI_HEALTH_CHECK_INTERVAL_MS 5000
#endif

#ifdef MICROPHONE_SPEAKER_TEST_MODE
static MicrophoneSpeakerTest microphoneSpeakerTest;
#else
static AudioManager audioManager;
static uint32_t lastWiFiHealthCheckMs = 0;

static void printWiFiResult(bool connected, const WiFiConnectionInfo &wifiInfo) {
  if (connected) {
    Serial.println("WiFi: connected");
    Serial.printf("WiFi: SSID: %s\n", wifiInfo.ssid);
    Serial.printf("WiFi: IP address: %s\n", wifiInfo.ipAddress.c_str());
    Serial.printf("WiFi: RSSI: %d dBm\n", wifiInfo.rssi);
    Serial.printf("WiFi: connection time: %lu ms\n", (unsigned long)wifiInfo.elapsedMs);
  } else {
    Serial.println("WiFi: failed to connect");
    Serial.printf("WiFi: SSID: %s\n", wifiInfo.ssid);
    Serial.printf("WiFi: status: %d\n", wifiInfo.status);
    Serial.printf("WiFi: elapsed time: %lu ms\n", (unsigned long)wifiInfo.elapsedMs);
  }
}

static void printWiFiHealth(bool connected, const WiFiConnectionInfo &wifiInfo) {
  if (connected) {
    Serial.printf("WiFi health: connected, RSSI=%d dBm, IP=%s\n",
                  wifiInfo.rssi,
                  wifiInfo.ipAddress.c_str());
  } else {
    Serial.printf("WiFi health: disconnected, status=%d\n", wifiInfo.status);
  }
}

static void handleWiFiHealthCheck() {
  if (millis() - lastWiFiHealthCheckMs < WIFI_HEALTH_CHECK_INTERVAL_MS) {
    return;
  }

  WiFiConnectionInfo wifiInfo = {};
  lastWiFiHealthCheckMs = millis();

  bool isWiFiConnected = readWiFiConnectionInfo(wifiInfo);
  if (isWiFiConnected) {
    setStatusLedConnected();
  } else {
    setStatusLedFailed();
  }
  printWiFiHealth(isWiFiConnected, wifiInfo);
}
#endif

void setup() {
#ifdef MICROPHONE_SPEAKER_TEST_MODE
  Serial.begin(115200);
  delay(1000);
  microphoneSpeakerTest.begin();
#else
  WiFiConnectionInfo wifiInfo;
  
  Serial.begin(115200);

  Serial.println("------------------------------");
  Serial.println("ESP32-S3 Audio Release 1");
  Serial.println("------------------------------");

  /* Initialization*/
  setStatusLedOff();
  wifiInfo = {};

  delay(1000);

  Serial.println("WiFi: starting station mode");
  Serial.printf("WiFi: target SSID: %s\n", WIFI_SSID);
  Serial.println("WiFi: ESP32-S3 supports 2.4 GHz networks only");

  bool isWiFiConnected = connectWiFi(wifiInfo);
  lastWiFiHealthCheckMs = millis();
  if (isWiFiConnected) {
    setStatusLedConnected();
  } else {
    setStatusLedFailed();
  }
  printWiFiResult(isWiFiConnected, wifiInfo);

  audioManager.begin();

  if (isWiFiConnected) {
    Serial.println("Audio mode: WiFi connected, WAV playback");
    if (!audioManager.playWavFile()) {
      Serial.println("Audio mode: WAV unavailable, using status beep");
      audioManager.playStatusBeep();
    }
  } else {
    Serial.println("Audio mode: WiFi unavailable, 1s beep / 1s silence");
    audioManager.playStatusBeep();
  }
#endif
}

void loop() {
#ifdef MICROPHONE_SPEAKER_TEST_MODE
  microphoneSpeakerTest.loop();
#else
  handleWiFiHealthCheck();
  delay(20);
#endif
}
