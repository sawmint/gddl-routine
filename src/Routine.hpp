#pragma once

#include "Gddl.hpp"
#include <Geode/Geode.hpp>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

enum class Kind { None = 0, MainGoal = 1, NewHardest = 2, NearHardest = 3, Break = 4 };

std::string kindName(Kind kind);

struct LevelRef {
    int id = 0;
    std::string name;
    int tier = 0;
    int percent = 0;
};

struct Pick {
    int id = 0;
    std::string name;
    int tier = 0;
    Kind kind = Kind::None;
    int skillTag = 0; // weak skill this pick trains, 0 if none
    gddl::TagCounts tags;
    std::vector<int> startposIds;
    std::vector<std::string> startposNames;
    int startposIndex = 0;
};

struct HistoryEntry {
    int id = 0;
    int tier = 0;
    int attempts = 0;
    bool completed = false;
    gddl::TagCounts tags;
};

class Routine {
public:
    static Routine& get();

    LevelRef hardest;
    LevelRef best;
    bool classic = true;
    bool platformer = false;

    Pick current;
    bool picking = false;
    std::string status;

    // Called on the main thread whenever the routine changes.
    std::function<void()> onChange;

    void load();
    void save();
    void reset();

    void setHardest(GJGameLevel* level, std::function<void(bool, std::string)> cb);
    void setBest(GJGameLevel* level, int percent, std::function<void(bool, std::string)> cb);

    // Checks for a completed level and picks a new one when needed.
    void refresh();

    int attempts() const;
    bool canSkip() const;
    bool hasStartpos() const;
    int currentStartposID() const;
    std::string currentStartposName() const;

    void skip();
    void startposBroken();

    // Finds the GJGameLevel for an ID through GD search and returns it.
    void findLevel(int id, std::function<void(GJGameLevel*)> cb);

    std::string weakSkillsText() const;

    // One-off pick in a tier range, tailored to the weakest skill. Does not change the routine.
    void recommend(int minTier, int maxTier, std::string difficulty, std::vector<int> exclude, std::function<void(std::optional<Pick>)> cb);

    // Puts a recommended level in place of the current routine level.
    void replaceCurrent(Pick pick);

private:
    struct Search {
        Kind kind = Kind::None;
        int minTier = 0;
        int maxTier = 0;
        int tag = 0;
        std::string difficulty;
        bool explicitIds = false;
        std::vector<int> ids;
        std::set<int> exclude;
        size_t index = 0;
        int tries = 0;
        std::function<void(std::optional<Pick>)> cb;
    };

    int m_breaksLeft = 0;
    Kind m_lastMain = Kind::None;
    std::set<int> m_done;
    std::vector<HistoryEntry> m_history;
    std::map<int, geode::Ref<GJGameLevel>> m_levels;

    void changed();
    void finishCurrent(bool completed);
    void pickNext();
    void setPicked(std::optional<Pick> pick);
    void findPick(std::shared_ptr<Search> s);
    void tryNext(std::shared_ptr<Search> s);
    void findStartpos(gddl::LevelInfo const& info, std::function<void(std::vector<geode::Ref<GJGameLevel>>)> cb);
    bool isCompleted(int id) const;
    bool lengthAllowed(int gddlLength) const;
    int limitForTier(int tier) const;
    int weakestTag() const;
    bool mainGoalReady() const;
};
