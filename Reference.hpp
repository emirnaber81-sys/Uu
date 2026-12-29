#pragma once
#include "Generator.hpp"
#include "Types.hpp"
#include <functional>
#include <unordered_set>
#include <string>
#include <vector>

namespace autodeco {

struct RefChannelColor {
    int channel = 0;
    RGBA color;
};

/// What we learn from a reference level (decompressed level string).
struct ReferenceInfo {
    bool valid = false;
    std::string name;
    std::vector<RefChannelColor> channels;           // from the level header
    std::vector<RGBA> triggerColors;                 // colour trigger targets / pulse colours
    std::vector<RGBA> pulseColors;
    int pulses = 0, moves = 0, alphas = 0, colorTriggers = 0, objects = 0;
    std::vector<std::pair<int, int>> topObjectIds;   // (id, count), most used first
    std::vector<TplPiece> blockTpl, hazardTpl;       // deco pattern found around blocks / spikes (see extractTemplates)
};

/// Parses a decompressed GD level string (header;obj;obj;...).
ReferenceInfo parseReference(std::string const& levelData, std::string const& name);

/// Finds the most common deco arrangement around the reference level's blocks and spikes.
/// `isDeco(id)` says whether an object id is a plain decoration (not a trigger/portal/pad...).
/// Anchors are objects whose ids are in blockIds / hazardIds (unrotated ones only).
void extractTemplates(std::string const& levelData, ReferenceInfo& ref, std::function<bool(int)> const& isDeco,
                      std::unordered_set<int> const& blockIds, std::unordered_set<int> const& hazardIds);

/// Compact JSON for the AI prompt.
std::string referenceToJson(ReferenceInfo const& r);

/// Offline fallback: builds a style from the reference palette, starting from `base`.
Style styleFromReference(ReferenceInfo const& r, Style base);

/// Digits (>= 5) found in the text, or empty.
std::string findLevelId(std::string const& text);

} // namespace autodeco
