import pytest

from proglang.game import Game
from proglang.loader import load_world
from proglang.render import strip_markup
from proglang.rng import Rng
from proglang.state import GameState


class CaptureSink:
    def __init__(self):
        self.lines = []

    def write(self, text="", style=None):
        self.lines.append(text)

    def blank(self):
        self.lines.append("")

    def block(self, text):
        self.lines.extend(text.split("\n"))

    def plain(self):
        return "\n".join(strip_markup(line) for line in self.lines)


@pytest.fixture
def world():
    return load_world()


@pytest.fixture
def state(world):
    return GameState(player_name="Alex", pronoun_id="they", hearts=3, room=world["meta"]["start"])


@pytest.fixture
def sink():
    return CaptureSink()


@pytest.fixture
def game(world, state, sink):
    return Game(world, state, sink, Rng(1234))
