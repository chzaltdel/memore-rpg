"""Player-name validation. ASCII only so the rule is identical in every port."""

import re

MAX_LEN = 30
_ALLOWED = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -'")


def normalize_name(raw: str) -> str:
    return re.sub(r"\s+", " ", raw.strip())


def validate_name(raw: str):
    """Return (normalized_name, None) or (None, error_message)."""
    name = normalize_name(raw)
    if not name:
        return None, "Your name cannot be empty."
    if len(name) > MAX_LEN:
        return None, f"Your name must be {MAX_LEN} characters or fewer."
    if any(ch not in _ALLOWED for ch in name):
        return None, "Use only letters, numbers, spaces, hyphens, and apostrophes."
    if not any(ch.isalnum() for ch in name):
        return None, "Your name needs at least one letter or number."
    return name, None
