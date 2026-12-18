#include "dsp/StereoGain.hpp"
#include <cstdio>

int main()
{
    dsp::StereoGain gain;
    gain.reset(48000, -6.0206f, false);
    float left[] = {-1.0f, 0.4f}, right[] = {0.5f, 0.0f};
    const float* inputs[] = {left, right};
    float* outputs[] = {left, right};
    const auto peaks = gain.process(inputs, outputs, 2, -6.0206f, false);
    if (std::abs(left[0] + 0.5f) > 1e-5f || std::abs(right[0] - 0.25f) > 1e-5f ||
        peaks.input != 1.0f || std::abs(peaks.output - 0.5f) > 1e-5f) {
        std::puts("Incorrect in-place stereo gain or peaks");
        return 1;
    }
    // 5 ms at 48 kHz, across multiple callbacks, then exact unity in bypass.
    float previous = 0.5f;
    for (int i = 0; i < 241; ++i) {
        left[0] = 1.0f;
        gain.process(inputs, outputs, 1, -6.0206f, true);
        if (left[0] < previous || left[0] - previous > 0.003f || (i >= 239 && left[0] != 1.0f)) {
            std::puts("Invalid bypass transition");
            return 1;
        }
        previous = left[0];
    }
}
