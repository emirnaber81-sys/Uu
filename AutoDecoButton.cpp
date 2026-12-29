#include "AutoDecoButton.hpp"
#include "DecoPopup.hpp"
#include <Geode/ui/BasedButtonSprite.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace autodeco {

namespace {
// Tries a few editor-style icon frames; returns nullptr when none of them exist (never crashes on a missing frame).
CCSprite* findIconSprite() {
    auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    for (char const* name : {"GJ_hammerIcon_001.png", "GJ_buildBtn_001.png", "GJ_hammerBtn_001.png"}) {
        if (cache->spriteFrameByName(name)) return CCSprite::createWithSpriteFrameName(name);
    }
    return nullptr;
}
} // namespace

AutoDecoButton* AutoDecoButton::create(LevelEditorLayer* editor) {
    auto ret = new AutoDecoButton();
    if (ret->init(editor)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool AutoDecoButton::init(LevelEditorLayer* editor) {
    if (!CCLayer::init()) return false;
    m_editor = editor;

    // ---- round GD-style button: green circle + icon (or "AI" text if no icon frame is available)
    CCNode* top = findIconSprite();
    if (top) {
        top->setScale(0.75f);
    } else {
        auto label = CCLabelBMFont::create("AI", "bigFont.fnt");
        label->setScale(0.7f);
        top = label;
    }
    auto circle = CircleButtonSprite::create(top, CircleBaseColor::Green, CircleBaseSize::Small);
    if (!circle) return false;
    m_icon = circle;
    m_radius = std::max(18.f, circle->getContentSize().width * 0.5f);
    this->addChild(m_icon);

    // ---- restore saved position (clamped to the screen)
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto mod = Mod::get();
    float x = mod->getSavedValue<float>("btn-x", 32.f);
    float y = mod->getSavedValue<float>("btn-y", win.height * 0.62f);
    x = std::clamp(x, m_radius, win.width - m_radius);
    y = std::clamp(y, m_radius, win.height - m_radius);
    m_icon->setPosition({x, y});

    this->setTouchMode(kCCTouchesOneByOne);
    this->setTouchEnabled(true);
    return true;
}

void AutoDecoButton::registerWithTouchDispatcher() {
    // very high priority so the editor does not eat the touch; we only swallow touches that hit the button
    CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
}

bool AutoDecoButton::hit(CCPoint const& p) const {
    auto d = ccpSub(p, m_icon->getPosition());
    return std::sqrt(d.x * d.x + d.y * d.y) <= m_radius * 1.15f;
}

bool AutoDecoButton::ccTouchBegan(CCTouch* touch, CCEvent*) {
    if (!this->isVisible() || !m_icon || !this->getParent()) return false;
    auto p = this->getParent()->convertToNodeSpace(touch->getLocation());
    if (!hit(p)) return false;
    m_tracking = true;
    m_dragging = false;
    m_startTouch = p;
    m_grabOffset = ccpSub(m_icon->getPosition(), p);
    m_icon->setScale(0.92f);
    return true;
}

void AutoDecoButton::ccTouchMoved(CCTouch* touch, CCEvent*) {
    if (!m_tracking || !this->getParent()) return;
    auto p = this->getParent()->convertToNodeSpace(touch->getLocation());
    if (!m_dragging) {
        auto d = ccpSub(p, m_startTouch);
        if (std::sqrt(d.x * d.x + d.y * d.y) < 10.f) return; // small wiggle still counts as a tap
        m_dragging = true;
    }
    auto win = CCDirector::sharedDirector()->getWinSize();
    auto np = ccpAdd(p, m_grabOffset);
    np.x = std::clamp(np.x, m_radius, win.width - m_radius);
    np.y = std::clamp(np.y, m_radius, win.height - m_radius);
    m_icon->setPosition(np);
}

void AutoDecoButton::ccTouchEnded(CCTouch*, CCEvent*) {
    if (!m_tracking) return;
    m_tracking = false;
    m_icon->setScale(1.f);
    if (m_dragging) {
        m_dragging = false;
        savePosition();
        return;
    }
    if (m_editor) DecoPopup::open(m_editor);
}

void AutoDecoButton::ccTouchCancelled(CCTouch*, CCEvent*) {
    if (!m_tracking) return;
    m_tracking = false;
    m_icon->setScale(1.f);
    if (m_dragging) {
        m_dragging = false;
        savePosition();
    }
}

void AutoDecoButton::savePosition() {
    auto pos = m_icon->getPosition();
    Mod::get()->setSavedValue<float>("btn-x", pos.x);
    Mod::get()->setSavedValue<float>("btn-y", pos.y);
}

} // namespace autodeco
