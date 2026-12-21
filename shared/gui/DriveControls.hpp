#pragma once

#include "NanoVG.hpp"
#include "dsp/DriveModels.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace gui {
class DriveControls {
    using VG = DGL_NAMESPACE::NanoVG;
    using Color = DGL_NAMESPACE::Color;
    const dsp::drive::ModelOrder& order;
    float x, y, width, row, top, sx, sy;
    const char* target;
    int hover = -1;
    float anchor = 0, initial = 0;
    bool dragged = false;
    static constexpr float half = 29;
    int item(float px, float py) const
    {
        if (px < x || px >= x + width || py < top || py >= top + row * dsp::drive::modelCount) return -1;
        return int((py - top) / row);
    }
public:
    bool open = false;
    DriveControls(const dsp::drive::ModelOrder& list, float left, float upper, float w,
                  float itemHeight, float switchX = 0, float switchY = 0, const char* label = nullptr)
        : order(list), x(left), y(upper), width(w), row(itemHeight),
          top(y > row * dsp::drive::modelCount + 10 ? y - 6 - row * dsp::drive::modelCount : y + 44),
          sx(switchX), sy(switchY), target(label) {}
    bool onMenu(float px, float py) const { return px >= x && px <= x + width && py >= y && py <= y + 38; }
    bool onSwitch(float px, float py) const
    {
        return target && std::abs(py - sy) <= 19 && px >= sx - (std::strlen(target) > 3 ? 135 : 78) && px <= sx + 70;
    }
    bool highlight(float px, float py)
    {
        const int next = item(px, py);
        if (next == hover) return false;
        hover = next;
        return true;
    }
    int close(float px, float py)
    {
        open = false;
        hover = -1;
        const int i = item(px, py);
        return i < 0 ? -1 : int(order.index(dsp::drive::Model(i)));
    }
    float scroll(float current, float delta) const
    {
        const auto m = order.models[unsigned(current)];
        return float(order.index(dsp::drive::Model(std::clamp(int(m) + int(delta), 0, int(dsp::drive::modelCount)-1))));
    }
    void start(float px, float value) { anchor = px; initial = value; dragged = false; }
    float route(float px, bool release = false)
    {
        if (std::abs(px - anchor) >= 3) dragged = true;
        if (dragged) return float(px >= sx);
        if (!release) return initial;
        return std::abs(anchor - sx) <= half ? 1 - initial : float(anchor > sx);
    }
    void draw(VG& vg, Color accent, unsigned index, bool mix = false, bool moving = false) const
    {
        const auto bg = Color::fromHTML("#111418"), edge = Color::fromHTML("#3c424a");
        const auto ink = Color::fromHTML("#f2f0e6"), muted = Color::fromHTML("#a6b0ba");
        const auto box = [&](float a, float b, float w, float h, float r, Color c) {
            vg.beginPath(); vg.roundedRect(a,b,w,h,r); vg.fillColor(c); vg.fill();
        };
        const auto label = [&](float a, float b, float size, const char* text, Color color, int align = VG::ALIGN_LEFT) {
            vg.textAlign(align | VG::ALIGN_MIDDLE); vg.fontSize(size); vg.fillColor(color); vg.text(a,b,text,nullptr);
        };
        if (target) {
            if (std::abs(sy - y) < 40) label(sx, sy - 35, 11, "TARGET", accent, VG::ALIGN_CENTER);
            label(sx - half - 10, sy, 14, target, mix ? muted : ink, VG::ALIGN_RIGHT);
            label(sx + half + 10, sy, 14, "Mix", mix ? ink : muted);
            box(sx - half, sy - 14, half * 2, 28, 14, moving ? accent : edge);
            box(sx - half + 1, sy - 13, half * 2 - 2, 26, 13, bg);
            vg.beginPath(); vg.circle(sx + (mix ? 15 : -15), sy, 10); vg.fillColor(accent); vg.fill();
        }
        const unsigned model = order.models[index];
        label(x, y - 16, 11, "CIRCUIT", accent);
        box(x, y, width, 38, 6, open ? accent : edge);
        box(x + 1, y + 1, width - 2, 36, 5, bg);
        label(x + 12, y + 19, width < 220 ? 13 : 14, dsp::drive::modelNames[model], ink);
        const float ax = x + width - 18, dy = open ? -2 : 2;
        vg.beginPath(); vg.moveTo(ax - 5, y + 19 - dy); vg.lineTo(ax, y + 19 + dy);
        vg.lineTo(ax + 5, y + 19 - dy); vg.strokeWidth(2); vg.strokeColor(accent); vg.stroke();
        if (!open) return;
        const float height = row * dsp::drive::modelCount;
        box(x - 2, top - 2, width + 4, height + 4, 6, edge);
        box(x, top, width, height, 4, bg);
        for (unsigned i = 0; i < dsp::drive::modelCount; ++i) {
            const float ty = top + row * i;
            if (hover == int(i)) box(x, ty, width, row, 4, Color::fromHTML("#394049"));
            if (i == model) box(x + 5, ty + 5, 3, row - 10, 1, accent);
            label(x + 14, ty + row/2, 13, dsp::drive::modelNames[i], i == model ? accent : ink);
        }
    }
};
}
