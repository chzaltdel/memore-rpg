#include <algorithm>
#include <cassert>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "ansi.hpp"
#include "game.hpp"
#include "loader.hpp"
#include "names.hpp"
#include "parser.hpp"
#include "render.hpp"
#include "rng.hpp"
#include "state.hpp"
#include "summary.hpp"
#include "validate.hpp"

using namespace proglang;

namespace {

class CaptureSink : public Sink {
public:
    std::vector<std::string> lines;

    void write(const std::string& text = "", const std::string& /*style*/ = "") override {
        lines.push_back(text);
    }

    void blank() override {
        lines.emplace_back("");
    }

    void block(const std::string& text) override {
        std::size_t start = 0;
        while (true) {
            std::size_t pos = text.find('\n', start);
            if (pos == std::string::npos) {
                lines.push_back(text.substr(start));
                break;
            }
            lines.push_back(text.substr(start, pos - start));
            start = pos + 1;
        }
    }

    std::string plain() const {
        std::string out;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (i > 0) out += '\n';
            out += strip_markup(lines[i]);
        }
        return out;
    }
};

std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

void choose_option(Game& game, const std::string& needle) {
    assert(game.dialogue.has_value());
    const auto& options = game.dialogue->options;
    std::string low_needle = to_lower(needle);
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (to_lower(options[i].get_string("text")).find(low_needle) != std::string::npos) {
            game.handle_dialogue(std::to_string(i + 1));
            return;
        }
    }
    assert(false && "option not found");
}

// ---------- test_rng ----------

void test_rng_parity() {
    Rng a(42);
    Rng b(42);
    std::vector<uint32_t> expected5 = {565663470u, 3244226384u, 2504567229u, 903561869u, 4026996297u};
    std::vector<uint32_t> seq_a;
    std::vector<uint32_t> seq_b;
    for (int i = 0; i < 20; ++i) {
        seq_a.push_back(a.next_u32());
        seq_b.push_back(b.next_u32());
    }
    assert(seq_a == seq_b);
    for (std::size_t i = 0; i < expected5.size(); ++i) {
        assert(seq_a[i] == expected5[i]);
    }

    Rng c(1);
    Rng d(2);
    std::vector<uint32_t> seq_c;
    std::vector<uint32_t> seq_d;
    for (int i = 0; i < 10; ++i) {
        seq_c.push_back(c.next_u32());
        seq_d.push_back(d.next_u32());
    }
    assert(seq_c != seq_d);

    Rng rng(7);
    bool seen1 = false, seen2 = false, seen3 = false;
    for (int i = 0; i < 200; ++i) {
        int v = rng.randint(1, 3);
        assert(v >= 1 && v <= 3);
        if (v == 1) seen1 = true;
        if (v == 2) seen2 = true;
        if (v == 3) seen3 = true;
    }
    assert(seen1 && seen2 && seen3);

    std::vector<int> s1 = {1, 2, 3, 4, 5};
    std::vector<int> s2 = {1, 2, 3, 4, 5};
    Rng rng_a(99);
    Rng rng_b(99);
    rng_a.shuffle(s1);
    rng_b.shuffle(s2);
    assert(s1 == s2);
    std::sort(s1.begin(), s1.end());
    assert((s1 == std::vector<int>{1, 2, 3, 4, 5}));
}

// ---------- test_names ----------

void test_names() {
    auto r1 = validate_name("Alex");
    assert(r1.first == "Alex" && !r1.second.has_value());
    auto r2 = validate_name("  Jean-Luc  2  ");
    assert(r2.first == "Jean-Luc 2" && !r2.second.has_value());
    auto r3 = validate_name("O'Brien");
    assert(r3.first == "O'Brien" && !r3.second.has_value());

    auto empty = validate_name("   ");
    assert(!empty.first.has_value() && empty.second.has_value());

    auto too_long = validate_name(std::string(31, 'a'));
    assert(!too_long.first.has_value() && too_long.second.has_value());

    for (const char* bad : {"Alex!", "a/b", "x>y", "Jos\xc3\xa9"}) {
        auto res = validate_name(bad);
        assert(!res.first.has_value() && res.second.has_value());
    }

    auto no_alnum = validate_name("---");
    assert(!no_alnum.first.has_value() && no_alnum.second.has_value());
}

// ---------- test_parser ----------

void test_parser(const World& world) {
    const json::Value& syn = world.synonyms;

    assert(parse_command("look around", syn) == (Command{"look around", std::nullopt, std::nullopt, std::nullopt}));
    assert(parse_command("look", syn) == (Command{"look around", std::nullopt, std::nullopt, std::nullopt}));
    assert(parse_command("  LOOK   AROUND  ", syn) == (Command{"look around", std::nullopt, std::nullopt, std::nullopt}));

    assert(parse_command("go to the hall", syn) == (Command{"go to", "hall", std::nullopt, std::nullopt}));
    assert(parse_command("go hall", syn) == (Command{"go to", "hall", std::nullopt, std::nullopt}));

    assert(parse_command("use the door", syn) == (Command{"use", "door", std::nullopt, std::nullopt}));
    assert(parse_command("use the rusty key on the front door", syn) ==
           (Command{"use", "rusty key", "on", "front door"}));
    assert(parse_command("use sword on the goblin", syn) ==
           (Command{"use", "sword", "on", "goblin"}));

    assert(parse_command("take the letter", syn) == (Command{"take", "letter", std::nullopt, std::nullopt}));
    assert(parse_command("check window", syn) == (Command{"check", "window", std::nullopt, std::nullopt}));

    assert(parse_command("inventory", syn) == (Command{"inventory", std::nullopt, std::nullopt, std::nullopt}));
    assert(parse_command("help", syn) == (Command{"help", std::nullopt, std::nullopt, std::nullopt}));

    bool threw_unknown = false;
    try {
        parse_command("dance wildly", syn);
    } catch (const ParseError& e) {
        assert(e.key() == "unknown_command");
        threw_unknown = true;
    }
    assert(threw_unknown);

    bool threw_missing = false;
    try {
        parse_command("take", syn);
    } catch (const ParseError& e) {
        assert(e.key() == "missing_target");
        threw_missing = true;
    }
    assert(threw_missing);
}

// ---------- test_summary & validate ----------

void test_summary(const World& world) {
    assert(validate_world(world).empty());

    {
        GameState state;
        state.player_name = "Alex";
        state.pronoun_id = "they";
        state.hearts = 0;
        state.room = "hall";
        state.outcome = "death";
        state.last_damage_source = "goblin";
        state.turns = 12;
        state.flags = {"spared_goblin", "defeated_ice_giant", "_secret"};
        std::string text = build_summary(world, state);
        assert(contains(text, "Player: Alex (they/them)"));
        assert(contains(text, "Outcome: Death"));
        assert(contains(text, "Cause: goblin"));
        assert(contains(text, "Turns: 12"));
        assert(contains(text, "Flags: defeated_ice_giant, spared_goblin"));
        assert(!contains(text, "_secret"));
    }

    {
        GameState state;
        state.player_name = "Alex";
        state.pronoun_id = "he";
        state.hearts = 2;
        state.room = "gate";
        state.outcome = "ending";
        state.ending_id = "mercy";
        std::string text = build_summary(world, state);
        assert(contains(text, "Outcome: Ending \xe2\x80\x94 The Quiet Mercy [mercy]"));
        assert(contains(text, "Flags: none"));
    }

    assert(sanitize_filename("Jean-Luc 2") == "Jean-Luc_2");
    assert(sanitize_filename("O'Brien") == "O'Brien");
    assert(sanitize_filename("   ") == "player");

    {
        namespace fs = std::filesystem;
        fs::path tmp = fs::temp_directory_path() / "memore_rpg_cpp_test_runs";
        fs::remove_all(tmp);
        GameState state;
        state.player_name = "Alex";
        state.pronoun_id = "they";
        state.hearts = 1;
        state.room = "hall";
        state.outcome = "ending";
        state.ending_id = "flight";
        fs::path path = write_summary(world, state, tmp);
        assert(fs::exists(path));
        std::string content;
        {
            std::ifstream ifs(path, std::ios::binary);
            std::ostringstream ss;
            ss << ifs.rdbuf();
            content = ss.str();
        }
        assert(content.rfind("=== PENDING", 0) == 0);
        assert(content.find('\r') == std::string::npos);
        fs::remove_all(tmp);
    }
}

// ---------- test_game ----------

GameState make_state(const World& world) {
    GameState s;
    s.player_name = "Alex";
    s.pronoun_id = "they";
    s.hearts = 3;
    s.room = world.meta.get_string("start");
    return s;
}

void test_game(const World& world) {
    // 1. look lists room
    {
        GameState st = make_state(world);
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("look around");
        std::string text = sink.plain();
        assert(contains(text, "Bedroom"));
        assert(contains(text, "letter"));
        assert(contains(text, "rusty key"));
        assert(contains(text, "window"));
    }

    // 2. take and inventory
    {
        GameState st = make_state(world);
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("take letter");
        assert(std::find(st.inventory.begin(), st.inventory.end(), "letter") != st.inventory.end());
        g.handle_command("inventory");
        assert(contains(sink.plain(), "letter"));
    }

    // 3. door requires use then go
    {
        GameState st = make_state(world);
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("go to hall");
        assert(contains(to_lower(sink.plain()), "closed"));
        g.handle_command("use door");
        g.handle_command("go to hall");
        assert(st.room == "hall");
    }

    // 4. blocked door
    {
        GameState st = make_state(world);
        st.room = "hall";
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use front door");
        assert(contains(to_lower(sink.plain()), "goblin"));
        assert(st.opened.find("front_door") == st.opened.end());
    }

    // 5. correct weapon
    {
        GameState st = make_state(world);
        st.room = "hall";
        st.inventory.push_back("sword");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use sword on goblin");
        assert(st.defeated.find("goblin") != st.defeated.end());
        assert(st.hearts == 3);
    }

    // 6. wrong weapon costs heart
    {
        GameState st = make_state(world);
        st.room = "hall";
        st.inventory.push_back("axe");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use axe on goblin");
        assert(st.hearts == 2);
        assert(st.defeated.find("goblin") == st.defeated.end());
    }

    // 7. three wrong guesses kill
    {
        GameState st = make_state(world);
        st.room = "hall";
        st.inventory.push_back("axe");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        for (int i = 0; i < 3; ++i) {
            g.handle_command("use axe on goblin");
        }
        assert(st.hearts == 0);
        assert(st.outcome == "death");
        assert(g.finished);
    }

    // 8. check requires approach
    {
        GameState st = make_state(world);
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("check window");
        assert(contains(to_lower(sink.plain()), "walk over"));
        g.handle_command("go to window");
        g.handle_command("check window");
        assert(contains(to_lower(sink.plain()), "courtyard"));
    }

    // 9. locked cellar
    {
        GameState st = make_state(world);
        st.room = "hall";
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use stairs");
        assert(contains(to_lower(sink.plain()), "locked"));
        st.inventory.push_back("rusty_key");
        g.handle_command("use stairs");
        assert(st.opened.find("stairs") != st.opened.end());
    }

    // 10. hermit gift and one-shot
    {
        GameState st = make_state(world);
        st.room = "courtyard";
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("talk to hermit");
        assert(g.mode == "dialogue");
        choose_option(g, "Tell me what I am facing");
        choose_option(g, "I will. Thank you");
        assert(g.mode == "normal");
        assert(std::find(st.inventory.begin(), st.inventory.end(), "moon_charm") != st.inventory.end());
        assert(st.flags.find("hermit_gift") != st.flags.end());
        g.handle_command("talk to hermit");
        assert(contains(to_lower(sink.plain()), "nothing more to say"));
    }

    // 11. leaving hermit early locks gift
    {
        GameState st = make_state(world);
        st.room = "courtyard";
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("talk to hermit");
        choose_option(g, "Leave");
        assert(st.flags.find("_failed_hermit") != st.flags.end());
        g.handle_command("talk to hermit");
        assert(contains(to_lower(sink.plain()), "nothing more to say"));
        assert(std::find(st.inventory.begin(), st.inventory.end(), "moon_charm") == st.inventory.end());
    }

    // 12. spare goblin unlocks passage
    {
        GameState st = make_state(world);
        st.room = "hall";
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("talk to goblin");
        choose_option(g, "Lower your blade");
        assert(st.flags.find("spared_goblin") != st.flags.end());
        auto enemies = g.present_enemies();
        assert(std::find(enemies.begin(), enemies.end(), "goblin") == enemies.end());
        st.room = "courtyard";
        auto objs = g.visible_objects();
        bool found_secret = false;
        for (const auto& o : objs) {
            if (o.get_string("id") == "secret_passage") found_secret = true;
        }
        assert(found_secret);
    }

    // 13. mercy ending
    {
        GameState st = make_state(world);
        st.room = "gate";
        st.inventory.push_back("moon_charm");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use moon_charm on fire demon");
        assert(st.outcome == "ending");
        assert(st.ending_id == "mercy");
    }

    // 14. conqueror ending
    {
        GameState st = make_state(world);
        st.room = "gate";
        st.inventory.push_back("flaming_sword");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use flaming sword on fire demon");
        assert(st.outcome == "ending");
        assert(st.ending_id == "conqueror");
    }

    // 15. flight ending
    {
        GameState st = make_state(world);
        st.room = "road";
        st.flags.insert("spared_goblin");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.finish();
        assert(st.outcome == "ending");
        assert(st.ending_id == "flight");
    }

    // 16. name and pronoun templates
    {
        GameState st = make_state(world);
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        assert(g.fmt("Hello {name}, {they}.") == "Hello Alex, they.");
    }

    // 17. noise words in target names and destination room names
    {
        GameState st = make_state(world);
        st.room = "courtyard";
        st.flags.insert("spared_goblin");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use passage behind the fountain");
        assert(st.opened.find("secret_passage") != st.opened.end());
        g.handle_command("go to passage behind the fountain");
        assert(st.room == "road");
        assert(st.outcome == "ending");
        assert(st.ending_id == "flight");
    }
    {
        GameState st = make_state(world);
        st.room = "courtyard";
        st.flags.insert("spared_goblin");
        CaptureSink sink;
        Rng rng(1234);
        Game g(world, st, sink, rng);
        g.handle_command("use passage behind the fountain");
        g.handle_command("go to the long road");
        assert(st.room == "road");
        assert(st.outcome == "ending");
        assert(st.ending_id == "flight");
    }
}

void test_ansi_and_render() {
    std::map<std::string, std::string> env_mono = {{"NO_COLOR", "1"}};
    assert(detect_tier(false, &env_mono) == "mono");
    std::map<std::string, std::string> env_tc = {{"COLORTERM", "truecolor"}};
    assert(detect_tier(false, &env_tc) == "truecolor");
    std::map<std::string, std::string> env_256 = {{"TERM", "xterm-256color"}};
    assert(detect_tier(false, &env_256) == "256");

    assert(strip_markup("Hello [[good]]world[[/]]!") == "Hello world!");
}

}  // namespace

int main(int /*argc*/, char** argv) {
    World world = load_world(std::nullopt, argv[0]);
    test_rng_parity();
    test_names();
    test_parser(world);
    test_summary(world);
    test_game(world);
    test_ansi_and_render();
    std::cout << "All C++ tests passed!\n";
    return 0;
}
