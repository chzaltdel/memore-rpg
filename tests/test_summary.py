import time

from proglang.loader import load_world
from proglang.state import GameState
from proglang.summary import build_summary, sanitize_filename, write_summary
from proglang.validate import validate_world


def test_world_validates():
    world = load_world()
    assert validate_world(world) == []


def test_death_summary():
    world = load_world()
    state = GameState(player_name="Alex", pronoun_id="they", hearts=0, room="hall")
    state.outcome = "death"
    state.last_damage_source = "goblin"
    state.turns = 12
    state.flags = {"spared_goblin", "defeated_ice_giant", "_secret"}
    text = build_summary(world, state)
    assert "Player: Alex (they/them)" in text
    assert "Outcome: Death" in text
    assert "Cause: goblin" in text
    assert "Turns: 12" in text
    assert "Flags: defeated_ice_giant, spared_goblin" in text
    assert "_secret" not in text


def test_ending_summary():
    world = load_world()
    state = GameState(player_name="Alex", pronoun_id="he", hearts=2, room="gate")
    state.outcome = "ending"
    state.ending_id = "mercy"
    text = build_summary(world, state)
    assert "Outcome: Ending \u2014 The Quiet Mercy [mercy]" in text
    assert "Flags: none" in text


def test_sanitize_filename():
    assert sanitize_filename("Jean-Luc 2") == "Jean-Luc_2"
    assert sanitize_filename("O'Brien") == "O'Brien"
    assert sanitize_filename("   ") == "player"


def test_write_summary(tmp_path):
    world = load_world()
    state = GameState(player_name="Alex", pronoun_id="they", hearts=1, room="hall")
    state.outcome = "ending"
    state.ending_id = "flight"
    path = write_summary(world, state, runs_dir=tmp_path)
    assert path.exists()
    assert path.read_text(encoding="utf-8").startswith("=== PENDING")
