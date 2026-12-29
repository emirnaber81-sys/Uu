#include "Generator.hpp"
#include "Color.hpp"
#include "Style.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <sstream>

namespace autodeco {
namespace {

enum Slot {
    sFillDark = 0, sFill, sFillLight, sDetail, sDetailLight, sGlow, sGlowSoft, sAccent, sAccentLight,
    sEmber, sEmberSoft, sMountFar, sMountMid, sMountNear, sHazard, sHazardDark, sHazardGlow, sInner, sCount
};
static_assert(sCount == kPaletteSize, "palette size mismatch");

std::string fmt(float v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.3f", v);
    std::string s = buf;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    if (s.empty() || s == "-0") s = "0";
    return s;
}

struct Obj {
    std::string s;
    Obj(int id, float x, float y) { s = "1," + std::to_string(id) + ",2," + fmt(x) + ",3," + fmt(y); }
    Obj& kv(int key, float v) { s += "," + std::to_string(key) + "," + fmt(v); return *this; }
    Obj& kvi(int key, int v) { s += "," + std::to_string(key) + "," + std::to_string(v); return *this; }
    Obj& groups(std::vector<int> const& g) {
        if (g.empty()) return *this;
        s += ",57,";
        for (size_t i = 0; i < g.size(); ++i) s += (i ? "." : "") + std::to_string(g[i]);
        return *this;
    }
    std::string done() { return s + ";"; }
};

// save-string keys (checked against GD 2.2 object property numbers)
constexpr int K_ROT = 6, K_FLIPX = 4, K_FLIPY = 5, K_EDITOR_LAYER = 20, K_COLOR1 = 21, K_COLOR2 = 22,
              K_ZLAYER = 24, K_ZORDER = 25, K_SCALEX = 128, K_SCALEY = 129, K_NO_TOUCH = 121;

struct Sink {
    GenResult& r;
    size_t cap;
    bool full() const { return r.objects.size() >= cap; }
    bool add(std::string s) {
        if (full()) { r.truncated = true; return false; }
        r.objects.push_back(std::move(s));
        return true;
    }
};

unsigned hashCell(int a, int b) {
    unsigned h = unsigned(a) * 73856093u ^ unsigned(b) * 19349663u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

} // namespace

std::string GenResult::report() const {
    std::ostringstream o;
    o << objects.size() << " obj: " << fills << " fill, " << glows << " glow, " << crust << " crust, " << inner
      << " inner, " << spikes << " spikes, " << sparks << " sparks, " << glowObjects << " glowobj, " << mountains
      << " mtn, " << embers << " embers, " << extras << " extra, " << pulses << " pulse, " << moves << " move, "
      << triggers << " color";
    if (truncated) o << " (limit reached)";
    return o.str();
}

std::string tplToString(std::vector<TplPiece> const& t) {
    std::string s;
    for (auto const& p : t) {
        s += std::to_string(p.id) + "," + fmt(p.dx) + "," + fmt(p.dy) + "," + fmt(p.rot) + "," + fmt(p.sx) + "," +
             fmt(p.sy) + "," + (p.fx ? "1" : "0") + "," + (p.fy ? "1" : "0") + "," + std::to_string(p.z) + "," +
             std::to_string(p.zo) + "," + std::to_string(p.c1) + "," + std::to_string(p.c2) + ";";
    }
    return s;
}

std::vector<TplPiece> tplFromString(std::string const& s) {
    std::vector<TplPiece> out;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t e = s.find(';', pos);
        if (e == std::string::npos) e = s.size();
        std::string rec = s.substr(pos, e - pos);
        pos = e + 1;
        std::vector<std::string> f;
        size_t q = 0;
        while (q <= rec.size()) {
            size_t c = rec.find(',', q);
            if (c == std::string::npos) { f.push_back(rec.substr(q)); break; }
            f.push_back(rec.substr(q, c - q));
            q = c + 1;
        }
        if (f.size() < 12) continue;
        TplPiece p;
        p.id = std::atoi(f[0].c_str());
        p.dx = float(std::atof(f[1].c_str())); p.dy = float(std::atof(f[2].c_str()));
        p.rot = float(std::atof(f[3].c_str()));
        p.sx = float(std::atof(f[4].c_str())); p.sy = float(std::atof(f[5].c_str()));
        p.fx = f[6] == "1"; p.fy = f[7] == "1";
        p.z = std::atoi(f[8].c_str()); p.zo = std::atoi(f[9].c_str());
        p.c1 = std::atoi(f[10].c_str()); p.c2 = std::atoi(f[11].c_str());
        if (p.id > 0) out.push_back(p);
    }
    return out;
}

GenResult generate(Analysis const& a, Style const& styleIn, GenOptions const& opt) {
    Style st = styleIn;
    st.topSpikeDensity = 0.f; // no extra spikes: they looked wrong and are not wanted
    st.hangDensity = 0.f;
    GenResult res;
    if (a.empty()) return res;
    Sink sink{res, size_t(std::max(50, opt.maxObjects))};
    std::mt19937 rng(opt.seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto chance = [&](float p) { return p > 0.f && rnd(0.f, 1.f) < p; };
    auto ch = [&](int slot) { return opt.channelStart + slot; };

    // ---------------------------------------------------------------- palette with shades
    RGBA bgBase = st.background ? *st.background : RGBA{0, 0, 0, 1.f};
    std::array<RGBA, sCount> pal;
    pal[sFillDark] = darker(st.fill, 0.40f);
    pal[sFill] = st.fill;
    pal[sFillLight] = lighter(st.fill, 0.25f);
    pal[sDetail] = st.detail;
    pal[sDetailLight] = lighter(st.detail, 0.30f);
    pal[sGlow] = st.glow;
    pal[sGlowSoft] = st.glow; pal[sGlowSoft].a = st.glow.a * 0.5f;
    pal[sAccent] = st.accent;
    pal[sAccentLight] = lighter(st.accent, 0.35f);
    pal[sEmber] = st.ember;
    pal[sEmberSoft] = st.ember; pal[sEmberSoft].a = st.ember.a * 0.55f;
    pal[sMountFar] = mix(st.mountain, bgBase, 0.5f);
    pal[sMountMid] = st.mountain;
    pal[sMountNear] = darker(st.mountain, 0.25f);
    pal[sHazard] = st.hazard;
    pal[sHazardDark] = darker(st.hazard, 0.5f);
    pal[sHazardGlow] = st.hazardGlow;
    pal[sInner] = mix(st.fill, st.detail, 0.5f);

    auto channelByName = [&](std::string const& n) {
        if (n == "fill") return ch(sFill);
        if (n == "detail") return ch(sDetail);
        if (n == "glow") return ch(sGlow);
        if (n == "ember") return ch(sEmber);
        if (n == "mountain") return ch(sMountMid);
        if (n == "hazard") return ch(sHazard);
        if (n == "hazard_glow") return ch(sHazardGlow);
        return ch(sAccent);
    };
    auto fillShade = [&](float x, float y) {
        unsigned h = hashCell(int(std::floor(x / kCell)), int(std::floor(y / kCell))) % 100;
        return h < 22 ? sFillDark : (h < 78 ? sFill : sFillLight);
    };

    float minXw = a.minX - 30.f;
    float baseY = a.minY - 15.f;

    auto decorate = [&](Obj& o, int c1, int c2, int z, int zorder) {
        o.kvi(K_EDITOR_LAYER, opt.editorLayer).kvi(K_NO_TOUCH, 1).kvi(K_COLOR1, c1).kvi(K_COLOR2, c2)
            .kvi(K_ZLAYER, z).kvi(K_ZORDER, zorder);
    };
    auto transform = [&](Obj& o, RawObject const& src, float mul) {
        if (src.rot != 0.f) o.kv(K_ROT, src.rot);
        if (src.flipX) o.kvi(K_FLIPX, 1);
        if (src.flipY) o.kvi(K_FLIPY, 1);
        if (src.sx != 1.f || mul != 1.f) o.kv(K_SCALEX, src.sx * mul);
        if (src.sy != 1.f || mul != 1.f) o.kv(K_SCALEY, src.sy * mul);
    };
    static const std::vector<int> kNoGroups;
    auto groupsOfCell = [&](int gx, int gy) -> std::vector<int> const& {
        if (!opt.inheritGroups) return kNoGroups;
        auto it = a.cellGroups.find(cellKey(gx, gy));
        return it == a.cellGroups.end() ? kNoGroups : it->second;
    };

    // ---------------------------------------------------------------- 1) colour triggers (never truncated away)
    {
        float tx = minXw - 120.f, ty = 15.f;
        auto trig = [&](int channel, RGBA c, bool blend) {
            Obj o(899, tx, ty);
            o.kvi(K_EDITOR_LAYER, opt.editorLayer).kvi(7, c.r).kvi(8, c.g).kvi(9, c.b).kv(10, 0.f)
                .kv(35, c.a).kvi(23, channel).kvi(36, 1);
            if (blend && luminance(c) > 40.f) o.kvi(17, 1); // additive blending for light colours only (black would vanish)
            sink.add(o.done());
            ++res.triggers;
            ty += 30.f;
        };
        for (int i = 0; i < sCount; ++i) {
            bool glowy = i == sGlow || i == sGlowSoft || i == sHazardGlow || i == sEmber || i == sEmberSoft;
            trig(ch(i), pal[i], glowy);
        }
        if (st.background) trig(1000, *st.background, false);
        if (st.ground) trig(1001, *st.ground, false);
    }

    // ---------------------------------------------------------------- 2) music synced pulses
    if (st.pulseEnabled && !opt.beats.empty()) {
        RGBA pc = st.pulse ? readablePulse(*st.pulse) : readablePulse(lighter(st.glow, 0.2f));
        const int targets[] = {ch(sGlow), ch(sAccent), ch(sHazardGlow), ch(sEmber)};
        constexpr int kTargets = 4;
        size_t maxBeats = size_t(std::max(1, opt.maxPulseObjects / kTargets));
        size_t stride = std::max<size_t>(1, (opt.beats.size() + maxBeats - 1) / maxBeats);
        float lastX = -1e9f;
        for (size_t i = 0; i < opt.beats.size(); i += stride) {
            auto const& b = opt.beats[i];
            if (b.x - lastX < 45.f) continue;
            lastX = b.x;
            for (int k = 0; k < kTargets; ++k) {
                Obj o(1006, b.x, 75.f + 30.f * k);
                o.kvi(K_EDITOR_LAYER, opt.editorLayer).kvi(7, pc.r).kvi(8, pc.g).kvi(9, pc.b)
                    .kv(45, 0.02f).kv(46, 0.f).kv(47, b.strength >= 0.95f ? 0.38f : 0.22f)
                    .kvi(48, 0).kvi(52, 0).kvi(51, targets[k]).kvi(36, 1);
                if (!sink.add(o.done())) break;
                ++res.pulses;
            }
        }
    }

    // ---------------------------------------------------------------- 3) balanced float animation (net movement = 0)
    bool animate = st.animate && opt.emberGroup > 0 && st.emberCount > 0;
    if (animate) {
        int pairs = 0;
        for (float x = minXw; x < a.maxX && pairs < 60; x += 240.f, ++pairs) {
            float amp = rnd(12.f, 28.f), dur = rnd(0.8f, 1.6f);
            float x2 = x + dur * speedUnitsPerSecond(0) + 6.f;
            Obj up(901, x, 15.f - 45.f);
            up.kvi(K_EDITOR_LAYER, opt.editorLayer).kv(28, 0.f).kv(29, amp).kv(10, dur).kvi(51, opt.emberGroup).kvi(30, 1).kvi(36, 1);
            Obj down(901, x2, 15.f - 45.f);
            down.kvi(K_EDITOR_LAYER, opt.editorLayer).kv(28, 0.f).kv(29, -amp).kv(10, dur).kvi(51, opt.emberGroup).kvi(30, 1).kvi(36, 1);
            if (!sink.add(up.done()) || !sink.add(down.done())) break;
            res.moves += 2;
        }
    }

    // ---------------------------------------------------------------- 4) fill copies of every block / slope (hitbox objects)
    std::vector<bool> replaced(a.objects.size(), false);
    for (size_t i = 0; i < a.objects.size(); ++i) {
        auto const& o = a.objects[i];
        if (o.kind == Kind::Hazard) continue;
        Obj ob(o.id, o.x, o.y);
        transform(ob, o, 1.f);
        if (opt.inheritGroups) ob.groups(o.groups);
        decorate(ob, ch(fillShade(o.x, o.y)), ch(sDetail), opt.zFill, 1);
        if (!sink.add(ob.done())) break;
        replaced[i] = true;
        ++res.fills;
    }
    // ---------------------------------------------------------------- 5) hazard copies
    for (size_t i = 0; i < a.objects.size(); ++i) {
        auto const& o = a.objects[i];
        if (o.kind != Kind::Hazard) continue;
        Obj ob(o.id, o.x, o.y);
        transform(ob, o, 1.f);
        if (opt.inheritGroups) ob.groups(o.groups);
        decorate(ob, ch(sHazard), ch(sHazardDark), opt.zHazard, 1);
        if (!sink.add(ob.done())) break;
        replaced[i] = true;
        ++res.fills;
    }

    // ---------------------------------------------------------------- 6) crust strips on open tops
    std::vector<std::pair<int, std::pair<int, int>>> topRuns; // gy, (start, end) for glow objects
    {
        std::map<int, std::set<int>> openTop;
        for (auto const& o : a.objects) {
            if (o.kind != Kind::Block) continue;
            int gx = int(std::floor(o.x / kCell)), gy = int(std::floor(o.y / kCell));
            if (!a.isSolid(gx, gy + 1)) openTop[gy].insert(gx);
        }
        for (auto const& [gy, xs] : openTop) {
            int start = 0, prev = 0;
            bool open = false;
            auto flush = [&] {
                if (!open) return;
                topRuns.push_back({gy, {start, prev}});
                if (st.crustEnabled) {
                    float w = float(prev - start + 1);
                    float cx = float(start + prev + 1) * kCell * 0.5f;
                    float cy = float(gy + 1) * kCell - st.crustThickness * kCell * 0.5f;
                    Obj ob(1, cx, cy);
                    ob.kv(K_SCALEX, w).kv(K_SCALEY, st.crustThickness);
                    decorate(ob, ch(sAccent), ch(sAccentLight), opt.zCrust, 2);
                    if (sink.add(ob.done())) ++res.crust;
                }
                open = false;
            };
            for (int x : xs) {
                if (!open) { start = prev = x; open = true; }
                else if (x == prev + 1) prev = x;
                else { flush(); start = prev = x; }
            }
            flush();
        }
    }

    // ---------------------------------------------------------------- 6b) hand made templates (copied onto every block / spike)
    bool haveTpl = !opt.blockTpl.empty() || !opt.hazardTpl.empty();
    if (haveTpl) {
        // colour mapping: the template's distinct channels (ascending) -> palette roles
        std::vector<int> used;
        for (auto const* t : {&opt.blockTpl, &opt.hazardTpl})
            for (auto const& p : *t) for (int c : {p.c1, p.c2}) if (c > 0) used.push_back(c);
        std::sort(used.begin(), used.end());
        used.erase(std::unique(used.begin(), used.end()), used.end());
        const int roles[] = {sDetail, sDetailLight, sInner, sFillLight, sAccentLight, sAccent, sGlow, sGlowSoft, sFill};
        auto mapCh = [&](int c) {
            if (c <= 0 || !opt.tplRecolor) return c;
            size_t idx = std::find(used.begin(), used.end(), c) - used.begin();
            return ch(roles[idx % (sizeof(roles) / sizeof(roles[0]))]);
        };
        auto place = [&](std::vector<TplPiece> const& tpl, RawObject const& o) {
            float r = o.rot * 3.14159265f / 180.f, cs = std::cos(r), sn = std::sin(r);
            for (auto const& p : tpl) {
                float ox = p.dx * cs + p.dy * sn, oy = -p.dx * sn + p.dy * cs; // GD rotates clockwise
                Obj ob(p.id, o.x + ox, o.y + oy);
                if (p.rot + o.rot != 0.f) ob.kv(K_ROT, p.rot + o.rot);
                if (p.fx) ob.kvi(K_FLIPX, 1);
                if (p.fy) ob.kvi(K_FLIPY, 1);
                if (p.sx != 1.f) ob.kv(K_SCALEX, p.sx);
                if (p.sy != 1.f) ob.kv(K_SCALEY, p.sy);
                int gx = int(std::floor(o.x / kCell)), gy = int(std::floor(o.y / kCell));
                if (opt.inheritGroups) ob.groups(groupsOfCell(gx, gy));
                decorate(ob, mapCh(p.c1), mapCh(p.c2), p.z, p.zo);
                if (!sink.add(ob.done())) return false;
                ++res.inner;
            }
            return true;
        };
        for (auto const& o : a.objects) {
            if (o.kind == Kind::Block && !opt.blockTpl.empty() && !place(opt.blockTpl, o)) break;
            if (o.kind == Kind::Hazard && !opt.hazardTpl.empty() && !place(opt.hazardTpl, o)) break;
        }
    }

    // ---------------------------------------------------------------- 7) block face design (layered pieces, like hand made deco)
    if (!opt.designIds.empty() && opt.blockTpl.empty()) {
        const float rots[] = {0.f, 90.f, 180.f, 270.f};
        float dens = std::max(st.innerDensity, 0.45f);
        for (auto const& o : a.objects) {
            if (o.kind != Kind::Block) continue;
            int gx = int(std::floor(o.x / kCell)), gy = int(std::floor(o.y / kCell));
            if (!chance(dens)) continue;
            int layers = 1 + int(rnd(0.f, 2.99f));
            for (int l = 0; l < layers; ++l) {
                int id = opt.designIds[size_t(rnd(0.f, float(opt.designIds.size()) - 0.01f))];
                Obj ob(id, o.x, o.y);
                ob.kv(K_ROT, rots[int(rnd(0.f, 3.99f))]);
                float sc = l == 0 ? 1.f : (l == 1 ? 0.7f : 0.45f);
                ob.kv(K_SCALEX, sc).kv(K_SCALEY, sc);
                ob.groups(groupsOfCell(gx, gy));
                int c = l == 0 ? ch(sDetail) : (l == 1 ? ch(sDetailLight) : ch(sInner));
                decorate(ob, c, ch(sDetailLight), opt.zFill, 2 + l);
                if (!sink.add(ob.done())) goto designDone;
                ++res.inner;
            }
        }
    designDone:;
    }

    // ---------------------------------------------------------------- 8) glow halos (behind the fill)
    if (opt.useGlow && st.glowEnabled) {
        for (size_t i = 0; i < a.objects.size(); ++i) {
            if (!replaced[i]) continue;
            auto const& o = a.objects[i];
            bool hz = o.kind == Kind::Hazard;
            if (hz) continue; // no outline copies around spikes
            Obj ob(o.id, o.x, o.y);
            transform(ob, o, st.glowScale);
            if (opt.inheritGroups) ob.groups(o.groups);
            int c = hz ? ch(sHazardGlow) : ch(sGlow);
            decorate(ob, c, c, hz ? opt.zHazardGlow : opt.zGlow, 0);
            if (!sink.add(ob.done())) break;
            ++res.glows;
        }
        // wide, faint outer halo: gives the soft "bloom" look around platforms and spikes
        for (size_t i = 0; i < a.objects.size(); ++i) {
            if (!replaced[i]) continue;
            auto const& o = a.objects[i];
            bool hz = o.kind == Kind::Hazard;
            if (hz) continue; // spikes are never scaled: scaling moves them off their base
            Obj ob(o.id, o.x, o.y);
            transform(ob, o, st.glowScale * 1.45f);
            if (opt.inheritGroups) ob.groups(o.groups);
            int c = hz ? ch(sHazardGlow) : ch(sGlowSoft);
            decorate(ob, c, c, hz ? opt.zHazardGlow : opt.zGlow, -1);
            if (!sink.add(ob.done())) break;
            ++res.glows;
        }
    }

    // ---------------------------------------------------------------- 9) glow decoration objects along open tops
    if (opt.useGlow && !opt.glowObjectIds.empty()) {
        size_t n = 0;
        for (auto const& [gy, run] : topRuns) {
            for (int gx = run.first; gx <= run.second; gx += 2) {
                int id = opt.glowObjectIds[n++ % opt.glowObjectIds.size()];
                Obj ob(id, float(gx) * kCell + 15.f, float(gy + 1) * kCell + 4.f);
                ob.kv(K_SCALEX, 1.4f).kv(K_SCALEY, 1.4f);
                ob.groups(groupsOfCell(gx, gy));
                decorate(ob, ch(sGlow), ch(sGlowSoft), opt.zGlow, 3);
                if (!sink.add(ob.done())) goto glowDone;
                ++res.glowObjects;
                if (res.glowObjects >= 300) goto glowDone;
            }
        }
    glowDone:;
        // soft light ball behind every spike (the spike itself is never scaled)
        int sp = 0;
        for (auto const& o : a.objects) {
            if (o.kind != Kind::Hazard) continue;
            Obj ob(opt.spikeGlowId, o.x, o.y + 8.f);
            ob.kv(K_SCALEX, 1.5f).kv(K_SCALEY, 1.5f);
            if (opt.inheritGroups) ob.groups(o.groups);
            decorate(ob, ch(sHazardGlow), ch(sHazardGlow), opt.zHazardGlow, 0);
            if (!sink.add(ob.done())) break;
            ++res.glowObjects;
            if (++sp >= 250) break;
        }
    }

    // ---------------------------------------------------------------- 10) decorative spikes on top / underside
    if (st.topSpikeDensity > 0.f || st.hangDensity > 0.f) {
        for (auto const& o : a.objects) {
            if (o.kind != Kind::Block) continue;
            int gx = int(std::floor(o.x / kCell)), gy = int(std::floor(o.y / kCell));
            if (!a.isSolid(gx, gy + 1) && !a.isHazard(gx, gy + 1) && chance(st.topSpikeDensity)) {
                float s = rnd(st.topSpikeMin, st.topSpikeMax);
                Obj ob(8, o.x + rnd(-6.f, 6.f), float(gy + 1) * kCell + 15.f * s - 2.f);
                ob.kv(K_SCALEX, s).kv(K_SCALEY, s);
                ob.groups(groupsOfCell(gx, gy));
                decorate(ob, ch(sAccent), ch(sAccentLight), opt.zCrust, 3);
                if (!sink.add(ob.done())) break;
                ++res.spikes;
            }
            if (!a.isSolid(gx, gy - 1) && !a.isHazard(gx, gy - 1) && chance(st.hangDensity)) {
                float s = rnd(st.hangMin, st.hangMax);
                Obj ob(8, o.x + rnd(-6.f, 6.f), float(gy) * kCell - 15.f * s + 2.f);
                ob.kv(K_ROT, 180.f).kv(K_SCALEX, s).kv(K_SCALEY, s);
                ob.groups(groupsOfCell(gx, gy));
                decorate(ob, ch(sAccent), ch(sAccentLight), opt.zCrust, 3);
                if (!sink.add(ob.done())) break;
                ++res.spikes;
            }
        }
    }

    // ---------------------------------------------------------------- 11) sparks above hazards
    if (st.sparksPerHazard > 0) {
        for (auto const& o : a.objects) {
            if (o.kind != Kind::Hazard) continue;
            for (int k = 0; k < st.sparksPerHazard; ++k) {
                float s = rnd(0.1f, 0.22f);
                Obj ob(1, o.x + rnd(-12.f, 12.f), o.y + rnd(16.f, 44.f));
                ob.kv(K_ROT, rnd(0.f, 90.f)).kv(K_SCALEX, s).kv(K_SCALEY, s);
                if (opt.inheritGroups) ob.groups(o.groups);
                decorate(ob, ch(sHazardGlow), ch(sHazardGlow), opt.zHazardGlow, 3);
                if (!sink.add(ob.done())) goto sparksDone;
                ++res.sparks;
            }
        }
    sparksDone:;
    }

    // ---------------------------------------------------------------- 12) background mountains (3 depth layers)
    if (st.mountainCount > 0) {
        float span = std::max(300.f, a.maxX - a.minX + 120.f);
        for (int i = 0; i < st.mountainCount; ++i) {
            int depth = i % 3; // 0 far, 1 mid, 2 near
            float s = rnd(st.mountainMin, st.mountainMax) * (depth == 0 ? 1.3f : (depth == 1 ? 1.0f : 0.8f));
            float x = minXw + (float(i) + 0.5f) * span / float(st.mountainCount) + rnd(-40.f, 40.f);
            float y = baseY + 15.f * s - 40.f;
            Obj ob(8, x, y);
            ob.kv(K_SCALEX, s * rnd(1.0f, 1.6f)).kv(K_SCALEY, s);
            decorate(ob, ch(sMountFar + depth), ch(sMountFar + depth), opt.zMountain, depth);
            if (!sink.add(ob.done())) break;
            ++res.mountains;
        }
    }

    // ---------------------------------------------------------------- 13) floating particles / embers
    for (int i = 0; i < st.emberCount; ++i) {
        float s = rnd(st.emberMin, st.emberMax);
        Obj ob(1, rnd(minXw, a.maxX + 60.f), rnd(baseY + 20.f, a.maxY + 150.f));
        ob.kv(K_ROT, rnd(0.f, 90.f)).kv(K_SCALEX, s).kv(K_SCALEY, s);
        if (animate) ob.kvi(57, opt.emberGroup);
        decorate(ob, ch(i % 3 == 0 ? sEmberSoft : sEmber), ch(sEmber), opt.zEmber, 4);
        if (!sink.add(ob.done())) break;
        ++res.embers;
    }

    // ---------------------------------------------------------------- 14) explicit AI placed extras
    for (auto const& e : st.extras) {
        if (std::find(opt.allowedExtraIds.begin(), opt.allowedExtraIds.end(), e.id) == opt.allowedExtraIds.end())
            continue;
        Obj ob(e.id, e.gx * kCell + 15.f, e.gy * kCell + 15.f);
        if (e.rot != 0.f) ob.kv(K_ROT, e.rot);
        if (e.scale != 1.f) ob.kv(K_SCALEX, e.scale).kv(K_SCALEY, e.scale);
        int c = channelByName(e.color);
        decorate(ob, c, c, zLayerFromName(e.layer, opt.zCrust), 5);
        if (!sink.add(ob.done())) break;
        ++res.extras;
    }

    if (opt.hideOriginals)
        for (size_t i = 0; i < replaced.size(); ++i)
            if (replaced[i]) res.hideIndices.push_back(i);

    return res;
}

} // namespace autodeco
