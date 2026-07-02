#include <Arduino.h>
#include <math.h>

#include "StatusLed.h"

#ifndef STATUS_LED_PIN
#define STATUS_LED_PIN RGB_BUILTIN
#endif

#ifndef STATUS_LED_MAX_BRIGHTNESS
#define STATUS_LED_MAX_BRIGHTNESS 48
#endif

static void setStatusLedColor(uint8_t red, uint8_t green, uint8_t blue) {
    neopixelWrite(STATUS_LED_PIN, red, green, blue);
}

void setStatusLedConnecting() {
    static constexpr float FULL_CYCLE_RAD = 6.28318530718f;
    float phase = (millis() % 1800) / 1800.0f;
    float wave = (sin((phase * FULL_CYCLE_RAD) - (FULL_CYCLE_RAD / 4.0f)) + 1.0f) / 2.0f;
    uint8_t brightness = 4 + (uint8_t)(wave * (STATUS_LED_MAX_BRIGHTNESS - 4));

    setStatusLedColor(0, 0, brightness);
}

void setStatusLedConnected() {
    setStatusLedColor(0, STATUS_LED_MAX_BRIGHTNESS, 0);
}

void setStatusLedFailed() {
    setStatusLedColor(STATUS_LED_MAX_BRIGHTNESS, 0, 0);
}

void setStatusLedOff() {
    setStatusLedColor(0, 0, 0);
}
