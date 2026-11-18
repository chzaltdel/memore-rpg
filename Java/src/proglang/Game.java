package proglang;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * Game logic and command resolution. No direct terminal access; writes via a Sink.
 */
public final class Game {
    private static final String BULLET = "\u2022";
    private static final String EM_DASH = "\u2014";
    private static final String HEART_FULL = "\u2665";
    private static final String HEART_EMPTY = "\u2661";

    public static final class Ambiguous extends RuntimeException {
        public Ambiguous() {
            super("ambiguous");
        }
    }

    public static final class DialogueContext {
        public final Json.Value npc;
        public final String dialogueId;
        public String node;
        public List<Json.Value> options;

        public DialogueContext(Json.Value npc, String dialogueId, String node, List<Json.Value> options) {
            this.npc = npc;
            this.dialogueId = dialogueId;
            this.node = node;
            this.options = options;
        }
    }

    public final Loader.World world;
    public final GameState state;
    public final Render.Sink sink;
    public final Rng rng;
    public String mode = "normal";   // "normal" | "dialogue"
    public DialogueContext dialogue = null;
    public boolean finished = false;
    public final int maxHearts;

    public Game(Loader.World world, GameState state, Render.Sink sink, Rng rng) {
        this.world = world;
        this.state = state;
        this.sink = sink;
        this.rng = rng;
        this.maxHearts = (int) world.meta.getInt("hearts", 3L);
    }

    // ---------- text helpers ----------

    private static boolean isTokenChar(char c) {
        return (c >= 'a' && c <= 'z')
                || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9')
                || c == '_';
    }

    private static boolean isAsciiDigits(String s) {
        if (s == null || s.isEmpty()) {
            return false;
        }
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c < '0' || c > '9') {
                return false;
            }
        }
        return true;
    }

    private static String repeatGlyph(String glyph, int count) {
        if (count <= 0) {
            return "";
        }
        StringBuilder out = new StringBuilder(glyph.length() * count);
        for (int i = 0; i < count; i++) {
            out.append(glyph);
        }
        return out.toString();
    }

    public Json.Value pronouns() {
        List<Json.Value> sets = world.pronouns.get("sets").asArray();
        for (Json.Value entry : sets) {
            if (entry.getString("id").equals(state.pronounId)) {
                return entry;
            }
        }
        return sets.get(0);
    }

    public String fmt(String text) {
        return fmt(text, Collections.emptyMap());
    }

    public String fmt(String text, Map<String, String> kwargs) {
        if (text == null || text.isEmpty()) {
            return "";
        }
        Map<String, String> values = new HashMap<>();
        values.put("name", state.playerName);
        for (Map.Entry<String, Json.Value> kv : pronouns().asObject().entrySet()) {
            Json.Value v = kv.getValue();
            if (v.isString()) {
                values.put(kv.getKey(), v.asString());
            } else if (v.isInt()) {
                values.put(kv.getKey(), Long.toString(v.asInt()));
            } else if (v.isBool()) {
                values.put(kv.getKey(), v.asBool() ? "True" : "False");
            }
        }
        if (kwargs != null) {
            values.putAll(kwargs);
        }

        StringBuilder out = new StringBuilder(text.length());
        int i = 0;
        while (i < text.length()) {
            if (text.charAt(i) == '{') {
                int j = i + 1;
                while (j < text.length() && isTokenChar(text.charAt(j))) {
                    j++;
                }
                if (j > i + 1 && j < text.length() && text.charAt(j) == '}') {
                    String key = text.substring(i + 1, j);
                    String val = values.get(key);
                    if (val != null) {
                        out.append(val);
                    } else {
                        out.append(text, i, j + 1);
                    }
                    i = j + 1;
                    continue;
                }
            }
            out.append(text.charAt(i));
            i++;
        }
        return out.toString();
    }

    public String msg(String key) {
        return msg(key, Collections.emptyMap());
    }

    public String msg(String key, Map<String, String> kwargs) {
        String text = world.strings.get("errors").getString(key, key);
        return fmt(text, kwargs);
    }

    // ---------- world queries ----------

    public Json.Value room() {
        return world.rooms.get(state.room);
    }

    public String roomLabel(String rid) {
        return Loader.roomName(world, rid);
    }

    public List<String> visibleItems() {
        List<String> out = new ArrayList<>();
        for (Json.Value iidVal : room().get("items").asArray()) {
            String iid = iidVal.asString();
            if (!state.taken.contains(iid)) {
                out.add(iid);
            }
        }
        return out;
    }

    public List<Json.Value> visibleObjects() {
        List<Json.Value> out = new ArrayList<>();
        for (Json.Value obj : room().get("objects").asArray()) {
            String hidden = obj.getString("hidden_unless_flag", "");
            if (!hidden.isEmpty() && !state.flags.contains(hidden)) {
                continue;
            }
            out.add(obj);
        }
        return out;
    }

    private boolean isGone(String characterId) {
        return state.defeated.contains(characterId)
                || state.spared.contains(characterId)
                || state.flags.contains("defeated_" + characterId)
                || state.flags.contains("spared_" + characterId);
    }

    public List<String> presentEnemies() {
        List<String> out = new ArrayList<>();
        for (Json.Value eidVal : room().get("enemies").asArray()) {
            String eid = eidVal.asString();
            if (!isGone(eid)) {
                out.add(eid);
            }
        }
        return out;
    }

    public List<String> presentNpcs() {
        List<String> out = new ArrayList<>();
        for (Json.Value nidVal : room().get("npcs").asArray()) {
            String nid = nidVal.asString();
            if (!isGone(nid)) {
                out.add(nid);
            }
        }
        return out;
    }

    private String cleanTarget(String text) {
        List<String> noise = new ArrayList<>();
        Json.Value noiseVal = world.synonyms.find("noise");
        if (noiseVal != null) {
            for (Json.Value w : noiseVal.asArray()) {
                noise.add(w.asString());
            }
        }
        return Parser.stripNoise(Parser.normalizeText(text), noise);
    }

    private Json.Value matchCandidate(String name, List<Json.Value> candidates) {
        String query = cleanTarget(name);
        if (query.isEmpty()) {
            return null;
        }
        for (Json.Value cand : candidates) {
            if (cand.getString("id").equals(query)) {
                return cand;
            }
        }
        for (Json.Value cand : candidates) {
            if (cleanTarget(cand.getString("name")).equals(query)) {
                return cand;
            }
        }
        List<Json.Value> prefixed = new ArrayList<>();
        for (Json.Value cand : candidates) {
            String cid = cand.getString("id");
            String cname = cleanTarget(cand.getString("name"));
            if (cid.startsWith(query) || cname.startsWith(query)) {
                prefixed.add(cand);
            }
        }
        if (prefixed.size() == 1) {
            return prefixed.get(0);
        }
        if (prefixed.size() > 1) {
            throw new Ambiguous();
        }
        return null;
    }

    public Json.Value findInventory(String name) {
        List<Json.Value> cands = new ArrayList<>(state.inventory.size());
        for (String iid : state.inventory) {
            cands.add(world.items.get(iid));
        }
        return matchCandidate(name, cands);
    }

    public Json.Value findRoomItem(String name) {
        List<Json.Value> cands = new ArrayList<>();
        for (String iid : visibleItems()) {
            cands.add(world.items.get(iid));
        }
        return matchCandidate(name, cands);
    }

    public Json.Value findObject(String name) {
        return matchCandidate(name, visibleObjects());
    }

    public Json.Value findEnemy(String name) {
        List<Json.Value> cands = new ArrayList<>();
        for (String eid : presentEnemies()) {
            cands.add(world.enemies.get(eid));
        }
        return matchCandidate(name, cands);
    }

    public Json.Value findNpc(String name) {
        List<Json.Value> cands = new ArrayList<>();
        for (String nid : presentNpcs()) {
            cands.add(world.npcs.get(nid));
        }
        return matchCandidate(name, cands);
    }

    // ---------- command entry ----------

    public void handleCommand(String line) {
        if (finished) {
            return;
        }
        String text = line != null ? line.trim() : "";
        if (text.isEmpty()) {
            return;
        }

        Parser.Command cmd;
        try {
            cmd = Parser.parseCommand(text, world.synonyms);
        } catch (Parser.ParseError exc) {
            sink.write(msg(exc.key(), exc.kwargs()), "muted");
            return;
        }

        boolean handled;
        try {
            handled = dispatch(cmd);
        } catch (Ambiguous ignored) {
            sink.write(msg("ambiguous"), "muted");
            return;
        }

        if (handled) {
            state.turns += 1;
        }
    }

    private boolean dispatch(Parser.Command cmd) {
        String verb = cmd.verb;
        if ("help".equals(verb)) {
            doHelp();
            return false;
        }
        if ("look around".equals(verb)) {
            return doLook();
        }
        if ("go to".equals(verb)) {
            return doGo(cmd.obj != null ? cmd.obj : "");
        }
        if ("use".equals(verb)) {
            return doUse(cmd.obj != null ? cmd.obj : "", cmd.prep, cmd.obj2);
        }
        if ("check".equals(verb)) {
            return doCheck(cmd.obj != null ? cmd.obj : "");
        }
        if ("take".equals(verb)) {
            return doTake(cmd.obj != null ? cmd.obj : "");
        }
        if ("inventory".equals(verb)) {
            return doInventory();
        }
        if ("talk to".equals(verb)) {
            return doTalk(cmd.obj != null ? cmd.obj : "");
        }
        return false;
    }

    // ---------- actions ----------

    public boolean doLook() {
        Json.Value r = room();
        sink.blank();
        sink.write(r.getString("name"), "room");
        sink.write(fmt(r.getString("desc", "")));

        List<String> items = visibleItems();
        if (!items.isEmpty()) {
            sink.blank();
            sink.write("You notice:", "muted");
            for (String iid : items) {
                sink.write(BULLET + " [[highlight]]" + world.items.get(iid).getString("name") + "[[/]]");
            }
        }

        List<Json.Value> objects = visibleObjects();
        if (!objects.isEmpty()) {
            sink.blank();
            sink.write("You can approach:", "muted");
            for (Json.Value obj : objects) {
                sink.write(BULLET + " [[highlight]]" + obj.getString("name") + "[[/]]");
            }
        }

        List<String> enemies = presentEnemies();
        if (!enemies.isEmpty()) {
            sink.blank();
            for (String eid : enemies) {
                sink.write("A [[danger]]" + world.enemies.get(eid).getString("name") + "[[/]] is here.", "danger");
            }
        }

        Set<String> enemyIds = new HashSet<>(enemies);
        for (String nid : presentNpcs()) {
            if (enemyIds.contains(nid)) {
                continue;
            }
            sink.write("The [[dialogue]]" + world.npcs.get(nid).getString("name") + "[[/]] is here.");
        }

        List<String> ways = waysOut();
        sink.blank();
        if (!ways.isEmpty()) {
            sink.write("Ways out: " + String.join(", ", ways), "muted");
        } else {
            sink.write("No open passages from here.", "muted");
        }
        return true;
    }

    public List<String> waysOut() {
        List<String> out = new ArrayList<>();
        for (Json.Value ex : room().get("exits").asArray()) {
            String label = ex.getString("label", "");
            out.add(!label.isEmpty() ? label : roomLabel(ex.getString("to")));
        }
        for (Json.Value obj : visibleObjects()) {
            Json.Value use = obj.get("use");
            if ("door".equals(use.getString("type")) && state.opened.contains(obj.getString("id"))) {
                out.add(roomLabel(use.getString("goto", "")));
            }
        }
        return out;
    }

    private boolean matchesAny(String target, List<String> options) {
        String query = cleanTarget(target);
        if (query.isEmpty()) {
            return false;
        }
        List<String> normalized = new ArrayList<>();
        for (String opt : options) {
            if (opt != null && !opt.isEmpty()) {
                String cleaned = cleanTarget(opt);
                if (!cleaned.isEmpty()) {
                    normalized.add(cleaned);
                }
            }
        }
        for (String o : normalized) {
            if (query.equals(o)) {
                return true;
            }
        }
        int prefixCount = 0;
        for (String o : normalized) {
            if (o.startsWith(query)) {
                prefixCount++;
            }
        }
        return prefixCount == 1;
    }

    public boolean doGo(String target) {
        // 1. open passages
        for (Json.Value ex : room().get("exits").asArray()) {
            String dest = ex.getString("to");
            if (matchesAny(target, Arrays.asList(dest, roomLabel(dest), ex.getString("label", "")))) {
                moveTo(dest);
                return true;
            }
        }

        // 2. doors that are open
        for (Json.Value obj : visibleObjects()) {
            Json.Value use = obj.get("use");
            if ("door".equals(use.getString("type")) && state.opened.contains(obj.getString("id"))) {
                String dest = use.getString("goto", "");
                if (!dest.isEmpty() && matchesAny(target, Arrays.asList(dest, roomLabel(dest), obj.getString("name")))) {
                    moveTo(dest);
                    return true;
                }
            }
        }

        // 3. a closed door's destination
        for (Json.Value obj : visibleObjects()) {
            Json.Value use = obj.get("use");
            if ("door".equals(use.getString("type")) && !state.opened.contains(obj.getString("id"))) {
                String dest = use.getString("goto", "");
                if (!dest.isEmpty() && matchesAny(target, Arrays.asList(dest, roomLabel(dest)))) {
                    sink.write(msg("door_closed", Collections.singletonMap("door", obj.getString("name"))), "muted");
                    return false;
                }
            }
        }

        // 4. approach a highlighted object
        Json.Value obj = findObject(target);
        if (obj != null) {
            Json.Value use = obj.get("use");
            if ("door".equals(use.getString("type"))) {
                if (state.opened.contains(obj.getString("id"))) {
                    moveTo(use.getString("goto"));
                    return true;
                }
                sink.write(msg("door_closed", Collections.singletonMap("door", obj.getString("name"))), "muted");
                return false;
            }
            state.approached = obj.getString("id");
            sink.write(msg("walked", Collections.singletonMap("target", obj.getString("name"))), "muted");
            return true;
        }

        // 5. a room that exists but is not adjacent
        for (String rid : world.rooms.asObject().keySet()) {
            if (matchesAny(target, Arrays.asList(rid, roomLabel(rid)))) {
                sink.write(msg("cant_go"), "muted");
                return false;
            }
        }

        sink.write(msg("not_here"), "muted");
        return false;
    }

    public void moveTo(String dest) {
        state.room = dest;
        state.approached = null;
        sink.blank();
        sink.write(msg("entered", Collections.singletonMap("room", roomLabel(dest))), "muted");
        List<String> enemies = presentEnemies();
        if (!enemies.isEmpty()) {
            List<String> names = new ArrayList<>(enemies.size());
            for (String eid : enemies) {
                names.add(world.enemies.get(eid).getString("name"));
            }
            sink.write("The [[danger]]" + String.join(", ", names) + "[[/]] blocks your way.", "danger");
        }
        if (room().getBool("finish", false)) {
            finish();
        }
    }

    public boolean doUse(String obj, String prep, String obj2) {
        if (obj2 != null && !obj2.isEmpty()) {
            Json.Value source = findInventory(obj);
            Json.Value targetEnemy = findEnemy(obj2);
            Json.Value targetObject = findObject(obj2);

            if (source != null && targetEnemy != null
                    && "moon_charm".equals(source.getString("id"))
                    && "fire_demon".equals(targetEnemy.getString("id"))) {
                banish(targetEnemy);
                return true;
            }

            if (source != null && "weapon".equals(source.getString("kind"))) {
                if (targetEnemy != null) {
                    attack(source, targetEnemy);
                    return true;
                }
                if (findNpc(obj2) != null) {
                    sink.write(msg("cant_attack", Collections.singletonMap("target", obj2)), "muted");
                } else {
                    sink.write(msg("no_enemy", Collections.singletonMap("enemy", obj2)), "muted");
                }
                return false;
            }

            if (source != null && targetObject != null) {
                return unlockWith(source, targetObject);
            }

            sink.write(msg("nothing_happens"), "muted");
            return false;
        }

        Json.Value inv = findInventory(obj);
        if (inv != null) {
            return useItem(inv);
        }

        Json.Value target = findObject(obj);
        if (target != null) {
            return useObject(target);
        }

        if (findNpc(obj) != null || findEnemy(obj) != null) {
            sink.write(msg("cant_use"), "muted");
            return false;
        }

        sink.write(msg("not_here"), "muted");
        return false;
    }

    public boolean useItem(Json.Value item) {
        if ("weapon".equals(item.getString("kind"))) {
            sink.write(msg("ready_weapon", Collections.singletonMap("weapon", item.getString("name"))), "muted");
            return true;
        }
        if ("note".equals(item.getString("type"))) {
            sink.write(msg("read", Collections.singletonMap("item", item.getString("name"))), "muted");
            String body = item.getString("text", "");
            if (body.isEmpty()) {
                body = item.getString("desc", "");
            }
            sink.write(fmt(body), "dialogue");
            return true;
        }
        if ("key".equals(item.getString("type"))) {
            sink.write("You'll need to use that on something.", "muted");
            return true;
        }
        sink.write(fmt(item.getString("desc", "")), "muted");
        return true;
    }

    public boolean useObject(Json.Value obj) {
        Json.Value use = obj.get("use");
        String utype = use.getString("type", "");
        String oid = obj.getString("id");
        String oname = obj.getString("name");

        if ("door".equals(utype)) {
            String blocked = use.getString("blocked_by_enemy", "");
            if (!blocked.isEmpty() && presentEnemies().contains(blocked)) {
                sink.write(msg("door_blocked",
                        Collections.singletonMap("enemy", world.enemies.get(blocked).getString("name"))), "muted");
                return false;
            }
            if (state.opened.contains(oid)) {
                Map<String, String> args = new HashMap<>();
                args.put("door", oname);
                args.put("target", roomLabel(use.getString("goto", "")));
                sink.write(msg("already_open", args), "muted");
                return false;
            }
            String locked = use.getString("locked_by", "");
            if (!locked.isEmpty()) {
                if (state.inventory.contains(locked)) {
                    state.opened.add(oid);
                    Map<String, String> args = new HashMap<>();
                    args.put("door", oname);
                    args.put("item", world.items.get(locked).getString("name"));
                    sink.write(msg("unlocked", args), "good");
                    return true;
                }
                sink.write(msg("door_locked", Collections.singletonMap("door", oname)), "muted");
                return false;
            }
            state.opened.add(oid);
            sink.write(msg("opened", Collections.singletonMap("door", oname)), "good");
            sink.write("Beyond it you can see the " + roomLabel(use.getString("goto", "")) + ".", "muted");
            return true;
        }

        if ("ending".equals(utype)) {
            finish();
            return true;
        }

        if (!oid.equals(state.approached)) {
            sink.write(msg("need_approach", Collections.singletonMap("target", oname)), "muted");
            return false;
        }
        sink.write(fmt(obj.getString("check", "You see nothing special.")), "muted");
        for (Json.Value flag : use.get("set").asArray()) {
            state.flags.add(flag.asString());
        }
        return true;
    }

    public boolean unlockWith(Json.Value item, Json.Value obj) {
        Json.Value use = obj.get("use");
        if (!"door".equals(use.getString("type"))) {
            sink.write(msg("nothing_happens"), "muted");
            return false;
        }
        if (!use.getString("locked_by").equals(item.getString("id"))) {
            sink.write(msg("doesnt_fit"), "muted");
            return false;
        }
        String oid = obj.getString("id");
        String oname = obj.getString("name");
        if (state.opened.contains(oid)) {
            Map<String, String> args = new HashMap<>();
            args.put("door", oname);
            args.put("target", roomLabel(use.getString("goto", "")));
            sink.write(msg("already_open", args), "muted");
            return false;
        }
        String blocked = use.getString("blocked_by_enemy", "");
        if (!blocked.isEmpty() && presentEnemies().contains(blocked)) {
            sink.write(msg("door_blocked",
                    Collections.singletonMap("enemy", world.enemies.get(blocked).getString("name"))), "muted");
            return false;
        }
        state.opened.add(oid);
        Map<String, String> args = new HashMap<>();
        args.put("door", oname);
        args.put("item", item.getString("name"));
        sink.write(msg("unlocked", args), "good");
        return true;
    }

    public boolean doCheck(String target) {
        Json.Value inv = findInventory(target);
        if (inv != null) {
            sink.write(fmt(inv.getString("desc", "")), "muted");
            return true;
        }

        Json.Value item = findRoomItem(target);
        if (item != null) {
            sink.write(fmt(item.getString("desc", "")), "muted");
            return true;
        }

        Json.Value obj = findObject(target);
        if (obj != null) {
            if (!"door".equals(obj.get("use").getString("type")) && !obj.getString("id").equals(state.approached)) {
                sink.write(msg("need_approach", Collections.singletonMap("target", obj.getString("name"))), "muted");
                return false;
            }
            sink.write(fmt(obj.getString("check", "You see nothing special.")), "muted");
            return true;
        }

        Json.Value npc = findNpc(target);
        if (npc != null) {
            sink.write(fmt(npc.getString("desc", "")), "dialogue");
            return true;
        }

        Json.Value enemy = findEnemy(target);
        if (enemy != null) {
            sink.write(fmt(enemy.getString("desc", "")), "danger");
            return true;
        }

        sink.write(msg("not_here"), "muted");
        return false;
    }

    public boolean doTake(String target) {
        Json.Value item = findRoomItem(target);
        if (item == null) {
            if (findInventory(target) != null) {
                sink.write(msg("already_have"), "muted");
            } else {
                sink.write(msg("not_here"), "muted");
            }
            return false;
        }
        if (!item.getBool("takeable", false)) {
            sink.write(msg("not_takeable"), "muted");
            return false;
        }
        String iid = item.getString("id");
        state.taken.add(iid);
        state.inventory.add(iid);
        if (iid.equals(state.approached)) {
            state.approached = null;
        }
        sink.write(msg("took", Collections.singletonMap("item", item.getString("name"))), "good");
        return true;
    }

    public boolean doInventory() {
        sink.blank();
        sink.write(msg("inventory_header"), "room");
        if (state.inventory.isEmpty()) {
            sink.write(msg("inventory_empty"), "muted");
        } else {
            for (String iid : state.inventory) {
                sink.write(BULLET + " [[highlight]]" + world.items.get(iid).getString("name") + "[[/]]");
            }
        }
        showHearts();
        return true;
    }

    public void showHearts() {
        int hearts = Math.max(0, Math.min(state.hearts, maxHearts));
        String filled = repeatGlyph(HEART_FULL, hearts);
        String empty = repeatGlyph(HEART_EMPTY, maxHearts - hearts);
        String style = (hearts <= 1) ? "danger" : "good";
        sink.write("Hearts: " + filled + empty, style);
    }

    // ---------- combat ----------

    public void attack(Json.Value weapon, Json.Value enemy) {
        String eid = enemy.getString("id");
        if (weapon.getString("type").equals(enemy.getString("weakness"))) {
            state.defeated.add(eid);
            Map<String, String> args = new HashMap<>();
            args.put("weapon", weapon.getString("name"));
            args.put("enemy", enemy.getString("name"));
            sink.write(msg("correct_weapon", args), "good");
            if ("fire_demon".equals(eid)) {
                state.flags.add("defeated_fire_demon");
                finish();
            } else if ("ice_giant".equals(eid)) {
                state.flags.add("defeated_ice_giant");
            } else if ("goblin".equals(eid)) {
                state.flags.add("defeated_goblin");
            }
        } else {
            state.hearts -= 1;
            state.lastDamageSource = enemy.getString("name");
            Map<String, String> args = new HashMap<>();
            args.put("weapon", weapon.getString("name"));
            args.put("enemy", enemy.getString("name"));
            sink.write(msg("wrong_weapon", args), "bad");
            showHearts();
            if (state.hearts <= 0) {
                death();
            }
        }
    }

    public void banish(Json.Value enemy) {
        state.defeated.add(enemy.getString("id"));
        state.flags.add("banished_demon");
        sink.write("The moon charm flares white. The fire demon bows, unravels, and is gone.", "good");
        finish();
    }

    // ---------- dialogue ----------

    public boolean doTalk(String target) {
        Json.Value npc = findNpc(target);
        if (npc == null) {
            sink.write(msg("no_npc"), "muted");
            return false;
        }
        String nid = npc.getString("id");
        if (npc.getBool("one_shot", false)
                && (state.flags.contains("_completed_" + nid) || state.flags.contains("_failed_" + nid))) {
            sink.write(msg("npc_done", Collections.singletonMap("name", npc.getString("name"))), "muted");
            return false;
        }
        String dlgId = npc.getString("dialogue", "");
        Json.Value dlg = world.dialogues.find(dlgId);
        if (dlg == null) {
            sink.write(msg("npc_done", Collections.singletonMap("name", npc.getString("name"))), "muted");
            return false;
        }
        mode = "dialogue";
        dialogue = new DialogueContext(npc, dlgId, dlg.getString("start"), new ArrayList<>());
        showNode();
        return true;
    }

    private void showNode() {
        DialogueContext ctx = dialogue;
        Json.Value dlg = world.dialogues.get(ctx.dialogueId);
        Json.Value node = dlg.get("nodes").get(ctx.node);
        String speaker = node.getString("speaker", "");
        if (speaker.isEmpty()) {
            speaker = ctx.npc.getString("name");
        }

        sink.blank();
        sink.write(speaker + ":", "dialogue");
        sink.write(fmt(node.getString("text", "")), "dialogue");

        if (node.getBool("end", false)) {
            applyEffects(node);
            endDialogue(node.getBool("complete", false));
            return;
        }

        List<Json.Value> options = new ArrayList<>(node.get("options").asArray());
        if (options.isEmpty()) {
            endDialogue(false);
            return;
        }
        rng.shuffle(options);
        Json.Value leaveOpt = Json.Value.makeObject();
        leaveOpt.set("text", "Leave.");
        leaveOpt.set("leave", true);
        options.add(leaveOpt);
        ctx.options = options;

        sink.blank();
        for (int i = 0; i < ctx.options.size(); i++) {
            sink.write((i + 1) + ". " + fmt(ctx.options.get(i).getString("text")));
        }
    }

    private void applyEffects(Json.Value effects) {
        for (Json.Value flag : effects.get("set").asArray()) {
            state.flags.add(flag.asString());
        }
        for (Json.Value iidVal : effects.get("give").asArray()) {
            String iid = iidVal.asString();
            if (!state.inventory.contains(iid)) {
                state.inventory.add(iid);
                state.taken.add(iid);
                sink.write("You receive the [[item]]" + world.items.get(iid).getString("name") + "[[/]].", "good");
            }
        }
    }

    private void endDialogue(boolean success) {
        if (dialogue != null && dialogue.npc.getBool("one_shot", false)) {
            String nid = dialogue.npc.getString("id");
            state.flags.add(success ? ("_completed_" + nid) : ("_failed_" + nid));
        }
        mode = "normal";
        dialogue = null;
    }

    public void handleDialogue(String line) {
        if (finished || dialogue == null) {
            return;
        }
        String text = line != null ? line.trim() : "";
        if (!isAsciiDigits(text)) {
            sink.write(msg("invalid_choice"), "muted");
            return;
        }
        long index;
        try {
            index = Long.parseLong(text);
        } catch (NumberFormatException ignored) {
            sink.write(msg("invalid_choice"), "muted");
            return;
        }
        List<Json.Value> options = dialogue.options;
        if (index < 1 || index > options.size()) {
            sink.write(msg("invalid_choice"), "muted");
            return;
        }

        Json.Value option = options.get((int) (index - 1));
        state.turns += 1;
        if (option.getBool("leave", false)) {
            sink.write(msg("leave"), "muted");
            endDialogue(false);
            return;
        }

        applyEffects(option);
        String gotoNode = option.getString("goto", "");
        if (gotoNode.isEmpty()) {
            endDialogue(false);
            return;
        }
        dialogue.node = gotoNode;
        showNode();
    }

    // ---------- endings ----------

    public void finish() {
        Json.Value ending = null;
        for (Json.Value candidate : world.endings) {
            boolean allMet = true;
            for (Json.Value flagVal : candidate.get("requires_flags").asArray()) {
                if (!state.flags.contains(flagVal.asString())) {
                    allMet = false;
                    break;
                }
            }
            if (allMet) {
                ending = candidate;
                break;
            }
        }
        if (ending == null && !world.endings.isEmpty()) {
            ending = world.endings.get(world.endings.size() - 1);
        }

        state.outcome = "ending";
        state.endingId = (ending != null) ? ending.getString("id") : "unknown";
        sink.blank();
        sink.write(ending != null ? ending.getString("name", "Ending") : "Ending", "title");
        sink.write(fmt(ending != null ? ending.getString("text", "") : ""), "dialogue");
        finished = true;
        mode = "normal";
        dialogue = null;
    }

    public void death() {
        state.outcome = "death";
        sink.blank();
        sink.write(msg("death"), "danger");
        finished = true;
        mode = "normal";
        dialogue = null;
    }

    public void doHelp() {
        sink.blank();
        sink.write("Commands", "title");
        for (Json.Value entry : world.strings.get("help").asArray()) {
            sink.write(BULLET + " [[highlight]]" + entry.getString("command")
                    + "[[/]] " + EM_DASH + " " + entry.getString("desc"));
        }
    }
}
