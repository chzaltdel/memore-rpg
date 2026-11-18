#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "loader.hpp"
#include "render.hpp"
#include "state.hpp"

namespace proglang {

struct CliArgs {
    std::optional<std::filesystem::path> data;
    bool no_color = false;
    std::optional<uint64_t> seed;
    std::optional<int> width;
    std::optional<std::filesystem::path> runs_dir;
    bool validate = false;
    bool show_help = false;
};

std::string hearts_prompt(const GameState& state, int max_hearts);
int run_main(int argc, char** argv);

}  // namespace proglang
