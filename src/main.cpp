#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>

#include "Popups.hpp"
#include "Routine.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    Routine::get().load();
}

class $modify(RoutineSearchLayer, LevelSearchLayer) {
    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;

        auto winSize = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("routine-menu"_spr);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 10);

        auto spr = NineSlice::create("GJ_button_01.png");
        spr->setContentSize({48.f, 58.f});
        if (auto star = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png")) {
            star->setScale(1.1f);
            star->setPosition({24.f, 35.f});
            spr->addChild(star);
        }
        auto label = CCLabelBMFont::create("Routine", "bigFont.fnt");
        label->limitLabelWidth(40.f, 0.3f, 0.1f);
        label->setPosition({24.f, 13.f});
        spr->addChild(label);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto) {
            RoutinePopup::create()->show();
        });
        btn->setID("routine-button"_spr);
        btn->setPosition({winSize.width - 35.f, 38.f});
        menu->addChild(btn);

        // Open the routine once the scene transition has finished.
        this->schedule(schedule_selector(RoutineSearchLayer::checkRoutineOpen), 0.1f);
        return true;
    }

    void checkRoutineOpen(float) {
        auto running = CCDirector::get()->getRunningScene();
        if (!running || typeinfo_cast<CCTransitionScene*>(running) || this->getParent() != running) return;
        this->unschedule(schedule_selector(RoutineSearchLayer::checkRoutineOpen));
        auto popup = RoutinePopup::create();
        popup->m_scene = running;
        popup->show();
    }
};

class $modify(RoutineInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        if (level->m_demon.value() <= 0 || level->m_levelID.value() <= 0) return true;

        auto menu = CCMenu::create();
        menu->setID("routine-set-menu"_spr);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 10);

        Ref<GJGameLevel> lvl = level;
        auto hardestSpr = ButtonSprite::create("Set Hardest");
        hardestSpr->setScale(0.45f);
        auto hardestBtn = CCMenuItemExt::createSpriteExtra(hardestSpr, [lvl](auto) {
            Routine::get().setHardest(lvl, [](bool ok, std::string msg) {
                Notification::create(msg, ok ? NotificationIcon::Success : NotificationIcon::Error)->show();
            });
        });
        hardestBtn->setID("set-hardest"_spr);
        auto winSize = CCDirector::get()->getWinSize();
        hardestBtn->setPosition({50.f, winSize.height - 65.f});
        menu->addChild(hardestBtn);

        auto bestSpr = ButtonSprite::create("Set Best");
        bestSpr->setScale(0.45f);
        auto bestBtn = CCMenuItemExt::createSpriteExtra(bestSpr, [lvl](auto) {
            PercentPopup::create(lvl)->show();
        });
        bestBtn->setID("set-best"_spr);
        bestBtn->setPosition({50.f, winSize.height - 88.f});
        menu->addChild(bestBtn);
        return true;
    }
};
