#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "json.hpp"

namespace proglang {

struct World {
    json::Value meta;
    json::Value items;      // Object mapping id -> item/weapon object (insertion ordered)
    json::Value enemies;    // Object mapping id -> enemy object
    json::Value npcs;       // Object mapping id -> npc object (with "id" injected)
    json::Value dialogues;  // Object mapping dialogue_id -> dialogue object
    json::Value rooms;      // Object mapping room_id -> room object
    std::vector<json::Value> endings;
    json::Value synonyms;
    json::Value strings;
    json::Value pronouns;
    std::filesystem::path data_dir;
};

std::filesystem::path get_executable_dir(const char* argv0 = nullptr);
std::filesystem::path resolve_default_data_dir(const std::filesystem::path& exe_dir);
World load_world(const std::optional<std::filesystem::path>& data_dir = std::nullopt,
                 const char* argv0 = nullptr);
std::string room_name(const World& world, const std::string& room_id);

}  // namespace proglang
