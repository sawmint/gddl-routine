#include "Popups.hpp"
#include "Routine.hpp"

using namespace geode::prelude;

namespace {
    CCLabelBMFont* addLabel(CCNode* parent, char const* font, float scale, CCPoint pos) {
        auto label = CCLabelBMFont::create("", font);
        label->setScale(scale);
        label->setPosition(pos);
        parent->addChild(label);
        return label;
    }

    void setText(CCLabelBMFont* label, std::string const& text, float width, float scale) {
        label->setString(text.c_str());
        label->limitLabelWidth(width, scale, 0.1f);
    }

    CCMenuItemSpriteExtra* addButton(CCMenu* menu, char const* text, CCPoint pos, geode::Function<void(CCMenuItemSpriteExtra*)> cb, float maxWidth = 0.f) {
        auto spr = ButtonSprite::create(text);
        float scale = 0.6f;
        if (maxWidth > 0.f && spr->getContentSize().width * scale > maxWidth) {
            scale = maxWidth / spr->getContentSize().width;
        }
        spr->setScale(scale);
        spr->setCascadeColorEnabled(true);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, std::move(cb));
        btn->setPosition(pos);
        menu->addChild(btn);
        return btn;
    }

    void setButtonEnabled(CCMenuItemSpriteExtra* btn, bool enabled) {
        btn->setEnabled(enabled);
        if (auto spr = typeinfo_cast<CCRGBAProtocol*>(btn->getNormalImage())) {
            spr->setColor(enabled ? ccColor3B{255, 255, 255} : ccColor3B{110, 110, 110});
        }
    }
}

// ---------------- RoutinePopup ----------------

namespace {
    std::string infoText(Pick const& pick) {
        std::vector<std::pair<int, int>> tags(pick.tags.begin(), pick.tags.end());
        std::sort(tags.begin(), tags.end(), [](auto const& a, auto const& b) { return a.second > b.second; });
        std::string tagText;
        for (size_t i = 0; i < tags.size() && i < 3; i++) {
            if (i) tagText += ", ";
            tagText += gddl::tagName(tags[i].first);
        }
        if (tagText.empty()) return fmt::format("Tier {}", pick.tier);
        return fmt::format("Tier {}: {}", pick.tier, tagText);
    }

    void pushLevel(GJGameLevel* level) {
        CCDirector::get()->pushScene(CCTransitionFade::create(0.5f, LevelInfoLayer::scene(level, false)));
    }
}

RoutinePopup* RoutinePopup::create() {
    auto ret = new RoutinePopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool RoutinePopup::init() {
    if (!Popup::init(400.f, 250.f)) return false;
    this->setTitle("GDDL Routine");

    m_kindLabel = addLabel(m_mainLayer, "goldFont.fnt", 0.8f, {200.f, 195.f});
    m_nameLabel = addLabel(m_mainLayer, "bigFont.fnt", 0.6f, {200.f, 170.f});
    m_infoLabel = addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {200.f, 147.f});
    m_statusLabel = addLabel(m_mainLayer, "chatFont.fnt", 0.6f, {200.f, 122.f});

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    m_playBtn = addButton(menu, "Play level", {130.f, 88.f}, [this](auto) {
        this->openLevel(Routine::get().current.id);
    });
    m_startposBtn = addButton(menu, "Play startpos", {270.f, 88.f}, [this](auto) {
        this->openLevel(Routine::get().currentStartposID());
    });
    m_brokenBtn = addButton(menu, "Startpos broken?", {130.f, 55.f}, [](auto) {
        createQuickPopup(
            "Startpos broken?",
            "Did you try this startpos both <cy>with</c> and <cy>without</c> Smart StartPos?",
            "No", "Yes",
            [](FLAlertLayer*, bool yes) {
                if (yes) Routine::get().startposBroken();
            }
        );
    });
    m_skipBtn = addButton(menu, "Skip level", {270.f, 55.f}, [](auto) {
        createQuickPopup(
            "Skip level?",
            "This level won't come back in your routine.",
            "Cancel", "Skip",
            [](FLAlertLayer*, bool yes) {
                if (yes) Routine::get().skip();
            }
        );
    });
    addButton(menu, "Custom Difficulty", {130.f, 22.f}, [](auto) {
        DemonsPopup::create()->show();
    });
    addButton(menu, "Options", {270.f, 22.f}, [](auto) {
        OptionsPopup::create()->show();
    });

    Routine::get().onChange = [this] { this->updateView(); };
    this->updateView();
    Routine::get().refresh();
    return true;
}

void RoutinePopup::updateView() {
    auto& r = Routine::get();
    auto const& cur = r.current;
    bool hasLevel = cur.id != 0 && !r.picking;

    if (hasLevel) {
        setText(m_kindLabel, kindName(cur.kind), 360.f, 0.8f);
        m_kindLabel->setColor(cur.kind == Kind::NewHardest ? ccColor3B{255, 200, 0} : ccColor3B{255, 255, 255});
        setText(m_nameLabel, cur.name, 360.f, 0.6f);
        setText(m_infoLabel, infoText(cur), 370.f, 0.4f);
        m_statusLabel->setPositionY(122.f);
        setText(m_statusLabel, m_loading ? "Loading level..." : r.weakSkillsText(), 370.f, 0.6f);
    }
    else {
        setText(m_kindLabel, "", 360.f, 0.8f);
        setText(m_nameLabel, "", 360.f, 0.6f);
        setText(m_infoLabel, "", 370.f, 0.4f);
        m_statusLabel->setPositionY(150.f);
        setText(m_statusLabel, r.status, 370.f, 0.6f);
    }

    setButtonEnabled(m_playBtn, hasLevel && !m_loading);
    setButtonEnabled(m_startposBtn, hasLevel && !m_loading && r.hasStartpos());
    setButtonEnabled(m_brokenBtn, hasLevel && !m_loading);
    setButtonEnabled(m_skipBtn, hasLevel && !m_loading && r.canSkip());
}

void RoutinePopup::openLevel(int id) {
    if (!id || m_loading) return;
    m_loading = true;
    this->updateView();
    Ref<RoutinePopup> self = this;
    Routine::get().findLevel(id, [self](GJGameLevel* level) {
        self->m_loading = false;
        if (!level) {
            self->updateView();
            Notification::create("Couldn't load that level from GD search", NotificationIcon::Error)->show();
            return;
        }
        self->onClose(nullptr);
        pushLevel(level);
    });
}

void RoutinePopup::onClose(CCObject* sender) {
    Routine::get().onChange = nullptr;
    Popup::onClose(sender);
}

RoutinePopup::~RoutinePopup() {
    Routine::get().onChange = nullptr;
}

// ---------------- DemonsPopup ----------------

namespace {
    struct Band {
        char const* name;
        int minTier;
        int maxTier;
        char const* difficulty;
        char const* example;
    };

    // Tier ranges from GDDL data. The extreme bands split extremes into groups of similar size.
    Band const BANDS[] = {
        {"Easy Demon", 1, 5, "Easy", "Change of Scene"},
        {"Medium Demon", 3, 10, "Medium", "B"},
        {"Hard Demon", 8, 15, "Hard", "Future Funk"},
        {"Insane Demon", 15, 20, "Insane", "Windy Landscape"},
        {"Easy Extreme", 20, 21, "Extreme", "Acu"},
        {"Mid Extreme", 22, 23, "Extreme", "Retention"},
        {"Hard Extreme", 24, 26, "Extreme", "Blade of Justice"},
        {"Insane Extreme", 27, 30, "Extreme", "Killbot"},
        {"Extreme Extreme", 31, 39, "Extreme", "Acheron"},
    };
}

DemonsPopup* DemonsPopup::create() {
    auto ret = new DemonsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DemonsPopup::init() {
    if (!Popup::init(420.f, 250.f)) return false;
    this->setTitle("Pick a difficulty");

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    for (int i = 0; i < 9; i++) {
        auto const& band = BANDS[i];
        float x = 75.f + (i % 3) * 135.f;
        float y = 180.f - (i / 3) * 62.f;
        addButton(menu, band.name, {x, y}, [band](auto) {
            RecommendPopup::create(band.name, band.minTier, band.maxTier, band.difficulty)->show();
        }, 120.f);
        setText(addLabel(m_mainLayer, "chatFont.fnt", 0.55f, {x, y - 22.f}), fmt::format("e.g. {}", band.example), 125.f, 0.55f);
    }
    return true;
}

// ---------------- RecommendPopup ----------------

RecommendPopup* RecommendPopup::create(std::string title, int minTier, int maxTier, std::string difficulty) {
    auto ret = new RecommendPopup();
    if (ret->init(std::move(title), minTier, maxTier, std::move(difficulty))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool RecommendPopup::init(std::string title, int minTier, int maxTier, std::string difficulty) {
    if (!Popup::init(360.f, 200.f)) return false;
    this->setTitle(title.c_str());
    m_minTier = minTier;
    m_maxTier = maxTier;
    m_difficulty = std::move(difficulty);

    m_nameLabel = addLabel(m_mainLayer, "bigFont.fnt", 0.6f, {180.f, 140.f});
    m_infoLabel = addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {180.f, 117.f});
    m_statusLabel = addLabel(m_mainLayer, "chatFont.fnt", 0.6f, {180.f, 95.f});

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    m_playBtn = addButton(menu, "Play level", {110.f, 60.f}, [this](auto) {
        if (m_pick) this->openLevel(m_pick->id);
    });
    m_startposBtn = addButton(menu, "Play startpos", {250.f, 60.f}, [this](auto) {
        if (m_pick && !m_pick->startposIds.empty()) this->openLevel(m_pick->startposIds[m_pick->startposIndex]);
    });
    m_anotherBtn = addButton(menu, "Another", {110.f, 25.f}, [this](auto) {
        this->fetch();
    });
    m_useBtn = addButton(menu, "Use in routine", {250.f, 25.f}, [this](auto) {
        if (!m_pick) return;
        Ref<RecommendPopup> self = this;
        createQuickPopup(
            "Are you sure?",
            fmt::format("Replace your current routine level with <cy>{}</c>?", m_pick->name),
            "Cancel", "Replace",
            [self](FLAlertLayer*, bool yes) {
                if (!yes || !self->m_pick) return;
                Routine::get().replaceCurrent(*self->m_pick);
                Notification::create(fmt::format("{} is now in your routine", self->m_pick->name), NotificationIcon::Success)->show();
                self->onClose(nullptr);
            }
        );
    });

    this->fetch();
    return true;
}

void RecommendPopup::fetch() {
    if (m_loading) return;
    m_loading = true;
    m_pick.reset();
    this->updateView();
    Ref<RecommendPopup> self = this;
    Routine::get().recommend(m_minTier, m_maxTier, m_difficulty, m_seen, [self](std::optional<Pick> pick) {
        self->m_loading = false;
        self->m_pick = std::move(pick);
        if (self->m_pick) self->m_seen.push_back(self->m_pick->id);
        self->updateView();
    });
}

void RecommendPopup::updateView() {
    if (m_pick) {
        setText(m_nameLabel, m_pick->name, 330.f, 0.6f);
        setText(m_infoLabel, infoText(*m_pick), 330.f, 0.4f);
        setText(m_statusLabel, "", 330.f, 0.6f);
    }
    else {
        setText(m_nameLabel, "", 330.f, 0.6f);
        setText(m_infoLabel, "", 330.f, 0.4f);
        setText(m_statusLabel, m_loading ? "Finding a level..." : "No level found. Try Another.", 330.f, 0.6f);
    }
    setButtonEnabled(m_playBtn, m_pick.has_value() && !m_loading);
    setButtonEnabled(m_startposBtn, m_pick.has_value() && !m_loading && !m_pick->startposIds.empty());
    setButtonEnabled(m_anotherBtn, !m_loading);
    setButtonEnabled(m_useBtn, m_pick.has_value() && !m_loading);
}

void RecommendPopup::openLevel(int id) {
    if (!id || m_loading) return;
    m_loading = true;
    setText(m_statusLabel, "Loading level...", 330.f, 0.6f);
    Ref<RecommendPopup> self = this;
    Routine::get().findLevel(id, [self](GJGameLevel* level) {
        self->m_loading = false;
        self->updateView();
        if (!level) {
            Notification::create("Couldn't load that level from GD search", NotificationIcon::Error)->show();
            return;
        }
        pushLevel(level);
    });
}

// ---------------- OptionsPopup ----------------

OptionsPopup* OptionsPopup::create() {
    auto ret = new OptionsPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool OptionsPopup::init() {
    if (!Popup::init(340.f, 230.f)) return false;
    this->setTitle("Routine Options");
    auto& r = Routine::get();

    auto hardest = r.hardest.id
        ? fmt::format("Hardest: {} (Tier {})", r.hardest.name, r.hardest.tier)
        : std::string("Hardest: not set");
    auto best = r.best.id
        ? fmt::format("Best progress: {} {}% (Tier {})", r.best.name, r.best.percent, r.best.tier)
        : std::string("Best progress: not set");

    setText(addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {170.f, 180.f}), hardest, 310.f, 0.4f);
    setText(addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {170.f, 160.f}), best, 310.f, 0.4f);
    setText(addLabel(m_mainLayer, "bigFont.fnt", 0.35f, {170.f, 140.f}), r.weakSkillsText(), 310.f, 0.35f);
    setText(
        addLabel(m_mainLayer, "chatFont.fnt", 0.6f, {170.f, 120.f}),
        "To change these, open a level from search and tap Set Hardest or Set Best.",
        310.f, 0.6f
    );

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    auto classicToggle = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [](CCMenuItemToggler* t) {
        // The callback runs before the toggle flips.
        Routine::get().classic = !t->isToggled();
        Routine::get().save();
    });
    classicToggle->toggle(r.classic);
    classicToggle->setPosition({70.f, 85.f});
    menu->addChild(classicToggle);
    addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {120.f, 85.f})->setString("Classic");

    auto platToggle = CCMenuItemExt::createTogglerWithStandardSprites(0.7f, [](CCMenuItemToggler* t) {
        Routine::get().platformer = !t->isToggled();
        Routine::get().save();
    });
    platToggle->toggle(r.platformer);
    platToggle->setPosition({190.f, 85.f});
    menu->addChild(platToggle);
    addLabel(m_mainLayer, "bigFont.fnt", 0.4f, {255.f, 85.f})->setString("Platformer");

    addButton(menu, "Reset routine", {170.f, 35.f}, [this](auto) {
        createQuickPopup(
            "Reset routine?",
            "This clears your hardest, best progress, current level and history.",
            "Cancel", "Reset",
            [this](FLAlertLayer*, bool yes) {
                if (!yes) return;
                Routine::get().reset();
                this->onClose(nullptr);
                Routine::get().refresh();
            }
        );
    });
    return true;
}

// ---------------- PercentPopup ----------------

PercentPopup* PercentPopup::create(GJGameLevel* level) {
    auto ret = new PercentPopup();
    if (ret->init(level)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PercentPopup::init(GJGameLevel* level) {
    if (!Popup::init(240.f, 150.f)) return false;
    m_level = level;
    this->setTitle("Best progress %");

    m_input = TextInput::create(100.f, "0-99");
    m_input->setCommonFilter(CommonFilter::Uint);
    m_input->setMaxCharCount(2);
    m_input->setString(std::to_string(std::min(99, static_cast<int>(level->m_normalPercent.value()))));
    m_input->setPosition({120.f, 85.f});
    m_mainLayer->addChild(m_input);

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    addButton(menu, "Save", {120.f, 35.f}, [this](auto) {
        int percent = numFromString<int>(std::string(m_input->getString())).unwrapOr(0);
        percent = std::clamp(percent, 0, 99);
        Routine::get().setBest(m_level, percent, [](bool ok, std::string msg) {
            Notification::create(msg, ok ? NotificationIcon::Success : NotificationIcon::Error)->show();
        });
        this->onClose(nullptr);
    });
    return true;
}
