#pragma once

#include <string>
#include <vector>

#include "loader.hpp"

namespace proglang {

/**
 * Validate world content schemas and cross-references.
 * Returns a list of human-readable error strings (empty when valid).
 */
std::vector<std::string> validate_world(const World& world);

}  // namespace proglang
