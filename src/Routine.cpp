#include "Routine.hpp"
#include "GdSearch.hpp"

#include <algorithm>
#include <random>

using namespace geode::prelude;

namespace {
    std::mt19937& rng() {
        static std::mt19937 gen{std::random_device{}()};
        return gen;
    }

    bool chance(double p) {
        return std::uniform_real_distribution<double>(0, 1)(rng()) < p;
    }

    std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    int getInt(matjson::Value const& obj, std::string_view key, int fallback = 0) {
        if (!obj.isObject() || !obj.contains(key)) return fallback;
        return static_cast<int>(obj[key].asInt().unwrapOr(fallback));
    }

    std::string getStr(matjson::Value const& obj, std::string_view key) {
        if (!obj.isObject() || !obj.contains(key)) return "";
        return obj[key].asString().unwrapOr("");
    }

    matjson::Value refToJson(LevelRef const& r) {
        auto o = matjson::Value::object();
        o.set("id", r.id);
        o.set("name", r.name);
        o.set("tier", r.tier);
        o.set("percent", r.percent);
        return o;
    }

    LevelRef refFromJson(matjson::Value const& o) {
        return {getInt(o, "id"), getStr(o, "name"), getInt(o, "tier"), getInt(o, "percent")};
    }

    matjson::Value tagsToJson(gddl::TagCounts const& tags) {
        auto o = matjson::Value::object();
        for (auto const& [tag, count] : tags) o.set(std::to_string(tag), count);
        return o;
    }

    gddl::TagCounts tagsFromJson(matjson::Value const& o) {
        gddl::TagCounts tags;
        if (!o.isObject()) return tags;
        for (auto const& value : o) {
            auto key = value.getKey();
            if (!key) continue;
            auto tag = numFromString<int>(*key);
            if (tag) tags[tag.unwrap()] = static_cast<int>(value.asInt().unwrapOr(0));
        }
        return tags;
    }

    // Tags that say more about how long a level takes to learn than about a skill.
    bool isSkillTag(int tag) {
        return tag != 9 && tag != 10 && tag != 16 && tag != 17;
    }
}

std::string kindName(Kind kind) {
    switch (kind) {
        case Kind::MainGoal: return "Main goal";
        case Kind::NewHardest: return "NEW HARDEST";
        case Kind::NearHardest: return "Skill builder";
        case Kind::Break: return "Break level";
        default: return "";
    }
}

Routine& Routine::get() {
    static Routine instance;
    return instance;
}

void Routine::changed() {
    if (onChange) onChange();
}

void Routine::save() {
    auto v = matjson::Value::object();
    v.set("hardest", refToJson(hardest));
    v.set("best", refToJson(best));
    v.set("classic", classic);
    v.set("platformer", platformer);
    v.set("breaksLeft", m_breaksLeft);
    v.set("lastMain", static_cast<int>(m_lastMain));

    auto cur = matjson::Value::object();
    cur.set("id", current.id);
    cur.set("name", current.name);
    cur.set("tier", current.tier);
    cur.set("kind", static_cast<int>(current.kind));
    cur.set("skillTag", current.skillTag);
    cur.set("tags", tagsToJson(current.tags));
    auto spIds = matjson::Value::array();
    for (int id : current.startposIds) spIds.push(id);
    cur.set("startposIds", spIds);
    auto spNames = matjson::Value::array();
    for (auto const& n : current.startposNames) spNames.push(n);
    cur.set("startposNames", spNames);
    cur.set("startposIndex", current.startposIndex);
    v.set("current", cur);

    auto done = matjson::Value::array();
    for (int id : m_done) done.push(id);
    v.set("done", done);

    auto hist = matjson::Value::array();
    for (auto const& h : m_history) {
        auto o = matjson::Value::object();
        o.set("id", h.id);
        o.set("tier", h.tier);
        o.set("attempts", h.attempts);
        o.set("completed", h.completed);
        o.set("tags", tagsToJson(h.tags));
        hist.push(o);
    }
    v.set("history", hist);

    Mod::get()->setSavedValue<matjson::Value>("routine", v);
    // Write to disk now so the routine survives a crash or force close.
    if (auto res = Mod::get()->saveData(); !res) {
        log::warn("Failed to save routine: {}", res.unwrapErr());
    }
}

void Routine::load() {
    auto v = Mod::get()->getSavedValue<matjson::Value>("routine");
    if (!v.isObject()) return;
    if (v.contains("hardest")) hardest = refFromJson(v["hardest"]);
    if (v.contains("best")) best = refFromJson(v["best"]);
    if (v.contains("classic")) classic = v["classic"].asBool().unwrapOr(true);
    if (v.contains("platformer")) platformer = v["platformer"].asBool().unwrapOr(false);
    m_breaksLeft = getInt(v, "breaksLeft");
    m_lastMain = static_cast<Kind>(getInt(v, "lastMain"));

    if (v.contains("current")) {
        auto const& c = v["current"];
        current.id = getInt(c, "id");
        current.name = getStr(c, "name");
        current.tier = getInt(c, "tier");
        current.kind = static_cast<Kind>(getInt(c, "kind"));
        current.skillTag = getInt(c, "skillTag");
        if (c.contains("tags")) current.tags = tagsFromJson(c["tags"]);
        if (c.contains("startposIds") && c["startposIds"].isArray()) {
            for (auto const& id : c["startposIds"]) current.startposIds.push_back(static_cast<int>(id.asInt().unwrapOr(0)));
        }
        if (c.contains("startposNames") && c["startposNames"].isArray()) {
            for (auto const& n : c["startposNames"]) current.startposNames.push_back(n.asString().unwrapOr(""));
        }
        current.startposIndex = getInt(c, "startposIndex");
    }

    if (v.contains("done") && v["done"].isArray()) {
        for (auto const& id : v["done"]) m_done.insert(static_cast<int>(id.asInt().unwrapOr(0)));
    }
    if (v.contains("history") && v["history"].isArray()) {
        for (auto const& o : v["history"]) {
            HistoryEntry h;
            h.id = getInt(o, "id");
            h.tier = getInt(o, "tier");
            h.attempts = getInt(o, "attempts");
            h.completed = o.contains("completed") && o["completed"].asBool().unwrapOr(false);
            if (o.contains("tags")) h.tags = tagsFromJson(o["tags"]);
            m_history.push_back(std::move(h));
        }
    }
}

void Routine::reset() {
    auto keepClassic = classic;
    auto keepPlatformer = platformer;
    auto keepOnChange = std::move(onChange);
    *this = Routine();
    classic = keepClassic;
    platformer = keepPlatformer;
    onChange = std::move(keepOnChange);
    this->save();
}

void Routine::setHardest(GJGameLevel* level, std::function<void(bool, std::string)> cb) {
    int id = level->m_levelID.value();
    std::string name = level->m_levelName;
    gddl::fetchLevel(id, [this, id, name, cb = std::move(cb)](std::optional<gddl::LevelInfo> info) {
        if (!info || info->tier == 0) {
            cb(false, "This level has no GDDL tier.");
            return;
        }
        hardest = {id, name, info->tier, 100};
        m_done.insert(id);
        this->save();
        cb(true, fmt::format("Hardest set to {} (Tier {}).", name, info->tier));
        this->changed();
    });
}

void Routine::setBest(GJGameLevel* level, int percent, std::function<void(bool, std::string)> cb) {
    int id = level->m_levelID.value();
    std::string name = level->m_levelName;
    gddl::fetchLevel(id, [this, id, name, percent, cb = std::move(cb)](std::optional<gddl::LevelInfo> info) {
        if (!info || info->tier == 0) {
            cb(false, "This level has no GDDL tier.");
            return;
        }
        best = {id, name, info->tier, percent};
        this->save();
        cb(true, fmt::format("Best progress set to {}% on {} (Tier {}).", percent, name, info->tier));
        this->changed();
    });
}

bool Routine::isCompleted(int id) const {
    auto level = GameLevelManager::sharedState()->getSavedLevel(id);
    return level && level->m_normalPercent.value() >= 100;
}

int Routine::attempts() const {
    auto glm = GameLevelManager::sharedState();
    int total = 0;
    auto add = [&](int id) {
        if (auto level = glm->getSavedLevel(id)) total += level->m_attempts.value();
    };
    if (current.id) add(current.id);
    for (int id : current.startposIds) add(id);
    return total;
}

int Routine::limitForTier(int tier) const {
    int h = std::max(1, hardest.tier);
    return std::clamp(1000 * tier / h, 100, 1000);
}

bool Routine::canSkip() const {
    return current.id != 0;
}

bool Routine::hasStartpos() const {
    return current.startposIndex < static_cast<int>(current.startposIds.size());
}

int Routine::currentStartposID() const {
    return this->hasStartpos() ? current.startposIds[current.startposIndex] : 0;
}

std::string Routine::currentStartposName() const {
    if (!this->hasStartpos() || current.startposIndex >= static_cast<int>(current.startposNames.size())) return "";
    return current.startposNames[current.startposIndex];
}

bool Routine::lengthAllowed(int gddlLength) const {
    bool allowClassic = classic || !platformer;
    if (gddlLength == 6) return platformer;
    return allowClassic;
}

bool Routine::mainGoalReady() const {
    return best.id && !m_done.contains(best.id) && !this->isCompleted(best.id) &&
        best.tier > hardest.tier && best.tier <= hardest.tier + 3 && best.percent >= 60;
}

int Routine::weakestTag() const {
    if (m_history.size() < 3) return 0;
    std::map<int, double> score;
    std::map<int, double> weight;
    for (auto const& h : m_history) {
        int total = 0;
        for (auto const& [tag, count] : h.tags) total += count;
        if (total == 0) continue;
        double struggle = static_cast<double>(h.attempts) / this->limitForTier(h.tier);
        if (!h.completed) struggle = std::max(struggle, 1.0);
        for (auto const& [tag, count] : h.tags) {
            if (!isSkillTag(tag)) continue;
            double share = static_cast<double>(count) / total;
            if (share < 0.1) continue;
            score[tag] += share * struggle;
            weight[tag] += share;
        }
    }
    int worst = 0;
    double worstScore = -1;
    for (auto const& [tag, w] : weight) {
        if (w < 0.5) continue;
        double s = score[tag] / w;
        if (s > worstScore) {
            worstScore = s;
            worst = tag;
        }
    }
    return worst;
}

std::string Routine::weakSkillsText() const {
    int tag = this->weakestTag();
    if (!tag) return "Weak skill: needs 3 finished levels";
    return "Weak skill: " + gddl::tagName(tag);
}

void Routine::refresh() {
    if (picking) return;
    if (!hardest.id) {
        status = "Open your hardest demon from search and tap Set Hardest.";
        this->changed();
        return;
    }
    if (!current.id) {
        this->pickNext();
        return;
    }
    if (this->isCompleted(current.id)) {
        this->finishCurrent(true);
        return;
    }
    this->changed();
}

void Routine::finishCurrent(bool completed) {
    HistoryEntry h;
    h.id = current.id;
    h.tier = current.tier;
    h.attempts = this->attempts();
    h.completed = completed;
    h.tags = current.tags;
    m_history.push_back(h);
    m_done.insert(current.id);

    if (completed) {
        bool hardKind = current.kind == Kind::MainGoal || current.kind == Kind::NewHardest || current.kind == Kind::NearHardest;
        if (hardKind && current.tier > hardest.tier) {
            hardest = {current.id, current.name, current.tier, 100};
        }
        if (best.id == current.id) best = {};

        if (current.kind == Kind::MainGoal || current.kind == Kind::NewHardest) {
            int breaks = 2 + (h.attempts >= this->limitForTier(current.tier) / 2 ? 1 : 0);
            if (chance(0.25)) breaks -= 1;
            m_breaksLeft = breaks;
        }
        else if (current.kind == Kind::NearHardest) {
            m_breaksLeft = chance(0.5) ? 1 : 0;
        }
    }

    current = Pick();
    this->save();
    this->pickNext();
}

void Routine::skip() {
    if (!this->canSkip()) return;
    this->finishCurrent(false);
}

void Routine::startposBroken() {
    current.startposIndex += 1;
    if (this->hasStartpos()) {
        this->save();
        this->changed();
        return;
    }
    // Out of startpos copies: drop this level and pick another one.
    m_done.insert(current.id);
    current = Pick();
    this->save();
    this->pickNext();
}

void Routine::pickNext() {
    picking = true;
    status = "Picking your next level...";
    this->changed();

    int h = std::max(1, hardest.tier);
    Kind kind;
    if (m_breaksLeft > 0) {
        kind = Kind::Break;
        m_breaksLeft -= 1;
    }
    else if (m_lastMain == Kind::NewHardest || m_lastMain == Kind::MainGoal) {
        kind = Kind::NearHardest;
    }
    else {
        kind = this->mainGoalReady() ? Kind::MainGoal : Kind::NewHardest;
    }
    if (kind != Kind::Break) m_lastMain = kind;

    auto s = std::make_shared<Search>();
    s->kind = kind;
    s->cb = [this](std::optional<Pick> pick) { this->setPicked(std::move(pick)); };
    switch (kind) {
        case Kind::MainGoal:
            s->minTier = h + 1;
            s->maxTier = h + 2;
            s->explicitIds = true;
            s->ids = {best.id};
            // If the main goal has no working startpos, fall back to a new hardest.
            s->cb = [this, h](std::optional<Pick> pick) {
                if (pick) {
                    this->setPicked(std::move(pick));
                    return;
                }
                m_lastMain = Kind::NewHardest;
                auto next = std::make_shared<Search>();
                next->kind = Kind::NewHardest;
                next->minTier = h + 1;
                next->maxTier = h + 2;
                next->cb = [this](std::optional<Pick> p) { this->setPicked(std::move(p)); };
                this->findPick(next);
            };
            break;
        case Kind::NewHardest:
            s->minTier = h + 1;
            s->maxTier = h + 2;
            break;
        case Kind::NearHardest:
            s->minTier = std::max(1, h - 1);
            s->maxTier = h;
            s->tag = this->weakestTag();
            break;
        default:
            s->minTier = std::max(1, h - 5);
            s->maxTier = std::max(1, h - 3);
            break;
    }
    this->findPick(s);
}

void Routine::setPicked(std::optional<Pick> pick) {
    picking = false;
    if (!pick) {
        status = "No level with a working startpos found. Close and reopen to retry.";
        this->changed();
        return;
    }
    current = std::move(*pick);
    status.clear();
    this->save();
    this->changed();
}

void Routine::replaceCurrent(Pick pick) {
    if (!pick.id) return;
    // A harder pick counts as a new hardest so beating it updates the hardest and earns breaks.
    pick.kind = pick.tier > hardest.tier ? Kind::NewHardest : Kind::NearHardest;
    if (pick.kind == Kind::NewHardest) m_lastMain = Kind::NewHardest;
    picking = false;
    current = std::move(pick);
    status.clear();
    this->save();
    this->changed();
}

void Routine::recommend(int minTier, int maxTier, std::string difficulty, std::vector<int> exclude, std::function<void(std::optional<Pick>)> cb) {
    auto s = std::make_shared<Search>();
    s->kind = Kind::None;
    s->minTier = minTier;
    s->maxTier = maxTier;
    s->tag = this->weakestTag();
    s->difficulty = std::move(difficulty);
    s->exclude.insert(exclude.begin(), exclude.end());
    s->cb = std::move(cb);
    this->findPick(s);
}

void Routine::findPick(std::shared_ptr<Search> s) {
    if (s->explicitIds) {
        this->tryNext(s);
        return;
    }
    gddl::fetchList(s->minTier, s->maxTier, s->tag, s->difficulty, [this, s](std::optional<std::vector<gddl::ListEntry>> list) {
        if (!list) {
            s->cb(std::nullopt);
            return;
        }
        std::vector<gddl::ListEntry> fresh;
        for (auto const& e : *list) {
            if (m_done.contains(e.id) || s->exclude.contains(e.id) || e.id == hardest.id || this->isCompleted(e.id)) continue;
            fresh.push_back(e);
        }
        std::sort(fresh.begin(), fresh.end(), [](auto const& a, auto const& b) { return a.enjoyment > b.enjoyment; });
        if (fresh.size() > 15) fresh.resize(15);
        std::shuffle(fresh.begin(), fresh.end(), rng());
        s->ids.clear();
        for (auto const& e : fresh) s->ids.push_back(e.id);
        s->index = 0;
        this->tryNext(s);
    });
}

void Routine::tryNext(std::shared_ptr<Search> s) {
    if (s->index >= s->ids.size() || s->tries >= 8) {
        if (s->tag > 0 && !s->explicitIds) {
            // No luck with the weak skill: try the same tiers with any skill.
            s->tag = 0;
            s->tries = 0;
            this->findPick(s);
            return;
        }
        s->cb(std::nullopt);
        return;
    }
    s->tries += 1;
    int id = s->ids[s->index];
    s->index += 1;
    gddl::fetchLevel(id, [this, s](std::optional<gddl::LevelInfo> info) {
        bool ok = info && !info->twoPlayer && this->lengthAllowed(info->length) &&
            (s->explicitIds || (info->tier > 0 && info->ratingCount >= 20));
        if (!ok) {
            this->tryNext(s);
            return;
        }
        auto level = *info;
        this->findStartpos(level, [this, s, level](std::vector<Ref<GJGameLevel>> copies) {
            if (copies.empty()) {
                if (s->kind != Kind::None) m_done.insert(level.id);
                this->tryNext(s);
                return;
            }
            gddl::fetchTags(level.id, [this, s, level, copies](std::optional<gddl::TagCounts> tags) {
                Pick pick;
                pick.id = level.id;
                pick.name = level.name;
                pick.tier = level.tier;
                pick.kind = s->kind;
                pick.skillTag = s->tag;
                if (tags) pick.tags = *tags;
                for (auto const& copy : copies) {
                    pick.startposIds.push_back(copy->m_levelID.value());
                    pick.startposNames.push_back(copy->m_levelName);
                    m_levels[copy->m_levelID.value()] = copy;
                }
                s->cb(std::move(pick));
            });
        });
    });
}

void Routine::findStartpos(gddl::LevelInfo const& info, std::function<void(std::vector<Ref<GJGameLevel>>)> cb) {
    GdSearch::get()->search(info.name + " startpos", [info, cb = std::move(cb)](std::vector<Ref<GJGameLevel>> results) {
        auto name = lower(info.name);
        std::vector<Ref<GJGameLevel>> known;
        std::vector<Ref<GJGameLevel>> unknown;
        for (auto const& level : results) {
            if (level->m_levelID.value() == info.id) continue;
            if (lower(level->m_levelName).find(name) == std::string::npos) continue;
            if (info.songID > 0 && level->m_songID != info.songID) continue;
            if (info.songID < 0 && (level->m_songID != 0 || level->m_audioTrack != -info.songID - 1)) continue;
            if (info.length > 0 && level->m_levelLength != info.length - 1) continue;
            int objects = level->m_objectCount.value();
            if (info.objects > 0 && objects > 0) {
                double diff = std::abs(objects - info.objects) / static_cast<double>(info.objects);
                if (diff > 0.15) continue;
                known.push_back(level);
            }
            else {
                unknown.push_back(level);
            }
        }
        known.insert(known.end(), unknown.begin(), unknown.end());
        cb(known);
    });
}

void Routine::findLevel(int id, std::function<void(GJGameLevel*)> cb) {
    auto it = m_levels.find(id);
    if (it != m_levels.end()) {
        cb(it->second);
        return;
    }
    GdSearch::get()->search(std::to_string(id), [this, id, cb = std::move(cb)](std::vector<Ref<GJGameLevel>> results) {
        for (auto const& level : results) {
            if (level->m_levelID.value() == id) {
                m_levels[id] = level;
                cb(level);
                return;
            }
        }
        cb(nullptr);
    });
}
