#pragma once

#include "dsp/Oversampling2x.hpp"
#include <cstdio>

namespace checks {
// Exercise in-place processing across non-aligned host blocks, including
// rapid reversals during both the filter warm-up and the crossfade.
template<class Processor, class Values>
bool drySwitch(Values v, unsigned index)
{
    for (double rate : {44100., 48000., 96000., 192000.}) {
        Processor p(rate);
        unsigned n = 0;
        const auto sample = [](int i) { return i < 0 ? 0.f : float((i * 71 % 193) - 96) / 128; };
        for (unsigned frames : {257u, 17u, 3u, 139u, 79u, 1201u, 1303u}) {
            float l[1303], r[1303];
            for (unsigned i = 0; i < frames; ++i) {
                l[i] = sample(n + i);
                r[i] = -0.5f * l[i];
            }
            const float* in[] = {l,r};
            float* out[] = {l,r};
            p.process(in, out, frames, v);
            for (unsigned i = 0; i < frames; ++i) {
                const float x = sample(int(n + i) - int(dsp::oversamplingLatency));
                if (l[i] != x || r[i] != -0.5f * x) return false;
            }
            n += frames;
            v[index] = 1 - v[index];
        }
    }
    return true;
}

// At 48 kHz, 10 kHz's third harmonic folds to 18 kHz without oversampling.
// Measure that bin and the fundamental after settling, over integer cycles.
template<class Processor, class Values>
bool alias(Values v, unsigned index)
{
    constexpr int length = 4800;
    constexpr double w = 6.283185307179586 / 48000;
    double level[2]{};
    for (int os : {0, 1}) {
        Processor p(48000);
        v[index] = float(os);
        float l[length], r[length]{};
        const float* in[] = {l,r};
        float* out[] = {l,r};
        for (int block = 0; block < 2; ++block) {
            for (int i = 0; i < length; ++i) l[i] = float(0.12589254 * std::sin(w * 10000 * i));
            p.process(in, out, length, v);
        }
        const auto bin = [&](int hz) {
            double x = 0, y = 0;
            for (int i = 0; i < length; ++i) {
                x += l[i] * std::cos(w * hz * i);
                y += l[i] * std::sin(w * hz * i);
            }
            return 2 * std::hypot(x,y) / length;
        };
        for (float s : r) if (s != 0) return false;
        if (!(bin(10000) > 0.02)) return false;
        level[os] = 20 * std::log10(std::max(bin(18000), 1e-12));
    }
    std::printf("18 kHz alias: %.2f -> %.2f dBFS (%.2f dB reduction)\n",
                level[0], level[1], level[0] - level[1]);
    return level[0] > -70 && level[1] < level[0] - 30;
}

template<class Processor, class Values>
bool switchSignal(Values v, unsigned index, double linearGain)
{
    for (double rate : {44100., 48000., 96000., 192000.}) {
        Processor p(rate);
        const auto sine = [rate](int n) { return 0.04 * std::sin(6.283185307179586 * 83 * n / rate); };
        double prev = 0;
        for (int block = 0; block < 48; ++block) {
            constexpr int size = 257;
            float l[size], r[size]{};
            const float* in[] = {l,r};
            float* out[] = {l,r};
            v[index] = float((block / 8) % 2);
            for (int i = 0; i < size; ++i) l[i] = float(sine(block * size + i));
            const auto peaks = p.process(in, out, size, v);
            if (block && !(peaks[2] > 1e-4)) return false;
            for (int i = 0; i < size; ++i) {
                const int n = block * size + i - int(dsp::oversamplingLatency);
                if (r[i] != 0 || !(std::abs(l[i] - prev) < 0.02)) return false;
                if (linearGain && n > 128 && std::abs(l[i] - linearGain * sine(n)) > 1e-5) return false;
                prev = l[i];
            }
        }
    }
    return true;
}
}
