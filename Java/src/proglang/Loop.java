package proglang;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.security.SecureRandom;
import java.util.List;
import java.util.Locale;

/**
 * CLI entry point, menu, character creation, and the run loop.
 */
public final class Loop {
    private Loop() {}

    private static final String HEART_FULL = "\u2665";
    private static final String HEART_EMPTY = "\u2661";

    private static final class EofException extends RuntimeException {}

    public static final class CliArgs {
        public Path data = null;
        public boolean noColor = false;
        public Long seed = null;
        public Integer width = null;
        public Path runsDir = null;
        public boolean validate = false;
        public boolean showHelp = false;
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

    private static String readLine(BufferedReader in, PrintWriter out, String prompt) {
        out.print(prompt);
        out.flush();
        try {
            String line = in.readLine();
            if (line == null) {
                throw new EofException();
            }
            return line;
        } catch (IOException exc) {
            throw new EofException();
        }
    }

    private static long randomSeedU32() {
        return new SecureRandom().nextInt() & 0xFFFFFFFFL;
    }

    private static void printHelp(PrintWriter out) {
        out.print(
                "usage: proglang [-h] [--data DATA] [--no-color] [--seed SEED] [--width WIDTH]\n"
                        + "                [--runs-dir RUNS_DIR] [--validate]\n\n"
                        + "PENDING - a terminal text adventure\n\n"
                        + "options:\n"
                        + "  -h, --help           show this help message and exit\n"
                        + "  --data DATA          path to the data directory\n"
                        + "  --no-color           disable ANSI colour\n"
                        + "  --seed SEED          fixed RNG seed (for testing)\n"
                        + "  --width WIDTH        wrap width (defaults to terminal width)\n"
                        + "  --runs-dir RUNS_DIR  where to write run summaries\n"
                        + "  --validate           validate content and exit\n"
        );
        out.flush();
    }

    private static String parseCli(String[] argv, CliArgs args) {
        for (int i = 0; i < argv.length; i++) {
            String arg = argv[i];
            String key = arg;
            String inlineVal = null;
            int eq = arg.indexOf('=');
            if (eq != -1 && arg.startsWith("--")) {
                key = arg.substring(0, eq);
                inlineVal = arg.substring(eq + 1);
            }

            if ("-h".equals(key) || "--help".equals(key)) {
                args.showHelp = true;
                return null;
            } else if ("--no-color".equals(key)) {
                args.noColor = true;
            } else if ("--validate".equals(key)) {
                args.validate = true;
            } else if ("--data".equals(key)) {
                String val;
                if (inlineVal != null) {
                    val = inlineVal;
                } else {
                    if (i + 1 >= argv.length) {
                        return "argument " + key + ": expected one argument";
                    }
                    val = argv[++i];
                }
                args.data = Paths.get(val);
            } else if ("--runs-dir".equals(key)) {
                String val;
                if (inlineVal != null) {
                    val = inlineVal;
                } else {
                    if (i + 1 >= argv.length) {
                        return "argument " + key + ": expected one argument";
                    }
                    val = argv[++i];
                }
                args.runsDir = Paths.get(val);
            } else if ("--seed".equals(key)) {
                String val;
                if (inlineVal != null) {
                    val = inlineVal;
                } else {
                    if (i + 1 >= argv.length) {
                        return "argument " + key + ": expected one argument";
                    }
                    val = argv[++i];
                }
                try {
                    args.seed = Long.parseLong(val);
                } catch (NumberFormatException ignored) {
                    return "argument --seed: invalid int value: '" + val + "'";
                }
            } else if ("--width".equals(key)) {
                String val;
                if (inlineVal != null) {
                    val = inlineVal;
                } else {
                    if (i + 1 >= argv.length) {
                        return "argument " + key + ": expected one argument";
                    }
                    val = argv[++i];
                }
                try {
                    args.width = Integer.parseInt(val);
                } catch (NumberFormatException ignored) {
                    return "argument --width: invalid int value: '" + val + "'";
                }
            } else {
                return "unrecognized arguments: " + arg;
            }
        }
        return null;
    }

    public static String heartsPrompt(GameState state, int maxHearts) {
        int hearts = Math.max(0, Math.min(state.hearts, maxHearts));
        StringBuilder out = new StringBuilder("[");
        for (int i = 0; i < hearts; i++) {
            out.append(HEART_FULL);
        }
        for (int i = 0; i < maxHearts - hearts; i++) {
            out.append(HEART_EMPTY);
        }
        out.append("] ");
        return out.toString();
    }

    private static String[] createCharacter(Loader.World world,
                                            Render.Renderer renderer,
                                            BufferedReader in,
                                            PrintWriter out) {
        renderer.blank();
        renderer.write("Create your character", "title");

        String name;
        while (true) {
            String raw = readLine(in, out, "Name: ");
            Names.ValidationResult res = Names.validateName(raw);
            if (res.name != null) {
                name = res.name;
                break;
            }
            renderer.write(res.error, "bad");
        }

        List<Json.Value> sets = world.pronouns.get("sets").asArray();
        renderer.blank();
        renderer.write("Pronouns:", "muted");
        for (int i = 0; i < sets.size(); i++) {
            renderer.write("  " + (i + 1) + ". " + sets.get(i).getString("display"));
        }

        String pronounId;
        while (true) {
            String raw = readLine(in, out, "Choose 1-" + sets.size() + ": ")
                    .trim().toLowerCase(Locale.ROOT);
            if (isAsciiDigits(raw)) {
                long idx;
                try {
                    idx = Long.parseLong(raw);
                } catch (NumberFormatException ignored) {
                    idx = -1;
                }
                if (idx >= 1 && idx <= sets.size()) {
                    pronounId = sets.get((int) (idx - 1)).getString("id");
                    break;
                }
            }
            String matchedId = null;
            for (Json.Value entry : sets) {
                if (entry.getString("id").equals(raw)) {
                    matchedId = entry.getString("id");
                    break;
                }
            }
            if (matchedId != null) {
                pronounId = matchedId;
                break;
            }
            renderer.write("Choose one of the listed numbers.", "muted");
        }

        return new String[]{name, pronounId};
    }

    private static void showMenu(Render.Renderer renderer) {
        renderer.blank();
        renderer.write("1. Start", "highlight");
        renderer.write("2. Exit", "highlight");
    }

    private static void playRun(Loader.World world,
                                Render.Renderer renderer,
                                CliArgs args,
                                BufferedReader in,
                                PrintWriter out) {
        String[] identity = createCharacter(world, renderer, in, out);
        String name = identity[0];
        String pronounId = identity[1];

        long seed = (args.seed != null) ? args.seed : randomSeedU32();
        Rng rng = new Rng(seed);

        GameState state = new GameState(
                name,
                pronounId,
                (int) world.meta.getInt("hearts", 3L),
                world.meta.getString("start")
        );
        Game game = new Game(world, state, renderer, rng);

        renderer.blank();
        String intro = world.meta.getString("intro", "");
        if (!intro.isEmpty()) {
            renderer.write(game.fmt(intro), "muted");
        }
        renderer.blank();

        while (!game.finished) {
            String line = readLine(in, out, heartsPrompt(state, game.maxHearts));
            if ("dialogue".equals(game.mode)) {
                game.handleDialogue(line);
            } else {
                game.handleCommand(line);
            }
        }

        renderer.blank();
        String summary = Summary.buildSummary(world, state);
        renderer.block(summary);

        try {
            Path path = Summary.writeSummary(world, state, args.runsDir);
            renderer.block("Run saved to " + path);
        } catch (IOException | RuntimeException exc) {
            renderer.write("Could not save the run record: " + exc.getMessage(), "bad");
        }

        readLine(in, out, "[Press Enter to return to the menu]");
    }

    private static void configureWindowsConsole() {
        String os = System.getProperty("os.name", "").toLowerCase(Locale.ROOT);
        if (!os.contains("win") || System.console() == null) {
            return;
        }
        try {
            new ProcessBuilder("cmd.exe", "/c", "chcp 65001 >nul")
                    .inheritIO()
                    .start()
                    .waitFor();
        } catch (IOException | InterruptedException ignored) {
            if (ignored instanceof InterruptedException) {
                Thread.currentThread().interrupt();
            }
        }
    }

    public static int runMain(String[] argv) {
        PrintWriter out = new PrintWriter(System.out, true, StandardCharsets.UTF_8);
        PrintWriter err = new PrintWriter(System.err, true, StandardCharsets.UTF_8);
        BufferedReader in = new BufferedReader(new InputStreamReader(System.in, StandardCharsets.UTF_8));

        CliArgs args = new CliArgs();
        String cliError = parseCli(argv, args);
        if (cliError != null) {
            err.print("proglang: error: " + cliError + "\n");
            err.flush();
            return 2;
        }
        if (args.showHelp) {
            printHelp(out);
            return 0;
        }

        Loader.World world;
        try {
            world = Loader.loadWorld(args.data);
        } catch (Exception exc) {
            err.print("data error: " + exc.getMessage() + "\n");
            err.flush();
            return 2;
        }

        List<String> errors = Validate.validateWorld(world);
        if (!errors.isEmpty()) {
            for (String error : errors) {
                err.print("data error: " + error + "\n");
            }
            err.flush();
            return 2;
        }
        if (args.validate) {
            out.print("content OK\n");
            out.flush();
            return 0;
        }

        configureWindowsConsole();

        String tier = Ansi.detectTier(args.noColor);
        Render.Renderer renderer = new Render.Renderer(tier, out, args.width);

        renderer.write(world.meta.getString("title", "PENDING"), "title");
        renderer.write("A terminal text adventure.", "muted");

        try {
            while (true) {
                showMenu(renderer);
                String choice = readLine(in, out, "> ").trim().toLowerCase(Locale.ROOT);
                if ("1".equals(choice) || "start".equals(choice) || "s".equals(choice)) {
                    playRun(world, renderer, args, in, out);
                } else if ("2".equals(choice) || "exit".equals(choice) || "q".equals(choice)) {
                    break;
                } else {
                    renderer.write("Choose 1 or 2.", "muted");
                }
            }
        } catch (EofException ignored) {
            renderer.blank();
            renderer.write("Goodbye.", "muted");
            return 0;
        }

        renderer.blank();
        renderer.write("Goodbye.", "muted");
        return 0;
    }
}
