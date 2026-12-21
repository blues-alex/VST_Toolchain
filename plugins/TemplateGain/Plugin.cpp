#include "DistrhoPlugin.hpp"
#include "Parameters.hpp"
#include "dsp/ScopedNoDenormals.hpp"
#include "dsp/StereoGain.hpp"

START_NAMESPACE_DISTRHO

class GainPlugin final : public Plugin {
public:
    GainPlugin() : Plugin(params::count, 0, 0) {}

    uint32_t getVersion() const override { return d_version(0, 1, 0); }

    void initParameter(uint32_t index, Parameter& p) override
    {
        switch (index) {
        case params::gain:
            p.name = "Gain";
            p.symbol = "gain";
            p.unit = "dB";
            p.hints = kParameterIsAutomatable;
            p.ranges.min = params::minDb;
            p.ranges.max = params::maxDb;
            p.ranges.def = params::defaultDb;
            break;
        case params::bypass:
            p.initDesignation(kParameterDesignationBypass);
            break;
        case params::inputPeak:
        case params::outputPeak:
            p.name = index == params::inputPeak ? "Input peak" : "Output peak";
            p.symbol = index == params::inputPeak ? "input_peak" : "output_peak";
            p.hints = kParameterIsOutput;
            p.ranges.max = 4.0f;
            break;
        }
    }

    float getParameterValue(uint32_t index) const override
    {
        return index < params::count ? values[index] : 0.0f;
    }

    void setParameterValue(uint32_t index, float value) override
    {
        if (index == params::gain)
            values[index] = std::clamp(value, params::minDb, params::maxDb);
        if (index == params::bypass)
            values[index] = value >= 0.5f;
    }

    void activate() override
    {
        gain.reset(getSampleRate(), values[params::gain], values[params::bypass]);
        values[params::inputPeak] = values[params::outputPeak] = 0.0f;
    }

    void run(const float** inputs, float** outputs, uint32_t frames) override
    {
        const dsp::ScopedNoDenormals guard;
        const auto peaks = gain.process(inputs, outputs, frames, values[params::gain], values[params::bypass]);
        values[params::inputPeak] = std::min(peaks.input, 4.0f);
        values[params::outputPeak] = std::min(peaks.output, 4.0f);
    }

private:
    float values[params::count] = {params::defaultDb};
    dsp::StereoGain gain;
};

Plugin* createPlugin() { return new GainPlugin; }

END_NAMESPACE_DISTRHO
