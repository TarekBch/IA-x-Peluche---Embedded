
#include <Arduino.h>
#include "driver/i2s.h"

#include "../common/SampleSource.h"
#include "Speaker.h"

// number of frames to try and send at once (a frame is a left and right sample)
#define NUM_FRAMES_TO_SEND 512

void speakerWriterTask(void *param) {
    Speaker *speaker = (Speaker *)param;
    Frame_t *frames = (Frame_t *)malloc(sizeof(Frame_t) * NUM_FRAMES_TO_SEND);
    if (frames == nullptr) {
        Serial.println("Failed to allocate I2S audio buffer");
        vTaskDelete(nullptr);
    }

    while (true) {
        speaker->m_sample_generator->getFrames(frames, NUM_FRAMES_TO_SEND);

        size_t bytesWritten = 0;
        size_t bytesToWrite = NUM_FRAMES_TO_SEND * sizeof(Frame_t);
        esp_err_t err = i2s_write(speaker->m_i2sPort, frames, bytesToWrite, &bytesWritten, portMAX_DELAY);
        if (err != ESP_OK) {
            Serial.printf("i2s_write failed: %s\n", esp_err_to_name(err));
            delay(1000);
        } else if (bytesWritten != bytesToWrite) {
            Serial.printf("i2s_write short write: %u/%u bytes\n",
                          (unsigned)bytesWritten,
                          (unsigned)bytesToWrite);
        }
    }
}

void Speaker::start(i2s_port_t i2sPort, i2s_pin_config_t &i2sPins, SampleSource *sample_generator) {
    m_sample_generator = sample_generator;
    // i2s config for writing both channels of I2S
    i2s_config_t i2sConfig = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = (uint32_t)m_sample_generator->sampleRate(),
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 1024,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0};

    m_i2sPort = i2sPort;
    Serial.println("I2S: starting 16-bit stereo output");
    esp_err_t err = i2s_driver_install(m_i2sPort, &i2sConfig, 4, &m_i2sQueue);
    if (err != ESP_OK) {
        Serial.printf("i2s_driver_install failed: %s\n", esp_err_to_name(err));
        return;
    }
    err = i2s_set_pin(m_i2sPort, &i2sPins);
    if (err != ESP_OK) {
        Serial.printf("i2s_set_pin failed: %s\n", esp_err_to_name(err));
        return;
    }
    err = i2s_zero_dma_buffer(m_i2sPort);
    if (err != ESP_OK) {
        Serial.printf("i2s_zero_dma_buffer failed: %s\n", esp_err_to_name(err));
        return;
    }
    err = i2s_set_clk(m_i2sPort,
                      (uint32_t)m_sample_generator->sampleRate(),
                      I2S_BITS_PER_SAMPLE_16BIT,
                      I2S_CHANNEL_STEREO);
    if (err != ESP_OK) {
        Serial.printf("i2s_set_clk failed: %s\n", esp_err_to_name(err));
        return;
    }
    BaseType_t taskResult = xTaskCreate(speakerWriterTask, "Speaker Writer Task", 4096, this, 1, &m_i2sWriterTaskHandle);
    if (taskResult != pdPASS) {
        Serial.println("Failed to create I2S writer task");
        return;
    }

    Serial.println("I2S output started");
}
