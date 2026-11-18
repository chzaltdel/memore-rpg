package proglang;

import java.io.PrintStream;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * ANSI-aware renderer. Parses [[style]]text[[/]] markup and word-wraps.
 */
public final class Render {
    private Render() {}

    private static final Pattern MARKUP = Pattern.compile("\\[\\[([a-zA-Z0-9_]+)\\]\\](.*?)\\[\\[/\\]\\]", Pattern.DOTALL);

    public static final class Segment {
        public final String style;
        public final String text;

        public Segment(String style, String text) {
            this.style = style != null ? style : "";
            this.text = text != null ? text : "";
        }
    }

    public static final class StyledChar {
        public final String ch;
        public final String style;

        public StyledChar(String ch, String style) {
            this.ch = ch;
            this.style = style != null ? style : "";
        }
    }

    public interface Sink {
        void write(String text, String style);

        default void write(String text) {
            write(text, "");
        }

        default void write() {
            write("", "");
        }

        void blank();

        void block(String text);
    }

    public static List<Segment> parseSegments(String text) {
        List<Segment> segments = new ArrayList<>();
        if (text == null || text.isEmpty()) {
            return segments;
        }
        Matcher m = MARKUP.matcher(text);
        int pos = 0;
        while (m.find()) {
            if (m.start() > pos) {
                segments.add(new Segment("", text.substring(pos, m.start())));
            }
            segments.add(new Segment(m.group(1), m.group(2)));
            pos = m.end();
        }
        if (pos < text.length()) {
            segments.add(new Segment("", text.substring(pos)));
        }
        return segments;
    }

    public static String stripMarkup(String text) {
        if (text == null || text.isEmpty()) {
            return "";
        }
        StringBuilder out = new StringBuilder();
        for (Segment seg : parseSegments(text)) {
            out.append(seg.text);
        }
        return out.toString();
    }

    private static void flushWord(List<List<StyledChar>> lines,
                                  List<StyledChar> current,
                                  int[] currentLen,
                                  List<StyledChar> word,
                                  int width) {
        if (word.isEmpty()) {
            return;
        }
        int wlen = word.size();
        if (currentLen[0] > 0 && currentLen[0] + 1 + wlen > width) {
            lines.add(new ArrayList<>(current));
            current.clear();
            currentLen[0] = 0;
        }
        if (currentLen[0] > 0) {
            current.add(new StyledChar(" ", word.get(0).style));
            currentLen[0] += 1;
        }
        current.addAll(word);
        currentLen[0] += wlen;
        word.clear();
    }

    public static List<List<StyledChar>> wrapSegments(List<Segment> segments, int width) {
        List<List<StyledChar>> lines = new ArrayList<>();
        List<StyledChar> current = new ArrayList<>();
        int[] currentLen = new int[]{0};
        List<StyledChar> word = new ArrayList<>();

        for (Segment seg : segments) {
            String t = seg.text;
            for (int i = 0; i < t.length(); ) {
                int cp = t.codePointAt(i);
                int charCount = Character.charCount(cp);
                String ch = t.substring(i, i + charCount);
                i += charCount;

                if (cp == '\n') {
                    flushWord(lines, current, currentLen, word, width);
                    lines.add(new ArrayList<>(current));
                    current.clear();
                    currentLen[0] = 0;
                } else if (Character.isWhitespace(cp)) {
                    flushWord(lines, current, currentLen, word, width);
                } else {
                    word.add(new StyledChar(ch, seg.style));
                }
            }
        }
        flushWord(lines, current, currentLen, word, width);
        if (!current.isEmpty() || lines.isEmpty()) {
            lines.add(current);
        }
        return lines;
    }

    private static String styledRun(String text, String style, String tier) {
        String code = Ansi.styleCode(tier, style);
        if (!code.isEmpty()) {
            return "\u001B[" + code + "m" + text + "\u001B[0m";
        }
        return text;
    }

    public static String emitLine(List<StyledChar> chars, String tier) {
        if (chars == null || chars.isEmpty()) {
            return "";
        }
        StringBuilder out = new StringBuilder();
        String currentStyle = chars.get(0).style;
        StringBuilder buf = new StringBuilder(chars.get(0).ch);

        for (int i = 1; i < chars.size(); i++) {
            StyledChar sc = chars.get(i);
            if (!sc.style.equals(currentStyle)) {
                out.append(styledRun(buf.toString(), currentStyle, tier));
                buf.setLength(0);
                buf.append(sc.ch);
                currentStyle = sc.style;
            } else {
                buf.append(sc.ch);
            }
        }
        out.append(styledRun(buf.toString(), currentStyle, tier));
        return out.toString();
    }

    private static int detectTerminalColumns() {
        String colsEnv = System.getenv("COLUMNS");
        if (colsEnv != null && !colsEnv.isEmpty()) {
            try {
                int v = Integer.parseInt(colsEnv.trim());
                if (v > 0) {
                    return v;
                }
            } catch (NumberFormatException ignored) {
                // Fall back to default 80 columns.
            }
        }
        return 80;
    }

    public static final class Renderer implements Sink {
        private final String tier;
        private final PrintWriter out;
        private final int width;

        public Renderer() {
            this("16", System.out, null);
        }

        public Renderer(String tier, PrintStream stream, Integer width) {
            this(tier, new PrintWriter(stream != null ? stream : System.out, true, StandardCharsets.UTF_8), width);
        }

        public Renderer(String tier, PrintWriter writer, Integer width) {
            this.tier = tier != null ? tier : "16";
            this.out = writer != null
                    ? writer
                    : new PrintWriter(System.out, true, StandardCharsets.UTF_8);
            int resolved = (width != null) ? width : detectTerminalColumns();
            this.width = Math.max(40, resolved);
        }

        @Override
        public void write(String text, String style) {
            String effective = text != null ? text : "";
            if (style != null && !style.isEmpty() && !effective.contains("[[")) {
                effective = "[[" + style + "]]" + effective + "[[/]]";
            }
            for (List<StyledChar> lineChars : wrapSegments(parseSegments(effective), width)) {
                out.print(emitLine(lineChars, tier));
                out.print('\n');
            }
            out.flush();
        }

        public void line(String text, String style) {
            write(text, style);
        }

        public void line(String text) {
            write(text, "");
        }

        @Override
        public void blank() {
            out.print('\n');
            out.flush();
        }

        @Override
        public void block(String text) {
            String s = text != null ? text : "";
            String[] lines = s.split("\n", -1);
            for (String l : lines) {
                out.print(l);
                out.print('\n');
            }
            out.flush();
        }

        public void raw(String text) {
            if (text != null) {
                out.print(text);
                out.flush();
            }
        }

        public int width() {
            return width;
        }

        public String tier() {
            return tier;
        }
    }
}
