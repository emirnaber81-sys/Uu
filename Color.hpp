#pragma once
#include "Types.hpp"
#include <algorithm>
#include <cmath>

namespace autodeco {

inline float luminance(RGBA c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

inline float saturation(RGBA c) {
    float mx = float(std::max({c.r, c.g, c.b})), mn = float(std::min({c.r, c.g, c.b}));
    return mx <= 0.f ? 0.f : (mx - mn) / mx;
}

inline RGBA mix(RGBA a, RGBA b, float t) {
    RGBA o;
    o.r = int(std::lround(a.r + (b.r - a.r) * t));
    o.g = int(std::lround(a.g + (b.g - a.g) * t));
    o.b = int(std::lround(a.b + (b.b - a.b) * t));
    o.a = a.a + (b.a - a.a) * t;
    return o;
}

inline RGBA darker(RGBA c, float t) { return mix(c, RGBA{0, 0, 0, c.a}, t); }
inline RGBA lighter(RGBA c, float t) { return mix(c, RGBA{255, 255, 255, c.a}, t); }

/// Pulse colour that always stays bright: dark themes pulse white/grey instead of black.
inline RGBA readablePulse(RGBA c, float minLuminance = 170.f) {
    c.a = 1.f;
    for (int i = 0; i < 12 && luminance(c) < minLuminance; ++i) c = lighter(c, 0.2f);
    return c;
}

} // namespace autodeco
