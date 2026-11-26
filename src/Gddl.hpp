#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace gddl {
    // One level as GDDL describes it. Length uses GDDL numbering: 1-5 classic, 6 platformer.
    struct LevelInfo {
        int id = 0;
        std::string name;
        double rating = 0;
        int tier = 0; // 0 when GDDL has no rating
        int ratingCount = 0;
        double enjoyment = 0;
        int length = 0;
        bool twoPlayer = false;
        int songID = 0; // negative for GD main tracks
        int objects = 0;
    };

    struct ListEntry {
        int id = 0;
        std::string name;
        double rating = 0;
        double enjoyment = 0;
    };

    // tag ID -> vote count
    using TagCounts = std::map<int, int>;

    void fetchLevel(int id, std::function<void(std::optional<LevelInfo>)> cb);
    void fetchTags(int id, std::function<void(std::optional<TagCounts>)> cb);
    // topTag 0 means any skill. difficulty is a GD demon difficulty name like "Extreme", or empty for any.
    void fetchList(int minTier, int maxTier, int topTag, std::string const& difficulty, std::function<void(std::optional<std::vector<ListEntry>>)> cb);

    std::string tagName(int id);
}
