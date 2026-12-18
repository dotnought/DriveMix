#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <map>

namespace dm {
// Fixed point UI and persistence, 100 = unity. A finite floor avoids -inf in game math.
inline int parse(const char *s, int fallback) {
    char *end = nullptr;
    const double x = std::strtod(s, &end);
    if (end == s || *end || !std::isfinite(x) || x < 0 || x > 4)
        return fallback;
    return int(std::lround(x * 100));
}
inline float db(int value) { return value == 0 ? -100.f : 20.f * std::log10(value / 100.f); }
inline int adjusted(int original, int gain) { return original + int(std::lround(100 * db(gain))); }
struct Mix {
    int car = 100, engine = 100;
    std::map<uint32_t, int> overrides;
    int effective(uint32_t h) const {
        auto it = overrides.find(h);
        return it == overrides.end() ? engine : it->second;
    }
};
} // namespace dm
