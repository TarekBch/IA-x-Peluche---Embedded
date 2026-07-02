#ifndef MICROPHONE_H
#define MICROPHONE_H

#include <Arduino.h>
#include "driver/i2s.h"

struct MicrophoneSignalInfo {
    int32_t peak = 0;
    int32_t average = 0;
    uint32_t samplesRead = 0;
};

class Microphone {
private:
    i2s_port_t m_i2sPort;
    i2s_pin_config_t m_i2sPins;
    uint32_t m_sampleRate;
    bool m_started;

public:
    Microphone();
    bool begin(i2s_port_t i2sPort = I2S_NUM_0);
    bool readSignalInfo(MicrophoneSignalInfo &info, uint32_t sampleCount = 256);
};

#endif
