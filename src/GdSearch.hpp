#pragma once

#include <Geode/Geode.hpp>
#include <chrono>
#include <deque>
#include <functional>

// Runs GD online searches one at a time through GameLevelManager.
class GdSearch : public LevelManagerDelegate {
public:
    using Callback = std::function<void(std::vector<geode::Ref<GJGameLevel>>)>;

    static GdSearch* get();

    void search(std::string query, Callback cb);

    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key) override;
    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type) override;
    void loadLevelsFailed(char const* key) override;
    void loadLevelsFailed(char const* key, int type) override;

private:
    struct Request {
        std::string query;
        Callback cb;
    };

    std::deque<Request> m_queue;
    bool m_busy = false;
    std::string m_key;
    std::chrono::steady_clock::time_point m_started;

    void next();
    void finish(cocos2d::CCArray* levels, char const* key);
};
