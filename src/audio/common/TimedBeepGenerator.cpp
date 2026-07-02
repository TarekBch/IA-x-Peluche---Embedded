#include <math.h>
#include "TimedBeepGenerator.h"

TimedBeepGenerator::TimedBeepGenerator(int sample_rate, int frequency, float magnitude, uint32_t duration_ms, uint32_t silence_ms) {
    m_sample_rate = sample_rate;
    m_frequency = frequency;
    m_magnitude = magnitude;
    m_total_frames = ((uint64_t)sample_rate * duration_ms) / 1000;
    m_silence_frames = ((uint64_t)sample_rate * silence_ms) / 1000;
    m_frames_written = 0;
    m_current_position = 0;
}

void TimedBeepGenerator::getFrames(Frame_t *frames, int number_frames) {
    float full_wave_samples = (float)m_sample_rate / m_frequency;
    float step_per_sample = M_TWOPI / full_wave_samples;
    bool continuous = m_total_frames == 0;

    for (int i = 0; i < number_frames; i++) {
        if (!continuous && m_silence_frames > 0 && m_frames_written >= m_total_frames + m_silence_frames) {
            m_frames_written = 0;
            m_current_position = 0;
        }

        bool beeping = continuous || (!continuous && m_frames_written < m_total_frames);
        if (beeping) {
            int16_t sample = 30000 * m_magnitude * sin(m_current_position);
            frames[i].left = sample;
            frames[i].right = sample;

            m_current_position += step_per_sample;
            if (m_current_position > M_TWOPI) {
                m_current_position -= M_TWOPI;
            }

            if (!continuous) {
                m_frames_written++;
            }
        } else {
            frames[i].left = 0;
            frames[i].right = 0;
            if (m_silence_frames > 0) {
                m_frames_written++;
            }
        }
    }
}
