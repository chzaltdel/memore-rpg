"""ANSI style table and terminal capability detection."""

import os

STYLE_CODES = {
    "title":     {"16": "1;97", "256": "1;97", "truecolor": "1;38;2;240;225;170"},
    "room":      {"16": "1;96", "256": "1;96", "truecolor": "1;38;2;120;220;220"},
    "item":      {"16": "33",   "256": "33",   "truecolor": "38;2;220;190;90"},
    "danger":    {"16": "1;91", "256": "196",  "truecolor": "1;38;2;240;90;90"},
    "dialogue":  {"16": "36",   "256": "45",   "truecolor": "38;2;130;200;255"},
    "muted":     {"16": "90",   "256": "245",  "truecolor": "38;2;140;140;140"},
    "highlight": {"16": "90",   "256": "245",  "truecolor": "38;2;155;155;160"},
    "good":      {"16": "92",   "256": "82",   "truecolor": "38;2;120;220;120"},
    "bad":       {"16": "91",   "256": "196",  "truecolor": "1;38;2;230;90;90"},
}


def detect_tier(no_color: bool = False, env=None) -> str:
    env = env if env is not None else os.environ
    if no_color or env.get("NO_COLOR"):
        return "mono"
    term = env.get("TERM", "")
    if term == "dumb":
        return "mono"
    colorterm = env.get("COLORTERM", "").lower()
    if colorterm in ("truecolor", "24bit"):
        return "truecolor"
    if "256" in term:
        return "256"
    return "16"


def style_code(tier: str, style: str | None) -> str:
    if not style or tier == "mono":
        return ""
    return STYLE_CODES.get(style, {}).get(tier, "")
