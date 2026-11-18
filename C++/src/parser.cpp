#include "parser.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_set>

namespace proglang {

namespace {

bool is_no_arg_verb(const std::string& verb) {
    return verb == "look around" || verb == "inventory" || verb == "help";
}

std::size_t count_words(const std::string& s) {
    std::istringstream iss(s);
    std::string word;
    std::size_t count = 0;
    while (iss >> word) {
        ++count;
    }
    return count;
}

std::string to_upper_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return s;
}

std::string trim_ascii(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

}  // namespace

std::string normalize_text(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool in_ws = true;
    for (unsigned char ch : text) {
        if (std::isspace(ch)) {
            if (!in_ws) {
                out.push_back(' ');
                in_ws = true;
            }
        } else {
            out.push_back(static_cast<char>(std::tolower(ch)));
            in_ws = false;
        }
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

std::string strip_noise(const std::string& text, const std::vector<std::string>& noise) {
    std::unordered_set<std::string> noise_set(noise.begin(), noise.end());
    std::istringstream iss(text);
    std::string word;
    std::string out;
    while (iss >> word) {
        if (noise_set.find(word) == noise_set.end()) {
            if (!out.empty()) out.push_back(' ');
            out += word;
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> build_verb_index(const json::Value& synonyms) {
    std::vector<std::pair<std::string, std::string>> entries;
    const json::Value& verbs = synonyms["verbs"];
    for (const auto& kv : verbs.as_object()) {
        const std::string& canonical = kv.first;
        for (const auto& alias_val : kv.second.as_array()) {
            entries.emplace_back(alias_val.as_string(), canonical);
        }
    }
    std::stable_sort(entries.begin(), entries.end(),
                     [](const auto& a, const auto& b) {
                         std::size_t wa = count_words(a.first);
                         std::size_t wb = count_words(b.first);
                         if (wa != wb) return wa > wb;
                         return a.first.size() > b.first.size();
                     });
    return entries;
}

Command parse_command(const std::string& line, const json::Value& synonyms) {
    std::string text = normalize_text(line);
    if (text.empty()) {
        throw ParseError("unknown_command");
    }

    std::vector<std::string> noise;
    if (const json::Value* noise_val = synonyms.find("noise")) {
        for (const auto& w : noise_val->as_array()) {
            noise.push_back(w.as_string());
        }
    }

    std::vector<std::string> preps;
    if (const json::Value* preps_val = synonyms.find("prepositions")) {
        for (const auto& p : preps_val->as_array()) {
            preps.push_back(p.as_string());
        }
    } else {
        preps = {"on", "with"};
    }

    auto index = build_verb_index(synonyms);
    for (const auto& entry : index) {
        const std::string& alias = entry.first;
        const std::string& canonical = entry.second;

        std::string rest;
        if (text == alias) {
            rest = "";
        } else if (text.size() > alias.size() &&
                   text.compare(0, alias.size(), alias) == 0 &&
                   text[alias.size()] == ' ') {
            rest = text.substr(alias.size() + 1);
        } else {
            continue;
        }

        rest = strip_noise(rest, noise);

        if (is_no_arg_verb(canonical)) {
            if (!rest.empty()) {
                throw ParseError("unknown_command");
            }
            return Command{canonical, std::nullopt, std::nullopt, std::nullopt};
        }

        if (rest.empty()) {
            throw ParseError("missing_target", {{"verb", to_upper_ascii(canonical)}});
        }

        if (canonical == "use") {
            for (const std::string& prep : preps) {
                std::string marker = " " + prep + " ";
                std::size_t pos = rest.find(marker);
                if (pos != std::string::npos) {
                    std::string left = trim_ascii(rest.substr(0, pos));
                    std::string right = trim_ascii(rest.substr(pos + marker.size()));
                    if (!left.empty() && !right.empty()) {
                        return Command{"use", left, prep, right};
                    }
                }
            }
            return Command{"use", rest, std::nullopt, std::nullopt};
        }

        return Command{canonical, rest, std::nullopt, std::nullopt};
    }

    throw ParseError("unknown_command");
}

}  // namespace proglang
