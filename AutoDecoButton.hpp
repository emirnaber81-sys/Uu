#pragma once
#include <Geode/Geode.hpp>

namespace autodeco {

/// Round, draggable button that lives inside the level editor. Tap = open the AI Deco window,
/// drag = move it (position is remembered between sessions).
class AutoDecoButton : public cocos2d::CCLayer {
public:
    static AutoDecoButton* create(LevelEditorLayer* editor);

protected:
    bool init(LevelEditorLayer* editor);

    void registerWithTouchDispatcher() override;
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;

    bool hit(cocos2d::CCPoint const& parentSpacePoint) const;
    void savePosition();

    LevelEditorLayer* m_editor = nullptr; // not retained: the button is a child of the editor UI
    cocos2d::CCNode* m_icon = nullptr;
    cocos2d::CCPoint m_grabOffset;
    cocos2d::CCPoint m_startTouch;
    float m_radius = 20.f;
    bool m_tracking = false;
    bool m_dragging = false;
};

} // namespace autodeco
