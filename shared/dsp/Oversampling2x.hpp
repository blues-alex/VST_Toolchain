#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace dsp {
// 129-tap linear-phase half-band FIR. Each filter contributes 64 samples
// at 2x, i.e. 32 host frames. Only the odd phase needs a convolution.
inline constexpr unsigned oversamplingLatency = 64;

class HalfBand2x {
    static constexpr unsigned size = oversamplingLatency, half = size / 2;
    static_assert((size & (size - 1)) == 0);
    struct History {
        double data[size]{};
        unsigned head = 0;
        void push(double x) noexcept
        {
            head = (head - 1) & (size - 1);
            data[head] = x;
        }
        double operator[](unsigned age) const noexcept { return data[(head + age) & (size - 1)]; }
    } input, odd, output;

    // Blackman-windowed sinc, normalized to unity DC gain on each phase.
    inline static const auto weights = [] {
        constexpr double pi = 3.14159265358979323846;
        std::array<double, half> taps{};
        double sum = 0;
        for (unsigned i = 0; i < half; ++i) {
            const double t = pi * (size - 1 - 2 * i) / size;
            const double window = 0.42 + 0.5 * std::cos(t) + 0.08 * std::cos(2 * t);
            const double a = t * half;
            taps[i] = window * std::sin(a) / a;
            sum += 2 * taps[i];
        }
        for (auto& tap : taps) tap /= sum;
        return taps;
    }();

    static double interpolate(const History& h) noexcept
    {
        double sum = 0;
        for (unsigned i = 0; i < half; ++i)
            sum += weights[i] * (h[i] + h[size - 1 - i]);
        return sum;
    }

public:
    float push(float x) noexcept
    {
        input.push(x);
        return float(input[half]);
    }
    float between() const noexcept { return float(interpolate(input)); }

    // At even output time 2n the most recent odd sample is 2n-1. Keep
    // the linear Dry component out of the FIR, time-aligned with Wet.
    float down(float even, float nextOdd, float direct) noexcept
    {
        output.push(0.5 * even + direct);
        const double result = output[half] + 0.5 * interpolate(odd);
        odd.push(nextOdd);
        return float(result);
    }
};

// Engine::process accepts an optional final stereo buffer for the linear
// Dry contribution. At 2x it writes Wet and Dry separately. The first four
// peak slots are always measured at the host pins; later slots are LEDs.
template<class Engine, class Values, class Peaks, unsigned Switch>
class Oversampling2x {
    static constexpr unsigned delay = oversamplingLatency / 2;
    Engine native, doubled;
    HalfBand2x filters[2];
    float delayed[2][delay]{};
    unsigned position = 0, warmup = 0;
    bool first = true, enabled = false;
    double mix = 0, fadeStep;

public:
    explicit Oversampling2x(double rate) noexcept
        : native(rate), doubled(2 * rate), fadeStep(1.0 / std::max(1.0, 0.005 * rate)) {}

    Peaks process(const float** in, float** out, uint32_t frames, const Values& parameters) noexcept
    {
        Peaks peaks{};
        if (!frames) return peaks;
        Values v = parameters;
        const bool requested = v[Switch] >= 0.5f;
        v[Switch] = 0; // A quality change must not restart parameter ramps.
        if (first) {
            enabled = requested;
            mix = enabled ? 1 : 0;
            first = false;
        } else if (enabled != requested) {
            enabled = requested;
            // Resume from the active physical/envelope state. Run both paths
            // until the new delay lines are full, then crossfade for 5 ms.
            if (enabled && mix == 0) {
                doubled.resumeFrom(native, v);
                warmup = oversamplingLatency;
            } else if (!enabled && mix == 1) {
                native.resumeFrom(doubled, v);
                warmup = oversamplingLatency;
            } else warmup = 0;
        }

        constexpr uint32_t chunk = 64;
        float base[2][chunk], high[2][chunk * 2], dry[2][chunk * 2];
        const float* baseIn[] = {base[0], base[1]};
        const float* highIn[] = {high[0], high[1]};
        float* baseOut[] = {base[0], base[1]};
        float* highOut[] = {high[0], high[1]};
        float* direct[] = {dry[0], dry[1]};
        for (uint32_t offset = 0; offset < frames;) {
            const auto n = std::min(chunk, frames - offset);
            const bool runBase = !enabled || mix < 1, runHigh = enabled || mix > 0;
            for (unsigned c = 0; c < 2; ++c) {
                for (uint32_t i = 0; i < n; ++i) {
                    const float x = in[c][offset + i];
                    peaks[c] = std::max(peaks[c], std::abs(x));
                    base[c][i] = filters[c].push(x);
                    if (runHigh) {
                        high[c][2*i] = base[c][i];
                        high[c][2*i+1] = filters[c].between();
                    }
                }
            }
            const auto leds = [&](const Peaks& block) {
                for (unsigned i = 4; i < peaks.size(); ++i) peaks[i] = std::max(peaks[i], block[i]);
            };
            if (runBase) leds(native.process(baseIn, baseOut, n, v));
            if (runHigh) leds(doubled.process(highIn, highOut, 2*n, v, direct));
            for (uint32_t i = 0; i < n; ++i) {
                if (warmup) --warmup;
                else if (enabled) mix = std::min(1.0, mix + fadeStep);
                else mix = std::max(0.0, mix - fadeStep);
                for (unsigned c = 0; c < 2; ++c) {
                    const float a = delayed[c][position];
                    if (runBase) delayed[c][position] = base[c][i];
                    const float b = runHigh ? filters[c].down(high[c][2*i], high[c][2*i+1], dry[c][2*i]) : 0;
                    const float y = mix == 0 ? a : mix == 1 ? b : float(a + mix * (double(b) - a));
                    out[c][offset + i] = y;
                    peaks[c + 2] = std::max(peaks[c + 2], std::abs(y));
                }
                position = (position + 1) % delay;
            }
            offset += n;
        }
        return peaks;
    }
};
}
