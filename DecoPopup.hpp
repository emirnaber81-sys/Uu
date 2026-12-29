#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include <memory>
#include "ReferenceFetcher.hpp"
#include "Reference.hpp"
#include "Types.hpp"

namespace autodeco {

/// Minimal "chat style" AI Deco window, opened from the round editor button.
class DecoPopup : public geode::Popup {
public:
    static void open(LevelEditorLayer* editor);

protected:
    bool init(LevelEditorLayer* editor);
    ~DecoPopup();

    void onGenerate(cocos2d::CCObject*);
    void onUndo(cocos2d::CCObject*);
    void onTest(cocos2d::CCObject*);
    void onPreset(cocos2d::CCObject*);
    void onGlow(cocos2d::CCObject*);
    void onDump(cocos2d::CCObject*);
    void onCatalog(cocos2d::CCObject*);
    void onTplBlock(cocos2d::CCObject*);
    void onTplSpike(cocos2d::CCObject*);
    void onTplClear(cocos2d::CCObject*);
    void captureTpl(bool hazard);
    void applyPromptHints(Style& st, std::string const& wish);

    void startPipeline(bool dryRun);
    void afterReference(ReferenceInfo const& ref);
    void extractRefTemplates(std::string const& data, ReferenceInfo& ref);
    void askAI(std::string const& wish, ReferenceInfo const& ref);
    void finish(Style const& style, std::string const& note);

    void setStatus(std::string const& text, bool error = false);
    void setBusy(bool busy);
    void refreshStats(Analysis const& a);

    LevelEditorLayer* m_editor = nullptr;
    geode::TextInput* m_input = nullptr;
    geode::TextInput* m_refInput = nullptr;
    cocos2d::CCLabelBMFont* m_stats = nullptr;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    geode::LoadingSpinner* m_spinner = nullptr;
    std::unique_ptr<ReferenceFetcher> m_fetcher;
    std::string m_wish;
    bool m_dryRun = false;
    bool m_busy = false;
    std::vector<TplPiece> m_refBlockTpl, m_refHazardTpl;
    bool m_forcePulse = false;
    cocos2d::CCLabelBMFont* m_glowLabel = nullptr;
public:
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace autodeco
