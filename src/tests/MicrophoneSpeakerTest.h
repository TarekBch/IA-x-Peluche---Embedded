#ifndef MICROPHONE_SPEAKER_TEST_H
#define MICROPHONE_SPEAKER_TEST_H

#include <Arduino.h>

class MicrophoneSpeakerTest {
private:
    int16_t *m_recordedSamples;
    uint32_t m_recordedSampleCount;
    bool m_hasValidRecording;

    bool recordMicrophone();
    bool playRecording();
    bool saveRecording();
    void handleSerialDownloadCommand();
    void runMicrophoneDiagnostics();

public:
    MicrophoneSpeakerTest();
    void begin();
    void loop();
};

#endif
