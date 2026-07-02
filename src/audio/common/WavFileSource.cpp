#include "WavFileSource.h"

static uint16_t readLe16(File &file) {
    uint8_t bytes[2];
    if (file.read(bytes, sizeof(bytes)) != sizeof(bytes)) {
        return 0;
    }
    return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
}

static uint32_t readLe32(File &file) {
    uint8_t bytes[4];
    if (file.read(bytes, sizeof(bytes)) != sizeof(bytes)) {
        return 0;
    }
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

WavFileSource::WavFileSource(FS &fs, const char *path, float volume, bool loop)
    : m_fs(fs),
      m_path(path),
      m_volume(volume),
      m_loop(loop),
      m_dataStart(0),
      m_dataSize(0),
      m_dataRead(0),
      m_channels(0),
      m_sampleRate(0),
      m_bitsPerSample(0) {
}

bool WavFileSource::begin() {
    m_file = m_fs.open(m_path, "r");
    if (!m_file) {
        Serial.printf("WAV: file not found: %s\n", m_path);
        return false;
    }

    if (!readHeader()) {
        Serial.println("WAV: unsupported or invalid file");
        m_file.close();
        return false;
    }

    Serial.printf("WAV: playing %s, %lu Hz, %u channel(s), %u-bit PCM\n",
                  m_path,
                  (unsigned long)m_sampleRate,
                  m_channels,
                  m_bitsPerSample);
    return true;
}

bool WavFileSource::readChunkHeader(char id[4], uint32_t &size) {
    if (m_file.read((uint8_t *)id, 4) != 4) {
        return false;
    }

    size = readLe32(m_file);
    return true;
}

bool WavFileSource::readHeader() {
    char id[4];
    uint32_t size = 0;

    if (!readChunkHeader(id, size) || memcmp(id, "RIFF", 4) != 0) {
        return false;
    }

    if (m_file.read((uint8_t *)id, 4) != 4 || memcmp(id, "WAVE", 4) != 0) {
        return false;
    }

    bool foundFormat = false;
    bool foundData = false;

    while (m_file.available() && (!foundFormat || !foundData)) {
        if (!readChunkHeader(id, size)) {
            return false;
        }

        if (memcmp(id, "fmt ", 4) == 0) {
            uint16_t audioFormat = readLe16(m_file);
            m_channels = readLe16(m_file);
            m_sampleRate = readLe32(m_file);
            readLe32(m_file);
            readLe16(m_file);
            m_bitsPerSample = readLe16(m_file);

            if (size > 16) {
                m_file.seek(m_file.position() + size - 16);
            }

            foundFormat = audioFormat == 1 &&
                          (m_channels == 1 || m_channels == 2) &&
                          m_bitsPerSample == 16;
        } else if (memcmp(id, "data", 4) == 0) {
            m_dataStart = m_file.position();
            m_dataSize = size;
            m_dataRead = 0;
            foundData = true;
        } else {
            m_file.seek(m_file.position() + size);
        }

        if (size % 2 == 1) {
            m_file.seek(m_file.position() + 1);
        }
    }

    return foundFormat && foundData;
}

int16_t WavFileSource::readSample16() {
    if (m_dataRead + 2 > m_dataSize) {
        return 0;
    }

    int16_t sample = (int16_t)readLe16(m_file);
    m_dataRead += 2;
    return sample;
}

int16_t WavFileSource::scaleSample(int16_t sample) {
    int32_t scaled = (int32_t)(sample * m_volume);
    if (scaled > INT16_MAX) {
        return INT16_MAX;
    }
    if (scaled < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)scaled;
}

bool WavFileSource::restartData() {
    if (!m_loop) {
        return false;
    }

    m_file.seek(m_dataStart);
    m_dataRead = 0;
    return true;
}

void WavFileSource::getFrames(Frame_t *frames, int numberFrames) {
    for (int i = 0; i < numberFrames; i++) {
        if (m_dataRead >= m_dataSize && !restartData()) {
            frames[i].left = 0;
            frames[i].right = 0;
            continue;
        }

        if (m_channels == 1) {
            int16_t sample = scaleSample(readSample16());
            frames[i].left = sample;
            frames[i].right = sample;
        } else {
            frames[i].left = scaleSample(readSample16());
            frames[i].right = scaleSample(readSample16());
        }
    }
}
