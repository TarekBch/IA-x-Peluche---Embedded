#include "AudioManager.h"

#include <SPIFFS.h>

#include "common/TimedBeepGenerator.h"
#include "common/WavFileSource.h"

#ifndef I2S_SAMPLE_RATE_HZ
#define I2S_SAMPLE_RATE_HZ 44100
#endif

#ifndef I2S_COMMON_BCLK_PIN
#define I2S_COMMON_BCLK_PIN 5
#endif

#ifndef I2S_COMMON_WS_PIN
#define I2S_COMMON_WS_PIN 6
#endif

#ifndef I2S_SPEAKER_DOUT_PIN
#define I2S_SPEAKER_DOUT_PIN 7
#endif

#ifndef AUDIO_VOLUME_LEVEL
#define AUDIO_VOLUME_LEVEL 0.3
#endif

#ifndef WAV_FILE_PATH
#define WAV_FILE_PATH "/sample.wav"
#endif

#ifndef WIFI_FAIL_BEEP_DURATION_MS
#define WIFI_FAIL_BEEP_DURATION_MS 1000
#endif

#ifndef WIFI_FAIL_BEEP_SILENCE_MS
#define WIFI_FAIL_BEEP_SILENCE_MS 1000
#endif

static constexpr int SAMPLE_RATE_HZ = I2S_SAMPLE_RATE_HZ;
static constexpr int BEEP_FREQUENCY_HZ = 1000;

AudioManager::AudioManager()
    : m_source(nullptr),
      m_i2sPins{
          .bck_io_num = I2S_COMMON_BCLK_PIN,
          .ws_io_num = I2S_COMMON_WS_PIN,
          .data_out_num = I2S_SPEAKER_DOUT_PIN,
          .data_in_num = -1} {
}

SampleSource *AudioManager::createBeepSource(uint32_t durationMs, uint32_t silenceMs, float volume) {
    return new TimedBeepGenerator(SAMPLE_RATE_HZ,
                                  BEEP_FREQUENCY_HZ,
                                  volume,
                                  durationMs,
                                  silenceMs);
}

SampleSource *AudioManager::createWavSource() {
    if (!SPIFFS.begin(true)) {
        Serial.println("Audio mode: SPIFFS mount failed");
        return nullptr;
    }

    WavFileSource *wavSource = new WavFileSource(SPIFFS, WAV_FILE_PATH, AUDIO_VOLUME_LEVEL, true);
    if (!wavSource->begin()) {
        delete wavSource;
        return nullptr;
    }

    return wavSource;
}

void AudioManager::startSource(SampleSource *source) {
    m_source = source;
    m_speaker.start(I2S_NUM_1, m_i2sPins, m_source);
}

void AudioManager::begin() {
    Serial.printf("I2S pins: BCLK=%d, LRCLK/WS=%d, DOUT=%d\n",
                  m_i2sPins.bck_io_num,
                  m_i2sPins.ws_io_num,
                  m_i2sPins.data_out_num);
}

bool AudioManager::playWavFile() {
    SampleSource *source = createWavSource();
    if (source == nullptr) {
        return false;
    }

    startSource(source);
    return true;
}

void AudioManager::playStatusBeep() {
    startSource(createBeepSource(WIFI_FAIL_BEEP_DURATION_MS,
                                 WIFI_FAIL_BEEP_SILENCE_MS,
                                 AUDIO_VOLUME_LEVEL));
}
