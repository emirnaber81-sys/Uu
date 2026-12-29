#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include "AutoDecoButton.hpp"

using namespace geode::prelude;

// The only hook: puts the round, draggable "AI Deco" button into the level editor.
// Nothing heavy happens here; the real work starts only when the button is tapped.
class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        if (auto btn = autodeco::AutoDecoButton::create(editorLayer)) {
            btn->setID("auto-deco-button"_spr);
            this->addChild(btn, 200);
        }
        return true;
    }
};
