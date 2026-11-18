"""Dev-time content validator. Returns a list of human-readable errors."""

DEFAULT_PRONOUN_KEYS = {"id", "display", "they", "them", "their", "theirs"}


def validate_world(world: dict) -> list[str]:
    errors: list[str] = []
    rooms = world["rooms"]
    items = world["items"]
    enemies = world["enemies"]
    npcs = world["npcs"]
    dialogues = world["dialogues"]

    start = world["meta"].get("start")
    if start not in rooms:
        errors.append(f"meta.start references unknown room '{start}'")

    for rid, room in rooms.items():
        for iid in room.get("items", []):
            if iid not in items:
                errors.append(f"room '{rid}' references unknown item '{iid}'")
        for ex in room.get("exits", []):
            if ex.get("to") not in rooms:
                errors.append(f"room '{rid}' has exit to unknown room '{ex.get('to')}'")
        for nid in room.get("npcs", []):
            if nid not in npcs:
                errors.append(f"room '{rid}' references unknown npc '{nid}'")
        for eid in room.get("enemies", []):
            if eid not in enemies:
                errors.append(f"room '{rid}' references unknown enemy '{eid}'")
        for obj in room.get("objects", []):
            oid = obj.get("id", "?")
            use = obj.get("use", {})
            if use.get("type") == "door":
                dest = use.get("goto")
                if dest not in rooms:
                    errors.append(f"object '{oid}' in '{rid}' opens to unknown room '{dest}'")
            locked = use.get("locked_by")
            if locked and locked not in items:
                errors.append(f"object '{oid}' is locked by unknown item '{locked}'")
            blocked = use.get("blocked_by_enemy")
            if blocked and blocked not in enemies:
                errors.append(f"object '{oid}' is blocked by unknown enemy '{blocked}'")

    for did, dlg in dialogues.items():
        nodes = dlg.get("nodes", {})
        if dlg.get("start") not in nodes:
            errors.append(f"dialogue '{did}' has unknown start node")
        for nid, node in nodes.items():
            for opt in node.get("options", []):
                goto = opt.get("goto")
                if goto is not None and goto not in nodes:
                    errors.append(f"dialogue '{did}' node '{nid}' goes to unknown node '{goto}'")
                for gi in opt.get("give", []):
                    if gi not in items:
                        errors.append(f"dialogue '{did}' gives unknown item '{gi}'")
            for gi in node.get("give", []):
                if gi not in items:
                    errors.append(f"dialogue '{did}' node '{nid}' gives unknown item '{gi}'")

    for nid, npc in npcs.items():
        if npc.get("dialogue") not in dialogues:
            errors.append(f"npc '{nid}' references unknown dialogue '{npc.get('dialogue')}'")

    endings = world["endings"]
    if not endings:
        errors.append("no endings defined")
    if not any(not e.get("requires_flags") for e in endings):
        errors.append("no catch-all ending (one with empty requires_flags)")
    ids = [e.get("id") for e in endings]
    if len(ids) != len(set(ids)):
        errors.append("duplicate ending ids")

    for pron in world["pronouns"].get("sets", []):
        missing = DEFAULT_PRONOUN_KEYS - set(pron)
        if missing:
            errors.append(f"pronoun set '{pron.get('id')}' missing keys {sorted(missing)}")

    return errors
