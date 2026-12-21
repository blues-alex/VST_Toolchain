#pragma once

#include <array>

namespace dsp::drive {
enum Model : unsigned { silicon, germanium, ledShunt, asymSi, feedback, ax7, pushPull, bjt, jfet,
                        differential, rails, transformerEI, transformerLine, ferric, highBias, modelCount };
inline constexpr const char* modelNames[modelCount] = {
    "Si shunt", "Ge shunt", "LED shunt", "Si 1 vs 2", "Si feedback", "12AX7 single-ended",
    "2A3 push-pull", "BJT common emitter", "JFET common source", "BJT differential",
    "Op-amp rails", "Transformer EI", "Transformer Line", "Tape Ferric", "Tape High Bias"
};

// DPF stores integer preset values by symbol. Keep the six original families
// in slots 0..5 for Bass Puncher and SubKick. Menus always use circuit order.
struct ModelOrder {
    std::array<Model, modelCount> models;
    constexpr unsigned index(Model m) const noexcept
    {
        for (unsigned i = 0; i < modelCount; ++i) if (models[i] == m) return i;
        return modelCount;
    }
};
inline constexpr ModelOrder standardOrder = [] {
    ModelOrder order{};
    for (unsigned i = 0; i < modelCount; ++i) order.models[i] = Model(i);
    return order;
}();
inline constexpr ModelOrder legacyOrder{{ax7, silicon, germanium, transformerEI, ferric, rails,
    ledShunt, asymSi, feedback, pushPull, bjt, jfet, differential, transformerLine, highBias}};
}
