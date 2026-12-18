#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace dsp {
struct Peaks {
    float input = 0.0f;
    float output = 0.0f;
};

class StereoGain {
public:
    void reset(double sampleRate, float db, bool bypass) noexcept
    {
        rampLength = std::max(1u, static_cast<unsigned>(sampleRate * 0.005));
        current = target = linear(db, bypass);
        remaining = 0;
    }

    Peaks process(const float** inputs, float** outputs, uint32_t frames,
                  float db, bool bypass) noexcept
    {
        const float next = linear(db, bypass);
        if (next != target) {
            target = next;
            remaining = rampLength;
            step = (target - current) / rampLength;
        }

        Peaks peaks;
        for (uint32_t i = 0; i < frames; ++i) {
            if (remaining > 0) {
                current += step;
                if (--remaining == 0)
                    current = target;
            }
            for (unsigned ch = 0; ch < 2; ++ch) {
                const float sample = inputs[ch][i];
                const float result = sample * current;
                outputs[ch][i] = result;
                peaks.input = std::max(peaks.input, std::abs(sample));
                peaks.output = std::max(peaks.output, std::abs(result));
            }
        }
        return peaks;
    }

private:
    static float linear(float db, bool bypass) noexcept
    {
        return bypass ? 1.0f : std::pow(10.0f, db / 20.0f);
    }
    unsigned rampLength = 1, remaining = 0;
    float current = 1.0f, target = 1.0f, step = 0.0f;
};
}
