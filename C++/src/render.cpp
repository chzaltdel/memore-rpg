#include "render.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "ansi.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace proglang {

namespace {

bool is_word_char(unsigned char c) {
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') ||
           c == '_';
}

std::size_t utf8_char_len(unsigned char lead) {
    if ((lead & 0x80u) == 0) return 1;
    if ((lead & 0xE0u) == 0xC0u) return 2;
    if ((lead & 0xF0u) == 0xE0u) return 3;
    if ((lead & 0xF8u) == 0xF0u) return 4;
    return 1;
}

std::string styled_run(const std::string& text, const std::string& style, const std::string& tier) {
    std::string code = style_code(tier, style);
    if (!code.empty()) {
        return "\x1b[" + code + "m" + text + "\x1b[0m";
    }
    return text;
}

int detect_terminal_columns() {
    if (const char* cols_env = std::getenv("COLUMNS")) {
        if (*cols_env) {
            char* endptr = nullptr;
            long v = std::strtol(cols_env, &endptr, 10);
            if (*endptr == '\0' && v > 0) {
                return static_cast<int>(v);
            }
        }
    }
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE && hOut != nullptr) {
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (GetConsoleScreenBufferInfo(hOut, &csbi)) {
            int cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
            if (cols > 0) return cols;
        }
    }
#else
    struct winsize ws {};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        return static_cast<int>(ws.ws_col);
    }
#endif
    return 80;
}

}  // namespace

std::vector<Segment> parse_segments(const std::string& text) {
    std::vector<Segment> segments;
    std::size_t pos = 0;
    std::size_t search_from = 0;

    while (search_from < text.size()) {
        std::size_t open = text.find("[[", search_from);
        if (open == std::string::npos) {
            break;
        }
        std::size_t tag_start = open + 2;
        std::size_t tag_end = tag_start;
        while (tag_end < text.size() && is_word_char(static_cast<unsigned char>(text[tag_end]))) {
            ++tag_end;
        }
        if (tag_end > tag_start && tag_end + 1 < text.size() &&
            text[tag_end] == ']' && text[tag_end + 1] == ']') {
            std::size_t content_start = tag_end + 2;
            std::size_t close = text.find("[[/]]", content_start);
            if (close != std::string::npos) {
                if (open > pos) {
                    segments.push_back({"", text.substr(pos, open - pos)});
                }
                segments.push_back({text.substr(tag_start, tag_end - tag_start),
                                    text.substr(content_start, close - content_start)});
                pos = close + 5;
                search_from = pos;
                continue;
            }
        }
        search_from = open + 1;
    }

    if (pos < text.size()) {
        segments.push_back({"", text.substr(pos)});
    }
    return segments;
}

std::string strip_markup(const std::string& text) {
    std::string out;
    for (const auto& seg : parse_segments(text)) {
        out += seg.text;
    }
    return out;
}

std::vector<std::vector<StyledChar>> wrap_segments(const std::vector<Segment>& segments, int width) {
    std::vector<std::vector<StyledChar>> lines;
    std::vector<StyledChar> current;
    int current_len = 0;
    std::vector<StyledChar> word;

    auto flush_word = [&]() {
        if (word.empty()) return;
        int wlen = static_cast<int>(word.size());
        if (current_len > 0 && current_len + 1 + wlen > width) {
            lines.push_back(std::move(current));
            current.clear();
            current_len = 0;
        }
        if (current_len > 0) {
            current.push_back({" ", word[0].style});
            current_len += 1;
        }
        for (auto& sc : word) {
            current.push_back(std::move(sc));
        }
        current_len += wlen;
        word.clear();
    };

    for (const auto& seg : segments) {
        std::size_t i = 0;
        while (i < seg.text.size()) {
            std::size_t clen = utf8_char_len(static_cast<unsigned char>(seg.text[i]));
            if (i + clen > seg.text.size()) {
                clen = seg.text.size() - i;
            }
            std::string ch = seg.text.substr(i, clen);
            i += clen;

            if (ch == "\n") {
                flush_word();
                lines.push_back(std::move(current));
                current.clear();
                current_len = 0;
            } else if (ch.size() == 1 && std::isspace(static_cast<unsigned char>(ch[0]))) {
                flush_word();
            } else {
                word.push_back({std::move(ch), seg.style});
            }
        }
    }
    flush_word();
    if (!current.empty() || lines.empty()) {
        lines.push_back(std::move(current));
    }
    return lines;
}

std::string emit_line(const std::vector<StyledChar>& chars, const std::string& tier) {
    if (chars.empty()) {
        return "";
    }
    std::string out;
    std::string current_style = chars[0].style;
    std::string buf = chars[0].ch;

    for (std::size_t i = 1; i < chars.size(); ++i) {
        if (chars[i].style != current_style) {
            out += styled_run(buf, current_style, tier);
            buf = chars[i].ch;
            current_style = chars[i].style;
        } else {
            buf += chars[i].ch;
        }
    }
    out += styled_run(buf, current_style, tier);
    return out;
}

Renderer::Renderer(std::string tier, std::ostream* stream, std::optional<int> width)
    : tier_(std::move(tier)),
      stream_(stream ? stream : &std::cout),
      width_(std::max(40, width.value_or(detect_terminal_columns()))) {}

void Renderer::write(const std::string& text, const std::string& style) {
    std::string effective = text;
    if (!style.empty() && text.find("[[") == std::string::npos) {
        effective = "[[" + style + "]]" + text + "[[/]]";
    }
    for (const auto& line_chars : wrap_segments(parse_segments(effective), width_)) {
        (*stream_) << emit_line(line_chars, tier_) << '\n';
    }
    stream_->flush();
}

void Renderer::line(const std::string& text, const std::string& style) {
    write(text, style);
}

void Renderer::blank() {
    (*stream_) << '\n';
    stream_->flush();
}

void Renderer::block(const std::string& text) {
    std::size_t start = 0;
    while (true) {
        std::size_t pos = text.find('\n', start);
        if (pos == std::string::npos) {
            (*stream_) << text.substr(start) << '\n';
            break;
        }
        (*stream_) << text.substr(start, pos - start) << '\n';
        start = pos + 1;
    }
    stream_->flush();
}

void Renderer::raw(const std::string& text) {
    (*stream_) << text;
    stream_->flush();
}

}  // namespace proglang
