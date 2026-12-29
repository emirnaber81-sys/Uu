#pragma once
#include "Beats.hpp"
#include "Types.hpp"
#include <string>
#include <vector>

namespace autodeco {

/// One decoration object of a hand made template, position relative to its anchor block/spike.
struct TplPiece {
    int id = 0;
    float dx = 0.f, dy = 0.f, rot = 0.f, sx = 1.f, sy = 1.f;
    bool fx = false, fy = false;
    int z = 1, zo = 2, c1 = 0, c2 = 0;
};
std::string tplToString(std::vector<TplPiece> const& t);
std::vector<TplPiece> tplFromString(std::string const& s);

struct GenOptions {
    std::vector<TplPiece> blockTpl, hazardTpl; // hand made deco copied onto every block / spike
    bool tplRecolor = true;                    // map the template's colour channels onto the palette
    bool hideOriginals = true;   // Edit Group > Extra > Hide on the source objects
    bool useGlow = true;
    bool inheritGroups = true;   // deco copies join the groups of the original (existing triggers move them too)
    int maxObjects = 6000;
    int channelStart = 200;      // first colour channel; the mod uses 18 consecutive channels (200-217)
    int editorLayer = 7;         // all generated objects go to this editor layer
    // z layers use save-string values: B5=-5 B4=-3 B3=-1 B2=1 B1=3 T1=5 T2=7 T3=9 T4=11
    int zMountain = -5, zGlow = -1, zFill = 1, zCrust = 3, zEmber = 3, zHazard = 3, zHazardGlow = 1;
    unsigned seed = 12345;
    std::vector<int> allowedExtraIds = {1, 2, 3, 4, 5, 6, 7, 8, 39, 103, 392};
    // real object ids taken from the game's object list (soft light sprites: gradients, balls, rings)
    std::vector<int> glowObjectIds = {503, 504, 505, 1009, 1010, 1011, 1012, 1013, 1831, 1832, 1833, 1834, 1019, 1020, 1021};
    int spikeGlowId = 503;            // soft gradient behind spikes (50-54 are hard white shapes, not glows)
    // cell sized design pieces (light squares, outlines, edges, panels) used to fill block faces
    std::vector<int> designIds = {207, 208, 209, 210, 212, 213, 247, 248, 249, 250, 252, 253, 254, 1202, 1203, 1204,
                                  1205, 1206, 1207, 1208, 1209, 1922, 1923, 1924, 1925, 1926, 1927, 1928, 653, 654,
                                  655, 656, 657, 658, 659};
    std::vector<Beat> beats;          // music beats (x positions) for pulses
    int maxPulseObjects = 450;
    int emberGroup = 4001;            // group used by the floating particles (0 = no animation)
};

struct GenResult {
    std::vector<std::string> objects;  // one save-string per object, each ends with ';'
    std::vector<size_t> hideIndices;   // indices into Analysis::objects that got a replacement
    int triggers = 0, fills = 0, glows = 0, crust = 0, spikes = 0, mountains = 0, embers = 0, extras = 0;
    int inner = 0, sparks = 0, glowObjects = 0, pulses = 0, moves = 0;
    bool truncated = false;
    std::string report() const;
};

/// Number of colour channels used starting at GenOptions::channelStart.
constexpr int kPaletteSize = 18;

GenResult generate(Analysis const& a, Style const& style, GenOptions const& opt);

} // namespace autodeco
