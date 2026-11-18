#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "json.hpp"

namespace proglang {

struct Command {
    std::string verb;
    std::optional<std::string> obj;
    std::optional<std::string> prep;
    std::optional<std::string> obj2;

    bool operator==(const Command& other) const {
        return verb == other.verb &&
               obj == other.obj &&
               prep == other.prep &&
               obj2 == other.obj2;
    }

    bool operator!=(const Command& other) const {
        return !(*this == other);
    }
};

class ParseError : public std::runtime_error {
public:
    ParseError(std::string key, std::map<std::string, std::string> kwargs = {})
        : std::runtime_error(key), key_(std::move(key)), kwargs_(std::move(kwargs)) {}

    const std::string& key() const { return key_; }
    const std::map<std::string, std::string>& kwargs() const { return kwargs_; }

private:
    std::string key_;
    std::map<std::string, std::string> kwargs_;
};

std::string normalize_text(const std::string& text);
std::string strip_noise(const std::string& text, const std::vector<std::string>& noise);
std::vector<std::pair<std::string, std::string>> build_verb_index(const json::Value& synonyms);
Command parse_command(const std::string& line, const json::Value& synonyms);

}  // namespace proglang
