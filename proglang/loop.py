"""CLI entry point, menu, character creation, and the run loop."""

import argparse
import secrets
import sys

from .ansi import detect_tier
from .game import Game
from .loader import load_world
from .names import validate_name
from .render import Renderer
from .rng import Rng
from .state import GameState
from .summary import build_summary, write_summary
from .validate import validate_world


def _reconfigure_utf8() -> None:
    try:
        sys.stdout.reconfigure(encoding="utf-8")
        sys.stdin.reconfigure(encoding="utf-8")
    except (AttributeError, ValueError):
        pass


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="proglang", description="PENDING - a terminal text adventure")
    parser.add_argument("--data", default=None, help="path to the data directory")
    parser.add_argument("--no-color", action="store_true", help="disable ANSI colour")
    parser.add_argument("--seed", type=int, default=None, help="fixed RNG seed (for testing)")
    parser.add_argument("--width", type=int, default=None, help="wrap width (defaults to terminal width)")
    parser.add_argument("--runs-dir", default=None, help="where to write run summaries")
    parser.add_argument("--validate", action="store_true", help="validate content and exit")
    return parser


def hearts_prompt(state: GameState, max_hearts: int) -> str:
    hearts = max(0, min(state.hearts, max_hearts))
    filled = "\u2665" * hearts
    empty = "\u2661" * (max_hearts - hearts)
    return f"[{filled}{empty}] "


def create_character(world: dict, renderer: Renderer):
    renderer.blank()
    renderer.write("Create your character", "title")

    while True:
        raw = input("Name: ")
        name, error = validate_name(raw)
        if name is not None:
            break
        renderer.write(error, "bad")

    sets = world["pronouns"]["sets"]
    renderer.blank()
    renderer.write("Pronouns:", "muted")
    for index, entry in enumerate(sets, 1):
        renderer.write(f"  {index}. {entry['display']}")

    while True:
        raw = input(f"Choose 1-{len(sets)}: ").strip().lower()
        if raw.isdigit() and 1 <= int(raw) <= len(sets):
            pronoun_id = sets[int(raw) - 1]["id"]
            break
        match = [entry for entry in sets if entry["id"] == raw]
        if match:
            pronoun_id = match[0]["id"]
            break
        renderer.write("Choose one of the listed numbers.", "muted")

    return name, pronoun_id


def play_run(world: dict, renderer: Renderer, args) -> None:
    name, pronoun_id = create_character(world, renderer)
    seed = args.seed if args.seed is not None else secrets.randbits(32)
    rng = Rng(seed)

    state = GameState(
        player_name=name,
        pronoun_id=pronoun_id,
        hearts=int(world["meta"].get("hearts", 3)),
        room=world["meta"]["start"],
    )
    game = Game(world, state, renderer, rng)

    renderer.blank()
    intro = world["meta"].get("intro", "")
    if intro:
        renderer.write(game.fmt(intro), "muted")
    renderer.blank()

    while not game.finished:
        line = input(hearts_prompt(state, game.max_hearts))
        if game.mode == "dialogue":
            game.handle_dialogue(line)
        else:
            game.handle_command(line)

    renderer.blank()
    summary = build_summary(world, state)
    renderer.block(summary)

    try:
        path = write_summary(world, state, args.runs_dir)
        renderer.block(f"Run saved to {path}")
    except OSError as exc:
        renderer.write(f"Could not save the run record: {exc}", "bad")

    input("[Press Enter to return to the menu]")


def show_menu(renderer: Renderer) -> None:
    renderer.blank()
    renderer.write("1. Start", "highlight")
    renderer.write("2. Exit", "highlight")


def main(argv=None) -> int:
    _reconfigure_utf8()
    args = build_arg_parser().parse_args(argv)

    world = load_world(args.data)
    errors = validate_world(world)
    if errors:
        for error in errors:
            print(f"data error: {error}", file=sys.stderr)
        return 2
    if args.validate:
        print("content OK")
        return 0

    tier = detect_tier(args.no_color)
    renderer = Renderer(tier=tier, width=args.width)

    renderer.write(world["meta"].get("title", "PENDING"), "title")
    renderer.write("A terminal text adventure.", "muted")

    try:
        while True:
            show_menu(renderer)
            choice = input("> ").strip().lower()
            if choice in ("1", "start", "s"):
                play_run(world, renderer, args)
            elif choice in ("2", "exit", "q"):
                break
            else:
                renderer.write("Choose 1 or 2.", "muted")
    except (KeyboardInterrupt, EOFError):
        renderer.blank()
        renderer.write("Goodbye.", "muted")
        return 0

    renderer.blank()
    renderer.write("Goodbye.", "muted")
    return 0
