#pragma once
#include <Geode/Geode.hpp>
#include <functional>
#include <string>

namespace autodeco {

/// Looks a level up by name or ID on the GD servers and downloads its level data.
/// Destroying the object (or cancel()) detaches it from the game's delegates, so it is safe to drop at any time.
class ReferenceFetcher : public LevelManagerDelegate, public LevelDownloadDelegate {
public:
    using Callback = std::function<void(bool ok, std::string const& levelData, std::string const& name)>;

    ~ReferenceFetcher();
    void start(std::string query, Callback cb);
    void cancel();

private:
    using LevelManagerDelegate::loadLevelsFinished;
    using LevelManagerDelegate::loadLevelsFailed;

    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key) override;
    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type) override;
    void loadLevelsFailed(char const* key) override;
    void loadLevelsFailed(char const* key, int type) override;
    void levelDownloadFinished(GJGameLevel* level) override;
    void levelDownloadFailed(int response) override;

    void detach();
    void finish(bool ok, std::string const& data, std::string const& name);

    Callback m_cb;
    std::string m_name;
    bool m_waitingSearch = false;
    bool m_waitingDownload = false;
};

} // namespace autodeco
