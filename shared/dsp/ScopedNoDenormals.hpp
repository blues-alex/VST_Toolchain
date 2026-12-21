#pragma once

#include "extra/ScopedDenormalDisable.hpp"

namespace dsp {
// Floating-point control is thread-local. Hold this guard for one run()
// callback so the host gets its original flags back on every return path.
using ScopedNoDenormals = DISTRHO_NAMESPACE::ScopedDenormalDisable;
}
