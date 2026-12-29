#include <tuple>
#include <cstdlib>
#include "EditorBridge.hpp"
#include "Style.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <sstream>

using namespace geode::prelude;

namespace autodeco {

// originals hidden by the last runs (kept alive with Ref so "Undo" can safely restore them)
static std::vector<Ref<GameObject>> s_hidden;

static bool isModOutput(GameObject* o, int layer) {
    return o->m_editorLayer == layer || o->m_editorLayer2 == layer;
}

Collected collectFromEditor(LevelEditorLayer* editor, int decoLayer) {
    Collected out;
    if (!editor || !editor->m_objects) return out;
    log::info("AutoDeco: collecting from {} objects", editor->m_objects->count());

    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (!obj) continue;

        // speed portals (needed to convert music time to x)
        switch (obj->m_objectID) {
            case 200: out.info.speedChanges.push_back({obj->getPositionX(), 1}); break;
            case 201: out.info.speedChanges.push_back({obj->getPositionX(), 0}); break;
            case 202: out.info.speedChanges.push_back({obj->getPositionX(), 2}); break;
            case 203: out.info.speedChanges.push_back({obj->getPositionX(), 3}); break;
            case 1334: out.info.speedChanges.push_back({obj->getPositionX(), 4}); break;
            default: break;
        }

        if (isModOutput(obj, decoLayer)) continue; // our own previous output
        if (obj->m_isNoTouch) continue;            // no hitbox / pure decoration

        RawObject r;
        switch (obj->m_objectType) {
            case GameObjectType::Solid: r.kind = Kind::Block; break;
            case GameObjectType::Slope: r.kind = Kind::Slope; break;
            case GameObjectType::Hazard:
            case GameObjectType::AnimatedHazard: r.kind = Kind::Hazard; break;
            default: continue; // portals, pads, triggers, decoration: left alone
        }
        r.id = obj->m_objectID;
        r.x = obj->getPositionX();
        r.y = obj->getPositionY();
        r.rot = obj->getRotation();
        r.sx = std::abs(obj->m_scaleX) < 0.001f ? 1.f : std::abs(obj->m_scaleX);
        r.sy = std::abs(obj->m_scaleY) < 0.001f ? 1.f : std::abs(obj->m_scaleY);
        r.flipX = obj->m_isFlipX;
        r.flipY = obj->m_isFlipY;
        if (obj->m_groups) {
            int n = std::min<int>(obj->m_groupCount, 10);
            for (int i = 0; i < n; ++i) {
                int g = (*obj->m_groups)[i];
                if (g > 0) r.groups.push_back(g);
            }
        }
        out.raw.push_back(std::move(r));
        out.handles.push_back(obj);
    }

    if (auto settings = editor->m_levelSettings) {
        out.info.startSpeed = static_cast<int>(settings->m_startSpeed);
        out.info.songOffset = settings->m_songOffset;
        out.info.guidelines = std::string(settings->m_guidelineString);
    }
    return out;
}


namespace {
// Removes keys 21/22 (colour channels) from one object string and returns them.
std::tuple<std::string, int, int> splitColorKeys(std::string const& full) {
    std::string obj = full;
    while (!obj.empty() && obj.back() == ';') obj.pop_back();
    std::vector<std::string> parts;
    size_t pos = 0;
    while (pos <= obj.size()) {
        size_t c = obj.find(',', pos);
        if (c == std::string::npos) { parts.push_back(obj.substr(pos)); break; }
        parts.push_back(obj.substr(pos, c - pos));
        pos = c + 1;
    }
    std::string out;
    int c1 = 0, c2 = 0;
    for (size_t i = 0; i < parts.size(); i += 2) {
        std::string key = parts[i];
        std::string val = i + 1 < parts.size() ? parts[i + 1] : "";
        if (key == "21") { c1 = std::atoi(val.c_str()); continue; }
        if (key == "22") { c2 = std::atoi(val.c_str()); continue; }
        if (!out.empty()) out += ',';
        out += key;
        if (i + 1 < parts.size()) out += "," + val;
    }
    return {out + ";", c1, c2};
}
}


namespace {
// reads keys 2/3 (x/y) of one object string
bool readXY(std::string const& obj, float& x, float& y) {
    bool hx = false, hy = false;
    size_t pos = 0;
    std::vector<std::string> p;
    while (pos <= obj.size()) {
        size_t c = obj.find(',', pos);
        if (c == std::string::npos) { p.push_back(obj.substr(pos)); break; }
        p.push_back(obj.substr(pos, c - pos));
        pos = c + 1;
    }
    for (size_t i = 0; i + 1 < p.size(); i += 2) {
        if (p[i] == "2") { x = static_cast<float>(std::atof(p[i + 1].c_str())); hx = true; }
        if (p[i] == "3") { y = static_cast<float>(std::atof(p[i + 1].c_str())); hy = true; }
    }
    return hx && hy;
}

// returns the object string with x/y moved by (dx, dy)
std::string shiftXY(std::string const& full, float dx, float dy) {
    std::string obj = full;
    while (!obj.empty() && obj.back() == ';') obj.pop_back();
    std::vector<std::string> p;
    size_t pos = 0;
    while (pos <= obj.size()) {
        size_t c = obj.find(',', pos);
        if (c == std::string::npos) { p.push_back(obj.substr(pos)); break; }
        p.push_back(obj.substr(pos, c - pos));
        pos = c + 1;
    }
    std::string out;
    for (size_t i = 0; i < p.size(); i += 2) {
        std::string v = i + 1 < p.size() ? p[i + 1] : "";
        if (p[i] == "2") v = std::to_string(std::atof(v.c_str()) + dx);
        if (p[i] == "3") v = std::to_string(std::atof(v.c_str()) + dy);
        if (!out.empty()) out += ',';
        out += p[i];
        if (i + 1 < p.size()) out += "," + v;
    }
    return out + ";";
}
}

int applyToEditor(LevelEditorLayer* editor, Collected const& src, GenResult const& gen) {
    if (!editor || gen.objects.empty()) return 0;

    log::info("AutoDeco: creating {} objects", gen.objects.size());
    int created = 0;
    constexpr size_t kChunk = 150;
    float shiftX = 0.f, shiftY = 0.f;
    bool shiftApplied = false;
    for (size_t i = 0; i < gen.objects.size(); i += kChunk) {
        std::string chunk;
        std::vector<std::pair<int, int>> chans; // (base, detail) per object, 0 = none
        size_t last = std::min(gen.objects.size(), i + kChunk);
        for (size_t j = i; j < last; ++j) {
            auto [str, c1, c2] = splitColorKeys(shiftApplied ? shiftXY(gen.objects[j], shiftX, shiftY) : gen.objects[j]);
            chunk += str;
            chans.emplace_back(c1, c2);
        }
        auto arr = editor->createObjectsFromString(chunk, true, true);
        if (!arr) continue;

        // calibration: the first chunk tells us whether the game places objects where we asked
        if (i == 0 && !shiftApplied && arr->count() == chans.size() && arr->count() > 0) {
            float ex = 0, ey = 0;
            auto first = static_cast<GameObject*>(arr->objectAtIndex(0));
            if (first && readXY(gen.objects[0], ex, ey)) {
                float dx = first->getPositionX() - ex, dy = first->getPositionY() - ey;
                log::info("AutoDeco: placement check expected ({}, {}) got ({}, {}) offset ({}, {})", ex, ey,
                          first->getPositionX(), first->getPositionY(), dx, dy);
                if (std::abs(dx) > 0.5f || std::abs(dy) > 0.5f) {
                    // wrong spot: delete what we just made and redo everything shifted by -offset
                    std::vector<GameObject*> bad;
                    for (auto o : CCArrayExt<GameObject*>(arr)) if (o) bad.push_back(o);
                    for (auto o : bad) editor->removeObject(o, true);
                    shiftX = -dx; shiftY = -dy;
                    i = static_cast<size_t>(-1) - kChunk + 1; // loop increment brings i back to 0
                    created = 0;
                    shiftApplied = true;
                    continue;
                }
            }
        }
        created += static_cast<int>(arr->count());
        // colour channels are assigned after creation: giving them inside the string crashed GD on Android
        if (arr->count() == chans.size()) {
            for (size_t k = 0; k < chans.size(); ++k) {
                auto obj = static_cast<GameObject*>(arr->objectAtIndex(k));
                if (!obj) continue;
                if (chans[k].first > 0 && obj->m_baseColor) obj->m_baseColor->m_colorID = chans[k].first;
                if (chans[k].second > 0 && obj->m_detailColor) obj->m_detailColor->m_colorID = chans[k].second;
            }
        } else {
            log::warn("AutoDeco: object count mismatch ({} vs {}), colours skipped", arr->count(), chans.size());
        }
    }
    log::info("AutoDeco: created {} objects, hiding originals", created);

    for (auto idx : gen.hideIndices) {
        if (idx < src.handles.size() && src.handles[idx]) {
            src.handles[idx]->m_isHide = true;
            s_hidden.push_back(src.handles[idx]);
        }
    }
    log::info("AutoDeco: done");
    return created;
}

int undoDeco(LevelEditorLayer* editor, int decoLayer) {
    if (!editor || !editor->m_objects) return 0;

    std::vector<GameObject*> victims;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
        if (obj && isModOutput(obj, decoLayer)) victims.push_back(obj);
    for (auto v : victims) editor->removeObject(v, true);

    if (!s_hidden.empty()) {
        for (auto& h : s_hidden) if (h && h->getParent()) h->m_isHide = false;
        s_hidden.clear();
    } else {
        // after a restart we no longer know which ones we hid: restore every hidden non-mod object
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
            if (obj && !isModOutput(obj, decoLayer) && obj->m_isHide) obj->m_isHide = false;
    }
    return static_cast<int>(victims.size());
}

std::vector<int> discoverGlowObjects() {
    static std::vector<int> cache;
    static bool done = false;
    if (done) return cache;
    done = true;
    auto toolbox = ObjectToolbox::sharedState();
    if (!toolbox) return cache;
    for (int id = 1; id < 3000 && cache.size() < 400; ++id) {
        char const* frame = toolbox->intKeyToFrame(id);
        if (!frame) continue;
        std::string name = frame;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
        if (name.find("glow") != std::string::npos) cache.push_back(id);
    }
    return cache;
}

GenOptions optionsFromSettings() {
    auto mod = Mod::get();
    GenOptions o;
    o.hideOriginals = mod->getSettingValue<bool>("hide-originals");
    o.useGlow = mod->getSettingValue<bool>("use-glow") && mod->getSavedValue<bool>("glow-toggle", true);
    o.inheritGroups = mod->getSettingValue<bool>("inherit-groups");
    o.maxObjects = static_cast<int>(mod->getSettingValue<int64_t>("max-objects"));
    o.editorLayer = static_cast<int>(mod->getSettingValue<int64_t>("editor-layer"));
    o.channelStart = static_cast<int>(mod->getSettingValue<int64_t>("channel-start"));
    o.emberGroup = static_cast<int>(mod->getSettingValue<int64_t>("ember-group"));
    o.zGlow = zLayerFromName(mod->getSettingValue<std::string>("z-glow"), o.zGlow);
    o.zFill = zLayerFromName(mod->getSettingValue<std::string>("z-fill"), o.zFill);
    o.zCrust = zLayerFromName(mod->getSettingValue<std::string>("z-accent"), o.zCrust);
    o.zEmber = zLayerFromName(mod->getSettingValue<std::string>("z-ember"), o.zEmber);
    o.zMountain = zLayerFromName(mod->getSettingValue<std::string>("z-mountain"), o.zMountain);
    o.zHazard = zLayerFromName(mod->getSettingValue<std::string>("z-hazard"), o.zHazard);
    o.zHazardGlow = o.zGlow;
    o.seed = static_cast<unsigned>(std::time(nullptr));

    std::vector<int> ids;
    std::stringstream ss(mod->getSettingValue<std::string>("extra-object-ids"));
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        try { ids.push_back(std::stoi(tok)); } catch (...) {}
    }
    if (!ids.empty()) o.allowedExtraIds = ids;

    if (!mod->getSettingValue<bool>("use-glow-objects")) o.glowObjectIds.clear();
    o.blockTpl = tplFromString(mod->getSavedValue<std::string>("tpl-block", ""));
    o.hazardTpl = tplFromString(mod->getSavedValue<std::string>("tpl-hazard", ""));
    o.tplRecolor = mod->getSettingValue<bool>("template-recolor");
    return o;
}

} // namespace autodeco

namespace autodeco {

int captureTemplate(LevelEditorLayer* editor, bool hazard) {
    if (!editor || !editor->m_editorUI) return -1;
    auto sel = editor->m_editorUI->getSelectedObjects();
    if (!sel || sel->count() == 0) return -1;

    GameObject* anchor = nullptr;
    auto wanted = hazard ? GameObjectType::Hazard : GameObjectType::Solid;
    for (auto o : CCArrayExt<GameObject*>(sel)) {
        if (!o) continue;
        if (o->m_objectType == wanted || (hazard && o->m_objectType == GameObjectType::AnimatedHazard)) { anchor = o; break; }
    }
    if (!anchor) return -2; // selection must contain one real block (or spike) to place the deco on

    float ar = anchor->getRotation() * 3.14159265f / 180.f, cs = std::cos(ar), sn = std::sin(ar);
    std::vector<TplPiece> pieces;
    for (auto o : CCArrayExt<GameObject*>(sel)) {
        if (!o || o == anchor) continue;
        float dx = o->getPositionX() - anchor->getPositionX();
        float dy = o->getPositionY() - anchor->getPositionY();
        TplPiece p;
        p.id = o->m_objectID;
        p.dx = dx * cs - dy * sn;   // into the anchor's own frame
        p.dy = dx * sn + dy * cs;
        p.rot = o->getRotation() - anchor->getRotation();
        p.sx = std::abs(o->m_scaleX) < 0.001f ? 1.f : std::abs(o->m_scaleX);
        p.sy = std::abs(o->m_scaleY) < 0.001f ? 1.f : std::abs(o->m_scaleY);
        p.fx = o->m_isFlipX;
        p.fy = o->m_isFlipY;
        p.z = static_cast<int>(o->m_zLayer);
        p.zo = o->m_zOrder;
        if (o->m_baseColor) p.c1 = o->m_baseColor->m_colorID;
        if (o->m_detailColor) p.c2 = o->m_detailColor->m_colorID;
        pieces.push_back(p);
    }
    Mod::get()->setSavedValue<std::string>(hazard ? "tpl-hazard" : "tpl-block", tplToString(pieces));
    return static_cast<int>(pieces.size());
}

void clearTemplates() {
    Mod::get()->setSavedValue<std::string>("tpl-block", "");
    Mod::get()->setSavedValue<std::string>("tpl-hazard", "");
}

int templateCount(bool hazard) {
    return static_cast<int>(tplFromString(Mod::get()->getSavedValue<std::string>(hazard ? "tpl-hazard" : "tpl-block", "")).size());
}

} // namespace autodeco
