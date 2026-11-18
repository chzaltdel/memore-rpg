#include "game.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_set>

#include "parser.hpp"

namespace proglang {

namespace {

constexpr const char* UTF8_BULLET = "\xe2\x80\xa2";
constexpr const char* UTF8_EM_DASH = "\xe2\x80\x94";
constexpr const char* UTF8_HEART_FULL = "\xe2\x99\xa5";
constexpr const char* UTF8_HEART_EMPTY = "\xe2\x99\xa1";

bool is_token_char(unsigned char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') ||
           c == '_';
}

bool is_ascii_digits(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

std::string trim_ws(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string join_strings(const std::vector<std::string>& items, const std::string& sep) {
    std::string out;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i > 0) out += sep;
        out += items[i];
    }
    return out;
}

std::string repeat_utf8(const char* glyph, int count) {
    std::string out;
    for (int i = 0; i < count; ++i) {
        out += glyph;
    }
    return out;
}

bool contains_str(const std::vector<std::string>& vec, const std::string& val) {
    return std::find(vec.begin(), vec.end(), val) != vec.end();
}

}  // namespace

Game::Game(const World& world_ref, GameState& state_ref, Sink& sink_ref, Rng& rng_ref)
    : world(world_ref),
      state(state_ref),
      sink(sink_ref),
      rng(rng_ref),
      max_hearts(static_cast<int>(world_ref.meta.get_int("hearts", 3))) {}

// ---------- text helpers ----------

const json::Value& Game::pronouns() const {
    const auto& sets = world.pronouns["sets"].as_array();
    for (const auto& entry : sets) {
        if (entry.get_string("id") == state.pronoun_id) {
            return entry;
        }
    }
    return sets[0];
}

std::string Game::fmt(const std::string& text,
                      const std::map<std::string, std::string>& kwargs) const {
    std::map<std::string, std::string> values;
    values["name"] = state.player_name;
    for (const auto& kv : pronouns().as_object()) {
        if (kv.second.is_string()) {
            values[kv.first] = kv.second.as_string();
        } else if (kv.second.is_int()) {
            values[kv.first] = std::to_string(kv.second.as_int());
        } else if (kv.second.is_bool()) {
            values[kv.first] = kv.second.as_bool() ? "True" : "False";
        }
    }
    for (const auto& kv : kwargs) {
        values[kv.first] = kv.second;
    }

    std::string out;
    out.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '{') {
            std::size_t j = i + 1;
            while (j < text.size() && is_token_char(static_cast<unsigned char>(text[j]))) {
                ++j;
            }
            if (j > i + 1 && j < text.size() && text[j] == '}') {
                std::string key = text.substr(i + 1, j - (i + 1));
                auto it = values.find(key);
                if (it != values.end()) {
                    out += it->second;
                } else {
                    out.append(text, i, j - i + 1);
                }
                i = j + 1;
                continue;
            }
        }
        out.push_back(text[i]);
        ++i;
    }
    return out;
}

std::string Game::msg(const std::string& key,
                      const std::map<std::string, std::string>& kwargs) const {
    std::string text = world.strings["errors"].get_string(key, key);
    return fmt(text, kwargs);
}

// ---------- world queries ----------

const json::Value& Game::room() const {
    return world.rooms[state.room];
}

std::string Game::room_label(const std::string& rid) const {
    return room_name(world, rid);
}

std::vector<std::string> Game::visible_items() const {
    std::vector<std::string> out;
    for (const auto& iid_val : room()["items"].as_array()) {
        const std::string& iid = iid_val.as_string();
        if (state.taken.find(iid) == state.taken.end()) {
            out.push_back(iid);
        }
    }
    return out;
}

std::vector<json::Value> Game::visible_objects() const {
    std::vector<json::Value> out;
    for (const auto& obj : room()["objects"].as_array()) {
        std::string hidden = obj.get_string("hidden_unless_flag", "");
        if (!hidden.empty() && state.flags.find(hidden) == state.flags.end()) {
            continue;
        }
        out.push_back(obj);
    }
    return out;
}

bool Game::is_gone(const std::string& character_id) const {
    return state.defeated.find(character_id) != state.defeated.end() ||
           state.spared.find(character_id) != state.spared.end() ||
           state.flags.find("defeated_" + character_id) != state.flags.end() ||
           state.flags.find("spared_" + character_id) != state.flags.end();
}

std::vector<std::string> Game::present_enemies() const {
    std::vector<std::string> out;
    for (const auto& eid_val : room()["enemies"].as_array()) {
        const std::string& eid = eid_val.as_string();
        if (!is_gone(eid)) {
            out.push_back(eid);
        }
    }
    return out;
}

std::vector<std::string> Game::present_npcs() const {
    std::vector<std::string> out;
    for (const auto& nid_val : room()["npcs"].as_array()) {
        const std::string& nid = nid_val.as_string();
        if (!is_gone(nid)) {
            out.push_back(nid);
        }
    }
    return out;
}

std::string Game::clean_target(const std::string& text) const {
    std::vector<std::string> noise;
    if (const json::Value* noise_val = world.synonyms.find("noise")) {
        for (const auto& w : noise_val->as_array()) {
            noise.push_back(w.as_string());
        }
    }
    return strip_noise(normalize_text(text), noise);
}

std::optional<json::Value> Game::match_candidate(
    const std::string& name, const std::vector<json::Value>& candidates) const {
    std::string query = clean_target(name);
    if (query.empty()) {
        return std::nullopt;
    }
    for (const auto& cand : candidates) {
        if (cand.get_string("id") == query) {
            return cand;
        }
    }
    for (const auto& cand : candidates) {
        if (clean_target(cand.get_string("name")) == query) {
            return cand;
        }
    }
    std::vector<json::Value> prefixed;
    for (const auto& cand : candidates) {
        std::string cid = cand.get_string("id");
        std::string cname = clean_target(cand.get_string("name"));
        if (cid.rfind(query, 0) == 0 || cname.rfind(query, 0) == 0) {
            prefixed.push_back(cand);
        }
    }
    if (prefixed.size() == 1) {
        return prefixed[0];
    }
    if (prefixed.size() > 1) {
        throw Ambiguous();
    }
    return std::nullopt;
}

std::optional<json::Value> Game::find_inventory(const std::string& name) const {
    std::vector<json::Value> cands;
    cands.reserve(state.inventory.size());
    for (const auto& iid : state.inventory) {
        cands.push_back(world.items[iid]);
    }
    return match_candidate(name, cands);
}

std::optional<json::Value> Game::find_room_item(const std::string& name) const {
    std::vector<json::Value> cands;
    for (const auto& iid : visible_items()) {
        cands.push_back(world.items[iid]);
    }
    return match_candidate(name, cands);
}

std::optional<json::Value> Game::find_object(const std::string& name) const {
    return match_candidate(name, visible_objects());
}

std::optional<json::Value> Game::find_enemy(const std::string& name) const {
    std::vector<json::Value> cands;
    for (const auto& eid : present_enemies()) {
        cands.push_back(world.enemies[eid]);
    }
    return match_candidate(name, cands);
}

std::optional<json::Value> Game::find_npc(const std::string& name) const {
    std::vector<json::Value> cands;
    for (const auto& nid : present_npcs()) {
        cands.push_back(world.npcs[nid]);
    }
    return match_candidate(name, cands);
}

// ---------- command entry ----------

void Game::handle_command(const std::string& line) {
    if (finished) return;
    std::string text = trim_ws(line);
    if (text.empty()) return;

    Command cmd;
    try {
        cmd = parse_command(text, world.synonyms);
    } catch (const ParseError& exc) {
        sink.write(msg(exc.key(), exc.kwargs()), "muted");
        return;
    }

    bool handled = false;
    try {
        handled = dispatch(cmd);
    } catch (const Ambiguous&) {
        sink.write(msg("ambiguous"), "muted");
        return;
    }

    if (handled) {
        state.turns += 1;
    }
}

bool Game::dispatch(const Command& cmd) {
    const std::string& verb = cmd.verb;
    if (verb == "help") {
        do_help();
        return false;
    }
    if (verb == "look around") {
        return do_look();
    }
    if (verb == "go to") {
        return do_go(cmd.obj.value_or(""));
    }
    if (verb == "use") {
        return do_use(cmd.obj.value_or(""), cmd.prep, cmd.obj2);
    }
    if (verb == "check") {
        return do_check(cmd.obj.value_or(""));
    }
    if (verb == "take") {
        return do_take(cmd.obj.value_or(""));
    }
    if (verb == "inventory") {
        return do_inventory();
    }
    if (verb == "talk to") {
        return do_talk(cmd.obj.value_or(""));
    }
    return false;
}

// ---------- actions ----------

bool Game::do_look() {
    const json::Value& r = room();
    sink.blank();
    sink.write(r.get_string("name"), "room");
    sink.write(fmt(r.get_string("desc", "")));

    auto items = visible_items();
    if (!items.empty()) {
        sink.blank();
        sink.write("You notice:", "muted");
        for (const auto& iid : items) {
            sink.write(std::string(UTF8_BULLET) + " [[highlight]]" +
                       world.items[iid].get_string("name") + "[[/]]");
        }
    }

    auto objects = visible_objects();
    if (!objects.empty()) {
        sink.blank();
        sink.write("You can approach:", "muted");
        for (const auto& obj : objects) {
            sink.write(std::string(UTF8_BULLET) + " [[highlight]]" +
                       obj.get_string("name") + "[[/]]");
        }
    }

    auto enemies = present_enemies();
    if (!enemies.empty()) {
        sink.blank();
        for (const auto& eid : enemies) {
            sink.write("A [[danger]]" + world.enemies[eid].get_string("name") +
                       "[[/]] is here.", "danger");
        }
    }

    std::unordered_set<std::string> enemy_ids(enemies.begin(), enemies.end());
    for (const auto& nid : present_npcs()) {
        if (enemy_ids.find(nid) != enemy_ids.end()) {
            continue;
        }
        sink.write("The [[dialogue]]" + world.npcs[nid].get_string("name") +
                   "[[/]] is here.");
    }

    auto ways = ways_out();
    sink.blank();
    if (!ways.empty()) {
        sink.write("Ways out: " + join_strings(ways, ", "), "muted");
    } else {
        sink.write("No open passages from here.", "muted");
    }
    return true;
}

std::vector<std::string> Game::ways_out() const {
    std::vector<std::string> out;
    for (const auto& ex : room()["exits"].as_array()) {
        std::string label = ex.get_string("label", "");
        out.push_back(!label.empty() ? label : room_label(ex.get_string("to")));
    }
    for (const auto& obj : visible_objects()) {
        const json::Value& use = obj["use"];
        if (use.get_string("type") == "door" &&
            state.opened.find(obj.get_string("id")) != state.opened.end()) {
            out.push_back(room_label(use.get_string("goto", "")));
        }
    }
    return out;
}

bool Game::matches_any(const std::string& target,
                       const std::vector<std::string>& options) const {
    std::string query = clean_target(target);
    if (query.empty()) {
        return false;
    }
    std::vector<std::string> normalized;
    for (const auto& opt : options) {
        if (!opt.empty()) {
            std::string cleaned = clean_target(opt);
            if (!cleaned.empty()) {
                normalized.push_back(std::move(cleaned));
            }
        }
    }
    for (const auto& o : normalized) {
        if (query == o) return true;
    }
    int prefix_count = 0;
    for (const auto& o : normalized) {
        if (o.rfind(query, 0) == 0) {
            ++prefix_count;
        }
    }
    return prefix_count == 1;
}

bool Game::do_go(const std::string& target) {
    // 1. open passages
    for (const auto& ex : room()["exits"].as_array()) {
        std::string dest = ex.get_string("to");
        if (matches_any(target, {dest, room_label(dest), ex.get_string("label", "")})) {
            move_to(dest);
            return true;
        }
    }

    // 2. doors that are open
    for (const auto& obj : visible_objects()) {
        const json::Value& use = obj["use"];
        if (use.get_string("type") == "door" &&
            state.opened.find(obj.get_string("id")) != state.opened.end()) {
            std::string dest = use.get_string("goto", "");
            if (!dest.empty() &&
                matches_any(target, {dest, room_label(dest), obj.get_string("name")})) {
                move_to(dest);
                return true;
            }
        }
    }

    // 3. a closed door's destination
    for (const auto& obj : visible_objects()) {
        const json::Value& use = obj["use"];
        if (use.get_string("type") == "door" &&
            state.opened.find(obj.get_string("id")) == state.opened.end()) {
            std::string dest = use.get_string("goto", "");
            if (!dest.empty() && matches_any(target, {dest, room_label(dest)})) {
                sink.write(msg("door_closed", {{"door", obj.get_string("name")}}), "muted");
                return false;
            }
        }
    }

    // 4. approach a highlighted object
    auto obj = find_object(target);
    if (obj.has_value()) {
        const json::Value& use = (*obj)["use"];
        if (use.get_string("type") == "door") {
            if (state.opened.find(obj->get_string("id")) != state.opened.end()) {
                move_to(use.get_string("goto"));
                return true;
            }
            sink.write(msg("door_closed", {{"door", obj->get_string("name")}}), "muted");
            return false;
        }
        state.approached = obj->get_string("id");
        sink.write(msg("walked", {{"target", obj->get_string("name")}}), "muted");
        return true;
    }

    // 5. a room that exists but is not adjacent
    for (const auto& rkv : world.rooms.as_object()) {
        const std::string& rid = rkv.first;
        if (matches_any(target, {rid, room_label(rid)})) {
            sink.write(msg("cant_go"), "muted");
            return false;
        }
    }

    sink.write(msg("not_here"), "muted");
    return false;
}

void Game::move_to(const std::string& dest) {
    state.room = dest;
    state.approached.reset();
    sink.blank();
    sink.write(msg("entered", {{"room", room_label(dest)}}), "muted");
    auto enemies = present_enemies();
    if (!enemies.empty()) {
        std::vector<std::string> names;
        names.reserve(enemies.size());
        for (const auto& eid : enemies) {
            names.push_back(world.enemies[eid].get_string("name"));
        }
        sink.write("The [[danger]]" + join_strings(names, ", ") + "[[/]] blocks your way.",
                   "danger");
    }
    if (room().get_bool("finish", false)) {
        finish();
    }
}

bool Game::do_use(const std::string& obj,
                  const std::optional<std::string>& /*prep*/,
                  const std::optional<std::string>& obj2) {
    if (obj2.has_value() && !obj2->empty()) {
        auto source = find_inventory(obj);
        auto target_enemy = find_enemy(*obj2);
        auto target_object = find_object(*obj2);

        if (source.has_value() && target_enemy.has_value() &&
            source->get_string("id") == "moon_charm" &&
            target_enemy->get_string("id") == "fire_demon") {
            banish(*target_enemy);
            return true;
        }

        if (source.has_value() && source->get_string("kind") == "weapon") {
            if (target_enemy.has_value()) {
                attack(*source, *target_enemy);
                return true;
            }
            if (find_npc(*obj2).has_value()) {
                sink.write(msg("cant_attack", {{"target", *obj2}}), "muted");
            } else {
                sink.write(msg("no_enemy", {{"enemy", *obj2}}), "muted");
            }
            return false;
        }

        if (source.has_value() && target_object.has_value()) {
            return unlock_with(*source, *target_object);
        }

        sink.write(msg("nothing_happens"), "muted");
        return false;
    }

    auto inv = find_inventory(obj);
    if (inv.has_value()) {
        return use_item(*inv);
    }

    auto target = find_object(obj);
    if (target.has_value()) {
        return use_object(*target);
    }

    if (find_npc(obj).has_value() || find_enemy(obj).has_value()) {
        sink.write(msg("cant_use"), "muted");
        return false;
    }

    sink.write(msg("not_here"), "muted");
    return false;
}

bool Game::use_item(const json::Value& item) {
    if (item.get_string("kind") == "weapon") {
        sink.write(msg("ready_weapon", {{"weapon", item.get_string("name")}}), "muted");
        return true;
    }
    if (item.get_string("type") == "note") {
        sink.write(msg("read", {{"item", item.get_string("name")}}), "muted");
        std::string body = item.get_string("text", "");
        if (body.empty()) {
            body = item.get_string("desc", "");
        }
        sink.write(fmt(body), "dialogue");
        return true;
    }
    if (item.get_string("type") == "key") {
        sink.write("You'll need to use that on something.", "muted");
        return true;
    }
    sink.write(fmt(item.get_string("desc", "")), "muted");
    return true;
}

bool Game::use_object(const json::Value& obj) {
    const json::Value& use = obj["use"];
    std::string utype = use.get_string("type", "");
    std::string oid = obj.get_string("id");
    std::string oname = obj.get_string("name");

    if (utype == "door") {
        std::string blocked = use.get_string("blocked_by_enemy", "");
        if (!blocked.empty() && contains_str(present_enemies(), blocked)) {
            sink.write(msg("door_blocked",
                           {{"enemy", world.enemies[blocked].get_string("name")}}),
                       "muted");
            return false;
        }
        if (state.opened.find(oid) != state.opened.end()) {
            sink.write(msg("already_open",
                           {{"door", oname},
                            {"target", room_label(use.get_string("goto", ""))}}),
                       "muted");
            return false;
        }
        std::string locked = use.get_string("locked_by", "");
        if (!locked.empty()) {
            if (contains_str(state.inventory, locked)) {
                state.opened.insert(oid);
                sink.write(msg("unlocked",
                               {{"door", oname},
                                {"item", world.items[locked].get_string("name")}}),
                           "good");
                return true;
            }
            sink.write(msg("door_locked", {{"door", oname}}), "muted");
            return false;
        }
        state.opened.insert(oid);
        sink.write(msg("opened", {{"door", oname}}), "good");
        sink.write("Beyond it you can see the " + room_label(use.get_string("goto", "")) + ".",
                   "muted");
        return true;
    }

    if (utype == "ending") {
        finish();
        return true;
    }

    if (!state.approached.has_value() || *state.approached != oid) {
        sink.write(msg("need_approach", {{"target", oname}}), "muted");
        return false;
    }
    sink.write(fmt(obj.get_string("check", "You see nothing special.")), "muted");
    for (const auto& flag : use["set"].as_array()) {
        state.flags.insert(flag.as_string());
    }
    return true;
}

bool Game::unlock_with(const json::Value& item, const json::Value& obj) {
    const json::Value& use = obj["use"];
    if (use.get_string("type") != "door") {
        sink.write(msg("nothing_happens"), "muted");
        return false;
    }
    if (use.get_string("locked_by") != item.get_string("id")) {
        sink.write(msg("doesnt_fit"), "muted");
        return false;
    }
    std::string oid = obj.get_string("id");
    std::string oname = obj.get_string("name");
    if (state.opened.find(oid) != state.opened.end()) {
        sink.write(msg("already_open",
                       {{"door", oname},
                        {"target", room_label(use.get_string("goto", ""))}}),
                   "muted");
        return false;
    }
    std::string blocked = use.get_string("blocked_by_enemy", "");
    if (!blocked.empty() && contains_str(present_enemies(), blocked)) {
        sink.write(msg("door_blocked",
                       {{"enemy", world.enemies[blocked].get_string("name")}}),
                   "muted");
        return false;
    }
    state.opened.insert(oid);
    sink.write(msg("unlocked", {{"door", oname}, {"item", item.get_string("name")}}),
               "good");
    return true;
}

bool Game::do_check(const std::string& target) {
    auto inv = find_inventory(target);
    if (inv.has_value()) {
        sink.write(fmt(inv->get_string("desc", "")), "muted");
        return true;
    }

    auto item = find_room_item(target);
    if (item.has_value()) {
        sink.write(fmt(item->get_string("desc", "")), "muted");
        return true;
    }

    auto obj = find_object(target);
    if (obj.has_value()) {
        if ((*obj)["use"].get_string("type") != "door" &&
            (!state.approached.has_value() || *state.approached != obj->get_string("id"))) {
            sink.write(msg("need_approach", {{"target", obj->get_string("name")}}), "muted");
            return false;
        }
        sink.write(fmt(obj->get_string("check", "You see nothing special.")), "muted");
        return true;
    }

    auto npc = find_npc(target);
    if (npc.has_value()) {
        sink.write(fmt(npc->get_string("desc", "")), "dialogue");
        return true;
    }

    auto enemy = find_enemy(target);
    if (enemy.has_value()) {
        sink.write(fmt(enemy->get_string("desc", "")), "danger");
        return true;
    }

    sink.write(msg("not_here"), "muted");
    return false;
}

bool Game::do_take(const std::string& target) {
    auto item = find_room_item(target);
    if (!item.has_value()) {
        if (find_inventory(target).has_value()) {
            sink.write(msg("already_have"), "muted");
        } else {
            sink.write(msg("not_here"), "muted");
        }
        return false;
    }
    if (!item->get_bool("takeable", false)) {
        sink.write(msg("not_takeable"), "muted");
        return false;
    }
    std::string iid = item->get_string("id");
    state.taken.insert(iid);
    state.inventory.push_back(iid);
    if (state.approached.has_value() && *state.approached == iid) {
        state.approached.reset();
    }
    sink.write(msg("took", {{"item", item->get_string("name")}}), "good");
    return true;
}

bool Game::do_inventory() {
    sink.blank();
    sink.write(msg("inventory_header"), "room");
    if (state.inventory.empty()) {
        sink.write(msg("inventory_empty"), "muted");
    } else {
        for (const auto& iid : state.inventory) {
            sink.write(std::string(UTF8_BULLET) + " [[highlight]]" +
                       world.items[iid].get_string("name") + "[[/]]");
        }
    }
    show_hearts();
    return true;
}

void Game::show_hearts() {
    int hearts = std::max(0, std::min(state.hearts, max_hearts));
    std::string filled = repeat_utf8(UTF8_HEART_FULL, hearts);
    std::string empty = repeat_utf8(UTF8_HEART_EMPTY, max_hearts - hearts);
    std::string style = (hearts <= 1) ? "danger" : "good";
    sink.write("Hearts: " + filled + empty, style);
}

// ---------- combat ----------

void Game::attack(const json::Value& weapon, const json::Value& enemy) {
    std::string eid = enemy.get_string("id");
    if (weapon.get_string("type") == enemy.get_string("weakness")) {
        state.defeated.insert(eid);
        sink.write(msg("correct_weapon",
                       {{"weapon", weapon.get_string("name")},
                        {"enemy", enemy.get_string("name")}}),
                   "good");
        if (eid == "fire_demon") {
            state.flags.insert("defeated_fire_demon");
            finish();
        } else if (eid == "ice_giant") {
            state.flags.insert("defeated_ice_giant");
        } else if (eid == "goblin") {
            state.flags.insert("defeated_goblin");
        }
    } else {
        state.hearts -= 1;
        state.last_damage_source = enemy.get_string("name");
        sink.write(msg("wrong_weapon",
                       {{"weapon", weapon.get_string("name")},
                        {"enemy", enemy.get_string("name")}}),
                   "bad");
        show_hearts();
        if (state.hearts <= 0) {
            death();
        }
    }
}

void Game::banish(const json::Value& enemy) {
    state.defeated.insert(enemy.get_string("id"));
    state.flags.insert("banished_demon");
    sink.write("The moon charm flares white. The fire demon bows, unravels, and is gone.",
               "good");
    finish();
}

// ---------- dialogue ----------

bool Game::do_talk(const std::string& target) {
    auto npc = find_npc(target);
    if (!npc.has_value()) {
        sink.write(msg("no_npc"), "muted");
        return false;
    }
    std::string nid = npc->get_string("id");
    if (npc->get_bool("one_shot", false) &&
        (state.flags.find("_completed_" + nid) != state.flags.end() ||
         state.flags.find("_failed_" + nid) != state.flags.end())) {
        sink.write(msg("npc_done", {{"name", npc->get_string("name")}}), "muted");
        return false;
    }
    std::string dlg_id = npc->get_string("dialogue", "");
    const json::Value* dlg = world.dialogues.find(dlg_id);
    if (!dlg) {
        sink.write(msg("npc_done", {{"name", npc->get_string("name")}}), "muted");
        return false;
    }
    mode = "dialogue";
    dialogue = DialogueContext{
        *npc,
        dlg_id,
        dlg->get_string("start"),
        {}
    };
    show_node();
    return true;
}

void Game::show_node() {
    DialogueContext& ctx = *dialogue;
    const json::Value& dlg = world.dialogues[ctx.dialogue_id];
    const json::Value& node = dlg["nodes"][ctx.node];
    std::string speaker = node.get_string("speaker", "");
    if (speaker.empty()) {
        speaker = ctx.npc.get_string("name");
    }

    sink.blank();
    sink.write(speaker + ":", "dialogue");
    sink.write(fmt(node.get_string("text", "")), "dialogue");

    if (node.get_bool("end", false)) {
        apply_effects(node);
        end_dialogue(node.get_bool("complete", false));
        return;
    }

    std::vector<json::Value> options = node["options"].as_array();
    if (options.empty()) {
        end_dialogue(false);
        return;
    }
    rng.shuffle(options);
    json::Value leave_opt = json::Value::make_object();
    leave_opt.set("text", "Leave.");
    leave_opt.set("leave", true);
    options.push_back(std::move(leave_opt));
    ctx.options = std::move(options);

    sink.blank();
    for (std::size_t i = 0; i < ctx.options.size(); ++i) {
        sink.write(std::to_string(i + 1) + ". " + fmt(ctx.options[i].get_string("text")));
    }
}

void Game::apply_effects(const json::Value& effects) {
    for (const auto& flag : effects["set"].as_array()) {
        state.flags.insert(flag.as_string());
    }
    for (const auto& iid_val : effects["give"].as_array()) {
        const std::string& iid = iid_val.as_string();
        if (!contains_str(state.inventory, iid)) {
            state.inventory.push_back(iid);
            state.taken.insert(iid);
            sink.write("You receive the [[item]]" + world.items[iid].get_string("name") +
                       "[[/]].", "good");
        }
    }
}

void Game::end_dialogue(bool success) {
    if (dialogue.has_value() && dialogue->npc.get_bool("one_shot", false)) {
        std::string nid = dialogue->npc.get_string("id");
        state.flags.insert(success ? ("_completed_" + nid) : ("_failed_" + nid));
    }
    mode = "normal";
    dialogue.reset();
}

void Game::handle_dialogue(const std::string& line) {
    if (finished || !dialogue.has_value()) {
        return;
    }
    std::string text = trim_ws(line);
    if (!is_ascii_digits(text)) {
        sink.write(msg("invalid_choice"), "muted");
        return;
    }
    long long index = 0;
    try {
        index = std::stoll(text);
    } catch (...) {
        sink.write(msg("invalid_choice"), "muted");
        return;
    }
    const auto& options = dialogue->options;
    if (index < 1 || index > static_cast<long long>(options.size())) {
        sink.write(msg("invalid_choice"), "muted");
        return;
    }

    json::Value option = options[static_cast<std::size_t>(index - 1)];
    state.turns += 1;
    if (option.get_bool("leave", false)) {
        sink.write(msg("leave"), "muted");
        end_dialogue(false);
        return;
    }

    apply_effects(option);
    std::string goto_node = option.get_string("goto", "");
    if (goto_node.empty()) {
        end_dialogue(false);
        return;
    }
    dialogue->node = goto_node;
    show_node();
}

// ---------- endings ----------

void Game::finish() {
    const json::Value* ending = nullptr;
    for (const auto& candidate : world.endings) {
        bool all_met = true;
        for (const auto& flag_val : candidate["requires_flags"].as_array()) {
            if (state.flags.find(flag_val.as_string()) == state.flags.end()) {
                all_met = false;
                break;
            }
        }
        if (all_met) {
            ending = &candidate;
            break;
        }
    }
    if (!ending && !world.endings.empty()) {
        ending = &world.endings.back();
    }

    state.outcome = "ending";
    state.ending_id = ending ? ending->get_string("id") : "unknown";
    sink.blank();
    sink.write(ending ? ending->get_string("name", "Ending") : "Ending", "title");
    sink.write(fmt(ending ? ending->get_string("text", "") : ""), "dialogue");
    finished = true;
    mode = "normal";
    dialogue.reset();
}

void Game::death() {
    state.outcome = "death";
    sink.blank();
    sink.write(msg("death"), "danger");
    finished = true;
    mode = "normal";
    dialogue.reset();
}

void Game::do_help() {
    sink.blank();
    sink.write("Commands", "title");
    for (const auto& entry : world.strings["help"].as_array()) {
        sink.write(std::string(UTF8_BULLET) + " [[highlight]]" +
                   entry.get_string("command") + "[[/]] " +
                   UTF8_EM_DASH + " " + entry.get_string("desc"));
    }
}

}  // namespace proglang
