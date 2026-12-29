#include "ReferenceFetcher.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>

using namespace geode::prelude;

namespace autodeco {

ReferenceFetcher::~ReferenceFetcher() { detach(); }

void ReferenceFetcher::detach() {
    auto glm = GameLevelManager::sharedState();
    if (!glm) return;
    if (m_waitingSearch && glm->m_levelManagerDelegate == this) glm->m_levelManagerDelegate = nullptr;
    if (m_waitingDownload && glm->m_levelDownloadDelegate == this) glm->m_levelDownloadDelegate = nullptr;
    m_waitingSearch = false;
    m_waitingDownload = false;
}

void ReferenceFetcher::cancel() {
    detach();
    m_cb = nullptr;
}

void ReferenceFetcher::start(std::string query, Callback cb) {
    m_cb = std::move(cb);
    auto glm = GameLevelManager::sharedState();
    if (!glm) { finish(false, "", ""); return; }
    bool numeric = !query.empty() && query.size() <= 10 &&
                   std::all_of(query.begin(), query.end(), [](unsigned char c) { return std::isdigit(c); });
    if (numeric) {
        // an ID: skip the search step and download the level directly
        log::info("AutoDeco: downloading reference level {}", query);
        m_name = query;
        m_waitingDownload = true;
        glm->m_levelDownloadDelegate = this;
        glm->downloadLevel(std::atoi(query.c_str()), false, 0);
        return;
    }
    log::info("AutoDeco: searching reference level '{}'", query);
    m_waitingSearch = true;
    glm->m_levelManagerDelegate = this;
    glm->getOnlineLevels(GJSearchObject::create(SearchType::Search, query));
}

void ReferenceFetcher::finish(bool ok, std::string const& data, std::string const& name) {
    detach();
    auto cb = std::move(m_cb);
    m_cb = nullptr;
    if (cb) cb(ok, data, name);
}

void ReferenceFetcher::loadLevelsFinished(CCArray* levels, char const*) {
    auto glm = GameLevelManager::sharedState();
    if (glm && glm->m_levelManagerDelegate == this) glm->m_levelManagerDelegate = nullptr;
    m_waitingSearch = false;

    if (!levels || levels->count() == 0) { finish(false, "", ""); return; }
    auto level = static_cast<GJGameLevel*>(levels->objectAtIndex(0));
    if (!level) { finish(false, "", ""); return; }
    m_name = std::string(level->m_levelName);
    log::info("AutoDeco: found '{}'", m_name);
    int id = level->m_levelID.value();

    m_waitingDownload = true;
    glm->m_levelDownloadDelegate = this;
    glm->downloadLevel(id, false, 0);
}

void ReferenceFetcher::loadLevelsFinished(CCArray* levels, char const* key, int) {
    this->loadLevelsFinished(levels, key);
}

void ReferenceFetcher::loadLevelsFailed(char const*) {
    m_waitingSearch = false;
    finish(false, "", "");
}

void ReferenceFetcher::loadLevelsFailed(char const* key, int) {
    this->loadLevelsFailed(key);
}

void ReferenceFetcher::levelDownloadFinished(GJGameLevel* level) {
    auto glm = GameLevelManager::sharedState();
    if (glm && glm->m_levelDownloadDelegate == this) glm->m_levelDownloadDelegate = nullptr;
    m_waitingDownload = false;
    if (!level) { finish(false, "", ""); return; }

    log::info("AutoDeco: reference downloaded");
    std::string raw = std::string(level->m_levelString);
    std::string data;
    if (!raw.empty()) data = std::string(ZipUtils::decompressString(raw, false, 0));
    finish(!data.empty(), data, m_name);
}

void ReferenceFetcher::levelDownloadFailed(int) {
    m_waitingDownload = false;
    finish(false, "", "");
}

} // namespace autodeco
