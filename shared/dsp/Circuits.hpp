#pragma once

#include "DriveModels.hpp"
#include <algorithm>
#include <cmath>

namespace dsp::drive {
// Circuit Drive Standard.jsfx. The first eleven models are memoryless.
// Solve their operating points and build the transfer curves before run().
class Circuits {
    static constexpr int half = 2048;
    double table[transformerEI][2*half + 1]{};
    const double indexScale = half / std::log(513.0);

    template<class Above>
    static double solve(double high, Above above) noexcept
    {
        double low = 0;
        for (int i = 0; i < 36; ++i) {
            const double mid = (low + high) / 2;
            if (above(mid)) high = mid;
            else low = mid;
        }
        return (low + high) / 2;
    }
    static double diode(double x, double a, double b, double ris) noexcept
    {
        if (x < 0) std::swap(a, b);
        const double mag = std::abs(x);
        const double hi = std::min(mag, a * std::log(2 + mag / ris));
        return std::copysign(solve(hi, [=](double v) {
            return v + ris * (std::exp(v/a) - std::exp(-v/b)) > mag;
        }), x);
    }
    static double plate(double grid) noexcept
    {
        return solve(350, [=](double p) {
            const double z = 600 * (0.01 + grid / std::sqrt(300 + p*p));
            const double soft = std::max(z, 0.0) + std::log1p(std::exp(-std::abs(z)));
            return p + 150000 * 2.0 * std::pow(p * soft / 600, 1.4) / 1060 > 350;
        });
    }
    static double pair(double x) noexcept
    {
        const double scale = 0.04 / std::pow(300 / 4.2 - 62, 1.5);
        return std::copysign(solve(300, [=](double d) {
            const double a = std::max(0.0, -62 + std::abs(x) + (300 - d) / 4.2);
            const double b = std::max(0.0, -62 - std::abs(x) + (300 + d) / 4.2);
            return d > 750 * scale * (a*std::sqrt(a) - b*std::sqrt(b));
        }), x);
    }
    static double collector(double base) noexcept
    {
        const double bias = 0.02585 * std::log(1e11);
        const double forward = 0.001 * std::exp(std::min(1.2 - bias, base) / 0.02585);
        return solve(9.001, [=](double c) {
            return c + 4700 * (forward * (1 - 2 * std::exp(-c / 0.02585)) + 1e-14) > 9;
        });
    }
    static double drain(double gate) noexcept
    {
        const double g = std::max(0.0, gate + 2);
        return solve(9, [=](double d) {
            return d + 2200 * 0.0005 * (d < g ? d * (2*g - d) : g*g) > 9;
        });
    }
    const double plateQ = plate(-1.5), collectorQ = collector(0), drainQ = drain(-0.8);
    double raw(unsigned mode, double x) const noexcept
    {
        switch (mode) {
        case silicon: return diode(x, 0.045, 0.045, 1.04e-6);
        case germanium: return diode(x * 0.5, 0.035, 0.035, 1.89e-4);
        case ledShunt: return diode(x * 2.5, 0.065, 0.065, 2.03e-12);
        case asymSi: return diode(x, 0.045, 0.09, 1.04e-6);
        case feedback: return std::clamp(x + diode((51/4.7)*x, 0.045, 0.045, 5.304e-5), -4.5, 4.5);
        case ax7: return plateQ - plate(-1.5 + 2*x);
        case pushPull: return pair(40*x);
        case bjt: return collectorQ - collector(0.02*x);
        case jfet: return drainQ - drain(-0.8 + 1.1*x);
        case differential: return std::tanh(x);
        default: return std::clamp(x, -1.0, 1.0);
        }
    }
public:
    Circuits() noexcept
    {
        for (unsigned mode = 0; mode < transformerEI; ++mode) {
            const double slope = 500 * (raw(mode, 0.001) - raw(mode, -0.001));
            for (int i = -half; i <= half; ++i) {
                const double x = std::copysign(0.25 * std::expm1(std::abs(i) / indexScale), i);
                table[mode][i + half] = i ? raw(mode, x) / slope : 0;
            }
        }
    }
    double lookup(unsigned mode, double x) const noexcept
    {
        const double offset = std::min(double(half), indexScale * std::log1p(4 * std::abs(x)));
        const double pos = half + std::copysign(offset, x);
        const int index = std::min(2*half - 1, int(pos));
        const auto* row = table[mode];
        return row[index] + (pos - index) * (row[index+1] - row[index]);
    }
};
inline const Circuits circuits;

// Each route and stereo channel owns separate material state. Time constants
// are evaluated at the current processing rate, including when 2x is on.
struct Material {
    double magnetization = 0, envelope = 0;
    struct Response {
        double relaxation, envelopeRate, drive, bias, coercivity, remanence, headroom, divisor;
    };
    static Response response(unsigned mode, double rate) noexcept
    {
        const auto k = [rate](double seconds) { return -std::expm1(-1 / (seconds * rate)); };
        switch (mode) {
        case transformerEI: return {k(0.018), 0, 1.3, 0, 0.22, 0.16, 2, 1.462};
        case transformerLine: return {k(0.0025), 0, 1.8, 0, 0.11, 0.36, 3, 3.406};
        case ferric: return {k(0.035), k(0.08), 1/1.6, 0.18, 0.31, 0.13, 1.6, 1.811};
        default: return {k(0.012), k(0.018), 1/1.25, 0.42, 0.16, 0.24, 1.25, 2.395};
        }
    }
    double process(double x, const Response& r) noexcept
    {
        envelope += r.envelopeRate * (std::abs(x) - envelope);
        const double input = x * (1 + r.bias * envelope);
        const double target = std::tanh(r.drive * (input - r.coercivity * magnetization));
        magnetization += r.relaxation * (target - magnetization);
        const double flux = input - r.remanence * magnetization;
        return r.headroom * std::tanh(flux / r.headroom) / r.divisor;
    }
};
}
