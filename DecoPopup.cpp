#include "DecoPopup.hpp"
#include "AIClient.hpp"
#include "Analyzer.hpp"
#include "Beats.hpp"
#include "Catalog.hpp"
#include "EditorBridge.hpp"
#include "Generator.hpp"
#include "Prompt.hpp"
#include "Reference.hpp"
#include "Strings.hpp"
#include "Style.hpp"
#include <cctype>

using namespace geode::prelude;

namespace autodeco {

namespace {
// ---- "Claude-like" look: calm charcoal panel, terracotta primary button, muted grey secondary text
constexpr ccColor3B kPanel{58, 58, 60};
constexpr ccColor3B kChip{84, 84, 87};
constexpr ccColor3B kAccent{217, 119, 87};
constexpr ccColor3B kText{240, 236, 228};
constexpr ccColor3B kMuted{160, 155, 148};
constexpr ccColor3B kError{232, 120, 110};

struct PresetDef { char const* key; char const* promptTr; char const* promptEn; };
constexpr PresetDef kPresets[] = {
    {"p_hell",  "cehennem temali guzel volkanik arka planli bir level", "hell themed level with a beautiful volcanic background"},
    {"p_ice",   "buzlu karli donmus bir dunya, mavi isiklar",           "frozen icy snow world with blue glowing lights"},
    {"p_space", "derin uzay, siyah beyaz ve gri tonlari",               "deep space in black, white and grey tones"},
    {"p_neon",  "neon siberpunk sehir, pembe ve mavi isiklar",          "neon cyberpunk city with pink and cyan lights"},
};

CCNode* makePill(char const* text, float w, float h, ccColor3B bg, ccColor3B fg, float textScale) {
    auto pill = CCScale9Sprite::create("square02_001.png", {0, 0, 80, 80});
    pill->setContentSize({w, h});
    pill->setColor(bg);
    auto label = CCLabelBMFont::create(text, "bigFont.fnt");
    label->setScale(textScale);
    label->setColor(fg);
    label->setPosition({w / 2, h / 2});
    label->setTag(77);
    pill->addChild(label);
    return pill;
}

std::string trim(std::string s) {
    s.erase(0, s.find_first_not_of(" \t\r\n"));
    auto e = s.find_last_not_of(" \t\r\n");
    s.erase(e == std::string::npos ? 0 : e + 1);
    return s;
}

static DecoPopup* s_openPopup = nullptr;
} // namespace

void DecoPopup::open(LevelEditorLayer* editor) {
    if (!editor) return;
    if (s_openPopup) return;
    auto popup = new DecoPopup();
    if (popup->init(editor)) {
        popup->autorelease();
        s_openPopup = popup;
        popup->show();
    } else {
        delete popup;
    }
}

DecoPopup::~DecoPopup() {
    *m_alive = false;
    if (s_openPopup == this) s_openPopup = nullptr;
    if (m_fetcher) m_fetcher->cancel();
    if (m_editor) m_editor->release();
}

bool DecoPopup::init(LevelEditorLayer* editor) {
    log::info("AutoDeco: opening popup");
    if (!Popup::init(380.f, 292.f)) return false;
    m_editor = editor;
    m_editor->retain();

    // replace the stock GD background with a flat rounded panel
    if (m_bgSprite) m_bgSprite->setVisible(false);
    auto cs = m_mainLayer->getContentSize();
    float cx = cs.width / 2, cy = cs.height / 2;

    auto panel = CCScale9Sprite::create("square02_001.png", {0, 0, 80, 80});
    panel->setContentSize({380.f, 292.f});
    panel->setColor(kPanel);
    panel->setPosition({cx, cy});
    m_mainLayer->addChild(panel, -1);

    auto title = CCLabelBMFont::create(tr("title").c_str(), "goldFont.fnt");
    title->setScale(0.8f);
    title->setPosition({cx, cy + 102.f});
    m_mainLayer->addChild(title);

    {
        auto dumpBtn = CCMenuItemSpriteExtra::create(makePill(tr("dump").c_str(), 54, 20, kChip, kMuted, 0.35f), this,
                                                     menu_selector(DecoPopup::onDump));
        auto catBtn = CCMenuItemSpriteExtra::create(makePill(tr("catalog").c_str(), 64, 20, kChip, kMuted, 0.35f), this,
                                                    menu_selector(DecoPopup::onCatalog));
        catBtn->setPosition({cx + 84.f, cy + 104.f});
        auto dm = CCMenu::create();
        dm->addChild(catBtn);
        dm->setPosition({0.f, 0.f});
        dumpBtn->setPosition({cx + 150.f, cy + 104.f});
        dm->addChild(dumpBtn);
        m_mainLayer->addChild(dm);
    }

    m_stats = CCLabelBMFont::create("-", "bigFont.fnt");
    m_stats->setScale(0.4f);
    m_stats->setColor(kMuted);
    m_stats->setPosition({cx, cy + 80.f});
    m_mainLayer->addChild(m_stats);

    m_input = TextInput::create(330.f, tr("prompt_hint"), "bigFont.fnt");
    m_input->setMaxCharCount(240);
    m_input->setPosition({cx, cy - 34.f});
    m_mainLayer->addChild(m_input);

    m_refInput = TextInput::create(330.f, tr("ref_hint"), "bigFont.fnt");
    m_refInput->setMaxCharCount(80);
    m_refInput->setPosition({cx, cy + 52.f});
    m_mainLayer->addChild(m_refInput);

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    // quick prompts (subtle chips)
    int i = 0;
    for (auto const& p : kPresets) {
        auto btn = CCMenuItemSpriteExtra::create(makePill(tr(p.key).c_str(), 74, 22, kChip, kText, 0.4f), this,
                                                 menu_selector(DecoPopup::onPreset));
        btn->setTag(i);
        btn->setPosition({cx - 118.5f + i * 79.f, cy + 18.f});
        menu->addChild(btn);
        ++i;
    }

    auto gen = CCMenuItemSpriteExtra::create(ButtonSprite::create(tr("generate").c_str(), "goldFont.fnt", "GJ_button_01.png", 0.8f), this,
                                             menu_selector(DecoPopup::onGenerate));
    gen->setPosition({cx, cy - 66.f});
    menu->addChild(gen);

    auto undo = CCMenuItemSpriteExtra::create(makePill(tr("undo").c_str(), 80, 22, kChip, kMuted, 0.4f), this,
                                              menu_selector(DecoPopup::onUndo));
    undo->setPosition({cx - 40.f, cy - 96.f});
    menu->addChild(undo);

    auto test = CCMenuItemSpriteExtra::create(makePill(tr("test").c_str(), 120, 22, kChip, kMuted, 0.4f), this,
                                              menu_selector(DecoPopup::onTest));
    test->setPosition({cx + 95.f, cy - 96.f});
    menu->addChild(test);

    {
        bool on = Mod::get()->getSavedValue<bool>("glow-toggle", true);
        auto glowPill = makePill(on ? tr("glow_on").c_str() : tr("glow_off").c_str(), 70, 22, kChip, kMuted, 0.4f);
        m_glowLabel = static_cast<CCLabelBMFont*>(glowPill->getChildByTag(77));
        auto glowBtn = CCMenuItemSpriteExtra::create(glowPill, this, menu_selector(DecoPopup::onGlow));
        glowBtn->setPosition({cx - 140.f, cy - 96.f});
        glowBtn->setTag(1);
        menu->addChild(glowBtn);
    }

    {
        struct Def { char const* key; float x; float w; SEL_MenuHandler h; };
        Def defs[] = {{"tpl_block", -125.f, 110.f, menu_selector(DecoPopup::onTplBlock)},
                      {"tpl_spike", -5.f, 110.f, menu_selector(DecoPopup::onTplSpike)},
                      {"tpl_clear", 105.f, 90.f, menu_selector(DecoPopup::onTplClear)}};
        for (auto const& d : defs) {
            auto b2 = CCMenuItemSpriteExtra::create(makePill(tr(d.key).c_str(), d.w, 22, kChip, kText, 0.33f), this, d.h);
            b2->setPosition({cx + d.x, cy - 120.f});
            menu->addChild(b2);
        }
    }

    m_status = CCLabelBMFont::create("", "bigFont.fnt");
    m_status->setScale(0.35f);
    m_status->setColor(kMuted);
    m_status->setPosition({cx, cy - 138.f});
    m_mainLayer->addChild(m_status);

    m_spinner = LoadingSpinner::create(18.f);
    m_spinner->setPosition({cx + 170.f, cy - 138.f});
    m_spinner->setVisible(false);
    m_mainLayer->addChild(m_spinner);

    setStatus(tr("ready"));
    auto col = collectFromEditor(m_editor, optionsFromSettings().editorLayer);
    refreshStats(analyze(std::move(col.raw), col.info));
    return true;
}

void DecoPopup::setStatus(std::string const& text, bool error) {
    m_status->setString(text.c_str());
    m_status->setColor(error ? kError : kMuted);
    m_status->limitLabelWidth(340.f, 0.35f, 0.14f);
}

void DecoPopup::setBusy(bool busy) {
    m_busy = busy;
    m_spinner->setVisible(busy);
}

void DecoPopup::refreshStats(Analysis const& a) {
    if (a.empty()) { m_stats->setString(tr("no_objects").c_str()); return; }
    int len = static_cast<int>((a.maxX - a.minX) / kCell) + 1;
    int hei = static_cast<int>((a.maxY - a.minY) / kCell) + 1;
    std::string s = std::to_string(a.blocks) + " blocks  -  " + std::to_string(a.slopes) + " slopes  -  " +
                    std::to_string(a.hazards) + " spikes  -  " + std::to_string(len) + "x" + std::to_string(hei);
    m_stats->setString(s.c_str());
    m_stats->limitLabelWidth(340.f, 0.4f, 0.2f);
}

void DecoPopup::onPreset(CCObject* sender) {
    int idx = static_cast<CCNode*>(sender)->getTag();
    if (idx < 0 || idx >= static_cast<int>(std::size(kPresets))) return;
    bool en = Mod::get()->getSettingValue<std::string>("language") == "en";
    m_input->setString(en ? kPresets[idx].promptEn : kPresets[idx].promptTr);
}

void DecoPopup::onUndo(CCObject*) {
    int n = undoDeco(m_editor, optionsFromSettings().editorLayer);
    setStatus(tr("undone") + std::to_string(n));
}

void DecoPopup::onGlow(CCObject*) {
    bool on = !Mod::get()->getSavedValue<bool>("glow-toggle", true);
    Mod::get()->setSavedValue<bool>("glow-toggle", on);
    if (m_glowLabel) m_glowLabel->setString((on ? tr("glow_on") : tr("glow_off")).c_str());
}

void DecoPopup::onDump(CCObject*) {
    auto toolbox = ObjectToolbox::sharedState();
    if (!toolbox) { setStatus("ObjectToolbox yok", true); return; }
    int n = 0;
    log::info("AutoDeco: ---- OBJECT LIST BEGIN ----");
    for (int id = 1; id < 4500; ++id) {
        char const* frame = toolbox->intKeyToFrame(id);
        if (!frame || !*frame) continue;
        log::info("AutoDeco: obj {} {}", id, frame);
        ++n;
    }
    log::info("AutoDeco: ---- OBJECT LIST END ({}) ----", n);
    setStatus(tr("dump_done") + std::to_string(n));
}

void DecoPopup::onTplBlock(CCObject*) { captureTpl(false); }
void DecoPopup::onTplSpike(CCObject*) { captureTpl(true); }
void DecoPopup::onTplClear(CCObject*) {
    clearTemplates();
    setStatus(tr("tpl_cleared"));
}
void DecoPopup::captureTpl(bool hazard) {
    int n = captureTemplate(m_editor, hazard);
    if (n == -1) setStatus(tr("tpl_none_sel"), true);
    else if (n == -2) setStatus(tr("tpl_no_anchor"), true);
    else setStatus(tr("tpl_saved") + std::to_string(n));
}

void DecoPopup::onCatalog(CCObject*) {
    // range "100-196" (or a single id) typed in the prompt box; empty = 1-96
    std::string t = trim(m_input->getString());
    int a = 1, b = 96;
    if (!t.empty()) {
        auto dash = t.find('-');
        a = std::atoi(t.c_str());
        b = dash == std::string::npos ? a + 95 : std::atoi(t.c_str() + dash + 1);
    }
    setStatus(renderCatalog(a, b));
}

void DecoPopup::onTest(CCObject*) { startPipeline(true); }
void DecoPopup::onGenerate(CCObject*) { startPipeline(false); }

// ------------------------------------------------------------------ pipeline
// 1) validate + analyze  2) optional reference level  3) AI (or built-in style)  4) generate + create objects
void DecoPopup::startPipeline(bool dryRun) {
    if (m_busy) { setStatus(tr("busy")); return; }

    std::string wish = trim(m_input->getString());
    if (wish.empty() && trim(m_refInput->getString()).empty()) { setStatus(tr("empty_prompt"), true); return; }

    auto opt = optionsFromSettings();
    auto col = collectFromEditor(m_editor, opt.editorLayer);
    auto analysis = analyze(std::move(col.raw), col.info);
    refreshStats(analysis);
    if (analysis.empty()) { setStatus(tr("no_objects"), true); return; }

    m_wish = wish;
    m_dryRun = dryRun;
    m_refBlockTpl.clear();
    m_refHazardTpl.clear();

    // reference: explicit field, otherwise a level ID written inside the prompt
    std::string refQuery = trim(m_refInput->getString());
    if (refQuery.empty()) refQuery = findLevelId(wish);
    if (refQuery.empty()) { afterReference(ReferenceInfo{}); return; }

    setBusy(true);
    setStatus(tr("searching"));
    m_fetcher = std::make_unique<ReferenceFetcher>();
    auto alive = m_alive;
    DecoPopup* popup = this;
    m_fetcher->start(refQuery, [alive, popup](bool ok, std::string const& data, std::string const& name) {
        if (!*alive) return;
        popup->setBusy(false);
        ReferenceInfo ref;
        if (ok) {
            ref = parseReference(data, name);
            if (ref.valid) popup->extractRefTemplates(data, ref);
        }
        if (!ref.valid) popup->setStatus(tr("ref_failed"), true);
        popup->afterReference(ref);
    });
}

void DecoPopup::extractRefTemplates(std::string const& data, ReferenceInfo& ref) {
    std::unordered_set<int> blockIds{1, 2, 3, 4, 5, 6, 7}, hazardIds{8, 9, 39, 61, 103, 243, 244, 245, 392};
    auto col = collectFromEditor(m_editor, optionsFromSettings().editorLayer);
    for (auto const& r : col.raw) (r.kind == Kind::Hazard ? hazardIds : blockIds).insert(r.id);
    auto toolbox = ObjectToolbox::sharedState();
    auto isDeco = [toolbox](int id) {
        if (!toolbox || id < 1 || id > 4500) return false;
        char const* f = toolbox->intKeyToFrame(id);
        if (!f || !*f) return false;
        std::string n = f;
        if (n.rfind("edit_", 0) == 0) return false; // triggers
        for (char const* bad : {"portal", "pad", "ring", "orb", "bump", "gravity", "dash", "startpos", "coin", "key", "monster"})
            if (n.find(bad) != std::string::npos) return false;
        return true;
    };
    extractTemplates(data, ref, isDeco, blockIds, hazardIds);
    m_refBlockTpl = ref.blockTpl;
    m_refHazardTpl = ref.hazardTpl;
    log::info("AutoDeco: reference templates: {} block pieces, {} spike pieces", m_refBlockTpl.size(), m_refHazardTpl.size());
}

void DecoPopup::afterReference(ReferenceInfo const& ref) {
    auto mod = Mod::get();
    std::string key = mod->getSettingValue<std::string>("api-key");
    std::string url = mod->getSettingValue<std::string>("api-url");

    Style offline = presetFromPrompt(m_wish);
    // a theme named in the prompt (space, hell...) wins over the reference level's colours
    bool themed = offline.theme != "dark" && offline.theme != "custom";
    if (ref.valid && !themed) offline = styleFromReference(ref, offline);
    applyPromptHints(offline, m_wish);

    if (key.empty() || url.empty() || m_dryRun) {
        finish(offline, m_dryRun ? "test" : tr("offline"));
        return;
    }
    askAI(m_wish, ref);
}

void DecoPopup::askAI(std::string const& wish, ReferenceInfo const& ref) {
    auto mod = Mod::get();
    std::string key = mod->getSettingValue<std::string>("api-key");
    std::string url = mod->getSettingValue<std::string>("api-url");
    std::string model = mod->getSettingValue<std::string>("model");

    auto opt = optionsFromSettings();
    auto col = collectFromEditor(m_editor, opt.editorLayer);
    auto analysis = analyze(std::move(col.raw), col.info);
    auto summary = summarizeForAI(analysis, 600);
    auto body = buildRequestBody(model, buildSystemPrompt(opt.allowedExtraIds),
                                 buildUserPrompt(summary, wish, ref.valid ? referenceToJson(ref) : ""));

    Style offline = presetFromPrompt(wish);
    bool themed = offline.theme != "dark" && offline.theme != "custom";
    if (ref.valid && !themed) offline = styleFromReference(ref, offline);
    applyPromptHints(offline, wish);

    setBusy(true);
    setStatus(tr("asking_ai"));
    auto alive = m_alive;
    DecoPopup* popup = this;
    postJsonAsync(url, key, body, [alive, popup, offline](int code, std::string text) {
        if (!*alive) return;
        popup->setBusy(false);

        auto resp = parseChatResponse(text);
        if (code < 200 || code >= 300 || !resp.ok) {
            std::string why = !resp.error.empty() ? resp.error : ("HTTP " + std::to_string(code));
            popup->finish(offline, tr("ai_failed") + why);
            return;
        }
        auto style = parseStyleFromAI(resp.content, offline);
        if (style) popup->applyPromptHints(*style, popup->m_wish);
        if (!style) { popup->finish(offline, tr("ai_bad_json")); return; }
        popup->finish(*style, style->theme);
    });
}

// words in the prompt that switch features on
void DecoPopup::applyPromptHints(Style& st, std::string const& wish) {
    std::string w;
    for (unsigned char c : wish) w += static_cast<char>(std::tolower(c));
    auto has = [&](char const* s) { return w.find(s) != std::string::npos; };
    m_forcePulse = has("pulse") || has("vurus") || has("ritim") || has("beat");
    if (m_forcePulse) st.pulseEnabled = true;
    if (has("move") || has("hareket") || has("anim")) st.animate = true;
}

void DecoPopup::finish(Style const& style, std::string const& note) {
    auto opt = optionsFromSettings();
    if (!m_dryRun) undoDeco(m_editor, opt.editorLayer); // a new run replaces the previous deco
    auto col = collectFromEditor(m_editor, opt.editorLayer); // fresh object handles
    auto analysis = analyze(col.raw, col.info);
    if (analysis.empty()) { setStatus(tr("no_objects"), true); return; }

    // music beats -> pulse positions
    float endX = analysis.maxX + 300.f;
    opt.beats = beatsFromGuidelines(col.info.guidelines, col.info, endX);
    if (opt.beats.empty() && m_forcePulse) opt.beats = beatsFromBpm(120.f, col.info, endX);
    if (opt.beats.empty()) {
        int bpm = static_cast<int>(Mod::get()->getSettingValue<int64_t>("fallback-bpm"));
        if (bpm > 0) opt.beats = beatsFromBpm(static_cast<float>(bpm), col.info, endX);
    }

    log::info("AutoDeco: generating");
    // deco pattern copied from the reference level, unless the user made own templates
    std::string tplNote;
    if (opt.blockTpl.empty() && !m_refBlockTpl.empty()) { opt.blockTpl = m_refBlockTpl; }
    if (opt.hazardTpl.empty() && !m_refHazardTpl.empty()) { opt.hazardTpl = m_refHazardTpl; }
    if (!m_refBlockTpl.empty() || !m_refHazardTpl.empty())
        tplNote = tr("tpl_ref") + std::to_string(m_refBlockTpl.size()) + "/" + std::to_string(m_refHazardTpl.size());

    auto gen = generate(analysis, style, opt);
    std::string tail = (opt.beats.empty() ? tr("no_beats") : std::string()) + tplNote;

    if (m_dryRun) {
        setStatus("TEST: " + gen.report() + tail);
        return;
    }
    applyToEditor(m_editor, col, gen);
    refreshStats(analysis);
    setStatus(tr("applied") + "[" + note + "] " + gen.report() + tail);
}

} // namespace autodeco
