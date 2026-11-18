"""ANSI-aware renderer. Parses [[style]]text[[/]] markup and word-wraps."""

import re
import shutil
import sys

from .ansi import style_code

MARKUP = re.compile(r"\[\[(\w+)\]\](.*?)\[\[/\]\]", re.S)


def parse_segments(text: str):
    segments = []
    pos = 0
    for match in MARKUP.finditer(text):
        if match.start() > pos:
            segments.append((None, text[pos:match.start()]))
        segments.append((match.group(1), match.group(2)))
        pos = match.end()
    if pos < len(text):
        segments.append((None, text[pos:]))
    return segments


def strip_markup(text: str) -> str:
    return MARKUP.sub(lambda m: m.group(2), text)


def _chars(segments):
    for style, text in segments:
        for ch in text:
            yield ch, style


def wrap_segments(segments, width: int):
    lines = []
    current = []
    current_len = 0
    word = []

    def flush_word():
        nonlocal current, current_len, word
        if not word:
            return
        wlen = len(word)
        if current_len and current_len + 1 + wlen > width:
            lines.append(current)
            current = []
            current_len = 0
        if current_len:
            current.append((" ", word[0][1] if word else None))
            current_len += 1
        current.extend(word)
        current_len += wlen
        word = []

    for ch, style in _chars(segments):
        if ch == "\n":
            flush_word()
            lines.append(current)
            current = []
            current_len = 0
        elif ch.isspace():
            flush_word()
        else:
            word.append((ch, style))
    flush_word()
    if current or not lines:
        lines.append(current)
    return lines


def _styled(text: str, style, tier: str) -> str:
    code = style_code(tier, style)
    if code:
        return f"\x1b[{code}m{text}\x1b[0m"
    return text


def emit_line(chars, tier: str) -> str:
    if not chars:
        return ""
    pieces = []
    current_style = chars[0][1]
    buf = [chars[0][0]]
    for ch, style in chars[1:]:
        if style != current_style:
            pieces.append(_styled("".join(buf), current_style, tier))
            buf = [ch]
            current_style = style
        else:
            buf.append(ch)
    pieces.append(_styled("".join(buf), current_style, tier))
    return "".join(pieces)


class Renderer:
    def __init__(self, tier: str = "16", stream=None, width=None):
        self.tier = tier
        self.stream = stream or sys.stdout
        if width is None:
            width = shutil.get_terminal_size((80, 24)).columns
        self.width = max(40, width)

    def write(self, text: str = "", style: str | None = None):
        if style and "[[" not in text:
            text = f"[[{style}]]{text}[[/]]"
        for line in wrap_segments(parse_segments(text), self.width):
            self.stream.write(emit_line(line, self.tier) + "\n")
        self.stream.flush()

    def line(self, text: str = "", style: str | None = None):
        self.write(text, style)

    def blank(self):
        self.stream.write("\n")
        self.stream.flush()

    def block(self, text: str):
        """Write pre-formatted text verbatim (used for the run summary)."""
        for line in text.split("\n"):
            self.stream.write(line + "\n")
        self.stream.flush()

    def raw(self, text: str):
        self.stream.write(text)
        self.stream.flush()
