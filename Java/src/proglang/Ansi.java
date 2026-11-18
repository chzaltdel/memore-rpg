package proglang;

import java.util.Collections;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

/**
 * ANSI style table and terminal capability detection.
 */
public final class Ansi {
    private Ansi() {}

    public static final Map<String, Map<String, String>> STYLE_CODES;

    static {
        Map<String, Map<String, String>> table = new HashMap<>();
        table.put("title", tiers("1;97", "1;97", "1;38;2;240;225;170"));
        table.put("room", tiers("1;96", "1;96", "1;38;2;120;220;220"));
        table.put("item", tiers("33", "33", "38;2;220;190;90"));
        table.put("danger", tiers("1;91", "196", "1;38;2;240;90;90"));
        table.put("dialogue", tiers("36", "45", "38;2;130;200;255"));
        table.put("muted", tiers("90", "245", "38;2;140;140;140"));
        table.put("highlight", tiers("90", "245", "38;2;155;155;160"));
        table.put("good", tiers("92", "82", "38;2;120;220;120"));
        table.put("bad", tiers("91", "196", "1;38;2;230;90;90"));
        STYLE_CODES = Collections.unmodifiableMap(table);
    }

    private static Map<String, String> tiers(String c16, String c256, String cTruecolor) {
        Map<String, String> m = new HashMap<>();
        m.put("16", c16);
        m.put("256", c256);
        m.put("truecolor", cTruecolor);
        return Collections.unmodifiableMap(m);
    }

    public static String detectTier(boolean noColor) {
        return detectTier(noColor, System.getenv());
    }

    public static String detectTier(boolean noColor, Map<String, String> env) {
        Map<String, String> effectiveEnv = env != null ? env : System.getenv();
        String noColorEnv = effectiveEnv.get("NO_COLOR");
        if (noColor || (noColorEnv != null && !noColorEnv.isEmpty())) {
            return "mono";
        }
        String term = effectiveEnv.getOrDefault("TERM", "");
        if ("dumb".equals(term)) {
            return "mono";
        }
        String colorterm = effectiveEnv.getOrDefault("COLORTERM", "").toLowerCase(Locale.ROOT);
        if ("truecolor".equals(colorterm) || "24bit".equals(colorterm)) {
            return "truecolor";
        }
        if (term.contains("256")) {
            return "256";
        }
        return "16";
    }

    public static String styleCode(String tier, String style) {
        if (style == null || style.isEmpty() || "mono".equals(tier)) {
            return "";
        }
        Map<String, String> byTier = STYLE_CODES.get(style);
        if (byTier == null) {
            return "";
        }
        return byTier.getOrDefault(tier, "");
    }
}
