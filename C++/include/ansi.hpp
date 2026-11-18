#pragma once

#include <map>
#include <string>

namespace proglang {

std::string detect_tier(bool no_color = false,
                        const std::map<std::string, std::string>* env = nullptr);

std::string style_code(const std::string& tier, const std::string& style);

}  // namespace proglang
