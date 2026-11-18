package proglang;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Minimal UTF-8 JSON parser and Value representation preserving object key insertion order.
 */
public final class Json {
    private Json() {}

    public enum Type {
        NULL,
        BOOL,
        INT,
        DOUBLE,
        STRING,
        ARRAY,
        OBJECT
    }

    public static final class Value {
        private static final Value NULL_SINGLETON = new Value(Type.NULL, false, 0L, 0.0, null, null, null);

        private Type type;
        private boolean boolVal;
        private long intVal;
        private double doubleVal;
        private String strVal;
        private List<Value> arrVal;
        private Map<String, Value> objVal;

        private Value(Type type,
                      boolean boolVal,
                      long intVal,
                      double doubleVal,
                      String strVal,
                      List<Value> arrVal,
                      Map<String, Value> objVal) {
            this.type = type;
            this.boolVal = boolVal;
            this.intVal = intVal;
            this.doubleVal = doubleVal;
            this.strVal = strVal;
            this.arrVal = arrVal;
            this.objVal = objVal;
        }

        public static Value ofNull() {
            return NULL_SINGLETON;
        }

        public static Value of(boolean b) {
            return new Value(Type.BOOL, b, 0L, 0.0, null, null, null);
        }

        public static Value of(long i) {
            return new Value(Type.INT, false, i, 0.0, null, null, null);
        }

        public static Value of(double d) {
            return new Value(Type.DOUBLE, false, 0L, d, null, null, null);
        }

        public static Value of(String s) {
            return new Value(Type.STRING, false, 0L, 0.0, s != null ? s : "", null, null);
        }

        public static Value makeArray() {
            return new Value(Type.ARRAY, false, 0L, 0.0, null, new ArrayList<>(), null);
        }

        public static Value makeArray(List<Value> items) {
            return new Value(Type.ARRAY, false, 0L, 0.0, null, items, null);
        }

        public static Value makeObject() {
            return new Value(Type.OBJECT, false, 0L, 0.0, null, null, new LinkedHashMap<>());
        }

        public static Value makeObject(Map<String, Value> entries) {
            return new Value(Type.OBJECT, false, 0L, 0.0, null, null, entries);
        }

        public Value deepCopy() {
            switch (type) {
                case NULL:
                    return NULL_SINGLETON;
                case BOOL:
                    return of(boolVal);
                case INT:
                    return of(intVal);
                case DOUBLE:
                    return of(doubleVal);
                case STRING:
                    return of(strVal);
                case ARRAY: {
                    List<Value> copy = new ArrayList<>(arrVal.size());
                    for (Value item : arrVal) {
                        copy.add(item.deepCopy());
                    }
                    return makeArray(copy);
                }
                case OBJECT: {
                    Map<String, Value> copy = new LinkedHashMap<>(objVal.size());
                    for (Map.Entry<String, Value> entry : objVal.entrySet()) {
                        copy.put(entry.getKey(), entry.getValue().deepCopy());
                    }
                    return makeObject(copy);
                }
                default:
                    return NULL_SINGLETON;
            }
        }

        public Type type() {
            return type;
        }

        public boolean isNull() {
            return type == Type.NULL;
        }

        public boolean isBool() {
            return type == Type.BOOL;
        }

        public boolean isInt() {
            return type == Type.INT;
        }

        public boolean isDouble() {
            return type == Type.DOUBLE;
        }

        public boolean isNumber() {
            return type == Type.INT || type == Type.DOUBLE;
        }

        public boolean isString() {
            return type == Type.STRING;
        }

        public boolean isArray() {
            return type == Type.ARRAY;
        }

        public boolean isObject() {
            return type == Type.OBJECT;
        }

        public boolean asBool(boolean def) {
            return type == Type.BOOL ? boolVal : def;
        }

        public boolean asBool() {
            return asBool(false);
        }

        public long asInt(long def) {
            if (type == Type.INT) return intVal;
            if (type == Type.DOUBLE) return (long) doubleVal;
            return def;
        }

        public long asInt() {
            return asInt(0L);
        }

        public double asDouble(double def) {
            if (type == Type.DOUBLE) return doubleVal;
            if (type == Type.INT) return (double) intVal;
            return def;
        }

        public double asDouble() {
            return asDouble(0.0);
        }

        public String asString() {
            return type == Type.STRING ? strVal : "";
        }

        public String asString(String def) {
            return type == Type.STRING ? strVal : def;
        }

        public List<Value> asArray() {
            return type == Type.ARRAY ? Collections.unmodifiableList(arrVal) : Collections.emptyList();
        }

        public List<Value> asArrayMut() {
            if (type != Type.ARRAY) {
                throw new IllegalStateException("JSON value is not an array");
            }
            return arrVal;
        }

        public Map<String, Value> asObject() {
            return type == Type.OBJECT ? Collections.unmodifiableMap(objVal) : Collections.emptyMap();
        }

        public Map<String, Value> asObjectMut() {
            if (type != Type.OBJECT) {
                throw new IllegalStateException("JSON value is not an object");
            }
            return objVal;
        }

        public boolean contains(String key) {
            return type == Type.OBJECT && objVal.containsKey(key);
        }

        public Value find(String key) {
            if (type != Type.OBJECT) {
                return null;
            }
            return objVal.get(key);
        }

        public Value get(String key) {
            Value found = find(key);
            return found != null ? found : NULL_SINGLETON;
        }

        public void set(String key, Value val) {
            if (type == Type.NULL && this != NULL_SINGLETON) {
                type = Type.OBJECT;
                objVal = new LinkedHashMap<>();
            }
            if (type != Type.OBJECT) {
                throw new IllegalStateException("JSON value is not an object");
            }
            objVal.put(key, val != null ? val : NULL_SINGLETON);
        }

        public void set(String key, String val) {
            set(key, of(val));
        }

        public void set(String key, boolean val) {
            set(key, of(val));
        }

        public void set(String key, long val) {
            set(key, of(val));
        }

        public void setDefault(String key, Value val) {
            if (!contains(key)) {
                set(key, val);
            }
        }

        public void setDefault(String key, boolean val) {
            if (!contains(key)) {
                set(key, val);
            }
        }

        public String getString(String key, String def) {
            Value v = find(key);
            if (v == null || v.isNull()) {
                return def;
            }
            return v.asString(def);
        }

        public String getString(String key) {
            return getString(key, "");
        }

        public boolean getBool(String key, boolean def) {
            Value v = find(key);
            if (v == null || v.isNull()) {
                return def;
            }
            return v.asBool(def);
        }

        public long getInt(String key, long def) {
            Value v = find(key);
            if (v == null || v.isNull()) {
                return def;
            }
            return v.asInt(def);
        }

        public boolean empty() {
            switch (type) {
                case NULL:
                    return true;
                case BOOL:
                    return !boolVal;
                case INT:
                    return intVal == 0L;
                case DOUBLE:
                    return doubleVal == 0.0;
                case STRING:
                    return strVal.isEmpty();
                case ARRAY:
                    return arrVal.isEmpty();
                case OBJECT:
                    return objVal.isEmpty();
                default:
                    return true;
            }
        }
    }

    private static final class Parser {
        private final String src;
        private int pos;

        Parser(String input) {
            this.src = input;
            this.pos = 0;
        }

        Value parse() {
            skipBom();
            skipWs();
            Value v = parseValue();
            skipWs();
            if (pos != src.length()) {
                throw new IllegalArgumentException("Trailing characters after JSON value");
            }
            return v;
        }

        private void skipBom() {
            if (!src.isEmpty() && src.charAt(0) == '\uFEFF') {
                pos = 1;
            }
        }

        private void skipWs() {
            while (pos < src.length()) {
                char c = src.charAt(pos);
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    pos++;
                } else {
                    break;
                }
            }
        }

        private char peek() {
            if (pos >= src.length()) {
                throw new IllegalArgumentException("Unexpected end of JSON input");
            }
            return src.charAt(pos);
        }

        private char get() {
            char c = peek();
            pos++;
            return c;
        }

        private void expect(char expected) {
            char c = get();
            if (c != expected) {
                throw new IllegalArgumentException("Expected '" + expected + "' in JSON");
            }
        }

        private Value parseValue() {
            skipWs();
            char c = peek();
            if (c == '{') return parseObject();
            if (c == '[') return parseArray();
            if (c == '"') return Value.of(parseString());
            if (c == 't') return parseLiteral("true", Value.of(true));
            if (c == 'f') return parseLiteral("false", Value.of(false));
            if (c == 'n') return parseLiteral("null", Value.ofNull());
            if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
            throw new IllegalArgumentException("Unexpected character in JSON: " + c);
        }

        private Value parseLiteral(String lit, Value val) {
            for (int i = 0; i < lit.length(); i++) {
                if (pos >= src.length() || src.charAt(pos) != lit.charAt(i)) {
                    throw new IllegalArgumentException("Invalid literal, expected " + lit);
                }
                pos++;
            }
            return val;
        }

        private int parseHex4() {
            if (pos + 4 > src.length()) {
                throw new IllegalArgumentException("Incomplete unicode escape in JSON string");
            }
            int code = 0;
            for (int i = 0; i < 4; i++) {
                char c = src.charAt(pos++);
                code <<= 4;
                if (c >= '0' && c <= '9') {
                    code |= (c - '0');
                } else if (c >= 'a' && c <= 'f') {
                    code |= (c - 'a' + 10);
                } else if (c >= 'A' && c <= 'F') {
                    code |= (c - 'A' + 10);
                } else {
                    throw new IllegalArgumentException("Invalid hex digit in unicode escape");
                }
            }
            return code;
        }

        private String parseString() {
            expect('"');
            StringBuilder out = new StringBuilder();
            while (pos < src.length()) {
                char c = get();
                if (c == '"') {
                    return out.toString();
                }
                if (c == '\\') {
                    char esc = get();
                    switch (esc) {
                        case '"':
                            out.append('"');
                            break;
                        case '\\':
                            out.append('\\');
                            break;
                        case '/':
                            out.append('/');
                            break;
                        case 'b':
                            out.append('\b');
                            break;
                        case 'f':
                            out.append('\f');
                            break;
                        case 'n':
                            out.append('\n');
                            break;
                        case 'r':
                            out.append('\r');
                            break;
                        case 't':
                            out.append('\t');
                            break;
                        case 'u':
                            out.append((char) parseHex4());
                            break;
                        default:
                            throw new IllegalArgumentException("Invalid escape sequence in JSON string");
                    }
                } else {
                    out.append(c);
                }
            }
            throw new IllegalArgumentException("Unterminated JSON string");
        }

        private Value parseNumber() {
            int start = pos;
            if (src.charAt(pos) == '-') {
                pos++;
            }
            boolean isFloat = false;
            int intDigits = 0;
            while (pos < src.length() && src.charAt(pos) >= '0' && src.charAt(pos) <= '9') {
                pos++;
                intDigits++;
            }
            if (intDigits == 0) {
                throw new IllegalArgumentException("Invalid JSON number");
            }
            if (pos < src.length() && src.charAt(pos) == '.') {
                isFloat = true;
                pos++;
                int fracDigits = 0;
                while (pos < src.length() && src.charAt(pos) >= '0' && src.charAt(pos) <= '9') {
                    pos++;
                    fracDigits++;
                }
                if (fracDigits == 0) {
                    throw new IllegalArgumentException("Invalid JSON fractional number");
                }
            }
            if (pos < src.length() && (src.charAt(pos) == 'e' || src.charAt(pos) == 'E')) {
                isFloat = true;
                pos++;
                if (pos < src.length() && (src.charAt(pos) == '+' || src.charAt(pos) == '-')) {
                    pos++;
                }
                int expDigits = 0;
                while (pos < src.length() && src.charAt(pos) >= '0' && src.charAt(pos) <= '9') {
                    pos++;
                    expDigits++;
                }
                if (expDigits == 0) {
                    throw new IllegalArgumentException("Invalid JSON exponent");
                }
            }
            String numStr = src.substring(start, pos);
            if (isFloat) {
                return Value.of(Double.parseDouble(numStr));
            }
            return Value.of(Long.parseLong(numStr));
        }

        private Value parseArray() {
            expect('[');
            List<Value> arr = new ArrayList<>();
            skipWs();
            if (peek() == ']') {
                get();
                return Value.makeArray(arr);
            }
            while (true) {
                arr.add(parseValue());
                skipWs();
                char c = get();
                if (c == ']') break;
                if (c != ',') throw new IllegalArgumentException("Expected ',' or ']' in JSON array");
            }
            return Value.makeArray(arr);
        }

        private Value parseObject() {
            expect('{');
            Map<String, Value> obj = new LinkedHashMap<>();
            skipWs();
            if (peek() == '}') {
                get();
                return Value.makeObject(obj);
            }
            while (true) {
                skipWs();
                String key = parseString();
                skipWs();
                expect(':');
                Value val = parseValue();
                obj.put(key, val);
                skipWs();
                char c = get();
                if (c == '}') break;
                if (c != ',') throw new IllegalArgumentException("Expected ',' or '}' in JSON object");
            }
            return Value.makeObject(obj);
        }
    }

    public static Value parse(String text) {
        return new Parser(text).parse();
    }

    public static Value parseFile(Path path) throws IOException {
        String content = Files.readString(path, StandardCharsets.UTF_8);
        return parse(content);
    }
}
