#include "DistrhoUI.hpp"
#include "Parameters.hpp"
#include "gui/Theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

START_NAMESPACE_DISTRHO

class GainUI final : public UI {
public:
    GainUI() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true)
    {
        loadSharedResources();
    }

private:
    float values[params::count] = {params::defaultDb};
    bool dragging = false;
    float startY = 0, startDb = 0;

    void parameterChanged(uint32_t index, float value) override
    {
        if (index < params::count && values[index] != value) {
            values[index] = value;
            repaint();
        }
    }

    void update(uint32_t index, float value)
    {
        parameterChanged(index, value);
        setParameterValue(index, value);
    }

    bool onMouse(const MouseEvent& ev) override
    {
        if (ev.button != 1)
            return false;
        if (!ev.press) {
            if (!dragging)
                return false;
            dragging = false;
            editParameter(params::gain, false);
            return true;
        }
        const float x = ev.pos.getX(), y = ev.pos.getY();
        if (x >= 252 && x <= 340 && y >= 14 && y <= 42) {
            editParameter(params::bypass, true);
            update(params::bypass, values[params::bypass] < 0.5f);
            editParameter(params::bypass, false);
            return true;
        }
        if (std::hypot(x - 180, y - 134) > 70)
            return false;
        dragging = true;
        startY = y;
        startDb = values[params::gain];
        editParameter(params::gain, true);
        return true;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        if (!dragging)
            return false;
        const float db = startDb + (startY - ev.pos.getY()) * 0.25f;
        update(params::gain, std::clamp(db, params::minDb, params::maxDb));
        return true;
    }

    void box(float x, float y, float w, float h, const theme::Color& color)
    {
        beginPath();
        roundedRect(x, y, w, h, 4);
        fillColor(color);
        fill();
    }

    void label(float x, float y, float size, const char* str, const theme::Color& color)
    {
        fontSize(size);
        fillColor(color);
        text(x, y, str, nullptr);
    }

    void meter(float x, float peak, const char* name)
    {
        const float db = 20 * std::log10(std::max(peak, 0.001f));
        const float height = 128 * std::clamp((db + 60) / 60, 0.0f, 1.0f);
        box(x - 5, 68, 10, 128, theme::surface);
        if (height > 0)
            box(x - 5, 196 - height, 10, height, peak > 1 ? theme::clip : theme::accent);
        label(x, 215, 11, name, theme::muted);
    }

    void onNanoDisplay() override
    {
        const bool bypass = values[params::bypass] >= 0.5f;
        const float db = values[params::gain];
        const float fraction = (db - params::minDb) / (params::maxDb - params::minDb);
        fontFace(NANOVG_DEJAVU_SANS_TTF);
        box(0, 0, 360, 240, theme::background);
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        label(20, 28, 18, DISTRHO_PLUGIN_NAME, theme::text);
        textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
        box(252, 14, 88, 28, bypass ? theme::active : theme::surface);
        label(296, 28, 11, "BYPASS", bypass ? theme::background : theme::muted);
        meter(45, values[params::inputPeak], "IN");
        meter(315, values[params::outputPeak], "OUT");

        constexpr float pi = 3.14159265f;
        const float start = 0.75f * pi;
        lineCap(ROUND);
        strokeWidth(7);
        beginPath();
        arc(180, 134, 63, start, start + 1.5f * pi, CW);
        strokeColor(theme::track);
        stroke();
        if (fraction > 0) {
            beginPath();
            arc(180, 134, 63, start, start + fraction * 1.5f * pi, CW);
            strokeColor(bypass ? theme::muted : theme::accent);
            stroke();
        }
        char number[24];
        std::snprintf(number, sizeof(number), "%+.1f", db);
        label(180, 129, 30, number, theme::text);
        label(180, 155, 13, "dB", theme::muted);
        label(180, 195, 12, "GAIN", theme::muted);
    }
};

UI* createUI() { return new GainUI; }

END_NAMESPACE_DISTRHO
