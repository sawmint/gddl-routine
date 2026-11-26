#include "GdSearch.hpp"

using namespace geode::prelude;

GdSearch* GdSearch::get() {
    static GdSearch instance;
    return &instance;
}

void GdSearch::search(std::string query, Callback cb) {
    // GD only has one level delegate. If another screen took it over, the
    // running search never reports back, so give up on it after 15 seconds.
    if (m_busy && std::chrono::steady_clock::now() - m_started > std::chrono::seconds(15)) {
        log::warn("GD search for '{}' timed out", m_queue.empty() ? "" : m_queue.front().query);
        auto stale = std::move(m_queue.front());
        m_queue.pop_front();
        m_busy = false;
        stale.cb({});
    }
    m_queue.push_back({std::move(query), std::move(cb)});
    if (!m_busy) this->next();
}

void GdSearch::next() {
    if (m_queue.empty()) return;
    m_busy = true;
    m_started = std::chrono::steady_clock::now();
    auto obj = GJSearchObject::create(SearchType::Search, m_queue.front().query);
    m_key = obj->getKey();
    auto glm = GameLevelManager::sharedState();
    glm->m_levelManagerDelegate = this;
    glm->getOnlineLevels(obj);
}

void GdSearch::finish(CCArray* levels, char const* key) {
    if (!m_busy || !key || m_key != key) return;
    auto glm = GameLevelManager::sharedState();
    if (glm->m_levelManagerDelegate == this) glm->m_levelManagerDelegate = nullptr;

    std::vector<Ref<GJGameLevel>> out;
    if (levels) {
        for (auto level : CCArrayExt<GJGameLevel*>(levels)) {
            out.push_back(level);
        }
    }
    auto req = std::move(m_queue.front());
    m_queue.pop_front();
    m_busy = false;
    req.cb(std::move(out));
    if (!m_busy) this->next();
}

void GdSearch::loadLevelsFinished(CCArray* levels, char const* key) {
    this->finish(levels, key);
}

void GdSearch::loadLevelsFinished(CCArray* levels, char const* key, int) {
    this->finish(levels, key);
}

void GdSearch::loadLevelsFailed(char const* key) {
    this->finish(nullptr, key);
}

void GdSearch::loadLevelsFailed(char const* key, int) {
    this->finish(nullptr, key);
}
