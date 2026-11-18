package proglang;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * Dev-time content validator. Returns a list of human-readable errors.
 */
public final class Validate {
    private Validate() {}

    private static final List<String> DEFAULT_PRONOUN_KEYS = Arrays.asList(
            "display", "id", "their", "theirs", "them", "they"
    );

    public static List<String> validateWorld(Loader.World world) {
        List<String> errors = new ArrayList<>();
        Json.Value rooms = world.rooms;
        Json.Value items = world.items;
        Json.Value enemies = world.enemies;
        Json.Value npcs = world.npcs;
        Json.Value dialogues = world.dialogues;

        String start = world.meta.getString("start", "");
        if (!world.meta.contains("start") || !rooms.contains(start)) {
            errors.add("meta.start references unknown room '"
                    + (world.meta.contains("start") ? start : "None") + "'");
        }

        for (Map.Entry<String, Json.Value> rkv : rooms.asObject().entrySet()) {
            String rid = rkv.getKey();
            Json.Value room = rkv.getValue();

            for (Json.Value iidVal : room.get("items").asArray()) {
                String iid = iidVal.asString();
                if (!items.contains(iid)) {
                    errors.add("room '" + rid + "' references unknown item '" + iid + "'");
                }
            }
            for (Json.Value ex : room.get("exits").asArray()) {
                String to = ex.getString("to", "");
                if (!ex.contains("to") || !rooms.contains(to)) {
                    errors.add("room '" + rid + "' has exit to unknown room '"
                            + (ex.contains("to") ? to : "None") + "'");
                }
            }
            for (Json.Value nidVal : room.get("npcs").asArray()) {
                String nid = nidVal.asString();
                if (!npcs.contains(nid)) {
                    errors.add("room '" + rid + "' references unknown npc '" + nid + "'");
                }
            }
            for (Json.Value eidVal : room.get("enemies").asArray()) {
                String eid = eidVal.asString();
                if (!enemies.contains(eid)) {
                    errors.add("room '" + rid + "' references unknown enemy '" + eid + "'");
                }
            }
            for (Json.Value obj : room.get("objects").asArray()) {
                String oid = obj.getString("id", "?");
                Json.Value use = obj.get("use");
                if ("door".equals(use.getString("type"))) {
                    String dest = use.getString("goto", "");
                    if (!use.contains("goto") || !rooms.contains(dest)) {
                        errors.add("object '" + oid + "' in '" + rid
                                + "' opens to unknown room '"
                                + (use.contains("goto") ? dest : "None") + "'");
                    }
                }
                String locked = use.getString("locked_by", "");
                if (!locked.isEmpty() && !items.contains(locked)) {
                    errors.add("object '" + oid + "' is locked by unknown item '" + locked + "'");
                }
                String blocked = use.getString("blocked_by_enemy", "");
                if (!blocked.isEmpty() && !enemies.contains(blocked)) {
                    errors.add("object '" + oid + "' is blocked by unknown enemy '" + blocked + "'");
                }
            }
        }

        for (Map.Entry<String, Json.Value> dkv : dialogues.asObject().entrySet()) {
            String did = dkv.getKey();
            Json.Value dlg = dkv.getValue();
            Json.Value nodes = dlg.get("nodes");

            if (!dlg.contains("start") || !nodes.contains(dlg.getString("start"))) {
                errors.add("dialogue '" + did + "' has unknown start node");
            }
            for (Map.Entry<String, Json.Value> nkv : nodes.asObject().entrySet()) {
                String nid = nkv.getKey();
                Json.Value node = nkv.getValue();
                for (Json.Value opt : node.get("options").asArray()) {
                    Json.Value gotoVal = opt.find("goto");
                    if (gotoVal != null && !gotoVal.isNull()) {
                        String g = gotoVal.asString();
                        if (!nodes.contains(g)) {
                            errors.add("dialogue '" + did + "' node '" + nid
                                    + "' goes to unknown node '" + g + "'");
                        }
                    }
                    for (Json.Value giVal : opt.get("give").asArray()) {
                        String gi = giVal.asString();
                        if (!items.contains(gi)) {
                            errors.add("dialogue '" + did + "' gives unknown item '" + gi + "'");
                        }
                    }
                }
                for (Json.Value giVal : node.get("give").asArray()) {
                    String gi = giVal.asString();
                    if (!items.contains(gi)) {
                        errors.add("dialogue '" + did + "' node '" + nid
                                + "' gives unknown item '" + gi + "'");
                    }
                }
            }
        }

        for (Map.Entry<String, Json.Value> nkv : npcs.asObject().entrySet()) {
            String nid = nkv.getKey();
            Json.Value npc = nkv.getValue();
            String dlgId = npc.getString("dialogue", "");
            if (!npc.contains("dialogue") || !dialogues.contains(dlgId)) {
                errors.add("npc '" + nid + "' references unknown dialogue '"
                        + (npc.contains("dialogue") ? dlgId : "None") + "'");
            }
        }

        List<Json.Value> endings = world.endings;
        if (endings.isEmpty()) {
            errors.add("no endings defined");
        }
        boolean hasCatchAll = false;
        for (Json.Value e : endings) {
            if (e.get("requires_flags").asArray().isEmpty()) {
                hasCatchAll = true;
                break;
            }
        }
        if (!hasCatchAll) {
            errors.add("no catch-all ending (one with empty requires_flags)");
        }

        Set<String> seenIds = new HashSet<>();
        boolean dupEnding = false;
        for (Json.Value e : endings) {
            String eid = e.getString("id");
            if (!seenIds.add(eid)) {
                dupEnding = true;
                break;
            }
        }
        if (dupEnding) {
            errors.add("duplicate ending ids");
        }

        for (Json.Value pron : world.pronouns.get("sets").asArray()) {
            List<String> missing = new ArrayList<>();
            for (String key : DEFAULT_PRONOUN_KEYS) {
                if (!pron.contains(key)) {
                    missing.add(key);
                }
            }
            if (!missing.isEmpty()) {
                StringBuilder listStr = new StringBuilder("[");
                for (int i = 0; i < missing.size(); i++) {
                    if (i > 0) {
                        listStr.append(", ");
                    }
                    listStr.append("'").append(missing.get(i)).append("'");
                }
                listStr.append("]");
                String pid = pron.contains("id") ? pron.getString("id") : "None";
                errors.add("pronoun set '" + pid + "' missing keys " + listStr);
            }
        }

        return errors;
    }
}
