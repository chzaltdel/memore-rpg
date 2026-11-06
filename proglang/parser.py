"""Pure command parser: text in, Command out. No I/O, no game state."""

import re
from dataclasses import dataclass

NO_ARG_VERBS = ("look around", "inventory", "help")


@dataclass(frozen=True)
class Command:
    verb: str
    obj: str | None = None
    prep: str | None = None
    obj2: str | None = None


class ParseError(Exception):
    def __init__(self, key: str, **kwargs):
        super().__init__(key)
        self.key = key
        self.kwargs = kwargs


def normalize(text: str) -> str:
    return re.sub(r"\s+", " ", text.strip().lower())


def strip_noise(text: str, noise) -> str:
    words = [w for w in text.split() if w not in set(noise)]
    return " ".join(words)


_index_cache: dict[int, list[tuple[str, str]]] = {}


def build_verb_index(synonyms) -> list[tuple[str, str]]:
    key = id(synonyms)
    if key in _index_cache:
        return _index_cache[key]
    entries: list[tuple[str, str]] = []
    for canonical, aliases in synonyms["verbs"].items():
        for alias in aliases:
            entries.append((alias, canonical))
    entries.sort(key=lambda e: (len(e[0].split()), len(e[0])), reverse=True)
    _index_cache[key] = entries
    return entries


def parse(line: str, synonyms) -> Command:
    text = normalize(line)
    if not text:
        raise ParseError("unknown_command")

    noise = synonyms.get("noise", [])
    preps = synonyms.get("prepositions", ["on", "with"])

    for alias, canonical in build_verb_index(synonyms):
        if text == alias:
            rest = ""
        elif text.startswith(alias + " "):
            rest = text[len(alias) + 1:]
        else:
            continue

        rest = strip_noise(rest, noise)

        if canonical in NO_ARG_VERBS:
            if rest:
                raise ParseError("unknown_command")
            return Command(canonical)

        if not rest:
            raise ParseError("missing_target", verb=canonical.upper())

        if canonical == "use":
            for prep in preps:
                marker = f" {prep} "
                if marker in rest:
                    left, right = rest.split(marker, 1)
                    left, right = left.strip(), right.strip()
                    if left and right:
                        return Command("use", left, prep, right)
            return Command("use", rest)

        return Command(canonical, rest)

    raise ParseError("unknown_command")
