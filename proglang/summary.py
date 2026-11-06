"""Run summary construction and .txt persistence."""

import time
from datetime import datetime
from pathlib import Path


def pronoun_set(world: dict, pronoun_id: str) -> dict:
    for entry in world["pronouns"]["sets"]:
        if entry["id"] == pronoun_id:
            return entry
    return world["pronouns"]["sets"][0]


def format_duration(seconds: float) -> str:
    total = max(0, int(seconds))
    hours, rem = divmod(total, 3600)
    minutes, secs = divmod(rem, 60)
    return f"{hours:02d}:{minutes:02d}:{secs:02d}"


def visible_flags(state) -> list[str]:
    return sorted(f for f in state.flags if not f.startswith("_"))


def build_summary(world: dict, state) -> str:
    title = world["meta"].get("title", "PENDING")
    pron = pronoun_set(world, state.pronoun_id)
    lines = [f"=== {title} \u2014 Run Summary ==="]
    lines.append(f"Player: {state.player_name} ({pron['display']})")

    if state.outcome == "ending":
        ending = next((e for e in world["endings"] if e["id"] == state.ending_id), None)
        name = ending["name"] if ending else state.ending_id
        eid = ending["id"] if ending else "unknown"
        lines.append(f"Outcome: Ending \u2014 {name} [{eid}]")
    else:
        lines.append("Outcome: Death")
        lines.append(f"Cause: {state.last_damage_source or 'unknown'}")

    lines.append(f"Turns: {state.turns}")
    lines.append(f"Play time: {format_duration(time.monotonic() - state.start_time)}")

    flags = visible_flags(state)
    lines.append(f"Flags: {', '.join(flags) if flags else 'none'}")
    return "\n".join(lines)


def sanitize_filename(name: str) -> str:
    out = []
    for ch in name:
        if ch.isalnum() or ch in "-'":
            out.append(ch)
        elif ch == " ":
            out.append("_")
        else:
            out.append("_")
    cleaned = "".join(out).strip("_")
    return cleaned or "player"


def write_summary(world: dict, state, runs_dir=None) -> Path:
    base = Path(runs_dir) if runs_dir else Path(__file__).resolve().parent / "runs"
    base.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    stem = f"{stamp}_{sanitize_filename(state.player_name)}"

    path = base / f"{stem}.txt"
    counter = 2
    while path.exists():
        path = base / f"{stem}-{counter}.txt"
        counter += 1

    text = build_summary(world, state) + "\n"
    with path.open("w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
    return path
