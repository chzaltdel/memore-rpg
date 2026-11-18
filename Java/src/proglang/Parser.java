package proglang;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Objects;
import java.util.Set;

/**
 * Pure command parser: text in, Command out. No I/O, no game state.
 */
public final class Parser {
    private Parser() {}

    public static final class Command {
        public final String verb;
        public final String obj;
        public final String prep;
        public final String obj2;

        public Command(String verb) {
            this(verb, null, null, null);
        }

        public Command(String verb, String obj) {
            this(verb, obj, null, null);
        }

        public Command(String verb, String obj, String prep, String obj2) {
            this.verb = verb;
            this.obj = obj;
            this.prep = prep;
            this.obj2 = obj2;
        }

        @Override
        public boolean equals(Object o) {
            if (this == o) return true;
            if (!(o instanceof Command)) return false;
            Command other = (Command) o;
            return Objects.equals(verb, other.verb)
                    && Objects.equals(obj, other.obj)
                    && Objects.equals(prep, other.prep)
                    && Objects.equals(obj2, other.obj2);
        }

        @Override
        public int hashCode() {
            return Objects.hash(verb, obj, prep, obj2);
        }

        @Override
        public String toString() {
            return "Command(" + verb + ", " + obj + ", " + prep + ", " + obj2 + ")";
        }
    }

    public static final class ParseError extends RuntimeException {
        private final String key;
        private final Map<String, String> kwargs;

        public ParseError(String key) {
            this(key, Collections.emptyMap());
        }

        public ParseError(String key, Map<String, String> kwargs) {
            super(key);
            this.key = key;
            this.kwargs = kwargs != null ? Collections.unmodifiableMap(new HashMap<>(kwargs)) : Collections.emptyMap();
        }

        public String key() {
            return key;
        }

        public Map<String, String> kwargs() {
            return kwargs;
        }
    }

    public static final class VerbEntry {
        public final String alias;
        public final String canonical;

        public VerbEntry(String alias, String canonical) {
            this.alias = alias;
            this.canonical = canonical;
        }
    }

    private static boolean isNoArgVerb(String verb) {
        return "look around".equals(verb) || "inventory".equals(verb) || "help".equals(verb);
    }

    private static int countWords(String s) {
        if (s == null || s.isEmpty()) {
            return 0;
        }
        int count = 0;
        boolean inWord = false;
        for (int i = 0; i < s.length(); i++) {
            if (Character.isWhitespace(s.charAt(i))) {
                inWord = false;
            } else if (!inWord) {
                count++;
                inWord = true;
            }
        }
        return count;
    }

    public static String normalizeText(String text) {
        if (text == null) {
            return "";
        }
        StringBuilder out = new StringBuilder(text.length());
        boolean inWs = true;
        for (int i = 0; i < text.length(); i++) {
            char ch = text.charAt(i);
            if (Character.isWhitespace(ch)) {
                if (!inWs) {
                    out.append(' ');
                    inWs = true;
                }
            } else {
                out.append(Character.toLowerCase(ch));
                inWs = false;
            }
        }
        if (out.length() > 0 && out.charAt(out.length() - 1) == ' ') {
            out.setLength(out.length() - 1);
        }
        return out.toString();
    }

    public static String stripNoise(String text, List<String> noise) {
        if (text == null || text.isEmpty()) {
            return "";
        }
        Set<String> noiseSet = new HashSet<>(noise);
        String[] words = text.trim().split("\\s+");
        StringBuilder out = new StringBuilder();
        for (String w : words) {
            if (!w.isEmpty() && !noiseSet.contains(w)) {
                if (out.length() > 0) {
                    out.append(' ');
                }
                out.append(w);
            }
        }
        return out.toString();
    }

    public static List<VerbEntry> buildVerbIndex(Json.Value synonyms) {
        List<VerbEntry> entries = new ArrayList<>();
        Json.Value verbs = synonyms.get("verbs");
        for (Map.Entry<String, Json.Value> kv : verbs.asObject().entrySet()) {
            String canonical = kv.getKey();
            for (Json.Value aliasVal : kv.getValue().asArray()) {
                entries.add(new VerbEntry(aliasVal.asString(), canonical));
            }
        }
        entries.sort((a, b) -> {
            int wa = countWords(a.alias);
            int wb = countWords(b.alias);
            if (wa != wb) {
                return Integer.compare(wb, wa);
            }
            return Integer.compare(b.alias.length(), a.alias.length());
        });
        return entries;
    }

    public static Command parseCommand(String line, Json.Value synonyms) {
        String text = normalizeText(line);
        if (text.isEmpty()) {
            throw new ParseError("unknown_command");
        }

        List<String> noise = new ArrayList<>();
        Json.Value noiseVal = synonyms.find("noise");
        if (noiseVal != null) {
            for (Json.Value w : noiseVal.asArray()) {
                noise.add(w.asString());
            }
        }

        List<String> preps = new ArrayList<>();
        Json.Value prepsVal = synonyms.find("prepositions");
        if (prepsVal != null) {
            for (Json.Value p : prepsVal.asArray()) {
                preps.add(p.asString());
            }
        } else {
            preps.addAll(Arrays.asList("on", "with"));
        }

        List<VerbEntry> index = buildVerbIndex(synonyms);
        for (VerbEntry entry : index) {
            String alias = entry.alias;
            String canonical = entry.canonical;

            String rest;
            if (text.equals(alias)) {
                rest = "";
            } else if (text.length() > alias.length()
                    && text.startsWith(alias)
                    && text.charAt(alias.length()) == ' ') {
                rest = text.substring(alias.length() + 1);
            } else {
                continue;
            }

            rest = stripNoise(rest, noise);

            if (isNoArgVerb(canonical)) {
                if (!rest.isEmpty()) {
                    throw new ParseError("unknown_command");
                }
                return new Command(canonical);
            }

            if (rest.isEmpty()) {
                throw new ParseError("missing_target",
                        Collections.singletonMap("verb", canonical.toUpperCase(Locale.ROOT)));
            }

            if ("use".equals(canonical)) {
                for (String prep : preps) {
                    String marker = " " + prep + " ";
                    int pos = rest.indexOf(marker);
                    if (pos != -1) {
                        String left = rest.substring(0, pos).trim();
                        String right = rest.substring(pos + marker.length()).trim();
                        if (!left.isEmpty() && !right.isEmpty()) {
                            return new Command("use", left, prep, right);
                        }
                    }
                }
                return new Command("use", rest);
            }

            return new Command(canonical, rest);
        }

        throw new ParseError("unknown_command");
    }
}
