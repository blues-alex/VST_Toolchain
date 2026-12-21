#pragma once

#include "Circuits.hpp"

namespace dsp::drive {
// Match AC RMS on the same -18 dBFS peak, 1 kHz / 48 kHz reference for
// every circuit. Even static curves can have harmonics near Nyquist.
struct DriveCalibration {
    static constexpr double reference = 0.12589254117941673;
    struct Gain { double input, output; };
    Gain gains[modelCount][101]{};

    DriveCalibration() noexcept
    {
        constexpr int period = 48;
        double sine[period], meanAbs = 0;
        for (int i = 0; i < period; ++i) {
            sine[i] = std::sin(6.283185307179586 * i / period);
            meanAbs += std::abs(sine[i]) / period;
        }
        for (unsigned mode = 0; mode < modelCount; ++mode) {
            const auto response = Material::response(mode, 48000);
            for (unsigned step = 1; step <= 100; ++step) {
                const double amount = step / 100.0;
                const double peak = 0.5 * amount + 2.5 * amount * amount;
                Material state;
                if (mode >= transformerEI) {
                    // Seed the envelope and let the magnetic transient decay
                    // before measuring, especially at low transformer drive.
                    state.envelope = peak * meanAbs;
                    for (int cycle = 0; cycle < 16; ++cycle)
                        for (double sample : sine) state.process(peak * sample, response);
                }
                double sum = 0, power = 0;
                for (double sample : sine) {
                    const double x = peak * sample;
                    const double y = mode < transformerEI ? circuits.lookup(mode, x) : state.process(x, response);
                    sum += y;
                    power += y*y;
                }
                const double mean = sum / period;
                gains[mode][step] = {peak / reference, reference / std::sqrt(2 * (power / period - mean*mean))};
            }
            gains[mode][0] = gains[mode][1]; // fade from bypass over the first percent
        }
    }
    Gain at(unsigned mode, double amount) const noexcept
    {
        const int i = std::clamp(int(amount), 0, 99);
        const auto a = gains[mode][i], b = gains[mode][i+1];
        const double input = a.input + (b.input - a.input) * (amount - i);
        // Interpolate total gain to avoid a level bump at low Drive settings.
        const double total = a.input*a.output + (b.input*b.output - a.input*a.output) * (amount - i);
        return {input, total / input};
    }
};
inline const DriveCalibration calibration;

class Saturation {
    struct Channel { Material material; double dc = 0; };
    struct Path {
        unsigned mode = silicon;
        Channel channels[4]{}; // Wet L/R and Mix L/R
        DriveCalibration::Gain gain{};
        double process(double x, unsigned channel, const Material::Response& response, double dcRate,
                       double& residual) noexcept
        {
            auto& state = channels[channel];
            const double u = gain.input * x;
            const double y = mode < transformerEI ? circuits.lookup(mode, u) : state.material.process(u, response);
            const double slope = mode < transformerEI ? 1 : 1 / response.divisor;
            residual = std::abs((y - u * slope) * gain.output);
            const double result = gain.output * y;
            state.dc += dcRate * (result - state.dc);
            return result - state.dc;
        }
    } current, previous;
    double dcRate, fadeStep, fade = 1;
    Material::Response responses[modelCount]{};
public:
    explicit Saturation(double rate) noexcept
        : dcRate(-std::expm1(-6.283185307179586 * 5 / rate)), fadeStep(1 / (0.006 * rate))
    {
        for (unsigned m = transformerEI; m < modelCount; ++m) responses[m] = Material::response(m, rate);
    }
    void resumeFrom(const Saturation& source) noexcept
    {
        current = source.current;
        previous = source.previous;
        fade = source.fade;
    }
    void beginFrame(unsigned mode, double amount, bool reset) noexcept
    {
        if (reset) {
            current = {};
            current.mode = mode;
            fade = 1;
        } else if (mode != current.mode && fade == 1) {
            previous = current;
            current = {};
            current.mode = mode;
            fade = 0;
        }
        fade = std::min(1.0, fade + fadeStep);
        current.gain = calibration.at(current.mode, amount);
        if (fade < 1) previous.gain = calibration.at(previous.mode, amount);
    }
    double process(double x, unsigned channel, double& residual) noexcept
    {
        const double y = current.process(x, channel, responses[current.mode], dcRate, residual);
        if (fade == 1) return y;
        double oldError;
        const double old = previous.process(x, channel, responses[previous.mode], dcRate, oldError);
        residual = oldError + (residual - oldError) * fade;
        return old + (y - old) * fade;
    }
};

// Advance once per stereo frame, independently of other plugin automation.
class Drive {
    struct Ramp {
        double value = 0, target = 0, step = 0;
        int remaining = 0;
        void set(double next, int frames) noexcept
        {
            if (frames && next == target) return;
            remaining = frames;
            target = next;
            if (frames) step = (next - value) / frames;
            else value = next;
        }
        void advance() noexcept
        {
            if (remaining) value = --remaining ? value + step : target;
        }
    } amount, route;
    Saturation sat;
    int ramp;
    Model model = silicon;
    double active = 0;
    bool first = true;
public:
    explicit Drive(double rate) noexcept : sat(rate), ramp(std::max(1, int(0.005 * rate + 0.5))) {}
    void set(double depth, Model circuit, double full = 0) noexcept
    {
        model = circuit;
        amount.set(depth, first ? 0 : ramp);
        route.set(full, first ? 0 : ramp);
        first = false;
    }
    void resumeFrom(const Drive& source) noexcept
    {
        sat.resumeFrom(source.sat);
        active = source.active;
        first = false;
        amount.set(source.amount.value, 0);
        route.set(source.route.value, 0);
    }
    void beginFrame() noexcept
    {
        amount.advance();
        route.advance();
        if (amount.value > 0) sat.beginFrame(model, amount.value, active == 0);
        active = std::clamp(amount.value, 0.0, 1.0);
    }
    struct Output { double signal, direct, error; };
    // Keep the two circuits warm across route changes. Only the linear dry
    // contribution can bypass the decimation filter without aliasing.
    Output parallel(unsigned c, double dry, double wet, double gain) noexcept
    {
        const double linearWet = gain * wet;
        if (!active) return {linearWet, dry, 0};
        double wetError, mixError;
        const double a = sat.process(wet, c, wetError);
        const double b = sat.process(dry + linearWet, c + 2, mixError);
        const double full = route.value;
        return {linearWet + active * ((1 - full) * gain * a + full * b - linearWet),
                (1 - active * full) * dry, active * ((1 - full) * gain * wetError + full * mixError)};
    }
    Output insert(unsigned c, double input, double mix) noexcept
    {
        if (!active) return {0, input, 0};
        double error;
        const double y = sat.process(input, c, error);
        const double blend = active * mix;
        return {blend * y, (1 - blend) * input, blend * error};
    }
};
}
