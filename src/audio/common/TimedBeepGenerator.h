#ifndef __timed_beep_generator_h__
#define __timed_beep_generator_h__

#include "SampleSource.h"

class TimedBeepGenerator : public SampleSource {
private:
    int m_sample_rate;
    int m_frequency;
    float m_magnitude;
    uint32_t m_total_frames;
    uint32_t m_silence_frames;
    uint32_t m_frames_written;
    float m_current_position;

public:
    TimedBeepGenerator(int sample_rate, int frequency, float magnitude, uint32_t duration_ms, uint32_t silence_ms = 0);
    virtual int sampleRate() { return m_sample_rate; }
    virtual void getFrames(Frame_t *frames, int number_frames);
};

#endif
