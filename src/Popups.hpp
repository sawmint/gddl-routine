#pragma once

#include "Routine.hpp"
#include <Geode/Geode.hpp>

class RoutinePopup : public geode::Popup {
public:
    static RoutinePopup* create();

protected:
    cocos2d::CCLabelBMFont* m_kindLabel = nullptr;
    cocos2d::CCLabelBMFont* m_nameLabel = nullptr;
    cocos2d::CCLabelBMFont* m_infoLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    CCMenuItemSpriteExtra* m_playBtn = nullptr;
    CCMenuItemSpriteExtra* m_startposBtn = nullptr;
    CCMenuItemSpriteExtra* m_brokenBtn = nullptr;
    CCMenuItemSpriteExtra* m_skipBtn = nullptr;
    bool m_loading = false;

    bool init();
    void updateView();
    void openLevel(int id);
    void onClose(cocos2d::CCObject* sender) override;
    ~RoutinePopup() override;
};

class DemonsPopup : public geode::Popup {
public:
    static DemonsPopup* create();

protected:
    bool init();
};

class RecommendPopup : public geode::Popup {
public:
    static RecommendPopup* create(std::string title, int minTier, int maxTier, std::string difficulty);

protected:
    std::string m_difficulty;
    int m_minTier = 0;
    int m_maxTier = 0;
    std::optional<Pick> m_pick;
    std::vector<int> m_seen;
    bool m_loading = false;
    cocos2d::CCLabelBMFont* m_nameLabel = nullptr;
    cocos2d::CCLabelBMFont* m_infoLabel = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    CCMenuItemSpriteExtra* m_playBtn = nullptr;
    CCMenuItemSpriteExtra* m_startposBtn = nullptr;
    CCMenuItemSpriteExtra* m_anotherBtn = nullptr;
    CCMenuItemSpriteExtra* m_useBtn = nullptr;

    bool init(std::string title, int minTier, int maxTier, std::string difficulty);
    void fetch();
    void updateView();
    void openLevel(int id);
};

class OptionsPopup : public geode::Popup {
public:
    static OptionsPopup* create();

protected:
    bool init();
};

class PercentPopup : public geode::Popup {
public:
    static PercentPopup* create(GJGameLevel* level);

protected:
    geode::Ref<GJGameLevel> m_level;
    geode::TextInput* m_input = nullptr;

    bool init(GJGameLevel* level);
};
