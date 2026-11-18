#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace proglang {

constexpr std::size_t NAME_MAX_LEN = 30;

std::string normalize_name(const std::string& raw);

/**
 * Validate a player name using the same ASCII-only rules as names.py.
 * Returns (normalized_name, nullopt) or (nullopt, error_message).
 */
std::pair<std::optional<std::string>, std::optional<std::string>> validate_name(
    const std::string& raw);

}  // namespace proglang
