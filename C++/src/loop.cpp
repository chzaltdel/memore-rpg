#include "loop.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>

#include "ansi.hpp"
#include "game.hpp"
#include "names.hpp"
#include "rng.hpp"
#include "summary.hpp"
#include "validate.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

namespace proglang {

namespace {

constexpr const char* UTF8_HEART_FULL = "\xe2\x99\xa5";
constexpr const char* UTF8_HEART_EMPTY = "\xe2\x99\xa1";

class EofError : public std::exception {};

void configure_console(bool no_color) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    if (!no_color) {
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE && hOut != nullptr) {
            DWORD mode = 0;
            if (GetConsoleMode(hOut, &mode)) {
                SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
            }
        }
    }
#else
    (void)no_color;
#endif
}

std::string trim_lower_ascii(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    std::string out = s.substr(start, end - start);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

bool is_ascii_digits(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

std::string read_line(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw EofError();
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

uint32_t random_seed_u32() {
    try {
        std::random_device rd;
        return static_cast<uint32_t>(rd());
    } catch (...) {
        auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        return static_cast<uint32_t>(now ^ (now >> 32));
    }
}

void print_help() {
    std::cout << "usage: proglang [-h] [--data DATA] [--no-color] [--seed SEED] "
                 "[--width WIDTH]\n"
                 "                [--runs-dir RUNS_DIR] [--validate]\n\n"
                 "PENDING - a terminal text adventure\n\n"
                 "options:\n"
                 "  -h, --help           show this help message and exit\n"
                 "  --data DATA          path to the data directory\n"
                 "  --no-color           disable ANSI colour\n"
                 "  --seed SEED          fixed RNG seed (for testing)\n"
                 "  --width WIDTH        wrap width (defaults to terminal width)\n"
                 "  --runs-dir RUNS_DIR  where to write run summaries\n"
                 "  --validate           validate content and exit\n";
}

bool parse_int_arg(const std::string& s, long long& out) {
    if (s.empty()) return false;
    char* endptr = nullptr;
    errno = 0;
    long long v = std::strtoll(s.c_str(), &endptr, 10);
    if (errno != 0 || *endptr != '\0') return false;
    out = v;
    return true;
}

bool parse_cli(int argc, char** argv, CliArgs& args, std::string& error_msg) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string key = arg;
        std::optional<std::string> inline_val;
        std::size_t eq = arg.find('=');
        if (eq != std::string::npos && arg.rfind("--", 0) == 0) {
            key = arg.substr(0, eq);
            inline_val = arg.substr(eq + 1);
        }

        auto next_val = [&](std::string& out_val) -> bool {
            if (inline_val.has_value()) {
                out_val = *inline_val;
                return true;
            }
            if (i + 1 >= argc) {
                error_msg = "argument " + key + ": expected one argument";
                return false;
            }
            out_val = argv[++i];
            return true;
        };

        if (key == "-h" || key == "--help") {
            args.show_help = true;
            return true;
        } else if (key == "--no-color") {
            args.no_color = true;
        } else if (key == "--validate") {
            args.validate = true;
        } else if (key == "--data") {
            std::string val;
            if (!next_val(val)) return false;
            args.data = std::filesystem::path(val);
        } else if (key == "--runs-dir") {
            std::string val;
            if (!next_val(val)) return false;
            args.runs_dir = std::filesystem::path(val);
        } else if (key == "--seed") {
            std::string val;
            if (!next_val(val)) return false;
            long long parsed = 0;
            if (!parse_int_arg(val, parsed)) {
                error_msg = "argument --seed: invalid int value: '" + val + "'";
                return false;
            }
            args.seed = static_cast<uint64_t>(parsed);
        } else if (key == "--width") {
            std::string val;
            if (!next_val(val)) return false;
            long long parsed = 0;
            if (!parse_int_arg(val, parsed)) {
                error_msg = "argument --width: invalid int value: '" + val + "'";
                return false;
            }
            args.width = static_cast<int>(parsed);
        } else {
            error_msg = "unrecognized arguments: " + arg;
            return false;
        }
    }
    return true;
}

std::pair<std::string, std::string> create_character(const World& world, Renderer& renderer) {
    renderer.blank();
    renderer.write("Create your character", "title");

    std::string name;
    while (true) {
        std::string raw = read_line("Name: ");
        auto res = validate_name(raw);
        if (res.first.has_value()) {
            name = *res.first;
            break;
        }
        renderer.write(*res.second, "bad");
    }

    const auto& sets = world.pronouns["sets"].as_array();
    renderer.blank();
    renderer.write("Pronouns:", "muted");
    for (std::size_t i = 0; i < sets.size(); ++i) {
        renderer.write("  " + std::to_string(i + 1) + ". " + sets[i].get_string("display"));
    }

    std::string pronoun_id;
    while (true) {
        std::string raw = trim_lower_ascii(
            read_line("Choose 1-" + std::to_string(sets.size()) + ": "));
        if (is_ascii_digits(raw)) {
            long long idx = 0;
            try {
                idx = std::stoll(raw);
            } catch (...) {
                idx = -1;
            }
            if (idx >= 1 && idx <= static_cast<long long>(sets.size())) {
                pronoun_id = sets[static_cast<std::size_t>(idx - 1)].get_string("id");
                break;
            }
        }
        bool matched = false;
        for (const auto& entry : sets) {
            if (entry.get_string("id") == raw) {
                pronoun_id = entry.get_string("id");
                matched = true;
                break;
            }
        }
        if (matched) break;
        renderer.write("Choose one of the listed numbers.", "muted");
    }

    return {name, pronoun_id};
}

void show_menu(Renderer& renderer) {
    renderer.blank();
    renderer.write("1. Start", "highlight");
    renderer.write("2. Exit", "highlight");
}

void play_run(const World& world, Renderer& renderer, const CliArgs& args, const char* argv0) {
    auto [name, pronoun_id] = create_character(world, renderer);
    uint64_t seed = args.seed.has_value() ? *args.seed : static_cast<uint64_t>(random_seed_u32());
    Rng rng(seed);

    GameState state;
    state.player_name = name;
    state.pronoun_id = pronoun_id;
    state.hearts = static_cast<int>(world.meta.get_int("hearts", 3));
    state.room = world.meta.get_string("start");

    Game game(world, state, renderer, rng);

    renderer.blank();
    std::string intro = world.meta.get_string("intro", "");
    if (!intro.empty()) {
        renderer.write(game.fmt(intro), "muted");
    }
    renderer.blank();

    while (!game.finished) {
        std::string line = read_line(hearts_prompt(state, game.max_hearts));
        if (game.mode == "dialogue") {
            game.handle_dialogue(line);
        } else {
            game.handle_command(line);
        }
    }

    renderer.blank();
    std::string summary = build_summary(world, state);
    renderer.block(summary);

    try {
        std::filesystem::path path = write_summary(world, state, args.runs_dir, argv0);
        renderer.block("Run saved to " + path.string());
    } catch (const std::exception& exc) {
        renderer.write(std::string("Could not save the run record: ") + exc.what(), "bad");
    }

    read_line("[Press Enter to return to the menu]");
}

}  // namespace

std::string hearts_prompt(const GameState& state, int max_hearts) {
    int hearts = std::max(0, std::min(state.hearts, max_hearts));
    std::string out = "[";
    for (int i = 0; i < hearts; ++i) out += UTF8_HEART_FULL;
    for (int i = 0; i < max_hearts - hearts; ++i) out += UTF8_HEART_EMPTY;
    out += "] ";
    return out;
}

int run_main(int argc, char** argv) {
    CliArgs args;
    std::string cli_error;
    if (!parse_cli(argc, argv, args, cli_error)) {
        std::cerr << "proglang: error: " << cli_error << '\n';
        return 2;
    }
    if (args.show_help) {
        print_help();
        return 0;
    }

    configure_console(args.no_color);
    const char* argv0 = (argc > 0) ? argv[0] : nullptr;

    World world;
    try {
        world = load_world(args.data, argv0);
    } catch (const std::exception& exc) {
        std::cerr << "data error: " << exc.what() << '\n';
        return 2;
    }

    auto errors = validate_world(world);
    if (!errors.empty()) {
        for (const auto& error : errors) {
            std::cerr << "data error: " << error << '\n';
        }
        return 2;
    }
    if (args.validate) {
        std::cout << "content OK\n";
        return 0;
    }

    std::string tier = detect_tier(args.no_color);
    Renderer renderer(tier, &std::cout, args.width);

    renderer.write(world.meta.get_string("title", "PENDING"), "title");
    renderer.write("A terminal text adventure.", "muted");

    try {
        while (true) {
            show_menu(renderer);
            std::string choice = trim_lower_ascii(read_line("> "));
            if (choice == "1" || choice == "start" || choice == "s") {
                play_run(world, renderer, args, argv0);
            } else if (choice == "2" || choice == "exit" || choice == "q") {
                break;
            } else {
                renderer.write("Choose 1 or 2.", "muted");
            }
        }
    } catch (const EofError&) {
        renderer.blank();
        renderer.write("Goodbye.", "muted");
        return 0;
    }

    renderer.blank();
    renderer.write("Goodbye.", "muted");
    return 0;
}

}  // namespace proglang
