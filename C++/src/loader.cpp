#include "loader.hpp"

#include <algorithm>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace proglang {

namespace fs = std::filesystem;

namespace {

json::Value read_json(const fs::path& path) {
    return json::parse_file(path.string());
}

}  // namespace

fs::path get_executable_dir(const char* argv0) {
    std::error_code ec;
#ifdef _WIN32
    std::vector<wchar_t> buf(MAX_PATH);
    while (true) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) break;
        if (len < buf.size()) {
            fs::path exe(std::wstring(buf.data(), len));
            return exe.parent_path();
        }
        buf.resize(buf.size() * 2);
    }
#elif defined(__linux__)
    fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    if (!ec && !exe.empty()) {
        return exe.parent_path();
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::string buf(size, '\0');
        if (_NSGetExecutablePath(&buf[0], &size) == 0) {
            fs::path exe = fs::weakly_canonical(fs::path(buf.c_str()), ec);
            if (!ec && !exe.empty()) {
                return exe.parent_path();
            }
        }
    }
#endif
    if (argv0 && *argv0) {
        fs::path p = fs::weakly_canonical(fs::path(argv0), ec);
        if (!ec && !p.empty()) {
            return p.parent_path();
        }
        return fs::path(argv0).parent_path();
    }
    return fs::current_path(ec);
}

fs::path resolve_default_data_dir(const fs::path& exe_dir) {
    std::error_code ec;
    std::vector<fs::path> candidates;
    if (!exe_dir.empty()) {
        candidates.push_back(exe_dir / ".." / "data");
        candidates.push_back(exe_dir / "data");
    }
    fs::path cwd = fs::current_path(ec);
    if (!cwd.empty()) {
        candidates.push_back(cwd / "data");
        candidates.push_back(cwd / ".." / "data");
    }
    for (const auto& cand : candidates) {
        if (fs::is_directory(cand, ec) && fs::exists(cand / "meta.json", ec)) {
            fs::path canonical = fs::weakly_canonical(cand, ec);
            return ec ? cand : canonical;
        }
    }
    if (!exe_dir.empty()) {
        return exe_dir / ".." / "data";
    }
    return cwd / "data";
}

World load_world(const std::optional<fs::path>& data_dir, const char* argv0) {
    fs::path base = data_dir.has_value()
                        ? *data_dir
                        : resolve_default_data_dir(get_executable_dir(argv0));

    json::Value meta = read_json(base / "meta.json");
    json::Value weapons_doc = read_json(base / "weapons.json");
    json::Value items_doc = read_json(base / "items.json");
    json::Value enemies_doc = read_json(base / "enemies.json");
    json::Value rooms_doc = read_json(base / "rooms.json");
    json::Value dialogue_doc = read_json(base / "dialogue.json");
    json::Value endings_doc = read_json(base / "endings.json");
    json::Value synonyms = read_json(base / "synonyms.json");
    json::Value strings = read_json(base / "strings.json");
    json::Value pronouns = read_json(base / "pronouns.json");

    json::Value items = json::Value::make_object();
    for (const auto& weapon_val : weapons_doc["weapons"].as_array()) {
        json::Value weapon = weapon_val;
        weapon.set("kind", "weapon");
        weapon.set_default("takeable", true);
        std::string id = weapon.get_string("id");
        items.set(id, std::move(weapon));
    }
    for (const auto& item_val : items_doc["items"].as_array()) {
        json::Value item = item_val;
        item.set("kind", "item");
        std::string id = item.get_string("id");
        items.set(id, std::move(item));
    }

    json::Value enemies = json::Value::make_object();
    for (const auto& enemy_val : enemies_doc["enemies"].as_array()) {
        enemies.set(enemy_val.get_string("id"), enemy_val);
    }

    json::Value npcs = json::Value::make_object();
    for (const auto& kv : dialogue_doc["npcs"].as_object()) {
        json::Value npc = kv.second;
        npc.set("id", kv.first);
        npcs.set(kv.first, std::move(npc));
    }

    std::vector<json::Value> endings = endings_doc["endings"].as_array();
    std::stable_sort(endings.begin(), endings.end(),
                     [](const json::Value& a, const json::Value& b) {
                         return a.get_int("priority", 999) < b.get_int("priority", 999);
                     });

    World world;
    world.meta = std::move(meta);
    world.items = std::move(items);
    world.enemies = std::move(enemies);
    world.npcs = std::move(npcs);
    world.dialogues = dialogue_doc["dialogues"];
    world.rooms = rooms_doc["rooms"];
    world.endings = std::move(endings);
    world.synonyms = std::move(synonyms);
    world.strings = std::move(strings);
    world.pronouns = std::move(pronouns);
    world.data_dir = std::move(base);
    return world;
}

std::string room_name(const World& world, const std::string& room_id) {
    const json::Value* room = world.rooms.find(room_id);
    if (!room) return room_id;
    return room->get_string("name", room_id);
}

}  // namespace proglang
