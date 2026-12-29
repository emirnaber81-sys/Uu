#include "Beats.hpp"
#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace autodeco {

float speedUnitsPerSecond(int speed) {
    switch (speed) {
        case 1: return 251.16f;
        case 2: return 387.42f;
        case 3: return 468.0f;
        case 4: return 576.0f;
        default: return 311.58f;
    }
}

float timeToX(float t, LevelInfo const& info) {
    auto changes = info.speedChanges;
    std::sort(changes.begin(), changes.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
    float x = 0.f;
    float speed = speedUnitsPerSecond(info.startSpeed);
    for (auto const& c : changes) {
        if (c.x <= x) { speed = speedUnitsPerSecond(c.speed); continue; }
        float seg = (c.x - x) / speed;
        if (t <= seg) return x + t * speed;
        t -= seg;
        x = c.x;
        speed = speedUnitsPerSecond(c.speed);
    }
    return x + t * speed;
}

std::vector<Beat> beatsFromGuidelines(std::string const& s, LevelInfo const& info, float maxX) {
    std::vector<Beat> out;
    std::vector<double> nums;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, '~')) {
        if (tok.empty()) continue;
        char* end = nullptr;
        double v = std::strtod(tok.c_str(), &end);
        if (end == tok.c_str()) continue;
        nums.push_back(v);
    }
    for (size_t i = 0; i + 1 < nums.size(); i += 2) {
        double songTime = nums[i];
        double value = nums[i + 1];
        float levelTime = float(songTime) - info.songOffset;
        if (levelTime < 0.f) continue;
        float x = timeToX(levelTime, info);
        if (x > maxX) break;
        float strength = value >= 0.95 ? 1.0f : (value >= 0.85 ? 0.9f : 0.8f);
        out.push_back({x, strength});
    }
    std::sort(out.begin(), out.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
    return out;
}

std::vector<Beat> beatsFromBpm(float bpm, LevelInfo const& info, float maxX) {
    std::vector<Beat> out;
    if (bpm < 40.f || bpm > 400.f) return out;
    float period = 60.f / bpm;
    for (int i = 0; i < 5000; ++i) {
        float levelTime = i * period - info.songOffset;
        if (levelTime < 0.f) continue;
        float x = timeToX(levelTime, info);
        if (x > maxX) break;
        out.push_back({x, (i % 4 == 0) ? 1.0f : 0.8f});
    }
    return out;
}

} // namespace autodeco
