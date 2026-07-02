#include "Microphone.h"

#ifndef I2S_SAMPLE_RATE_HZ
#define I2S_SAMPLE_RATE_HZ 44100
#endif

#ifndef I2S_COMMON_BCLK_PIN
#define I2S_COMMON_BCLK_PIN 5
#endif

#ifndef I2S_COMMON_WS_PIN
#define I2S_COMMON_WS_PIN 6
#endif

#ifndef I2S_MIC_DIN_PIN
#define I2S_MIC_DIN_PIN 4
#endif

Microphone::Microphone()
    : m_i2sPort(I2S_NUM_0),
      m_i2sPins{
          .bck_io_num = I2S_COMMON_BCLK_PIN,
          .ws_io_num = I2S_COMMON_WS_PIN,
          .data_out_num = -1,
          .data_in_num = I2S_MIC_DIN_PIN},
      m_sampleRate(I2S_SAMPLE_RATE_HZ),
      m_started(false) {
}

bool Microphone::begin(i2s_port_t i2sPort) {
    m_i2sPort = i2sPort;

    i2s_config_t i2sConfig = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = m_sampleRate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    Serial.printf("Microphone: starting I2S input on BCLK=%d, WS=%d, DIN=%d\n",
                  m_i2sPins.bck_io_num,
                  m_i2sPins.ws_io_num,
                  m_i2sPins.data_in_num);

    esp_err_t err = i2s_driver_install(m_i2sPort, &i2sConfig, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("Microphone: i2s_driver_install failed: %s\n", esp_err_to_name(err));
        return false;
    }

    err = i2s_set_pin(m_i2sPort, &m_i2sPins);
    if (err != ESP_OK) {
        Serial.printf("Microphone: i2s_set_pin failed: %s\n", esp_err_to_name(err));
        return false;
    }

    err = i2s_zero_dma_buffer(m_i2sPort);
    if (err != ESP_OK) {
        Serial.printf("Microphone: i2s_zero_dma_buffer failed: %s\n", esp_err_to_name(err));
        return false;
    }

    m_started = true;
    Serial.println("Microphone: I2S input started");
    return true;
}

bool Microphone::readSignalInfo(MicrophoneSignalInfo &info, uint32_t sampleCount) {
    info = {};

    if (!m_started || sampleCount == 0) {
        return false;
    }

    int32_t samples[64];
    uint64_t sum = 0;
    int32_t peak = 0;
    uint32_t totalSamplesRead = 0;

    while (totalSamplesRead < sampleCount) {
        uint32_t samplesToRead = min((uint32_t)64, sampleCount - totalSamplesRead);
        size_t bytesRead = 0;
        esp_err_t err = i2s_read(m_i2sPort,
                                 samples,
                                 samplesToRead * sizeof(int32_t),
                                 &bytesRead,
                                 pdMS_TO_TICKS(100));

        if (err != ESP_OK) {
            Serial.printf("Microphone: i2s_read failed: %s\n", esp_err_to_name(err));
            return false;
        }

        uint32_t currentSamplesRead = bytesRead / sizeof(int32_t);
        for (uint32_t i = 0; i < currentSamplesRead; i++) {
            int32_t sample = samples[i] >> 14;
            int32_t magnitude = abs(sample);
            sum += magnitude;

            if (magnitude > peak) {
                peak = magnitude;
            }
        }

        totalSamplesRead += currentSamplesRead;
        if (currentSamplesRead == 0) {
            break;
        }
    }

    if (totalSamplesRead == 0) {
        return false;
    }

    info.peak = peak;
    info.average = (int32_t)(sum / totalSamplesRead);
    info.samplesRead = totalSamplesRead;
    return true;
}
