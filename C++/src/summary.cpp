#include "summary.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace proglang {

namespace fs = std::filesystem;

namespace {

constexpr const char* UTF8_EM_DASH = "\xe2\x80\x94";

bool is_ascii_alnum(unsigned char ch) {
    return (ch >= 'a' && ch <= 'z') ||
           (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9');
}

}  // namespace

const json::Value& pronoun_set(const World& world, const std::string& pronoun_id) {
    const auto& sets = world.pronouns["sets"].as_array();
    for (const auto& entry : sets) {
        if (entry.get_string("id") == pronoun_id) {
            return entry;
        }
    }
    return sets[0];
}

std::string format_duration(double seconds) {
    int total = std::max(0, static_cast<int>(seconds));
    int hours = total / 3600;
    int rem = total % 3600;
    int minutes = rem / 60;
    int secs = rem % 60;
    std::ostringstream oss;
    oss << std::setfill('0')
        << std::setw(2) << hours << ':'
        << std::setw(2) << minutes << ':'
        << std::setw(2) << secs;
    return oss.str();
}

std::vector<std::string> visible_flags(const GameState& state) {
    std::vector<std::string> out;
    for (const auto& f : state.flags) {
        if (f.empty() || f[0] != '_') {
            out.push_back(f);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string build_summary(const World& world, const GameState& state) {
    std::string title = world.meta.get_string("title", "PENDING");
    const json::Value& pron = pronoun_set(world, state.pronoun_id);

    std::vector<std::string> lines;
    lines.push_back("=== " + title + " " + UTF8_EM_DASH + " Run Summary ===");
    lines.push_back("Player: " + state.player_name + " (" + pron.get_string("display") + ")");

    if (state.outcome.has_value() && *state.outcome == "ending") {
        const json::Value* ending = nullptr;
        std::string target_eid = state.ending_id.value_or("");
        for (const auto& e : world.endings) {
            if (e.get_string("id") == target_eid) {
                ending = &e;
                break;
            }
        }
        std::string name = ending ? ending->get_string("name") : target_eid;
        std::string eid = ending ? ending->get_string("id") : "unknown";
        lines.push_back("Outcome: Ending " + std::string(UTF8_EM_DASH) + " " + name +
                        " [" + eid + "]");
    } else {
        lines.push_back("Outcome: Death");
        std::string cause =
            (state.last_damage_source.has_value() && !state.last_damage_source->empty())
                ? *state.last_damage_source
                : "unknown";
        lines.push_back("Cause: " + cause);
    }

    lines.push_back("Turns: " + std::to_string(state.turns));
    double elapsed =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - state.start_time).count();
    lines.push_back("Play time: " + format_duration(elapsed));

    auto flags = visible_flags(state);
    std::string flags_str = "none";
    if (!flags.empty()) {
        flags_str.clear();
        for (std::size_t i = 0; i < flags.size(); ++i) {
            if (i > 0) flags_str += ", ";
            flags_str += flags[i];
        }
    }
    lines.push_back("Flags: " + flags_str);

    std::string result;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) result += '\n';
        result += lines[i];
    }
    return result;
}

std::string sanitize_filename(const std::string& name) {
    std::string out;
    out.reserve(name.size());
    for (unsigned char ch : name) {
        if (is_ascii_alnum(ch) || ch == '-' || ch == '\'') {
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('_');
        }
    }
    std::size_t start = 0;
    while (start < out.size() && out[start] == '_') {
        ++start;
    }
    std::size_t end = out.size();
    while (end > start && out[end - 1] == '_') {
        --end;
    }
    std::string cleaned = out.substr(start, end - start);
    return cleaned.empty() ? "player" : cleaned;
}

fs::path write_summary(const World& world,
                       const GameState& state,
                       const std::optional<fs::path>& runs_dir,
                       const char* argv0) {
    fs::path base = runs_dir.has_value() ? *runs_dir : (get_executable_dir(argv0) / "runs");
    fs::create_directories(base);

    std::time_t now = std::time(nullptr);
    std::tm tm_now {};
#ifdef _WIN32
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif
    char stamp_buf[32];
    std::strftime(stamp_buf, sizeof(stamp_buf), "%Y%m%d-%H%M%S", &tm_now);
    std::string stem = std::string(stamp_buf) + "_" + sanitize_filename(state.player_name);

    fs::path path = base / (stem + ".txt");
    int counter = 2;
    while (fs::exists(path)) {
        path = base / (stem + "-" + std::to_string(counter) + ".txt");
        ++counter;
    }

    std::string text = build_summary(world, state) + "\n";
    std::ofstream fh(path, std::ios::binary | std::ios::trunc);
    if (!fh) {
        throw std::runtime_error("cannot open file for writing: " + path.string());
    }
    fh.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!fh) {
        throw std::runtime_error("failed writing summary to: " + path.string());
    }
    return path;
}

}  // namespace proglang
