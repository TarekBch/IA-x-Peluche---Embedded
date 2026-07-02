#include "MicrophoneSpeakerTest.h"

#include <SPIFFS.h>
#include "driver/i2s.h"

#include "../audio/common/SampleSource.h"

#ifndef I2S_COMMON_BCLK_PIN
#define I2S_COMMON_BCLK_PIN 5
#endif

#ifndef I2S_COMMON_WS_PIN
#define I2S_COMMON_WS_PIN 6
#endif

#ifndef I2S_SPEAKER_DOUT_PIN
#define I2S_SPEAKER_DOUT_PIN 7
#endif

#ifndef I2S_MIC_DIN_PIN
#define I2S_MIC_DIN_PIN 4
#endif

#ifndef MICROPHONE_SPEAKER_TEST_SAMPLE_RATE_HZ
#define MICROPHONE_SPEAKER_TEST_SAMPLE_RATE_HZ 16000
#endif

#ifndef MICROPHONE_SPEAKER_TEST_RECORD_SECONDS
#define MICROPHONE_SPEAKER_TEST_RECORD_SECONDS 5
#endif

#ifndef MICROPHONE_SPEAKER_TEST_GAIN
#define MICROPHONE_SPEAKER_TEST_GAIN 3
#endif

#ifndef MICROPHONE_SPEAKER_TEST_WAV_PATH
#define MICROPHONE_SPEAKER_TEST_WAV_PATH "/recording.wav"
#endif

#ifndef MICROPHONE_SPEAKER_TEST_MIN_PEAK
#define MICROPHONE_SPEAKER_TEST_MIN_PEAK 100
#endif

#ifndef MICROPHONE_SPEAKER_TEST_MIN_AVERAGE
#define MICROPHONE_SPEAKER_TEST_MIN_AVERAGE 50
#endif

#ifndef MICROPHONE_SPEAKER_TEST_DISCARD_MS
#define MICROPHONE_SPEAKER_TEST_DISCARD_MS 250
#endif

static constexpr uint32_t TEST_SAMPLE_RATE_HZ = MICROPHONE_SPEAKER_TEST_SAMPLE_RATE_HZ;
static constexpr uint32_t TEST_RECORD_SECONDS = MICROPHONE_SPEAKER_TEST_RECORD_SECONDS;
static constexpr uint32_t TEST_SAMPLE_COUNT = TEST_SAMPLE_RATE_HZ * TEST_RECORD_SECONDS;
static constexpr uint32_t TEST_DISCARD_SAMPLES = (TEST_SAMPLE_RATE_HZ * MICROPHONE_SPEAKER_TEST_DISCARD_MS) / 1000;

static int16_t clampToInt16(int32_t value) {
    if (value > INT16_MAX) {
        return INT16_MAX;
    }
    if (value < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)value;
}

static void muteSpeakerDataLine() {
    pinMode(I2S_SPEAKER_DOUT_PIN, OUTPUT);
    digitalWrite(I2S_SPEAKER_DOUT_PIN, LOW);
}

static void writeLe16(File &file, uint16_t value) {
    file.write((uint8_t)(value & 0xff));
    file.write((uint8_t)((value >> 8) & 0xff));
}

static void writeLe32(File &file, uint32_t value) {
    file.write((uint8_t)(value & 0xff));
    file.write((uint8_t)((value >> 8) & 0xff));
    file.write((uint8_t)((value >> 16) & 0xff));
    file.write((uint8_t)((value >> 24) & 0xff));
}

static void printBase64Triplet(uint8_t a, uint8_t b, uint8_t c, uint8_t validCount) {
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Serial.write(table[a >> 2]);
    Serial.write(table[((a & 0x03) << 4) | (b >> 4)]);
    Serial.write(validCount > 1 ? table[((b & 0x0f) << 2) | (c >> 6)] : '=');
    Serial.write(validCount > 2 ? table[c & 0x3f] : '=');
}

MicrophoneSpeakerTest::MicrophoneSpeakerTest()
    : m_recordedSamples(nullptr),
      m_recordedSampleCount(TEST_SAMPLE_COUNT),
      m_hasValidRecording(false) {
}

void MicrophoneSpeakerTest::begin() {
    Serial.println("------------------------------");
    Serial.println("Microphone speaker test");
    Serial.println("------------------------------");
    Serial.println("Speak for 5 seconds after recording starts.");

    m_recordedSamples = (int16_t *)malloc(m_recordedSampleCount * sizeof(int16_t));
    if (m_recordedSamples == nullptr) {
        Serial.println("Microphone test: failed to allocate recording buffer");
        return;
    }

    if (!SPIFFS.begin(true)) {
        Serial.println("Microphone test: SPIFFS mount failed");
        return;
    }

    Serial.printf("Microphone test: last recording stored at %s\n", MICROPHONE_SPEAKER_TEST_WAV_PATH);
    Serial.println("Microphone test: send 'D' on serial to download the last recording");
    runMicrophoneDiagnostics();
}

void MicrophoneSpeakerTest::runMicrophoneDiagnostics() {
    const i2s_channel_fmt_t formats[] = {
        I2S_CHANNEL_FMT_ONLY_LEFT,
        I2S_CHANNEL_FMT_ONLY_RIGHT,
        I2S_CHANNEL_FMT_RIGHT_LEFT};
    const char *formatNames[] = {
        "ONLY_LEFT",
        "ONLY_RIGHT",
        "RIGHT_LEFT"};

    muteSpeakerDataLine();
    Serial.println("Microphone diagnostic: starting raw I2S checks");

    for (uint8_t formatIndex = 0; formatIndex < 3; formatIndex++) {
        i2s_config_t i2sConfig = {
            .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
            .sample_rate = TEST_SAMPLE_RATE_HZ,
            .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
            .channel_format = formats[formatIndex],
            .communication_format = I2S_COMM_FORMAT_STAND_I2S,
            .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
            .dma_buf_count = 4,
            .dma_buf_len = 512,
            .use_apll = false,
            .tx_desc_auto_clear = false,
            .fixed_mclk = 0};

        i2s_pin_config_t i2sPins = {
            .bck_io_num = I2S_COMMON_BCLK_PIN,
            .ws_io_num = I2S_COMMON_WS_PIN,
            .data_out_num = -1,
            .data_in_num = I2S_MIC_DIN_PIN};

        esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2sConfig, 0, nullptr);
        if (err != ESP_OK) {
            Serial.printf("Microphone diagnostic: %s install failed: %s\n",
                          formatNames[formatIndex],
                          esp_err_to_name(err));
            continue;
        }

        err = i2s_set_pin(I2S_NUM_0, &i2sPins);
        if (err != ESP_OK) {
            Serial.printf("Microphone diagnostic: %s set pin failed: %s\n",
                          formatNames[formatIndex],
                          esp_err_to_name(err));
            i2s_driver_uninstall(I2S_NUM_0);
            continue;
        }

        i2s_zero_dma_buffer(I2S_NUM_0);
        delay(100);

        int32_t rawSamples[256];
        size_t bytesRead = 0;
        err = i2s_read(I2S_NUM_0, rawSamples, sizeof(rawSamples), &bytesRead, pdMS_TO_TICKS(1000));
        if (err != ESP_OK || bytesRead == 0) {
            Serial.printf("Microphone diagnostic: %s read failed: %s, bytes=%u\n",
                          formatNames[formatIndex],
                          esp_err_to_name(err),
                          (unsigned)bytesRead);
            i2s_driver_uninstall(I2S_NUM_0);
            continue;
        }

        uint32_t samplesRead = bytesRead / sizeof(int32_t);
        int32_t rawMin = INT32_MAX;
        int32_t rawMax = INT32_MIN;
        int32_t decodedPeakShift8 = 0;
        int32_t decodedPeakShift14 = 0;
        int32_t decodedPeakShift16 = 0;
        uint32_t nonZeroSamples = 0;

        Serial.printf("Microphone diagnostic: %s first samples:", formatNames[formatIndex]);
        for (uint32_t i = 0; i < samplesRead; i++) {
            int32_t raw = rawSamples[i];
            if (raw != 0) {
                nonZeroSamples++;
            }
            if (raw < rawMin) {
                rawMin = raw;
            }
            if (raw > rawMax) {
                rawMax = raw;
            }

            decodedPeakShift8 = max(decodedPeakShift8, abs(raw >> 8));
            decodedPeakShift14 = max(decodedPeakShift14, abs(raw >> 14));
            decodedPeakShift16 = max(decodedPeakShift16, abs(raw >> 16));

            if (i < 8) {
                Serial.printf(" 0x%08lX", (unsigned long)raw);
            }
        }
        Serial.println();

        Serial.printf("Microphone diagnostic: %s samples=%lu, non_zero=%lu, raw_min=%ld, raw_max=%ld, peak>>8=%ld, peak>>14=%ld, peak>>16=%ld\n",
                      formatNames[formatIndex],
                      (unsigned long)samplesRead,
                      (unsigned long)nonZeroSamples,
                      (long)rawMin,
                      (long)rawMax,
                      (long)decodedPeakShift8,
                      (long)decodedPeakShift14,
                      (long)decodedPeakShift16);

        i2s_driver_uninstall(I2S_NUM_0);
        delay(100);
    }

    Serial.println("Microphone diagnostic: complete");
}

bool MicrophoneSpeakerTest::recordMicrophone() {
    muteSpeakerDataLine();

    i2s_config_t i2sConfig = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = TEST_SAMPLE_RATE_HZ,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0};

    i2s_pin_config_t i2sPins = {
        .bck_io_num = I2S_COMMON_BCLK_PIN,
        .ws_io_num = I2S_COMMON_WS_PIN,
        .data_out_num = -1,
        .data_in_num = I2S_MIC_DIN_PIN};

    Serial.printf("Microphone test: recording %lu samples at %lu Hz\n",
                  (unsigned long)m_recordedSampleCount,
                  (unsigned long)TEST_SAMPLE_RATE_HZ);

    esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2sConfig, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: i2s_driver_install failed: %s\n", esp_err_to_name(err));
        return false;
    }

    err = i2s_set_pin(I2S_NUM_0, &i2sPins);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: i2s_set_pin failed: %s\n", esp_err_to_name(err));
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }

    err = i2s_zero_dma_buffer(I2S_NUM_0);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: i2s_zero_dma_buffer failed: %s\n", esp_err_to_name(err));
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }

    Serial.println("Microphone test: recording started");

    uint32_t samplesWritten = 0;
    uint32_t lastLogSecond = 0;
    uint64_t absoluteSum = 0;
    uint64_t windowAbsoluteSum = 0;
    int32_t peak = 0;
    int32_t windowPeak = 0;
    uint32_t validSamples = 0;
    uint32_t windowSamples = 0;
    int32_t rawSamples[128];
    while (samplesWritten < m_recordedSampleCount) {
        uint32_t samplesToRead = min((uint32_t)128, m_recordedSampleCount - samplesWritten);
        size_t bytesRead = 0;
        err = i2s_read(I2S_NUM_0,
                       rawSamples,
                       samplesToRead * sizeof(int32_t),
                       &bytesRead,
                       portMAX_DELAY);

        if (err != ESP_OK) {
            Serial.printf("Microphone test: i2s_read failed: %s\n", esp_err_to_name(err));
            i2s_driver_uninstall(I2S_NUM_0);
            return false;
        }

        uint32_t samplesRead = bytesRead / sizeof(int32_t);
        for (uint32_t i = 0; i < samplesRead; i++) {
            int32_t sample = (rawSamples[i] >> 14) * MICROPHONE_SPEAKER_TEST_GAIN;
            int16_t clippedSample = clampToInt16(sample);
            int32_t magnitude = abs((int32_t)clippedSample);

            if (samplesWritten >= TEST_DISCARD_SAMPLES) {
                if (magnitude > peak) {
                    peak = magnitude;
                }
                if (magnitude > windowPeak) {
                    windowPeak = magnitude;
                }

                absoluteSum += magnitude;
                windowAbsoluteSum += magnitude;
                validSamples++;
                windowSamples++;
            }

            m_recordedSamples[samplesWritten++] = clippedSample;
        }

        uint32_t currentSecond = samplesWritten / TEST_SAMPLE_RATE_HZ;
        if (currentSecond > lastLogSecond) {
            lastLogSecond = currentSecond;
            uint32_t windowAverage = windowSamples > 0 ? (uint32_t)(windowAbsoluteSum / windowSamples) : 0;
            Serial.printf("Microphone test: level t=%lu sec, window_peak=%ld, window_average=%lu\n",
                          (unsigned long)currentSecond,
                          (long)windowPeak,
                          (unsigned long)windowAverage);

            windowPeak = 0;
            windowAbsoluteSum = 0;
            windowSamples = 0;
        }
    }

    i2s_driver_uninstall(I2S_NUM_0);
    uint32_t average = validSamples > 0 ? (uint32_t)(absoluteSum / validSamples) : 0;
    Serial.printf("Microphone test: recording complete, peak=%ld, average=%lu\n",
                  (long)peak,
                  (unsigned long)average);

    if (peak < MICROPHONE_SPEAKER_TEST_MIN_PEAK || average < MICROPHONE_SPEAKER_TEST_MIN_AVERAGE) {
        Serial.println("Microphone test: warning, recorded signal is not valid");
        Serial.println("Microphone test: check INMP441 L/R pin. Tie L/R to GND for left channel with current firmware.");
        m_hasValidRecording = false;
        return false;
    }

    m_hasValidRecording = true;
    return true;
}

bool MicrophoneSpeakerTest::saveRecording() {
    if (!m_hasValidRecording) {
        Serial.println("Microphone test: no valid recording to save");
        return false;
    }

    const char *temporaryPath = "/recording.tmp";
    SPIFFS.remove(temporaryPath);

    File file = SPIFFS.open(temporaryPath, "w");
    if (!file) {
        Serial.printf("Microphone test: failed to open %s for writing\n", temporaryPath);
        return false;
    }

    uint32_t dataSize = m_recordedSampleCount * sizeof(int16_t);
    file.write((const uint8_t *)"RIFF", 4);
    writeLe32(file, 36 + dataSize);
    file.write((const uint8_t *)"WAVE", 4);
    file.write((const uint8_t *)"fmt ", 4);
    writeLe32(file, 16);
    writeLe16(file, 1);
    writeLe16(file, 1);
    writeLe32(file, TEST_SAMPLE_RATE_HZ);
    writeLe32(file, TEST_SAMPLE_RATE_HZ * sizeof(int16_t));
    writeLe16(file, sizeof(int16_t));
    writeLe16(file, 16);
    file.write((const uint8_t *)"data", 4);
    writeLe32(file, dataSize);
    file.write((const uint8_t *)m_recordedSamples, dataSize);
    file.close();

    SPIFFS.remove(MICROPHONE_SPEAKER_TEST_WAV_PATH);
    if (!SPIFFS.rename(temporaryPath, MICROPHONE_SPEAKER_TEST_WAV_PATH)) {
        Serial.println("Microphone test: failed to finalize recording file");
        SPIFFS.remove(temporaryPath);
        return false;
    }

    Serial.printf("Microphone test: recording saved to %s (%lu bytes)\n",
                  MICROPHONE_SPEAKER_TEST_WAV_PATH,
                  (unsigned long)(44 + dataSize));
    return true;
}

bool MicrophoneSpeakerTest::playRecording() {
    i2s_config_t i2sConfig = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = TEST_SAMPLE_RATE_HZ,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = true,
        .fixed_mclk = 0};

    i2s_pin_config_t i2sPins = {
        .bck_io_num = I2S_COMMON_BCLK_PIN,
        .ws_io_num = I2S_COMMON_WS_PIN,
        .data_out_num = I2S_SPEAKER_DOUT_PIN,
        .data_in_num = -1};

    Serial.println("Microphone test: playing recording");

    esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2sConfig, 0, nullptr);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: speaker i2s_driver_install failed: %s\n", esp_err_to_name(err));
        return false;
    }

    err = i2s_set_pin(I2S_NUM_0, &i2sPins);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: speaker i2s_set_pin failed: %s\n", esp_err_to_name(err));
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }

    err = i2s_zero_dma_buffer(I2S_NUM_0);
    if (err != ESP_OK) {
        Serial.printf("Microphone test: speaker i2s_zero_dma_buffer failed: %s\n", esp_err_to_name(err));
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }

    Frame_t frames[128];
    uint32_t samplesPlayed = 0;
    while (samplesPlayed < m_recordedSampleCount) {
        uint32_t frameCount = min((uint32_t)128, m_recordedSampleCount - samplesPlayed);
        for (uint32_t i = 0; i < frameCount; i++) {
            int16_t sample = m_recordedSamples[samplesPlayed + i];
            frames[i].left = sample;
            frames[i].right = sample;
        }

        size_t bytesWritten = 0;
        err = i2s_write(I2S_NUM_0,
                        frames,
                        frameCount * sizeof(Frame_t),
                        &bytesWritten,
                        portMAX_DELAY);

        if (err != ESP_OK) {
            Serial.printf("Microphone test: i2s_write failed: %s\n", esp_err_to_name(err));
            i2s_driver_uninstall(I2S_NUM_0);
            return false;
        }

        samplesPlayed += bytesWritten / sizeof(Frame_t);
    }

    i2s_driver_uninstall(I2S_NUM_0);
    Serial.println("Microphone test: playback complete");
    return true;
}

void MicrophoneSpeakerTest::handleSerialDownloadCommand() {
    if (!Serial.available()) {
        return;
    }

    char command = Serial.read();
    if (command != 'D' && command != 'd') {
        return;
    }

    if (!m_hasValidRecording) {
        Serial.println("DOWNLOAD_ERROR no_valid_recording");
        return;
    }

    File file = SPIFFS.open(MICROPHONE_SPEAKER_TEST_WAV_PATH, "r");
    if (!file) {
        Serial.printf("DOWNLOAD_ERROR file_not_found %s\n", MICROPHONE_SPEAKER_TEST_WAV_PATH);
        return;
    }

    if (file.size() < 44) {
        Serial.printf("DOWNLOAD_ERROR invalid_file_size %lu\n", (unsigned long)file.size());
        file.close();
        return;
    }

    Serial.printf("DOWNLOAD_BEGIN %s %lu\n", MICROPHONE_SPEAKER_TEST_WAV_PATH, (unsigned long)file.size());

    uint8_t bytes[3];
    uint16_t lineLength = 0;
    while (file.available()) {
        uint8_t validCount = 0;
        while (validCount < 3 && file.available()) {
            bytes[validCount++] = file.read();
        }
        for (uint8_t i = validCount; i < 3; i++) {
            bytes[i] = 0;
        }

        printBase64Triplet(bytes[0], bytes[1], bytes[2], validCount);
        lineLength += 4;
        if (lineLength >= 76) {
            Serial.println();
            lineLength = 0;
        }
    }

    if (lineLength > 0) {
        Serial.println();
    }
    Serial.println("DOWNLOAD_END");
    file.close();
}

void MicrophoneSpeakerTest::loop() {
    if (m_recordedSamples == nullptr) {
        delay(1000);
        return;
    }

    handleSerialDownloadCommand();

    Serial.println("------------------------------");
    Serial.println("Microphone test: 10-second cycle");
    Serial.println("Microphone test: 5 seconds recording, then 5 seconds playback");
    Serial.println("------------------------------");

    if (!recordMicrophone()) {
        Serial.println("Microphone test: recording failed");
        delay(1000);
        return;
    }

    saveRecording();

    if (!playRecording()) {
        Serial.println("Microphone test: playback failed");
        delay(1000);
        return;
    }

    handleSerialDownloadCommand();
}
