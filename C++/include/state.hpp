#pragma once

#include <chrono>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

namespace proglang {

struct GameState {
    std::string player_name;
    std::string pronoun_id;
    int hearts = 3;
    std::string room;
    std::vector<std::string> inventory;
    std::set<std::string> flags;
    int turns = 0;
    std::optional<std::string> approached;
    std::unordered_set<std::string> taken;
    std::unordered_set<std::string> defeated;
    std::unordered_set<std::string> spared;
    std::unordered_set<std::string> opened;
    std::chrono::steady_clock::time_point start_time = std::chrono::steady_clock::now();
    std::optional<std::string> last_damage_source;
    std::optional<std::string> outcome;
    std::optional<std::string> ending_id;

    bool has_flag(const std::string& flag) const {
        return flags.find(flag) != flags.end();
    }
};

}  // namespace proglang
