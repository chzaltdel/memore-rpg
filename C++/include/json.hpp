#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace proglang::json {

class Value {
public:
    enum class Type {
        Null,
        Bool,
        Int,
        Double,
        String,
        Array,
        Object
    };

    using ArrayType = std::vector<Value>;
    using ObjectType = std::vector<std::pair<std::string, Value>>;

    Value() : type_(Type::Null) {}
    Value(std::nullptr_t) : type_(Type::Null) {}
    Value(bool b) : type_(Type::Bool), bool_val_(b) {}
    Value(int i) : type_(Type::Int), int_val_(i) {}
    Value(int64_t i) : type_(Type::Int), int_val_(i) {}
    Value(double d) : type_(Type::Double), double_val_(d) {}
    Value(const char* s) : type_(Type::String), str_val_(s ? s : "") {}
    Value(std::string s) : type_(Type::String), str_val_(std::move(s)) {}
    Value(ArrayType arr) : type_(Type::Array), arr_val_(std::move(arr)) {}
    Value(ObjectType obj) : type_(Type::Object), obj_val_(std::move(obj)) {}

    static Value make_array() { return Value(ArrayType{}); }
    static Value make_object() { return Value(ObjectType{}); }

    Type type() const { return type_; }
    bool is_null() const { return type_ == Type::Null; }
    bool is_bool() const { return type_ == Type::Bool; }
    bool is_int() const { return type_ == Type::Int; }
    bool is_double() const { return type_ == Type::Double; }
    bool is_number() const { return type_ == Type::Int || type_ == Type::Double; }
    bool is_string() const { return type_ == Type::String; }
    bool is_array() const { return type_ == Type::Array; }
    bool is_object() const { return type_ == Type::Object; }

    bool as_bool(bool def = false) const {
        if (type_ == Type::Bool) return bool_val_;
        return def;
    }

    int64_t as_int(int64_t def = 0) const {
        if (type_ == Type::Int) return int_val_;
        if (type_ == Type::Double) return static_cast<int64_t>(double_val_);
        return def;
    }

    double as_double(double def = 0.0) const {
        if (type_ == Type::Double) return double_val_;
        if (type_ == Type::Int) return static_cast<double>(int_val_);
        return def;
    }

    const std::string& as_string() const {
        static const std::string empty;
        return type_ == Type::String ? str_val_ : empty;
    }

    std::string as_string(const std::string& def) const {
        return type_ == Type::String ? str_val_ : def;
    }

    const ArrayType& as_array() const {
        static const ArrayType empty;
        return type_ == Type::Array ? arr_val_ : empty;
    }

    ArrayType& as_array_mut() {
        if (type_ != Type::Array) {
            throw std::runtime_error("JSON value is not an array");
        }
        return arr_val_;
    }

    const ObjectType& as_object() const {
        static const ObjectType empty;
        return type_ == Type::Object ? obj_val_ : empty;
    }

    ObjectType& as_object_mut() {
        if (type_ != Type::Object) {
            throw std::runtime_error("JSON value is not an object");
        }
        return obj_val_;
    }

    bool contains(const std::string& key) const {
        return find(key) != nullptr;
    }

    const Value* find(const std::string& key) const {
        if (type_ != Type::Object) return nullptr;
        for (const auto& kv : obj_val_) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    Value* find_mut(const std::string& key) {
        if (type_ != Type::Object) return nullptr;
        for (auto& kv : obj_val_) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    const Value& operator[](const std::string& key) const {
        static const Value null_val;
        const Value* found = find(key);
        return found ? *found : null_val;
    }

    Value& operator[](const std::string& key) {
        if (type_ == Type::Null) {
            type_ = Type::Object;
        }
        if (type_ != Type::Object) {
            throw std::runtime_error("JSON value is not an object");
        }
        for (auto& kv : obj_val_) {
            if (kv.first == key) return kv.second;
        }
        obj_val_.emplace_back(key, Value{});
        return obj_val_.back().second;
    }

    void set(const std::string& key, Value val) {
        (*this)[key] = std::move(val);
    }

    void set_default(const std::string& key, Value val) {
        if (!contains(key)) {
            (*this)[key] = std::move(val);
        }
    }

    std::string get_string(const std::string& key, const std::string& def = "") const {
        const Value* v = find(key);
        if (!v || v->is_null()) return def;
        return v->as_string(def);
    }

    bool get_bool(const std::string& key, bool def = false) const {
        const Value* v = find(key);
        if (!v || v->is_null()) return def;
        return v->as_bool(def);
    }

    int64_t get_int(const std::string& key, int64_t def = 0) const {
        const Value* v = find(key);
        if (!v || v->is_null()) return def;
        return v->as_int(def);
    }

    bool empty() const {
        switch (type_) {
            case Type::Null: return true;
            case Type::Bool: return !bool_val_;
            case Type::Int: return int_val_ == 0;
            case Type::Double: return double_val_ == 0.0;
            case Type::String: return str_val_.empty();
            case Type::Array: return arr_val_.empty();
            case Type::Object: return obj_val_.empty();
        }
        return true;
    }

private:
    Type type_ = Type::Null;
    bool bool_val_ = false;
    int64_t int_val_ = 0;
    double double_val_ = 0.0;
    std::string str_val_;
    ArrayType arr_val_;
    ObjectType obj_val_;
};

class Parser {
public:
    explicit Parser(const std::string& input) : src_(input), pos_(0) {}

    Value parse() {
        skip_bom();
        skip_ws();
        Value v = parse_value();
        skip_ws();
        if (pos_ != src_.size()) {
            throw std::runtime_error("Trailing characters after JSON value");
        }
        return v;
    }

private:
    const std::string& src_;
    std::size_t pos_;

    void skip_bom() {
        if (src_.size() >= 3 &&
            static_cast<unsigned char>(src_[0]) == 0xEF &&
            static_cast<unsigned char>(src_[1]) == 0xBB &&
            static_cast<unsigned char>(src_[2]) == 0xBF) {
            pos_ = 3;
        }
    }

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) {
            throw std::runtime_error("Unexpected end of JSON input");
        }
        return src_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    void expect(char expected) {
        char c = get();
        if (c != expected) {
            throw std::runtime_error(std::string("Expected '") + expected + "' in JSON");
        }
    }

    Value parse_value() {
        skip_ws();
        char c = peek();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return Value(parse_string());
        if (c == 't') return parse_literal("true", Value(true));
        if (c == 'f') return parse_literal("false", Value(false));
        if (c == 'n') return parse_literal("null", Value(nullptr));
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        throw std::runtime_error("Unexpected character in JSON");
    }

    Value parse_literal(const char* lit, Value val) {
        for (const char* p = lit; *p; ++p) {
            if (pos_ >= src_.size() || src_[pos_] != *p) {
                throw std::runtime_error(std::string("Invalid literal, expected ") + lit);
            }
            ++pos_;
        }
        return val;
    }

    static uint32_t parse_hex4(const std::string& s, std::size_t& pos) {
        if (pos + 4 > s.size()) {
            throw std::runtime_error("Incomplete unicode escape in JSON string");
        }
        uint32_t code = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s[pos++];
            code <<= 4;
            if (c >= '0' && c <= '9') code |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') code |= static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') code |= static_cast<uint32_t>(c - 'A' + 10);
            else throw std::runtime_error("Invalid hex digit in unicode escape");
        }
        return code;
    }

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7Fu) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }

    std::string parse_string() {
        expect('"');
        std::string out;
        while (pos_ < src_.size()) {
            char c = get();
            if (c == '"') {
                return out;
            }
            if (c == '\\') {
                char esc = get();
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        uint32_t cp = parse_hex4(src_, pos_);
                        if (cp >= 0xD800u && cp <= 0xDBFFu) {
                            if (pos_ + 2 <= src_.size() && src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                uint32_t low = parse_hex4(src_, pos_);
                                if (low >= 0xDC00u && low <= 0xDFFFu) {
                                    cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                                }
                            }
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        throw std::runtime_error("Invalid escape sequence in JSON string");
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    Value parse_number() {
        std::size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        bool is_float = false;
        while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
            ++pos_;
        }
        if (pos_ < src_.size() && src_[pos_] == '.') {
            is_float = true;
            ++pos_;
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                ++pos_;
            }
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) {
                ++pos_;
            }
            while (pos_ < src_.size() && src_[pos_] >= '0' && src_[pos_] <= '9') {
                ++pos_;
            }
        }
        std::string num_str = src_.substr(start, pos_ - start);
        if (is_float) {
            char* endptr = nullptr;
            double val = std::strtod(num_str.c_str(), &endptr);
            if (endptr != num_str.c_str() + num_str.size()) {
                throw std::runtime_error("Invalid JSON floating-point number");
            }
            return Value(val);
        }
        char* endptr = nullptr;
        long long val = std::strtoll(num_str.c_str(), &endptr, 10);
        if (endptr != num_str.c_str() + num_str.size()) {
            throw std::runtime_error("Invalid JSON integer");
        }
        return Value(static_cast<int64_t>(val));
    }

    Value parse_array() {
        expect('[');
        Value::ArrayType arr;
        skip_ws();
        if (peek() == ']') {
            get();
            return Value(std::move(arr));
        }
        while (true) {
            arr.push_back(parse_value());
            skip_ws();
            char c = get();
            if (c == ']') break;
            if (c != ',') throw std::runtime_error("Expected ',' or ']' in JSON array");
        }
        return Value(std::move(arr));
    }

    Value parse_object() {
        expect('{');
        Value::ObjectType obj;
        skip_ws();
        if (peek() == '}') {
            get();
            return Value(std::move(obj));
        }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            expect(':');
            Value val = parse_value();
            bool updated = false;
            for (auto& kv : obj) {
                if (kv.first == key) {
                    kv.second = std::move(val);
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                obj.emplace_back(std::move(key), std::move(val));
            }
            skip_ws();
            char c = get();
            if (c == '}') break;
            if (c != ',') throw std::runtime_error("Expected ',' or '}' in JSON object");
        }
        return Value(std::move(obj));
    }
};

inline Value parse(const std::string& text) {
    Parser p(text);
    return p.parse();
}

inline Value parse_file(const std::string& path) {
    std::ifstream fh(path, std::ios::binary);
    if (!fh) {
        throw std::runtime_error("Unable to open JSON file: " + path);
    }
    std::ostringstream ss;
    ss << fh.rdbuf();
    return parse(ss.str());
}

}  // namespace proglang::json
