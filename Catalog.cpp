#include "Catalog.hpp"
#include <Geode/Geode.hpp>
#include <Geode/loader/Dirs.hpp>
#include <filesystem>

using namespace geode::prelude;

namespace autodeco {

namespace {
constexpr int kCols = 12, kRows = 8, kCell = 96;
constexpr int kPerSheet = kCols * kRows;
constexpr int kMaxSheets = 6;
}

std::string renderCatalog(int from, int to) {
    if (from < 1) from = 1;
    if (to < from) to = from;
    if (to - from + 1 > kPerSheet * kMaxSheets) to = from + kPerSheet * kMaxSheets - 1;

    auto toolbox = ObjectToolbox::sharedState();
    if (!toolbox) return "ObjectToolbox yok";

    std::error_code ec;
    auto dir = dirs::getGeodeDir() / "autodeco";
    std::filesystem::create_directories(dir, ec);

    int sheets = 0, drawn = 0;
    for (int start = from; start <= to; start += kPerSheet) {
        int end = std::min(to, start + kPerSheet - 1);
        float W = kCols * kCell, H = kRows * kCell;

        auto root = CCNode::create();
        auto bg = CCLayerColor::create({40, 40, 44, 255}, W, H);
        root->addChild(bg);

        for (int id = start; id <= end; ++id) {
            int idx = id - start;
            float cx = (idx % kCols) * kCell + kCell / 2.f;
            float cy = H - ((idx / kCols) * kCell + kCell / 2.f);

            // cell frame
            auto cell = CCLayerColor::create({56, 56, 62, 255}, kCell - 4.f, kCell - 4.f);
            cell->setPosition({cx - kCell / 2.f + 2.f, cy - kCell / 2.f + 2.f});
            root->addChild(cell);

            char const* frame = toolbox->intKeyToFrame(id);
            if (frame && *frame) {
                if (auto spr = CCSprite::createWithSpriteFrameName(frame)) {
                    auto sz = spr->getContentSize();
                    float m = std::max(sz.width, sz.height);
                    if (m > 0.f) spr->setScale(std::min(1.5f, 62.f / m));
                    spr->setPosition({cx, cy + 8.f});
                    root->addChild(spr);
                    ++drawn;
                }
            }
            auto label = CCLabelBMFont::create(std::to_string(id).c_str(), "bigFont.fnt");
            label->setScale(0.32f);
            label->setPosition({cx, cy - kCell / 2.f + 10.f});
            root->addChild(label);
        }

        auto rt = CCRenderTexture::create(static_cast<int>(W), static_cast<int>(H));
        if (!rt) return "Render hatasi";
        rt->begin();
        root->visit();
        rt->end();
        if (auto img = rt->newCCImage(true)) {
            auto file = dir / fmt::format("katalog_{}-{}.png", start, end);
            img->saveToFile(file.string().c_str(), true);
            img->release();
            ++sheets;
        }
    }
    return fmt::format("{} resim, {} sprite: Android/media/com.geode.launcher/game/geode/autodeco/", sheets, drawn);
}

} // namespace autodeco
