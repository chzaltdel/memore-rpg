#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "loader.hpp"
#include "render.hpp"
#include "rng.hpp"
#include "state.hpp"

namespace proglang {

class Ambiguous : public std::runtime_error {
public:
    Ambiguous() : std::runtime_error("ambiguous") {}
};

struct DialogueContext {
    json::Value npc;
    std::string dialogue_id;
    std::string node;
    std::vector<json::Value> options;
};

class Game {
public:
    Game(const World& world, GameState& state, Sink& sink, Rng& rng);

    const World& world;
    GameState& state;
    Sink& sink;
    Rng& rng;
    std::string mode = "normal";  // "normal" | "dialogue"
    std::optional<DialogueContext> dialogue;
    bool finished = false;
    int max_hearts = 3;

    // text helpers
    const json::Value& pronouns() const;
    std::string fmt(const std::string& text,
                    const std::map<std::string, std::string>& kwargs = {}) const;
    std::string msg(const std::string& key,
                    const std::map<std::string, std::string>& kwargs = {}) const;

    // world queries
    const json::Value& room() const;
    std::string room_label(const std::string& rid) const;
    std::vector<std::string> visible_items() const;
    std::vector<json::Value> visible_objects() const;
    std::vector<std::string> present_enemies() const;
    std::vector<std::string> present_npcs() const;

    std::optional<json::Value> find_inventory(const std::string& name) const;
    std::optional<json::Value> find_room_item(const std::string& name) const;
    std::optional<json::Value> find_object(const std::string& name) const;
    std::optional<json::Value> find_enemy(const std::string& name) const;
    std::optional<json::Value> find_npc(const std::string& name) const;

    // command entry
    void handle_command(const std::string& line);
    void handle_dialogue(const std::string& line);

    // actions
    bool do_look();
    std::vector<std::string> ways_out() const;
    bool do_go(const std::string& target);
    void move_to(const std::string& dest);
    bool do_use(const std::string& obj,
                const std::optional<std::string>& prep,
                const std::optional<std::string>& obj2);
    bool use_item(const json::Value& item);
    bool use_object(const json::Value& obj);
    bool unlock_with(const json::Value& item, const json::Value& obj);
    bool do_check(const std::string& target);
    bool do_take(const std::string& target);
    bool do_inventory();
    void show_hearts();

    // combat
    void attack(const json::Value& weapon, const json::Value& enemy);
    void banish(const json::Value& enemy);

    // dialogue
    bool do_talk(const std::string& target);

    // endings & help
    void finish();
    void death();
    void do_help();

private:
    bool is_gone(const std::string& character_id) const;
    std::string clean_target(const std::string& text) const;
    std::optional<json::Value> match_candidate(const std::string& name,
                                               const std::vector<json::Value>& candidates) const;
    bool matches_any(const std::string& target, const std::vector<std::string>& options) const;
    bool dispatch(const struct Command& cmd);
    void show_node();
    void apply_effects(const json::Value& effects);
    void end_dialogue(bool success);
};

}  // namespace proglang
