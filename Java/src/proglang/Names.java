package proglang;

/**
 * Player-name validation. ASCII only so the rule is identical in every port.
 */
public final class Names {
    private Names() {}

    public static final int MAX_LEN = 30;

    public static final class ValidationResult {
        public final String name;
        public final String error;

        public ValidationResult(String name, String error) {
            this.name = name;
            this.error = error;
        }
    }

    private static boolean isAsciiSpace(char ch) {
        return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f' || ch == '\u000B';
    }

    private static boolean isAllowedAscii(int ch) {
        return (ch >= 'a' && ch <= 'z')
                || (ch >= 'A' && ch <= 'Z')
                || (ch >= '0' && ch <= '9')
                || ch == ' '
                || ch == '-'
                || ch == '\'';
    }

    private static boolean isAsciiAlnum(int ch) {
        return (ch >= 'a' && ch <= 'z')
                || (ch >= 'A' && ch <= 'Z')
                || (ch >= '0' && ch <= '9');
    }

    public static String normalizeName(String raw) {
        if (raw == null) {
            return "";
        }
        StringBuilder out = new StringBuilder(raw.length());
        boolean inWs = true;
        for (int i = 0; i < raw.length(); i++) {
            char ch = raw.charAt(i);
            if (isAsciiSpace(ch) || Character.isWhitespace(ch)) {
                if (!inWs) {
                    out.append(' ');
                    inWs = true;
                }
            } else {
                out.append(ch);
                inWs = false;
            }
        }
        if (out.length() > 0 && out.charAt(out.length() - 1) == ' ') {
            out.setLength(out.length() - 1);
        }
        return out.toString();
    }

    public static ValidationResult validateName(String raw) {
        String name = normalizeName(raw);
        if (name.isEmpty()) {
            return new ValidationResult(null, "Your name cannot be empty.");
        }
        if (name.codePointCount(0, name.length()) > MAX_LEN) {
            return new ValidationResult(null, "Your name must be " + MAX_LEN + " characters or fewer.");
        }
        for (int i = 0; i < name.length(); ) {
            int cp = name.codePointAt(i);
            if (!isAllowedAscii(cp)) {
                return new ValidationResult(null, "Use only letters, numbers, spaces, hyphens, and apostrophes.");
            }
            i += Character.charCount(cp);
        }
        boolean hasAlnum = false;
        for (int i = 0; i < name.length(); i++) {
            if (isAsciiAlnum(name.charAt(i))) {
                hasAlnum = true;
                break;
            }
        }
        if (!hasAlnum) {
            return new ValidationResult(null, "Your name needs at least one letter or number.");
        }
        return new ValidationResult(name, null);
    }
}
