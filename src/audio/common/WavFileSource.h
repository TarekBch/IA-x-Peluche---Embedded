#ifndef WAV_FILE_SOURCE_H
#define WAV_FILE_SOURCE_H

#include <Arduino.h>
#include <FS.h>

#include "SampleSource.h"

class WavFileSource : public SampleSource {
private:
    FS &m_fs;
    const char *m_path;
    float m_volume;
    bool m_loop;
    File m_file;
    uint32_t m_dataStart;
    uint32_t m_dataSize;
    uint32_t m_dataRead;
    uint16_t m_channels;
    uint32_t m_sampleRate;
    uint16_t m_bitsPerSample;

    bool readHeader();
    bool readChunkHeader(char id[4], uint32_t &size);
    int16_t readSample16();
    int16_t scaleSample(int16_t sample);
    bool restartData();

public:
    WavFileSource(FS &fs, const char *path, float volume, bool loop);
    bool begin();
    virtual int sampleRate() { return (int)m_sampleRate; }
    virtual void getFrames(Frame_t *frames, int numberFrames);
};

#endif
