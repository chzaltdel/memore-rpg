from proglang.game import Game


def test_look_lists_room(world, state, sink, game):
    game.handle_command("look around")
    text = sink.plain()
    assert "Bedroom" in text
    assert "letter" in text
    assert "rusty key" in text
    assert "window" in text


def test_take_and_inventory(world, state, sink, game):
    game.handle_command("take letter")
    assert "letter" in state.inventory
    game.handle_command("inventory")
    assert "letter" in sink.plain()


def test_door_requires_use_then_go(world, state, sink, game):
    game.handle_command("go to hall")
    assert "closed" in sink.plain().lower()
    game.handle_command("use door")
    game.handle_command("go to hall")
    assert state.room == "hall"


def test_blocked_door(world, state, sink, game):
    state.room = "hall"
    game.handle_command("use front door")
    assert "goblin" in sink.plain().lower()
    assert "front_door" not in state.opened


def test_correct_weapon(world, state, sink, game):
    state.room = "hall"
    state.inventory.append("sword")
    game.handle_command("use sword on goblin")
    assert "goblin" in state.defeated
    assert state.hearts == 3


def test_wrong_weapon_costs_heart(world, state, sink, game):
    state.room = "hall"
    state.inventory.append("axe")
    game.handle_command("use axe on goblin")
    assert state.hearts == 2
    assert "goblin" not in state.defeated


def test_three_wrong_guesses_kill(world, state, sink, game):
    state.room = "hall"
    state.inventory.append("axe")
    for _ in range(3):
        game.handle_command("use axe on goblin")
    assert state.hearts == 0
    assert state.outcome == "death"
    assert game.finished


def test_check_requires_approach(world, state, sink, game):
    game.handle_command("check window")
    assert "walk over" in sink.plain().lower()
    game.handle_command("go to window")
    game.handle_command("check window")
    assert "courtyard" in sink.plain().lower()


def test_locked_cellar(world, state, sink, game):
    state.room = "hall"
    game.handle_command("use stairs")
    assert "locked" in sink.plain().lower()
    state.inventory.append("rusty_key")
    game.handle_command("use stairs")
    assert "stairs" in state.opened


def _choose(game, needle):
    options = game.dialogue["options"]
    for index, option in enumerate(options, 1):
        if needle.lower() in option["text"].lower():
            game.handle_dialogue(str(index))
            return
    raise AssertionError(f"option not found: {needle}")


def test_hermit_gift_and_one_shot(world, state, sink, game):
    state.room = "courtyard"
    game.handle_command("talk to hermit")
    assert game.mode == "dialogue"
    _choose(game, "Tell me what I am facing")
    _choose(game, "I will. Thank you")
    assert game.mode == "normal"
    assert "moon_charm" in state.inventory
    assert "hermit_gift" in state.flags
    game.handle_command("talk to hermit")
    assert "nothing more to say" in sink.plain().lower()


def test_leaving_hermit_early_locks_gift(world, state, sink, game):
    state.room = "courtyard"
    game.handle_command("talk to hermit")
    _choose(game, "Leave")
    assert "_failed_hermit" in state.flags
    game.handle_command("talk to hermit")
    assert "nothing more to say" in sink.plain().lower()
    assert "moon_charm" not in state.inventory


def test_spare_goblin_unlocks_passage(world, state, sink, game):
    state.room = "hall"
    game.handle_command("talk to goblin")
    _choose(game, "Lower your blade")
    assert "spared_goblin" in state.flags
    assert "goblin" not in game.present_enemies()
    state.room = "courtyard"
    assert "secret_passage" in [o["id"] for o in game.visible_objects()]


def test_mercy_ending(world, state, sink, game):
    state.room = "gate"
    state.inventory.append("moon_charm")
    game.handle_command("use moon_charm on fire demon")
    assert state.outcome == "ending"
    assert state.ending_id == "mercy"


def test_conqueror_ending(world, state, sink, game):
    state.room = "gate"
    state.inventory.append("flaming_sword")
    game.handle_command("use flaming sword on fire demon")
    assert state.outcome == "ending"
    assert state.ending_id == "conqueror"


def test_flight_ending(world, state, sink, game):
    state.room = "road"
    state.flags.add("spared_goblin")
    game.finish()
    assert state.outcome == "ending"
    assert state.ending_id == "flight"


def test_name_and_pronoun_templates(game):
    assert game.fmt("Hello {name}, {they}.") == "Hello Alex, they."


def test_noise_words_in_target_names(world, state, sink, game):
    state.room = "courtyard"
    state.flags.add("spared_goblin")
    game.handle_command("use passage behind the fountain")
    assert "secret_passage" in state.opened
    game.handle_command("go to passage behind the fountain")
    assert state.room == "road"
    assert state.outcome == "ending"
    assert state.ending_id == "flight"


def test_noise_words_in_destination_room_name(world, state, sink, game):
    state.room = "courtyard"
    state.flags.add("spared_goblin")
    game.handle_command("use passage behind the fountain")
    game.handle_command("go to the long road")
    assert state.room == "road"
    assert state.outcome == "ending"
    assert state.ending_id == "flight"

