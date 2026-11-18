#include "validate.hpp"

#include <algorithm>
#include <array>
#include <unordered_set>

namespace proglang {

namespace {

constexpr std::array<const char*, 6> DEFAULT_PRONOUN_KEYS = {
    "display", "id", "their", "theirs", "them", "they"
};

}  // namespace

std::vector<std::string> validate_world(const World& world) {
    std::vector<std::string> errors;
    const json::Value& rooms = world.rooms;
    const json::Value& items = world.items;
    const json::Value& enemies = world.enemies;
    const json::Value& npcs = world.npcs;
    const json::Value& dialogues = world.dialogues;

    std::string start = world.meta.get_string("start", "");
    if (!world.meta.contains("start") || !rooms.contains(start)) {
        errors.push_back("meta.start references unknown room '" +
                         (world.meta.contains("start") ? start : "None") + "'");
    }

    for (const auto& rkv : rooms.as_object()) {
        const std::string& rid = rkv.first;
        const json::Value& room = rkv.second;

        for (const auto& iid_val : room["items"].as_array()) {
            const std::string& iid = iid_val.as_string();
            if (!items.contains(iid)) {
                errors.push_back("room '" + rid + "' references unknown item '" + iid + "'");
            }
        }
        for (const auto& ex : room["exits"].as_array()) {
            std::string to = ex.get_string("to", "");
            if (!ex.contains("to") || !rooms.contains(to)) {
                errors.push_back("room '" + rid + "' has exit to unknown room '" +
                                 (ex.contains("to") ? to : "None") + "'");
            }
        }
        for (const auto& nid_val : room["npcs"].as_array()) {
            const std::string& nid = nid_val.as_string();
            if (!npcs.contains(nid)) {
                errors.push_back("room '" + rid + "' references unknown npc '" + nid + "'");
            }
        }
        for (const auto& eid_val : room["enemies"].as_array()) {
            const std::string& eid = eid_val.as_string();
            if (!enemies.contains(eid)) {
                errors.push_back("room '" + rid + "' references unknown enemy '" + eid + "'");
            }
        }
        for (const auto& obj : room["objects"].as_array()) {
            std::string oid = obj.get_string("id", "?");
            const json::Value& use = obj["use"];
            if (use.get_string("type") == "door") {
                std::string dest = use.get_string("goto", "");
                if (!use.contains("goto") || !rooms.contains(dest)) {
                    errors.push_back("object '" + oid + "' in '" + rid +
                                     "' opens to unknown room '" +
                                     (use.contains("goto") ? dest : "None") + "'");
                }
            }
            std::string locked = use.get_string("locked_by", "");
            if (!locked.empty() && !items.contains(locked)) {
                errors.push_back("object '" + oid + "' is locked by unknown item '" +
                                 locked + "'");
            }
            std::string blocked = use.get_string("blocked_by_enemy", "");
            if (!blocked.empty() && !enemies.contains(blocked)) {
                errors.push_back("object '" + oid + "' is blocked by unknown enemy '" +
                                 blocked + "'");
            }
        }
    }

    for (const auto& dkv : dialogues.as_object()) {
        const std::string& did = dkv.first;
        const json::Value& dlg = dkv.second;
        const json::Value& nodes = dlg["nodes"];

        if (!dlg.contains("start") || !nodes.contains(dlg.get_string("start"))) {
            errors.push_back("dialogue '" + did + "' has unknown start node");
        }
        for (const auto& nkv : nodes.as_object()) {
            const std::string& nid = nkv.first;
            const json::Value& node = nkv.second;
            for (const auto& opt : node["options"].as_array()) {
                const json::Value* goto_val = opt.find("goto");
                if (goto_val && !goto_val->is_null()) {
                    const std::string& g = goto_val->as_string();
                    if (!nodes.contains(g)) {
                        errors.push_back("dialogue '" + did + "' node '" + nid +
                                         "' goes to unknown node '" + g + "'");
                    }
                }
                for (const auto& gi_val : opt["give"].as_array()) {
                    const std::string& gi = gi_val.as_string();
                    if (!items.contains(gi)) {
                        errors.push_back("dialogue '" + did + "' gives unknown item '" +
                                         gi + "'");
                    }
                }
            }
            for (const auto& gi_val : node["give"].as_array()) {
                const std::string& gi = gi_val.as_string();
                if (!items.contains(gi)) {
                    errors.push_back("dialogue '" + did + "' node '" + nid +
                                     "' gives unknown item '" + gi + "'");
                }
            }
        }
    }

    for (const auto& nkv : npcs.as_object()) {
        const std::string& nid = nkv.first;
        const json::Value& npc = nkv.second;
        std::string dlg_id = npc.get_string("dialogue", "");
        if (!npc.contains("dialogue") || !dialogues.contains(dlg_id)) {
            errors.push_back("npc '" + nid + "' references unknown dialogue '" +
                             (npc.contains("dialogue") ? dlg_id : "None") + "'");
        }
    }

    const auto& endings = world.endings;
    if (endings.empty()) {
        errors.push_back("no endings defined");
    }
    bool has_catch_all = false;
    for (const auto& e : endings) {
        if (e["requires_flags"].as_array().empty()) {
            has_catch_all = true;
            break;
        }
    }
    if (!has_catch_all) {
        errors.push_back("no catch-all ending (one with empty requires_flags)");
    }

    std::unordered_set<std::string> seen_ids;
    bool dup_ending = false;
    for (const auto& e : endings) {
        std::string eid = e.get_string("id");
        if (!seen_ids.insert(eid).second) {
            dup_ending = true;
            break;
        }
    }
    if (dup_ending) {
        errors.push_back("duplicate ending ids");
    }

    for (const auto& pron : world.pronouns["sets"].as_array()) {
        std::vector<std::string> missing;
        for (const char* key : DEFAULT_PRONOUN_KEYS) {
            if (!pron.contains(key)) {
                missing.emplace_back(key);
            }
        }
        if (!missing.empty()) {
            std::string list_str = "[";
            for (std::size_t i = 0; i < missing.size(); ++i) {
                if (i > 0) list_str += ", ";
                list_str += "'" + missing[i] + "'";
            }
            list_str += "]";
            std::string pid = pron.contains("id") ? pron.get_string("id") : "None";
            errors.push_back("pronoun set '" + pid + "' missing keys " + list_str);
        }
    }

    return errors;
}

}  // namespace proglang
