"""Game logic and command resolution. No direct terminal access; writes via a sink."""

import re

from .loader import room_name
from .parser import ParseError, normalize, parse, strip_noise

TOKEN = re.compile(r"\{(\w+)\}")


class Ambiguous(Exception):
    pass


class Game:
    def __init__(self, world, state, sink, rng):
        self.world = world
        self.state = state
        self.sink = sink
        self.rng = rng
        self.mode = "normal"          # "normal" | "dialogue"
        self.dialogue = None
        self.finished = False
        self.max_hearts = int(world["meta"].get("hearts", 3))

    # ---------- text helpers ----------

    def pronouns(self) -> dict:
        for entry in self.world["pronouns"]["sets"]:
            if entry["id"] == self.state.pronoun_id:
                return entry
        return self.world["pronouns"]["sets"][0]

    def fmt(self, text: str, **kwargs) -> str:
        values = {"name": self.state.player_name}
        values.update(self.pronouns())
        values.update(kwargs)
        return TOKEN.sub(lambda m: str(values.get(m.group(1), m.group(0))), text)

    def msg(self, key: str, **kwargs) -> str:
        text = self.world["strings"]["errors"].get(key, key)
        return self.fmt(text, **kwargs)

    # ---------- world queries ----------

    def room(self) -> dict:
        return self.world["rooms"][self.state.room]

    def room_label(self, rid: str) -> str:
        return room_name(self.world, rid)

    def visible_items(self) -> list[str]:
        return [iid for iid in self.room().get("items", []) if iid not in self.state.taken]

    def visible_objects(self) -> list[dict]:
        out = []
        for obj in self.room().get("objects", []):
            hidden = obj.get("hidden_unless_flag")
            if hidden and hidden not in self.state.flags:
                continue
            out.append(obj)
        return out

    def _is_gone(self, character_id: str) -> bool:
        return (
            character_id in self.state.defeated
            or character_id in self.state.spared
            or f"defeated_{character_id}" in self.state.flags
            or f"spared_{character_id}" in self.state.flags
        )

    def present_enemies(self) -> list[str]:
        return [
            eid for eid in self.room().get("enemies", [])
            if not self._is_gone(eid)
        ]

    def present_npcs(self) -> list[str]:
        return [
            nid for nid in self.room().get("npcs", [])
            if not self._is_gone(nid)
        ]

    def _clean(self, text: str) -> str:
        noise = self.world["synonyms"].get("noise", [])
        return strip_noise(normalize(text), noise)

    def _match(self, name: str, candidates: list[dict]):
        query = self._clean(name)
        if not query:
            return None
        for cand in candidates:
            if cand["id"] == query:
                return cand
        for cand in candidates:
            if self._clean(cand["name"]) == query:
                return cand
        prefixed = [
            cand for cand in candidates
            if cand["id"].startswith(query) or self._clean(cand["name"]).startswith(query)
        ]
        if len(prefixed) == 1:
            return prefixed[0]
        if len(prefixed) > 1:
            raise Ambiguous()
        return None

    def find_inventory(self, name: str):
        return self._match(name, [self.world["items"][i] for i in self.state.inventory])

    def find_room_item(self, name: str):
        return self._match(name, [self.world["items"][i] for i in self.visible_items()])

    def find_object(self, name: str):
        return self._match(name, self.visible_objects())

    def find_enemy(self, name: str):
        return self._match(name, [self.world["enemies"][e] for e in self.present_enemies()])

    def find_npc(self, name: str):
        return self._match(name, [self.world["npcs"][n] for n in self.present_npcs()])

    # ---------- command entry ----------

    def handle_command(self, line: str) -> None:
        if self.finished:
            return
        text = line.strip()
        if not text:
            return
        try:
            cmd = parse(text, self.world["synonyms"])
        except ParseError as exc:
            self.sink.write(self.msg(exc.key, **exc.kwargs), "muted")
            return
        try:
            handled = self._dispatch(cmd)
        except Ambiguous:
            self.sink.write(self.msg("ambiguous"), "muted")
            return
        if handled:
            self.state.turns += 1

    def _dispatch(self, cmd) -> bool:
        verb = cmd.verb
        if verb == "help":
            self.do_help()
            return False
        if verb == "look around":
            return self.do_look()
        if verb == "go to":
            return self.do_go(cmd.obj)
        if verb == "use":
            return self.do_use(cmd.obj, cmd.prep, cmd.obj2)
        if verb == "check":
            return self.do_check(cmd.obj)
        if verb == "take":
            return self.do_take(cmd.obj)
        if verb == "inventory":
            return self.do_inventory()
        if verb == "talk to":
            return self.do_talk(cmd.obj)
        return False

    # ---------- actions ----------

    def do_look(self) -> bool:
        room = self.room()
        self.sink.blank()
        self.sink.write(room["name"], "room")
        self.sink.write(self.fmt(room.get("desc", "")))

        items = self.visible_items()
        if items:
            self.sink.blank()
            self.sink.write("You notice:", "muted")
            for iid in items:
                self.sink.write(f"\u2022 [[highlight]]{self.world['items'][iid]['name']}[[/]]")

        objects = self.visible_objects()
        if objects:
            self.sink.blank()
            self.sink.write("You can approach:", "muted")
            for obj in objects:
                self.sink.write(f"\u2022 [[highlight]]{obj['name']}[[/]]")

        enemies = self.present_enemies()
        if enemies:
            self.sink.blank()
            for eid in enemies:
                self.sink.write(f"A [[danger]]{self.world['enemies'][eid]['name']}[[/]] is here.", "danger")

        enemy_ids = set(enemies)
        for nid in self.present_npcs():
            if nid in enemy_ids:
                continue
            self.sink.write(f"The [[dialogue]]{self.world['npcs'][nid]['name']}[[/]] is here.")

        ways = self.ways_out()
        self.sink.blank()
        if ways:
            self.sink.write("Ways out: " + ", ".join(ways), "muted")
        else:
            self.sink.write("No open passages from here.", "muted")
        return True

    def ways_out(self) -> list[str]:
        out = []
        for ex in self.room().get("exits", []):
            out.append(ex.get("label") or self.room_label(ex["to"]))
        for obj in self.visible_objects():
            use = obj.get("use", {})
            if use.get("type") == "door" and obj["id"] in self.state.opened:
                out.append(self.room_label(use.get("goto", "")))
        return out

    def _matches_any(self, target: str, options) -> bool:
        query = self._clean(target)
        if not query:
            return False
        normalized = [self._clean(o) for o in options if o]
        normalized = [o for o in normalized if o]
        if query in normalized:
            return True
        prefixed = [o for o in normalized if o.startswith(query)]
        return len(prefixed) == 1

    def do_go(self, target: str) -> bool:
        # 1. open passages
        for ex in self.room().get("exits", []):
            dest = ex["to"]
            if self._matches_any(target, [dest, self.room_label(dest), ex.get("label", "")]):
                self.move_to(dest)
                return True

        # 2. doors that are open
        for obj in self.visible_objects():
            use = obj.get("use", {})
            if use.get("type") == "door" and obj["id"] in self.state.opened:
                dest = use.get("goto")
                if dest and self._matches_any(target, [dest, self.room_label(dest), obj["name"]]):
                    self.move_to(dest)
                    return True

        # 3. a closed door's destination
        for obj in self.visible_objects():
            use = obj.get("use", {})
            if use.get("type") == "door" and obj["id"] not in self.state.opened:
                dest = use.get("goto")
                if dest and self._matches_any(target, [dest, self.room_label(dest)]):
                    self.sink.write(self.msg("door_closed", door=obj["name"]), "muted")
                    return False

        # 4. approach a highlighted object
        obj = self.find_object(target)
        if obj is not None:
            use = obj.get("use", {})
            if use.get("type") == "door":
                if obj["id"] in self.state.opened:
                    self.move_to(use["goto"])
                    return True
                self.sink.write(self.msg("door_closed", door=obj["name"]), "muted")
                return False
            self.state.approached = obj["id"]
            self.sink.write(self.msg("walked", target=obj["name"]), "muted")
            return True

        # 5. a room that exists but is not adjacent
        for rid in self.world["rooms"]:
            if self._matches_any(target, [rid, self.room_label(rid)]):
                self.sink.write(self.msg("cant_go"), "muted")
                return False

        self.sink.write(self.msg("not_here"), "muted")
        return False

    def move_to(self, dest: str) -> None:
        self.state.room = dest
        self.state.approached = None
        self.sink.blank()
        self.sink.write(self.msg("entered", room=self.room_label(dest)), "muted")
        if self.present_enemies():
            names = ", ".join(self.world["enemies"][e]["name"] for e in self.present_enemies())
            self.sink.write(f"The [[danger]]{names}[[/]] blocks your way.", "danger")
        if self.room().get("finish"):
            self.finish()

    def do_use(self, obj: str, prep: str | None, obj2: str | None) -> bool:
        if obj2:
            source = self.find_inventory(obj)
            target_enemy = self.find_enemy(obj2)
            target_object = self.find_object(obj2)

            if (
                source is not None
                and target_enemy is not None
                and source["id"] == "moon_charm"
                and target_enemy["id"] == "fire_demon"
            ):
                self.banish(target_enemy)
                return True

            if source is not None and source.get("kind") == "weapon":
                if target_enemy is not None:
                    self.attack(source, target_enemy)
                    return True
                if self.find_npc(obj2) is not None:
                    self.sink.write(self.msg("cant_attack", target=obj2), "muted")
                else:
                    self.sink.write(self.msg("no_enemy", enemy=obj2), "muted")
                return False

            if source is not None and target_object is not None:
                return self.unlock_with(source, target_object)

            self.sink.write(self.msg("nothing_happens"), "muted")
            return False

        inv = self.find_inventory(obj)
        if inv is not None:
            return self.use_item(inv)

        target = self.find_object(obj)
        if target is not None:
            return self.use_object(target)

        if self.find_npc(obj) is not None or self.find_enemy(obj) is not None:
            self.sink.write(self.msg("cant_use"), "muted")
            return False

        self.sink.write(self.msg("not_here"), "muted")
        return False

    def use_item(self, item: dict) -> bool:
        if item.get("kind") == "weapon":
            self.sink.write(self.msg("ready_weapon", weapon=item["name"]), "muted")
            return True
        if item.get("type") == "note":
            self.sink.write(self.msg("read", item=item["name"]), "muted")
            self.sink.write(self.fmt(item.get("text") or item.get("desc", "")), "dialogue")
            return True
        if item.get("type") == "key":
            self.sink.write("You'll need to use that on something.", "muted")
            return True
        self.sink.write(self.fmt(item.get("desc", "")), "muted")
        return True

    def use_object(self, obj: dict) -> bool:
        use = obj.get("use", {})
        utype = use.get("type")

        if utype == "door":
            blocked = use.get("blocked_by_enemy")
            if blocked and blocked in self.present_enemies():
                self.sink.write(
                    self.msg("door_blocked", enemy=self.world["enemies"][blocked]["name"]), "muted"
                )
                return False
            if obj["id"] in self.state.opened:
                self.sink.write(
                    self.msg("already_open", door=obj["name"], target=self.room_label(use.get("goto", ""))),
                    "muted",
                )
                return False
            locked = use.get("locked_by")
            if locked:
                if locked in self.state.inventory:
                    self.state.opened.add(obj["id"])
                    self.sink.write(
                        self.msg("unlocked", door=obj["name"], item=self.world["items"][locked]["name"]),
                        "good",
                    )
                    return True
                self.sink.write(self.msg("door_locked", door=obj["name"]), "muted")
                return False
            self.state.opened.add(obj["id"])
            self.sink.write(self.msg("opened", door=obj["name"]), "good")
            self.sink.write(f"Beyond it you can see the {self.room_label(use.get('goto', ''))}.", "muted")
            return True

        if utype == "ending":
            self.finish()
            return True

        if self.state.approached != obj["id"]:
            self.sink.write(self.msg("need_approach", target=obj["name"]), "muted")
            return False
        self.sink.write(self.fmt(obj.get("check", "You see nothing special.")), "muted")
        for flag in use.get("set", []):
            self.state.flags.add(flag)
        return True

    def unlock_with(self, item: dict, obj: dict) -> bool:
        use = obj.get("use", {})
        if use.get("type") != "door":
            self.sink.write(self.msg("nothing_happens"), "muted")
            return False
        if use.get("locked_by") != item["id"]:
            self.sink.write(self.msg("doesnt_fit"), "muted")
            return False
        if obj["id"] in self.state.opened:
            self.sink.write(
                self.msg("already_open", door=obj["name"], target=self.room_label(use.get("goto", ""))),
                "muted",
            )
            return False
        blocked = use.get("blocked_by_enemy")
        if blocked and blocked in self.present_enemies():
            self.sink.write(
                self.msg("door_blocked", enemy=self.world["enemies"][blocked]["name"]), "muted"
            )
            return False
        self.state.opened.add(obj["id"])
        self.sink.write(self.msg("unlocked", door=obj["name"], item=item["name"]), "good")
        return True

    def do_check(self, target: str) -> bool:
        inv = self.find_inventory(target)
        if inv is not None:
            self.sink.write(self.fmt(inv.get("desc", "")), "muted")
            return True

        item = self.find_room_item(target)
        if item is not None:
            self.sink.write(self.fmt(item.get("desc", "")), "muted")
            return True

        obj = self.find_object(target)
        if obj is not None:
            if obj.get("use", {}).get("type") != "door" and self.state.approached != obj["id"]:
                self.sink.write(self.msg("need_approach", target=obj["name"]), "muted")
                return False
            self.sink.write(self.fmt(obj.get("check", "You see nothing special.")), "muted")
            return True

        npc = self.find_npc(target)
        if npc is not None:
            self.sink.write(self.fmt(npc.get("desc", "")), "dialogue")
            return True

        enemy = self.find_enemy(target)
        if enemy is not None:
            self.sink.write(self.fmt(enemy.get("desc", "")), "danger")
            return True

        self.sink.write(self.msg("not_here"), "muted")
        return False

    def do_take(self, target: str) -> bool:
        item = self.find_room_item(target)
        if item is None:
            if self.find_inventory(target) is not None:
                self.sink.write(self.msg("already_have"), "muted")
            else:
                self.sink.write(self.msg("not_here"), "muted")
            return False
        if not item.get("takeable", False):
            self.sink.write(self.msg("not_takeable"), "muted")
            return False
        self.state.taken.add(item["id"])
        self.state.inventory.append(item["id"])
        if self.state.approached == item["id"]:
            self.state.approached = None
        self.sink.write(self.msg("took", item=item["name"]), "good")
        return True

    def do_inventory(self) -> bool:
        self.sink.blank()
        self.sink.write(self.msg("inventory_header"), "room")
        if not self.state.inventory:
            self.sink.write(self.msg("inventory_empty"), "muted")
        else:
            for iid in self.state.inventory:
                self.sink.write(f"\u2022 [[highlight]]{self.world['items'][iid]['name']}[[/]]")
        self.show_hearts()
        return True

    def show_hearts(self) -> None:
        hearts = max(0, min(self.state.hearts, self.max_hearts))
        filled = "\u2665" * hearts
        empty = "\u2661" * (self.max_hearts - hearts)
        style = "danger" if hearts <= 1 else "good"
        self.sink.write(f"Hearts: {filled}{empty}", style)

    # ---------- combat ----------

    def attack(self, weapon: dict, enemy: dict) -> None:
        eid = enemy["id"]
        if weapon["type"] == enemy["weakness"]:
            self.state.defeated.add(eid)
            self.sink.write(
                self.msg("correct_weapon", weapon=weapon["name"], enemy=enemy["name"]), "good"
            )
            if eid == "fire_demon":
                self.state.flags.add("defeated_fire_demon")
                self.finish()
            elif eid == "ice_giant":
                self.state.flags.add("defeated_ice_giant")
            elif eid == "goblin":
                self.state.flags.add("defeated_goblin")
        else:
            self.state.hearts -= 1
            self.state.last_damage_source = enemy["name"]
            self.sink.write(
                self.msg("wrong_weapon", weapon=weapon["name"], enemy=enemy["name"]), "bad"
            )
            self.show_hearts()
            if self.state.hearts <= 0:
                self.death()

    def banish(self, enemy: dict) -> None:
        self.state.defeated.add(enemy["id"])
        self.state.flags.add("banished_demon")
        self.sink.write(
            "The moon charm flares white. The fire demon bows, unravels, and is gone.", "good"
        )
        self.finish()

    # ---------- dialogue ----------

    def do_talk(self, target: str) -> bool:
        npc = self.find_npc(target)
        if npc is None:
            self.sink.write(self.msg("no_npc"), "muted")
            return False
        nid = npc["id"]
        if npc.get("one_shot") and (
            f"_completed_{nid}" in self.state.flags or f"_failed_{nid}" in self.state.flags
        ):
            self.sink.write(self.msg("npc_done", name=npc["name"]), "muted")
            return False
        dlg = self.world["dialogues"].get(npc.get("dialogue"))
        if dlg is None:
            self.sink.write(self.msg("npc_done", name=npc["name"]), "muted")
            return False
        self.mode = "dialogue"
        self.dialogue = {
            "npc": npc,
            "dialogue_id": npc["dialogue"],
            "node": dlg["start"],
            "options": [],
        }
        self._show_node()
        return True

    def _show_node(self) -> None:
        ctx = self.dialogue
        dlg = self.world["dialogues"][ctx["dialogue_id"]]
        node = dlg["nodes"][ctx["node"]]
        speaker = node.get("speaker", ctx["npc"]["name"])
        self.sink.blank()
        self.sink.write(f"{speaker}:", "dialogue")
        self.sink.write(self.fmt(node.get("text", "")), "dialogue")

        if node.get("end"):
            self._apply_effects(node)
            self._end_dialogue(bool(node.get("complete")))
            return

        options = list(node.get("options", []))
        if not options:
            self._end_dialogue(False)
            return
        self.rng.shuffle(options)
        options.append({"text": "Leave.", "leave": True})
        ctx["options"] = options

        self.sink.blank()
        for index, option in enumerate(options, 1):
            self.sink.write(f"{index}. {self.fmt(option['text'])}")

    def _apply_effects(self, effects: dict) -> None:
        for flag in effects.get("set", []):
            self.state.flags.add(flag)
        for iid in effects.get("give", []):
            if iid not in self.state.inventory:
                self.state.inventory.append(iid)
                self.state.taken.add(iid)
                self.sink.write(
                    f"You receive the [[item]]{self.world['items'][iid]['name']}[[/]].", "good"
                )

    def _end_dialogue(self, success: bool) -> None:
        ctx = self.dialogue
        if ctx and ctx["npc"].get("one_shot"):
            nid = ctx["npc"]["id"]
            self.state.flags.add(f"_completed_{nid}" if success else f"_failed_{nid}")
        self.mode = "normal"
        self.dialogue = None

    def handle_dialogue(self, line: str) -> None:
        if self.finished or self.dialogue is None:
            return
        text = line.strip()
        if not text.isdigit():
            self.sink.write(self.msg("invalid_choice"), "muted")
            return
        index = int(text)
        options = self.dialogue["options"]
        if index < 1 or index > len(options):
            self.sink.write(self.msg("invalid_choice"), "muted")
            return

        option = options[index - 1]
        self.state.turns += 1
        if option.get("leave"):
            self.sink.write(self.msg("leave"), "muted")
            self._end_dialogue(False)
            return

        self._apply_effects(option)
        goto = option.get("goto")
        if not goto:
            self._end_dialogue(False)
            return
        self.dialogue["node"] = goto
        self._show_node()

    # ---------- endings ----------

    def finish(self) -> None:
        ending = None
        for candidate in self.world["endings"]:
            if all(flag in self.state.flags for flag in candidate.get("requires_flags", [])):
                ending = candidate
                break
        if ending is None:
            ending = self.world["endings"][-1]

        self.state.outcome = "ending"
        self.state.ending_id = ending["id"]
        self.sink.blank()
        self.sink.write(ending.get("name", "Ending"), "title")
        self.sink.write(self.fmt(ending.get("text", "")), "dialogue")
        self.finished = True
        self.mode = "normal"
        self.dialogue = None

    def death(self) -> None:
        self.state.outcome = "death"
        self.sink.blank()
        self.sink.write(self.msg("death"), "danger")
        self.finished = True
        self.mode = "normal"
        self.dialogue = None

    def do_help(self) -> None:
        self.sink.blank()
        self.sink.write("Commands", "title")
        for entry in self.world["strings"].get("help", []):
            self.sink.write(f"\u2022 [[highlight]]{entry['command']}[[/]] \u2014 {entry['desc']}")
