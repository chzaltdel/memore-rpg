#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "loader.hpp"
#include "state.hpp"

namespace proglang {

const json::Value& pronoun_set(const World& world, const std::string& pronoun_id);
std::string format_duration(double seconds);
std::vector<std::string> visible_flags(const GameState& state);
std::string build_summary(const World& world, const GameState& state);
std::string sanitize_filename(const std::string& name);

std::filesystem::path write_summary(
    const World& world,
    const GameState& state,
    const std::optional<std::filesystem::path>& runs_dir = std::nullopt,
    const char* argv0 = nullptr);

}  // namespace proglang
