#pragma once
#include "Types.hpp"
#include <vector>

namespace autodeco {

struct Beat {
    float x = 0;         // level x position
    float strength = 1;  // 0.8 weak .. 1.0 strong
};

/// Units per second for a speed index (0 normal, 1 slow, 2 fast, 3 faster, 4 fastest).
float speedUnitsPerSecond(int speed);

/// Converts song time (seconds from level start) to an x position, following speed portals.
float timeToX(float seconds, LevelInfo const& info);

/// Beats from the editor's guideline string ("time~value~time~value~...").
std::vector<Beat> beatsFromGuidelines(std::string const& guidelines, LevelInfo const& info, float maxX);

/// Regular beat grid (fallback when the level has no guidelines).
std::vector<Beat> beatsFromBpm(float bpm, LevelInfo const& info, float maxX);

} // namespace autodeco
