#include "names.hpp"

#include <cctype>

namespace proglang {

namespace {

bool is_allowed_ascii(unsigned char ch) {
    return (ch >= 'a' && ch <= 'z') ||
           (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9') ||
           ch == ' ' || ch == '-' || ch == '\'';
}

bool is_ascii_alnum(unsigned char ch) {
    return (ch >= 'a' && ch <= 'z') ||
           (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9');
}

std::size_t utf8_codepoint_length(const std::string& s) {
    std::size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0u) != 0x80u) {
            ++count;
        }
    }
    return count;
}

}  // namespace

std::string normalize_name(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool in_ws = true;  // true initially trims leading whitespace
    for (unsigned char ch : raw) {
        if (std::isspace(ch)) {
            if (!in_ws) {
                out.push_back(' ');
                in_ws = true;
            }
        } else {
            out.push_back(static_cast<char>(ch));
            in_ws = false;
        }
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

std::pair<std::optional<std::string>, std::optional<std::string>> validate_name(
    const std::string& raw) {
    std::string name = normalize_name(raw);
    if (name.empty()) {
        return {std::nullopt, "Your name cannot be empty."};
    }
    if (utf8_codepoint_length(name) > NAME_MAX_LEN) {
        return {std::nullopt,
                "Your name must be " + std::to_string(NAME_MAX_LEN) + " characters or fewer."};
    }
    for (unsigned char ch : name) {
        if (!is_allowed_ascii(ch)) {
            return {std::nullopt,
                    "Use only letters, numbers, spaces, hyphens, and apostrophes."};
        }
    }
    bool has_alnum = false;
    for (unsigned char ch : name) {
        if (is_ascii_alnum(ch)) {
            has_alnum = true;
            break;
        }
    }
    if (!has_alnum) {
        return {std::nullopt, "Your name needs at least one letter or number."};
    }
    return {name, std::nullopt};
}

}  // namespace proglang
