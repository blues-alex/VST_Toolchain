#pragma once
#include "DistrhoUI.hpp"
#include "Window.hpp"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <string>

namespace gui {
// Defer the host gesture until a drag, a confirmed entry or a reset.
template<class Param, Param none, const auto& Specs>
class NumericUI : public DISTRHO_NAMESPACE::UI {
protected:
    enum class Part { other, knob, value, frequencyValue };
private:
    using ClickClock = std::chrono::steady_clock;
    ClickClock::time_point clickTime{};
    float clickX = 0, clickY = 0;
    Part lastPart = Part::other;
    std::string digits;
    std::size_t caret = 0;
    bool selected = false, changed = false;
    virtual void send(Param, float) = 0;

    void erase(bool backwards)
    {
        if (selected) {
            digits.clear();
            caret = 0;
            selected = false;
        } else if (backwards && caret) digits.erase(--caret, 1);
        else if (!backwards && caret < digits.size()) digits.erase(caret, 1);
        else return;
        changed = true;
    }
    void uiFocus(bool focused, DGL_NAMESPACE::CrossingMode) override
    {
        if (!focused) {
            finishEntry(true);
            endDrag();
            lastClick = none;
        }
    }
    bool onKeyboard(const KeyboardEvent& ev) override
    {
        if (editing == none) return false;
        if (!ev.press) return true;
        using namespace DGL_NAMESPACE;
        switch (ev.key) {
        case kKeyEnter: case '\n': case kKeyPadEnter: case 0xE070: // Pugl keypad Enter
            finishEntry(true); return true;
        case kKeyEscape: finishEntry(false); return true;
        case kKeyBackspace: erase(true); break;
        case kKeyDelete: erase(false); break;
        case kKeyHome: caret = 0; selected = false; break;
        case kKeyEnd: caret = digits.size(); selected = false; break;
        case kKeyLeft:
            if (selected) caret = 0;
            else if (caret) --caret;
            selected = false; break;
        case kKeyRight:
            if (selected) caret = digits.size();
            else if (caret < digits.size()) ++caret;
            selected = false; break;
        case 'a': if (ev.mod & kModifierControl) selected = true; break;
        default: return true;
        }
        repaint();
        return true;
    }
    bool onCharacterInput(const CharacterInputEvent& ev) override
    {
        if (editing == none) return false;
        const unsigned ch = ev.character == ',' ? '.' : ev.character;
        const bool sign = ch == '-' || ch == '+';
        if (!sign && ch != '.' && (ch < '0' || ch > '9')) return true;
        if (selected) erase(false);
        const bool signedText = !digits.empty() && (digits.front() == '-' || digits.front() == '+');
        if ((sign && caret) || (!caret && signedText)) return true;
        if (digits.size() >= 8 || (ch == '.' && digits.find('.') != std::string::npos)) return true;
        digits.insert(caret++, 1, char(ch));
        changed = true;
        repaint();
        return true;
    }
protected:
    using DISTRHO_NAMESPACE::UI::UI;
    Param editing = none, lastClick = none, moving = none;
    static Part dialPart(float dx, float dy, float radius, float valueY)
    {
        if (std::abs(dy - valueY) <= (radius < 30 ? 8 : 11)) return Part::value;
        if (std::hypot(dx,dy) <= radius + 3) return Part::knob;
        return Part::other;
    }
    void change(Param p, float value)
    {
        editParameter(p, true);
        send(p, value);
        editParameter(p, false);
    }
    void endDrag()
    {
        if (moving == none) return;
        if (lastClick != moving) editParameter(moving, false);
        moving = none;
        repaint();
    }
    void finishEntry(bool apply)
    {
        if (editing == none) return;
        const Param p = editing;
        editing = none;
        if (apply && changed && !digits.empty()) {
            float value = 0;
            const char* end = digits.data() + digits.size();
            const char* start = digits.data() + (digits.front() == '+');
            const auto result = std::from_chars(start, end, value, std::chars_format::fixed);
            if (result.ec == std::errc{} && result.ptr == end && std::isfinite(value))
                change(p, std::clamp(value, Specs[p].min, Specs[p].max));
        }
        repaint();
    }
    bool controlClick(Param p, Part part, float x, float y, float value)
    {
        if (p != none && p == editing && (part == Part::value || part == Part::frequencyValue)) {
            caret = digits.size();
            selected = false;
            repaint();
            return true;
        }
        finishEntry(true);
        if (p == none || part == Part::other) {
            lastClick = none;
            return false;
        }
        const auto now = ClickClock::now();
        const bool twice = lastClick == p && lastPart == part && now - clickTime <= std::chrono::milliseconds(400)
                           && std::abs(x-clickX) <= 4 && std::abs(y-clickY) <= 4;
        lastClick = twice ? none : p;
        lastPart = part;
        clickTime = now;
        clickX = x; clickY = y;
        if (!twice) return false;
        const auto& spec = Specs[p];
        if (part == Part::knob) {
            change(p, spec.initial);
            return true;
        }
        char buf[20];
        const int precision = spec.step >= 1 ? 0 : spec.step >= 0.1f ? 1 : 2;
        const auto result = std::to_chars(buf, buf + sizeof(buf), value, std::chars_format::fixed, precision);
        digits.assign(buf, result.ptr);
        editing = p;
        caret = digits.size();
        selected = true;
        changed = false;
        getWindow().focus();
        repaint();
        return true;
    }
    bool waitForDrag(const MotionEvent& ev)
    {
        if (lastClick != moving) return false;
        const float delta = lastPart == Part::frequencyValue ? ev.pos.getX()-clickX : ev.pos.getY()-clickY;
        if (std::abs(delta) < 3) return true;
        lastClick = none;
        editParameter(moving, true);
        return false;
    }
    void drawEntry(float x, float y, float w, DGL_NAMESPACE::Color accent)
    {
        using DGL_NAMESPACE::Color;
        const auto bg = Color::fromHTML("#111418"), ink = Color::fromHTML("#f2f0e6");
        const char* unit = Specs[editing].unit;
        const float field = w - (*unit ? 21 : 4);
        const float half = w < 80 ? 8 : 11;
        // Keep the entry legible even on dark, parameter-dependent dial colors.
        const Color highlight(accent, ink, 0.35f);
        beginPath(); roundedRect(x,y-half,w,2*half,4); fillColor(bg); fill();
        strokeWidth(1); strokeColor(highlight); stroke();
        if (selected) {
            beginPath(); roundedRect(x+3,y-half+2,field-3,2*half-4,2); fillColor(highlight); fill();
        }
        textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
        const float size = w < 100 ? 12 : 14;
        fontSize(size);
        fillColor(selected ? bg : ink);
        const char* start = digits.c_str();
        DGL_NAMESPACE::Rectangle<float> bounds;
        if (!digits.empty()) {
            const float width = textBounds(0,0,start,nullptr,bounds);
            if (width > field-7) fontSize(size*(field-7)/width);
            text(x+5,y,start,nullptr);
        }
        if (!selected) {
            const float dx = caret ? textBounds(0,0,start,start+caret,bounds) : 0;
            beginPath(); moveTo(x+5+dx,y-7); lineTo(x+5+dx,y+7); stroke();
        }
        if (*unit) {
            textAlign(ALIGN_RIGHT | ALIGN_MIDDLE); fontSize(10); fillColor(highlight);
            text(x+w-4,y,unit,nullptr);
        }
    }
};
}
