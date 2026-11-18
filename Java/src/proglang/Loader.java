package proglang;

import java.io.IOException;
import java.net.URISyntaxException;
import java.net.URL;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.security.CodeSource;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.Map;

/**
 * Load the shared JSON data into one World object the game can query.
 */
public final class Loader {
    private Loader() {}

    public static final class World {
        public final Json.Value meta;
        public final Json.Value items;
        public final Json.Value enemies;
        public final Json.Value npcs;
        public final Json.Value dialogues;
        public final Json.Value rooms;
        public final List<Json.Value> endings;
        public final Json.Value synonyms;
        public final Json.Value strings;
        public final Json.Value pronouns;
        public final Path dataDir;

        public World(Json.Value meta,
                     Json.Value items,
                     Json.Value enemies,
                     Json.Value npcs,
                     Json.Value dialogues,
                     Json.Value rooms,
                     List<Json.Value> endings,
                     Json.Value synonyms,
                     Json.Value strings,
                     Json.Value pronouns,
                     Path dataDir) {
            this.meta = meta;
            this.items = items;
            this.enemies = enemies;
            this.npcs = npcs;
            this.dialogues = dialogues;
            this.rooms = rooms;
            this.endings = endings;
            this.synonyms = synonyms;
            this.strings = strings;
            this.pronouns = pronouns;
            this.dataDir = dataDir;
        }
    }

    public static Path getAppDir() {
        try {
            CodeSource cs = Loader.class.getProtectionDomain().getCodeSource();
            if (cs != null) {
                URL loc = cs.getLocation();
                if (loc != null) {
                    Path p = Paths.get(loc.toURI()).toAbsolutePath().normalize();
                    if (Files.isRegularFile(p)) {
                        Path parent = p.getParent();
                        if (parent != null) {
                            return parent;
                        }
                    } else if (Files.isDirectory(p)) {
                        String name = p.getFileName() != null ? p.getFileName().toString() : "";
                        if (("classes".equals(name) || "test-classes".equals(name))
                                && p.getParent() != null
                                && "build".equals(p.getParent().getFileName() != null
                                        ? p.getParent().getFileName().toString()
                                        : "")
                                && p.getParent().getParent() != null) {
                            return p.getParent().getParent();
                        }
                        return p;
                    }
                }
            }
        } catch (URISyntaxException | SecurityException ignored) {
            // Fall back to current working directory below.
        }
        return Paths.get("").toAbsolutePath().normalize();
    }

    public static Path resolveDefaultDataDir() {
        Path appDir = getAppDir();
        Path cwd = Paths.get("").toAbsolutePath().normalize();

        List<Path> candidates = new ArrayList<>();
        if (appDir != null) {
            candidates.add(appDir.resolve("../data"));
            candidates.add(appDir.resolve("data"));
        }
        candidates.add(cwd.resolve("data"));
        candidates.add(cwd.resolve("../data"));

        for (Path cand : candidates) {
            Path norm = cand.toAbsolutePath().normalize();
            if (Files.isDirectory(norm) && Files.exists(norm.resolve("meta.json"))) {
                return norm;
            }
        }
        if (appDir != null) {
            return appDir.resolve("../data").toAbsolutePath().normalize();
        }
        return cwd.resolve("data").toAbsolutePath().normalize();
    }

    public static World loadWorld() throws IOException {
        return loadWorld(null);
    }

    public static World loadWorld(Path dataDir) throws IOException {
        Path base = (dataDir != null) ? dataDir : resolveDefaultDataDir();

        Json.Value meta = Json.parseFile(base.resolve("meta.json"));
        Json.Value weaponsDoc = Json.parseFile(base.resolve("weapons.json"));
        Json.Value itemsDoc = Json.parseFile(base.resolve("items.json"));
        Json.Value enemiesDoc = Json.parseFile(base.resolve("enemies.json"));
        Json.Value roomsDoc = Json.parseFile(base.resolve("rooms.json"));
        Json.Value dialogueDoc = Json.parseFile(base.resolve("dialogue.json"));
        Json.Value endingsDoc = Json.parseFile(base.resolve("endings.json"));
        Json.Value synonyms = Json.parseFile(base.resolve("synonyms.json"));
        Json.Value strings = Json.parseFile(base.resolve("strings.json"));
        Json.Value pronouns = Json.parseFile(base.resolve("pronouns.json"));

        Json.Value items = Json.Value.makeObject();
        for (Json.Value weaponVal : weaponsDoc.get("weapons").asArray()) {
            Json.Value weapon = weaponVal.deepCopy();
            weapon.set("kind", "weapon");
            weapon.setDefault("takeable", true);
            items.set(weapon.getString("id"), weapon);
        }
        for (Json.Value itemVal : itemsDoc.get("items").asArray()) {
            Json.Value item = itemVal.deepCopy();
            item.set("kind", "item");
            items.set(item.getString("id"), item);
        }

        Json.Value enemies = Json.Value.makeObject();
        for (Json.Value enemyVal : enemiesDoc.get("enemies").asArray()) {
            enemies.set(enemyVal.getString("id"), enemyVal);
        }

        Json.Value npcs = Json.Value.makeObject();
        for (Map.Entry<String, Json.Value> kv : dialogueDoc.get("npcs").asObject().entrySet()) {
            Json.Value npc = kv.getValue().deepCopy();
            npc.set("id", kv.getKey());
            npcs.set(kv.getKey(), npc);
        }

        List<Json.Value> endings = new ArrayList<>(endingsDoc.get("endings").asArray());
        endings.sort(Comparator.comparingLong(e -> e.getInt("priority", 999L)));

        return new World(
                meta,
                items,
                enemies,
                npcs,
                dialogueDoc.get("dialogues"),
                roomsDoc.get("rooms"),
                endings,
                synonyms,
                strings,
                pronouns,
                base
        );
    }

    public static String roomName(World world, String roomId) {
        Json.Value room = world.rooms.find(roomId);
        if (room == null) {
            return roomId;
        }
        return room.getString("name", roomId);
    }
}
