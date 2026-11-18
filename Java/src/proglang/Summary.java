package proglang;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Locale;

/**
 * Run summary construction and .txt persistence.
 */
public final class Summary {
    private Summary() {}

    private static final String EM_DASH = "\u2014";
    private static final DateTimeFormatter STAMP_FORMAT = DateTimeFormatter.ofPattern("yyyyMMdd-HHmmss");

    private static boolean isAsciiAlnum(char ch) {
        return (ch >= 'a' && ch <= 'z')
                || (ch >= 'A' && ch <= 'Z')
                || (ch >= '0' && ch <= '9');
    }

    public static Json.Value pronounSet(Loader.World world, String pronounId) {
        List<Json.Value> sets = world.pronouns.get("sets").asArray();
        for (Json.Value entry : sets) {
            if (entry.getString("id").equals(pronounId)) {
                return entry;
            }
        }
        return sets.get(0);
    }

    public static String formatDuration(double seconds) {
        int total = Math.max(0, (int) seconds);
        int hours = total / 3600;
        int rem = total % 3600;
        int minutes = rem / 60;
        int secs = rem % 60;
        return String.format(Locale.ROOT, "%02d:%02d:%02d", hours, minutes, secs);
    }

    public static List<String> visibleFlags(GameState state) {
        List<String> out = new ArrayList<>();
        for (String f : state.flags) {
            if (f.isEmpty() || f.charAt(0) != '_') {
                out.add(f);
            }
        }
        Collections.sort(out);
        return out;
    }

    public static String buildSummary(Loader.World world, GameState state) {
        String title = world.meta.getString("title", "PENDING");
        Json.Value pron = pronounSet(world, state.pronounId);

        List<String> lines = new ArrayList<>();
        lines.add("=== " + title + " " + EM_DASH + " Run Summary ===");
        lines.add("Player: " + state.playerName + " (" + pron.getString("display") + ")");

        if ("ending".equals(state.outcome)) {
            Json.Value ending = null;
            String targetEid = state.endingId != null ? state.endingId : "";
            for (Json.Value e : world.endings) {
                if (e.getString("id").equals(targetEid)) {
                    ending = e;
                    break;
                }
            }
            String name = (ending != null) ? ending.getString("name") : targetEid;
            String eid = (ending != null) ? ending.getString("id") : "unknown";
            lines.add("Outcome: Ending " + EM_DASH + " " + name + " [" + eid + "]");
        } else {
            lines.add("Outcome: Death");
            String cause = (state.lastDamageSource != null && !state.lastDamageSource.isEmpty())
                    ? state.lastDamageSource
                    : "unknown";
            lines.add("Cause: " + cause);
        }

        lines.add("Turns: " + state.turns);
        double elapsed = (System.nanoTime() - state.startTimeNanos) / 1_000_000_000.0;
        lines.add("Play time: " + formatDuration(elapsed));

        List<String> flags = visibleFlags(state);
        String flagsStr = flags.isEmpty() ? "none" : String.join(", ", flags);
        lines.add("Flags: " + flagsStr);

        return String.join("\n", lines);
    }

    public static String sanitizeFilename(String name) {
        StringBuilder out = new StringBuilder(name.length());
        for (int i = 0; i < name.length(); i++) {
            char ch = name.charAt(i);
            if (isAsciiAlnum(ch) || ch == '-' || ch == '\'') {
                out.append(ch);
            } else {
                out.append('_');
            }
        }
        int start = 0;
        while (start < out.length() && out.charAt(start) == '_') {
            start++;
        }
        int end = out.length();
        while (end > start && out.charAt(end - 1) == '_') {
            end--;
        }
        String cleaned = out.substring(start, end);
        return cleaned.isEmpty() ? "player" : cleaned;
    }

    public static Path writeSummary(Loader.World world, GameState state, Path runsDir) throws IOException {
        Path base = (runsDir != null) ? runsDir : Loader.getAppDir().resolve("runs");
        Files.createDirectories(base);

        String stamp = LocalDateTime.now().format(STAMP_FORMAT);
        String stem = stamp + "_" + sanitizeFilename(state.playerName);

        Path path = base.resolve(stem + ".txt");
        int counter = 2;
        while (Files.exists(path)) {
            path = base.resolve(stem + "-" + counter + ".txt");
            counter++;
        }

        String text = buildSummary(world, state) + "\n";
        Files.writeString(path, text, StandardCharsets.UTF_8);
        return path;
    }
}
