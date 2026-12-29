#include "Reference.hpp"
#include "Color.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace autodeco {

namespace {
std::vector<std::string> split(std::string const& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == d) { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}
int toInt(std::string const& s, int def = 0) {
    if (s.empty()) return def;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    return end == s.c_str() ? def : int(v);
}
} // namespace

std::string findLevelId(std::string const& text) {
    std::string cur;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] >= '0' && text[i] <= '9') { cur += text[i]; continue; }
        if (cur.size() >= 5 && cur.size() <= 10) return cur;
        cur.clear();
    }
    return "";
}

ReferenceInfo parseReference(std::string const& data, std::string const& name) {
    ReferenceInfo r;
    r.name = name;
    if (data.empty()) return r;
    auto parts = split(data, ';');
    if (parts.empty()) return r;

    // ---- header: find kS38 (colour channels)
    auto header = split(parts[0], ',');
    for (size_t i = 0; i + 1 < header.size(); ++i) {
        if (header[i] != "kS38") continue;
        for (auto const& entry : split(header[i + 1], '|')) {
            auto kv = split(entry, '_');
            std::map<int, std::string> m;
            for (size_t k = 0; k + 1 < kv.size(); k += 2) m[toInt(kv[k])] = kv[k + 1];
            if (!m.count(1) || !m.count(2) || !m.count(3) || !m.count(6)) continue;
            RefChannelColor c;
            c.channel = toInt(m[6]);
            c.color.r = std::clamp(toInt(m[1]), 0, 255);
            c.color.g = std::clamp(toInt(m[2]), 0, 255);
            c.color.b = std::clamp(toInt(m[3]), 0, 255);
            r.channels.push_back(c);
        }
        break;
    }

    // ---- objects
    std::map<int, int> hist;
    for (size_t i = 1; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        auto kv = split(parts[i], ',');
        std::map<int, std::string> m;
        for (size_t k = 0; k + 1 < kv.size(); k += 2) m[toInt(kv[k])] = kv[k + 1];
        if (!m.count(1)) continue;
        int id = toInt(m[1]);
        ++r.objects;
        auto readRgb = [&](RGBA& out) {
            if (!m.count(7) || !m.count(8) || !m.count(9)) return false;
            out.r = std::clamp(toInt(m[7]), 0, 255);
            out.g = std::clamp(toInt(m[8]), 0, 255);
            out.b = std::clamp(toInt(m[9]), 0, 255);
            return true;
        };
        RGBA c;
        switch (id) {
            case 899: ++r.colorTriggers; if (readRgb(c) && r.triggerColors.size() < 200) r.triggerColors.push_back(c); break;
            case 1006: ++r.pulses; if (readRgb(c) && r.pulseColors.size() < 200) r.pulseColors.push_back(c); break;
            case 901: ++r.moves; break;
            case 1007: ++r.alphas; break;
            default: ++hist[id]; break;
        }
    }
    std::vector<std::pair<int, int>> sorted(hist.begin(), hist.end());
    std::sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) { return a.second > b.second; });
    if (sorted.size() > 12) sorted.resize(12);
    r.topObjectIds = std::move(sorted);
    r.valid = r.objects > 0 || !r.channels.empty();
    return r;
}

static std::string rgbJson(RGBA c) {
    return "[" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "]";
}

std::string referenceToJson(ReferenceInfo const& r) {
    std::ostringstream o;
    o << "{\"level_name\":\"";
    for (char c : r.name) { if (c == '"' || c == '\\') o << '\\'; if ((unsigned char)c >= 0x20) o << c; }
    o << "\",\"object_count\":" << r.objects << ",\"triggers\":{\"pulse\":" << r.pulses << ",\"move\":" << r.moves
      << ",\"alpha\":" << r.alphas << ",\"color\":" << r.colorTriggers << "},\"channels\":{";
    bool first = true;
    for (auto const& c : r.channels) {
        if (!first) o << ',';
        first = false;
        o << '"' << c.channel << "\":" << rgbJson(c.color);
    }
    o << "},\"pulse_colors\":[";
    // unique-ish pulse colours (max 6)
    std::vector<RGBA> uniq;
    for (auto const& c : r.pulseColors) {
        bool dup = false;
        for (auto const& u : uniq) if (std::abs(u.r - c.r) + std::abs(u.g - c.g) + std::abs(u.b - c.b) < 40) dup = true;
        if (!dup) uniq.push_back(c);
        if (uniq.size() >= 6) break;
    }
    for (size_t i = 0; i < uniq.size(); ++i) o << (i ? "," : "") << rgbJson(uniq[i]);
    o << "],\"most_used_object_ids\":[";
    for (size_t i = 0; i < r.topObjectIds.size(); ++i)
        o << (i ? "," : "") << '[' << r.topObjectIds[i].first << ',' << r.topObjectIds[i].second << ']';
    o << "]}";
    return o.str();
}

namespace {
struct RefObj {
    int id = 0;
    float x = 0, y = 0, rot = 0, sx = 1, sy = 1;
    bool fx = false, fy = false;
    int z = 0, zo = 0, c1 = 0, c2 = 0;
};

std::vector<TplPiece> bestPattern(std::vector<RefObj> const& anchors, std::vector<RefObj> const& deco, float reachX,
                                  float reachUp, float reachDown) {
    // signature -> (count, pieces)
    std::map<std::string, std::pair<int, std::vector<TplPiece>>> seen;
    for (auto const& a : anchors) {
        std::vector<TplPiece> pieces;
        for (auto const& d : deco) {
            float dx = d.x - a.x, dy = d.y - a.y;
            if (std::abs(dx) > reachX || dy > reachUp || dy < -reachDown) continue;
            TplPiece p;
            p.id = d.id; p.dx = dx; p.dy = dy; p.rot = d.rot; p.sx = d.sx; p.sy = d.sy;
            p.fx = d.fx; p.fy = d.fy; p.z = d.z; p.zo = d.zo; p.c1 = d.c1; p.c2 = d.c2;
            pieces.push_back(p);
        }
        if (pieces.empty() || pieces.size() > 14) continue; // empty or part of a big free-form arrangement
        std::sort(pieces.begin(), pieces.end(), [](TplPiece const& l, TplPiece const& r) {
            return l.id != r.id ? l.id < r.id : (l.dx != r.dx ? l.dx < r.dx : l.dy < r.dy);
        });
        std::string sig;
        for (auto const& p : pieces)
            sig += std::to_string(p.id) + ":" + std::to_string(int(std::lround(p.dx / 4.f))) + ":" +
                   std::to_string(int(std::lround(p.dy / 4.f))) + ";";
        auto& slot = seen[sig];
        ++slot.first;
        if (slot.second.empty()) slot.second = pieces;
    }
    int best = 0;
    std::vector<TplPiece> out;
    for (auto const& [sig, v] : seen) {
        if (v.first > best) { best = v.first; out = v.second; }
    }
    return out;
}
} // namespace

void extractTemplates(std::string const& data, ReferenceInfo& ref, std::function<bool(int)> const& isDeco,
                      std::unordered_set<int> const& blockIds, std::unordered_set<int> const& hazardIds) {
    ref.blockTpl.clear();
    ref.hazardTpl.clear();
    auto parts = split(data, ';');
    std::vector<RefObj> blocks, hazards, deco;
    for (size_t i = 1; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        auto kv = split(parts[i], ',');
        std::map<int, std::string> m;
        for (size_t k = 0; k + 1 < kv.size(); k += 2) m[toInt(kv[k])] = kv[k + 1];
        if (!m.count(1) || !m.count(2) || !m.count(3)) continue;
        RefObj o;
        o.id = toInt(m[1]);
        o.x = float(std::atof(m[2].c_str()));
        o.y = float(std::atof(m[3].c_str()));
        if (m.count(6)) o.rot = float(std::atof(m[6].c_str()));
        if (m.count(128)) o.sx = float(std::atof(m[128].c_str()));
        if (m.count(129)) o.sy = float(std::atof(m[129].c_str()));
        o.fx = m.count(4) && m[4] == "1";
        o.fy = m.count(5) && m[5] == "1";
        if (m.count(24)) o.z = toInt(m[24]);
        if (m.count(25)) o.zo = toInt(m[25]);
        if (m.count(21)) o.c1 = toInt(m[21]);
        if (m.count(22)) o.c2 = toInt(m[22]);
        if (std::abs(o.sx) < 0.001f) o.sx = 1.f;
        if (std::abs(o.sy) < 0.001f) o.sy = 1.f;
        o.sx = std::abs(o.sx); o.sy = std::abs(o.sy);

        if (blockIds.count(o.id) && o.rot == 0.f) blocks.push_back(o);
        else if (hazardIds.count(o.id) && o.rot == 0.f) hazards.push_back(o);
        else if (isDeco(o.id)) deco.push_back(o);
    }
    if (blocks.size() > 4000) blocks.resize(4000);
    if (deco.size() > 20000) deco.resize(20000);
    ref.blockTpl = bestPattern(blocks, deco, 18.f, 18.f, 18.f);
    ref.hazardTpl = bestPattern(hazards, deco, 18.f, 24.f, 12.f);
}

Style styleFromReference(ReferenceInfo const& r, Style s) {
    if (!r.valid) return s;
    std::optional<RGBA> bg, ground;
    for (auto const& c : r.channels) {
        if (c.channel == 1000) bg = c.color;
        if (c.channel == 1001) ground = c.color;
    }
    // pool of candidate accent colours: channel colours + trigger colours (skip near-black/near-white)
    std::vector<RGBA> pool;
    for (auto const& c : r.channels) if (c.channel < 1000 || c.channel == 1004) pool.push_back(c.color);
    for (auto const& c : r.triggerColors) pool.push_back(c);
    for (auto const& c : r.pulseColors) pool.push_back(c);
    std::vector<RGBA> vivid;
    for (auto const& c : pool) if (saturation(c) > 0.25f && luminance(c) > 60.f) vivid.push_back(c);
    std::sort(vivid.begin(), vivid.end(), [](auto const& a, auto const& b) {
        return saturation(a) * luminance(a) > saturation(b) * luminance(b);
    });

    if (bg) s.background = *bg;
    if (ground) s.ground = *ground;
    RGBA base = bg ? *bg : s.fill;
    s.fill = mix(base, RGBA{0, 0, 0, 1.f}, 0.35f);
    s.fill.a = 1.f;
    s.mountain = mix(base, RGBA{0, 0, 0, 1.f}, 0.15f);
    if (!vivid.empty()) {
        s.glow = vivid[0]; s.glow.a = 0.75f;
        s.accent = vivid[0];
        s.ember = mix(vivid[0], RGBA{255, 255, 255, 1.f}, 0.3f);
        s.detail = vivid.size() > 1 ? mix(vivid[1], RGBA{0, 0, 0, 1.f}, 0.4f) : mix(vivid[0], RGBA{0, 0, 0, 1.f}, 0.5f);
        s.hazard = vivid.size() > 2 ? vivid[2] : vivid[0];
        s.hazardGlow = s.hazard; s.hazardGlow.a = 0.7f;
        s.pulse = r.pulseColors.empty() ? std::optional<RGBA>{} : std::optional<RGBA>{r.pulseColors.front()};
    }
    s.theme = "like " + r.name;
    return s;
}

} // namespace autodeco
