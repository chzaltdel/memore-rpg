#include "ansi.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <unordered_map>

namespace proglang {

namespace {

std::string get_env_var(const char* name, const std::map<std::string, std::string>* env) {
    if (env) {
        auto it = env->find(name);
        return it != env->end() ? it->second : "";
    }
    const char* val = std::getenv(name);
    return val ? std::string(val) : "";
}

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

const std::unordered_map<std::string, std::unordered_map<std::string, std::string>>& style_table() {
    static const std::unordered_map<std::string, std::unordered_map<std::string, std::string>> table = {
        {"title",     {{"16", "1;97"}, {"256", "1;97"}, {"truecolor", "1;38;2;240;225;170"}}},
        {"room",      {{"16", "1;96"}, {"256", "1;96"}, {"truecolor", "1;38;2;120;220;220"}}},
        {"item",      {{"16", "33"},   {"256", "33"},   {"truecolor", "38;2;220;190;90"}}},
        {"danger",    {{"16", "1;91"}, {"256", "196"},  {"truecolor", "1;38;2;240;90;90"}}},
        {"dialogue",  {{"16", "36"},   {"256", "45"},   {"truecolor", "38;2;130;200;255"}}},
        {"muted",     {{"16", "90"},   {"256", "245"},  {"truecolor", "38;2;140;140;140"}}},
        {"highlight", {{"16", "90"},   {"256", "245"},  {"truecolor", "38;2;155;155;160"}}},
        {"good",      {{"16", "92"},   {"256", "82"},   {"truecolor", "38;2;120;220;120"}}},
        {"bad",       {{"16", "91"},   {"256", "196"},  {"truecolor", "1;38;2;230;90;90"}}},
    };
    return table;
}

}  // namespace

std::string detect_tier(bool no_color, const std::map<std::string, std::string>* env) {
    if (no_color || !get_env_var("NO_COLOR", env).empty()) {
        return "mono";
    }
    std::string term = get_env_var("TERM", env);
    if (term == "dumb") {
        return "mono";
    }
    std::string colorterm = to_lower_ascii(get_env_var("COLORTERM", env));
    if (colorterm == "truecolor" || colorterm == "24bit") {
        return "truecolor";
    }
    if (term.find("256") != std::string::npos) {
        return "256";
    }
    return "16";
}

std::string style_code(const std::string& tier, const std::string& style) {
    if (style.empty() || tier == "mono") {
        return "";
    }
    const auto& table = style_table();
    auto sit = table.find(style);
    if (sit == table.end()) {
        return "";
    }
    auto tit = sit->second.find(tier);
    return tit != sit->second.end() ? tit->second : "";
}

}  // namespace proglang
