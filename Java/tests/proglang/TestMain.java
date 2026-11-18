package proglang;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * Standalone test suite matching python/tests/ and C++/tests/test_main.cpp.
 */
public final class TestMain {
    private TestMain() {}

    private static void check(boolean cond, String message) {
        if (!cond) {
            throw new AssertionError("Assertion failed: " + message);
        }
    }

    private static void checkEquals(Object expected, Object actual, String message) {
        if (!java.util.Objects.equals(expected, actual)) {
            throw new AssertionError(message + " (expected: " + expected + ", actual: " + actual + ")");
        }
    }

    private static final class CaptureSink implements Render.Sink {
        public final List<String> lines = new ArrayList<>();

        @Override
        public void write(String text, String style) {
            lines.add(text != null ? text : "");
        }

        @Override
        public void blank() {
            lines.add("");
        }

        @Override
        public void block(String text) {
            String s = text != null ? text : "";
            String[] split = s.split("\n", -1);
            Collections.addAll(lines, split);
        }

        public String plain() {
            StringBuilder out = new StringBuilder();
            for (int i = 0; i < lines.size(); i++) {
                if (i > 0) {
                    out.append('\n');
                }
                out.append(Render.stripMarkup(lines.get(i)));
            }
            return out.toString();
        }
    }

    private static void chooseOption(Game game, String needle) {
        check(game.dialogue != null, "dialogue must be active");
        List<Json.Value> options = game.dialogue.options;
        String lowNeedle = needle.toLowerCase(Locale.ROOT);
        for (int i = 0; i < options.size(); i++) {
            if (options.get(i).getString("text").toLowerCase(Locale.ROOT).contains(lowNeedle)) {
                game.handleDialogue(Integer.toString(i + 1));
                return;
            }
        }
        throw new AssertionError("option not found: " + needle);
    }

    private static GameState makeState(Loader.World world) {
        return new GameState("Alex", "they", 3, world.meta.getString("start"));
    }

    // ---------- test_rng ----------

    private static void testRngParity() {
        Rng a = new Rng(42L);
        Rng b = new Rng(42L);
        long[] expected5 = {565663470L, 3244226384L, 2504567229L, 903561869L, 4026996297L};
        List<Long> seqA = new ArrayList<>();
        List<Long> seqB = new ArrayList<>();
        for (int i = 0; i < 20; i++) {
            seqA.add(a.nextU32());
            seqB.add(b.nextU32());
        }
        checkEquals(seqA, seqB, "same seed must yield identical sequence");
        for (int i = 0; i < expected5.length; i++) {
            checkEquals(expected5[i], seqA.get(i), "PCG32 parity mismatch at index " + i);
        }

        Rng c = new Rng(1L);
        Rng d = new Rng(2L);
        List<Long> seqC = new ArrayList<>();
        List<Long> seqD = new ArrayList<>();
        for (int i = 0; i < 10; i++) {
            seqC.add(c.nextU32());
            seqD.add(d.nextU32());
        }
        check(!seqC.equals(seqD), "different seeds must yield different sequences");

        Rng rng = new Rng(7L);
        boolean seen1 = false;
        boolean seen2 = false;
        boolean seen3 = false;
        for (int i = 0; i < 200; i++) {
            int v = rng.randint(1, 3);
            check(v >= 1 && v <= 3, "randint out of range");
            if (v == 1) seen1 = true;
            if (v == 2) seen2 = true;
            if (v == 3) seen3 = true;
        }
        check(seen1 && seen2 && seen3, "randint should hit all values 1..3");

        List<Integer> s1 = new ArrayList<>(Arrays.asList(1, 2, 3, 4, 5));
        List<Integer> s2 = new ArrayList<>(Arrays.asList(1, 2, 3, 4, 5));
        Rng rngA = new Rng(99L);
        Rng rngB = new Rng(99L);
        rngA.shuffle(s1);
        rngB.shuffle(s2);
        checkEquals(s1, s2, "shuffle parity with same seed");
        Collections.sort(s1);
        checkEquals(Arrays.asList(1, 2, 3, 4, 5), s1, "shuffle must preserve elements");
    }

    // ---------- test_names ----------

    private static void testNames() {
        Names.ValidationResult r1 = Names.validateName("Alex");
        checkEquals("Alex", r1.name, "valid name Alex");
        check(r1.error == null, "valid name error should be null");

        Names.ValidationResult r2 = Names.validateName("  Jean-Luc  2  ");
        checkEquals("Jean-Luc 2", r2.name, "normalized whitespace name");
        check(r2.error == null, "valid name error should be null");

        Names.ValidationResult r3 = Names.validateName("O'Brien");
        checkEquals("O'Brien", r3.name, "valid name O'Brien");
        check(r3.error == null, "valid name error should be null");

        Names.ValidationResult empty = Names.validateName("   ");
        check(empty.name == null && empty.error != null, "empty name must fail");

        Names.ValidationResult tooLong = Names.validateName("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
        check(tooLong.name == null && tooLong.error != null, "31-char name must fail");

        for (String bad : Arrays.asList("Alex!", "a/b", "x>y", "Jos\u00e9")) {
            Names.ValidationResult res = Names.validateName(bad);
            check(res.name == null && res.error != null, "bad name must fail: " + bad);
        }

        Names.ValidationResult noAlnum = Names.validateName("---");
        check(noAlnum.name == null && noAlnum.error != null, "non-alnum name must fail");
    }

    // ---------- test_parser ----------

    private static void testParser(Loader.World world) {
        Json.Value syn = world.synonyms;

        checkEquals(new Parser.Command("look around"), Parser.parseCommand("look around", syn), "look around");
        checkEquals(new Parser.Command("look around"), Parser.parseCommand("look", syn), "look");
        checkEquals(new Parser.Command("look around"), Parser.parseCommand("  LOOK   AROUND  ", syn), "LOOK AROUND");

        checkEquals(new Parser.Command("go to", "hall"), Parser.parseCommand("go to the hall", syn), "go to the hall");
        checkEquals(new Parser.Command("go to", "hall"), Parser.parseCommand("go hall", syn), "go hall");

        checkEquals(new Parser.Command("use", "door"), Parser.parseCommand("use the door", syn), "use the door");
        checkEquals(
                new Parser.Command("use", "rusty key", "on", "front door"),
                Parser.parseCommand("use the rusty key on the front door", syn),
                "use rusty key on front door"
        );
        checkEquals(
                new Parser.Command("use", "sword", "on", "goblin"),
                Parser.parseCommand("use sword on the goblin", syn),
                "use sword on goblin"
        );

        checkEquals(new Parser.Command("take", "letter"), Parser.parseCommand("take the letter", syn), "take letter");
        checkEquals(new Parser.Command("check", "window"), Parser.parseCommand("check window", syn), "check window");

        checkEquals(new Parser.Command("inventory"), Parser.parseCommand("inventory", syn), "inventory");
        checkEquals(new Parser.Command("help"), Parser.parseCommand("help", syn), "help");

        boolean threwUnknown = false;
        try {
            Parser.parseCommand("dance wildly", syn);
        } catch (Parser.ParseError e) {
            checkEquals("unknown_command", e.key(), "unknown_command error key");
            threwUnknown = true;
        }
        check(threwUnknown, "unknown command must throw ParseError");

        boolean threwMissing = false;
        try {
            Parser.parseCommand("take", syn);
        } catch (Parser.ParseError e) {
            checkEquals("missing_target", e.key(), "missing_target error key");
            threwMissing = true;
        }
        check(threwMissing, "missing target must throw ParseError");
    }

    // ---------- test_summary & validate ----------

    private static void deleteRecursively(Path root) throws IOException {
        if (!Files.exists(root)) {
            return;
        }
        try (var stream = Files.walk(root)) {
            List<Path> paths = new ArrayList<>();
            stream.forEach(paths::add);
            Collections.reverse(paths);
            for (Path p : paths) {
                Files.deleteIfExists(p);
            }
        }
    }

    private static void testSummary(Loader.World world) throws IOException {
        check(Validate.validateWorld(world).isEmpty(), "world must validate cleanly");

        {
            GameState state = new GameState("Alex", "they", 0, "hall");
            state.outcome = "death";
            state.lastDamageSource = "goblin";
            state.turns = 12;
            state.flags.addAll(Arrays.asList("spared_goblin", "defeated_ice_giant", "_secret"));
            String text = Summary.buildSummary(world, state);
            check(text.contains("Player: Alex (they/them)"), "death summary player");
            check(text.contains("Outcome: Death"), "death summary outcome");
            check(text.contains("Cause: goblin"), "death summary cause");
            check(text.contains("Turns: 12"), "death summary turns");
            check(text.contains("Flags: defeated_ice_giant, spared_goblin"), "death summary sorted flags");
            check(!text.contains("_secret"), "internal flags hidden");
        }

        {
            GameState state = new GameState("Alex", "he", 2, "gate");
            state.outcome = "ending";
            state.endingId = "mercy";
            String text = Summary.buildSummary(world, state);
            check(text.contains("Outcome: Ending \u2014 The Quiet Mercy [mercy]"), "ending summary outcome");
            check(text.contains("Flags: none"), "ending summary empty flags");
        }

        checkEquals("Jean-Luc_2", Summary.sanitizeFilename("Jean-Luc 2"), "sanitize Jean-Luc 2");
        checkEquals("O'Brien", Summary.sanitizeFilename("O'Brien"), "sanitize O'Brien");
        checkEquals("player", Summary.sanitizeFilename("   "), "sanitize spaces");

        {
            Path tmp = Files.createTempDirectory("memore_rpg_java_test_runs");
            try {
                GameState state = new GameState("Alex", "they", 1, "hall");
                state.outcome = "ending";
                state.endingId = "flight";
                Path path = Summary.writeSummary(world, state, tmp);
                check(Files.exists(path), "summary file must exist");
                String content = Files.readString(path, StandardCharsets.UTF_8);
                check(content.startsWith("=== PENDING"), "summary file header");
                check(!content.contains("\r"), "summary file must use LF line endings");
            } finally {
                deleteRecursively(tmp);
            }
        }
    }

    // ---------- test_game ----------

    private static void testGame(Loader.World world) {
        // 1. look lists room
        {
            GameState st = makeState(world);
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("look around");
            String text = sink.plain();
            check(text.contains("Bedroom"), "look lists Bedroom");
            check(text.contains("letter"), "look lists letter");
            check(text.contains("rusty key"), "look lists rusty key");
            check(text.contains("window"), "look lists window");
        }

        // 2. take and inventory
        {
            GameState st = makeState(world);
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("take letter");
            check(st.inventory.contains("letter"), "letter in inventory");
            g.handleCommand("inventory");
            check(sink.plain().contains("letter"), "inventory shows letter");
        }

        // 3. door requires use then go
        {
            GameState st = makeState(world);
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("go to hall");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("closed"), "door closed message");
            g.handleCommand("use door");
            g.handleCommand("go to hall");
            checkEquals("hall", st.room, "moved to hall");
        }

        // 4. blocked door
        {
            GameState st = makeState(world);
            st.room = "hall";
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use front door");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("goblin"), "blocked by goblin");
            check(!st.opened.contains("front_door"), "front_door remains closed");
        }

        // 5. correct weapon
        {
            GameState st = makeState(world);
            st.room = "hall";
            st.inventory.add("sword");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use sword on goblin");
            check(st.defeated.contains("goblin"), "goblin defeated");
            checkEquals(3, st.hearts, "hearts preserved");
        }

        // 6. wrong weapon costs heart
        {
            GameState st = makeState(world);
            st.room = "hall";
            st.inventory.add("axe");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use axe on goblin");
            checkEquals(2, st.hearts, "wrong weapon costs 1 heart");
            check(!st.defeated.contains("goblin"), "goblin not defeated");
        }

        // 7. three wrong guesses kill
        {
            GameState st = makeState(world);
            st.room = "hall";
            st.inventory.add("axe");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            for (int i = 0; i < 3; i++) {
                g.handleCommand("use axe on goblin");
            }
            checkEquals(0, st.hearts, "0 hearts on death");
            checkEquals("death", st.outcome, "outcome is death");
            check(g.finished, "game is finished");
        }

        // 8. check requires approach
        {
            GameState st = makeState(world);
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("check window");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("walk over"), "need approach");
            g.handleCommand("go to window");
            g.handleCommand("check window");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("courtyard"), "window check reveals courtyard");
        }

        // 9. locked cellar
        {
            GameState st = makeState(world);
            st.room = "hall";
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use stairs");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("locked"), "stairs locked");
            st.inventory.add("rusty_key");
            g.handleCommand("use stairs");
            check(st.opened.contains("stairs"), "stairs unlocked");
        }

        // 10. hermit gift and one-shot
        {
            GameState st = makeState(world);
            st.room = "courtyard";
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("talk to hermit");
            checkEquals("dialogue", g.mode, "dialogue mode active");
            chooseOption(g, "Tell me what I am facing");
            chooseOption(g, "I will. Thank you");
            checkEquals("normal", g.mode, "returned to normal mode");
            check(st.inventory.contains("moon_charm"), "received moon_charm");
            check(st.flags.contains("hermit_gift"), "hermit_gift flag set");
            g.handleCommand("talk to hermit");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("nothing more to say"), "hermit one-shot done");
        }

        // 11. leaving hermit early locks gift
        {
            GameState st = makeState(world);
            st.room = "courtyard";
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("talk to hermit");
            chooseOption(g, "Leave");
            check(st.flags.contains("_failed_hermit"), "_failed_hermit set");
            g.handleCommand("talk to hermit");
            check(sink.plain().toLowerCase(Locale.ROOT).contains("nothing more to say"), "hermit refuses second talk");
            check(!st.inventory.contains("moon_charm"), "no moon_charm after leaving");
        }

        // 12. spare goblin unlocks passage
        {
            GameState st = makeState(world);
            st.room = "hall";
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("talk to goblin");
            chooseOption(g, "Lower your blade");
            check(st.flags.contains("spared_goblin"), "spared_goblin flag set");
            check(!g.presentEnemies().contains("goblin"), "goblin no longer enemy");
            st.room = "courtyard";
            boolean foundSecret = false;
            for (Json.Value o : g.visibleObjects()) {
                if ("secret_passage".equals(o.getString("id"))) {
                    foundSecret = true;
                    break;
                }
            }
            check(foundSecret, "secret_passage visible in courtyard");
        }

        // 13. mercy ending
        {
            GameState st = makeState(world);
            st.room = "gate";
            st.inventory.add("moon_charm");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use moon_charm on fire demon");
            checkEquals("ending", st.outcome, "mercy ending outcome");
            checkEquals("mercy", st.endingId, "mercy ending id");
        }

        // 14. conqueror ending
        {
            GameState st = makeState(world);
            st.room = "gate";
            st.inventory.add("flaming_sword");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use flaming sword on fire demon");
            checkEquals("ending", st.outcome, "conqueror ending outcome");
            checkEquals("conqueror", st.endingId, "conqueror ending id");
        }

        // 15. flight ending
        {
            GameState st = makeState(world);
            st.room = "road";
            st.flags.add("spared_goblin");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.finish();
            checkEquals("ending", st.outcome, "flight ending outcome");
            checkEquals("flight", st.endingId, "flight ending id");
        }

        // 16. name and pronoun templates
        {
            GameState st = makeState(world);
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            checkEquals("Hello Alex, they.", g.fmt("Hello {name}, {they}."), "name and pronoun fmt");
        }

        // 17. noise words in target names and destination room names
        {
            GameState st = makeState(world);
            st.room = "courtyard";
            st.flags.add("spared_goblin");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use passage behind the fountain");
            check(st.opened.contains("secret_passage"), "secret_passage opened via noisy name");
            g.handleCommand("go to passage behind the fountain");
            checkEquals("road", st.room, "moved to road via noisy passage name");
            checkEquals("ending", st.outcome, "flight ending outcome");
            checkEquals("flight", st.endingId, "flight ending id");
        }
        {
            GameState st = makeState(world);
            st.room = "courtyard";
            st.flags.add("spared_goblin");
            CaptureSink sink = new CaptureSink();
            Game g = new Game(world, st, sink, new Rng(1234L));
            g.handleCommand("use passage behind the fountain");
            g.handleCommand("go to the long road");
            checkEquals("road", st.room, "moved to road via noisy room name");
            checkEquals("ending", st.outcome, "flight ending outcome");
            checkEquals("flight", st.endingId, "flight ending id");
        }
    }

    // ---------- test_ansi & render ----------

    private static void testAnsiAndRender() {
        Map<String, String> envMono = new HashMap<>();
        envMono.put("NO_COLOR", "1");
        checkEquals("mono", Ansi.detectTier(false, envMono), "NO_COLOR detects mono");

        Map<String, String> envTc = new HashMap<>();
        envTc.put("COLORTERM", "truecolor");
        checkEquals("truecolor", Ansi.detectTier(false, envTc), "COLORTERM detects truecolor");

        Map<String, String> env256 = new HashMap<>();
        env256.put("TERM", "xterm-256color");
        checkEquals("256", Ansi.detectTier(false, env256), "TERM detects 256");

        checkEquals("Hello world!", Render.stripMarkup("Hello [[good]]world[[/]]!"), "stripMarkup");
    }

    public static void main(String[] args) throws IOException {
        Loader.World world = Loader.loadWorld();
        testRngParity();
        testNames();
        testParser(world);
        testSummary(world);
        testGame(world);
        testAnsiAndRender();
        System.out.println("All Java tests passed!");
    }
}
