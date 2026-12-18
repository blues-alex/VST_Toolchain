#pragma once

namespace params {
enum Index { gain, bypass, inputPeak, outputPeak, count };
constexpr float minDb = -60.0f;
constexpr float maxDb = 12.0f;
constexpr float defaultDb = 0.0f;
}
