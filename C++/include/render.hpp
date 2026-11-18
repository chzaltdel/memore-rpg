#pragma once

#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace proglang {

struct Segment {
    std::string style;
    std::string text;
};

struct StyledChar {
    std::string ch;  // single UTF-8 codepoint
    std::string style;
};

std::vector<Segment> parse_segments(const std::string& text);
std::string strip_markup(const std::string& text);
std::vector<std::vector<StyledChar>> wrap_segments(const std::vector<Segment>& segments, int width);
std::string emit_line(const std::vector<StyledChar>& chars, const std::string& tier);

class Sink {
public:
    virtual ~Sink() = default;
    virtual void write(const std::string& text = "", const std::string& style = "") = 0;
    virtual void blank() = 0;
    virtual void block(const std::string& text) = 0;
};

class Renderer : public Sink {
public:
    explicit Renderer(std::string tier = "16",
                      std::ostream* stream = &std::cout,
                      std::optional<int> width = std::nullopt);

    void write(const std::string& text = "", const std::string& style = "") override;
    void line(const std::string& text = "", const std::string& style = "");
    void blank() override;
    void block(const std::string& text) override;
    void raw(const std::string& text);

    int width() const { return width_; }
    const std::string& tier() const { return tier_; }

private:
    std::string tier_;
    std::ostream* stream_;
    int width_;
};

}  // namespace proglang
