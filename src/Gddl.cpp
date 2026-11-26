#include "Gddl.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <cmath>

using namespace geode::prelude;

namespace {
    constexpr auto BASE = "https://gdladder.com/api";

    void getJson(std::string url, std::function<void(std::optional<matjson::Value>)> cb) {
        async::spawn(
            web::WebRequest().get(std::move(url)),
            [cb = std::move(cb)](web::WebResponse res) {
                if (!res.ok()) {
                    log::warn("GDDL request failed with code {}", res.code());
                    cb(std::nullopt);
                    return;
                }
                auto json = res.json();
                if (!json) {
                    cb(std::nullopt);
                    return;
                }
                cb(std::move(json).unwrap());
            }
        );
    }

    double num(matjson::Value const& obj, std::string_view key, double fallback = 0) {
        if (!obj.isObject() || !obj.contains(key)) return fallback;
        auto const& v = obj[key];
        if (!v.isNumber()) return fallback;
        return v.asDouble().unwrapOr(fallback);
    }

    std::string str(matjson::Value const& obj, std::string_view key) {
        if (!obj.isObject() || !obj.contains(key)) return "";
        return obj[key].asString().unwrapOr("");
    }
}

namespace gddl {
    void fetchLevel(int id, std::function<void(std::optional<LevelInfo>)> cb) {
        getJson(fmt::format("{}/levels/{}", BASE, id), [id, cb = std::move(cb)](std::optional<matjson::Value> json) {
            if (!json || !json->isObject()) {
                cb(std::nullopt);
                return;
            }
            auto const& j = *json;
            LevelInfo info;
            info.id = id;
            info.rating = num(j, "Rating");
            info.tier = info.rating > 0 ? static_cast<int>(std::lround(info.rating)) : 0;
            info.ratingCount = static_cast<int>(num(j, "RatingCount"));
            info.enjoyment = num(j, "Enjoyment");
            if (j.contains("Meta")) {
                auto const& meta = j["Meta"];
                info.name = str(meta, "Name");
                info.length = static_cast<int>(num(meta, "Length"));
                info.twoPlayer = num(meta, "IsTwoPlayer") != 0;
                info.songID = static_cast<int>(num(meta, "SongID"));
                info.objects = static_cast<int>(num(meta, "objects"));
            }
            cb(info);
        });
    }

    void fetchTags(int id, std::function<void(std::optional<TagCounts>)> cb) {
        getJson(fmt::format("{}/levels/{}/tags", BASE, id), [cb = std::move(cb)](std::optional<matjson::Value> json) {
            if (!json || !json->isArray()) {
                cb(std::nullopt);
                return;
            }
            TagCounts tags;
            for (auto const& t : *json) {
                int tag = static_cast<int>(num(t, "TagID"));
                int count = static_cast<int>(num(t, "ReactCount"));
                if (tag > 0 && count > 0) tags[tag] = count;
            }
            cb(tags);
        });
    }

    void fetchList(int minTier, int maxTier, int topTag, std::string const& difficulty, std::function<void(std::optional<std::vector<ListEntry>>)> cb) {
        // GDDL rejects maxRating above 39
        minTier = std::clamp(minTier, 1, 39);
        maxTier = std::clamp(maxTier, minTier, 39);
        auto url = fmt::format(
            "{}/levels?limit=25&page=0&minRating={}&maxRating={}&twoPlayer=no&minSubmissionCount=30&sort=enjoyment&sortDirection=desc",
            BASE, minTier, maxTier
        );
        if (topTag > 0) url += fmt::format("&topTagID={}", topTag);
        if (!difficulty.empty()) url += "&difficulty=" + difficulty;
        getJson(url, [cb = std::move(cb)](std::optional<matjson::Value> json) {
            if (!json || !json->isObject() || !json->contains("data") || !(*json)["data"].isArray()) {
                cb(std::nullopt);
                return;
            }
            std::vector<ListEntry> out;
            for (auto const& l : (*json)["data"]) {
                ListEntry e;
                e.id = static_cast<int>(num(l, "id"));
                e.name = str(l, "name");
                e.rating = num(l, "rating");
                e.enjoyment = num(l, "enjoyment");
                if (e.id > 0 && e.rating > 0) out.push_back(std::move(e));
            }
            cb(out);
        });
    }

    std::string tagName(int id) {
        // From https://gdladder.com/api/tags
        static std::map<int, std::string> const names = {
            {1, "Cube"}, {2, "Ship"}, {3, "Ball"}, {4, "UFO"}, {5, "Wave"},
            {6, "Robot"}, {7, "Spider"}, {20, "Swing"}, {8, "Nerve Control"},
            {9, "Memory"}, {10, "Learny"}, {11, "Duals"}, {12, "Chokepoints"},
            {13, "High CPS"}, {14, "Timings"}, {15, "Flow"}, {16, "Overall"},
            {17, "Gimmicky"}, {18, "Fast-Paced"}, {19, "Slow-Paced"},
        };
        auto it = names.find(id);
        return it == names.end() ? fmt::format("Tag {}", id) : it->second;
    }
}
