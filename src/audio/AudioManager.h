#ifndef AUDIO_MANAGER_H
#define AUDIO_MANAGER_H

#include <Arduino.h>
#include "driver/i2s.h"

#include "output/Speaker.h"
#include "common/SampleSource.h"

class AudioManager {
private:
    Speaker m_speaker;
    SampleSource *m_source;
    i2s_pin_config_t m_i2sPins;

    SampleSource *createBeepSource(uint32_t durationMs, uint32_t silenceMs, float volume);
    SampleSource *createWavSource();
    void startSource(SampleSource *source);

public:
    AudioManager();
    void begin();
    bool playWavFile();
    void playStatusBeep();
};

#endif
