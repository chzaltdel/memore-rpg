import pytest

from proglang.loader import load_world
from proglang.parser import Command, ParseError, parse


@pytest.fixture(scope="module")
def synonyms():
    return load_world()["synonyms"]


def test_look_around(synonyms):
    assert parse("look around", synonyms) == Command("look around")
    assert parse("look", synonyms) == Command("look around")
    assert parse("  LOOK   AROUND  ", synonyms) == Command("look around")


def test_go_to(synonyms):
    assert parse("go to the hall", synonyms) == Command("go to", "hall")
    assert parse("go hall", synonyms) == Command("go to", "hall")


def test_use_single(synonyms):
    assert parse("use the door", synonyms) == Command("use", "door")


def test_use_on(synonyms):
    assert parse("use the rusty key on the front door", synonyms) == Command(
        "use", "rusty key", "on", "front door"
    )
    assert parse("use sword on the goblin", synonyms) == Command("use", "sword", "on", "goblin")


def test_take_and_check(synonyms):
    assert parse("take the letter", synonyms) == Command("take", "letter")
    assert parse("check window", synonyms) == Command("check", "window")


def test_no_arg_commands(synonyms):
    assert parse("inventory", synonyms) == Command("inventory")
    assert parse("help", synonyms) == Command("help")


def test_unknown(synonyms):
    with pytest.raises(ParseError) as exc:
        parse("dance wildly", synonyms)
    assert exc.value.key == "unknown_command"


def test_missing_target(synonyms):
    with pytest.raises(ParseError) as exc:
        parse("take", synonyms)
    assert exc.value.key == "missing_target"
