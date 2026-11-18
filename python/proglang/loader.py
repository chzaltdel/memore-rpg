"""Load the shared JSON data into one dictionary the game can query."""

import json
from pathlib import Path

DEFAULT_DATA_DIR = Path(__file__).resolve().parents[2] / "data"


def _read(path: Path):
    with path.open("r", encoding="utf-8") as fh:
        return json.load(fh)


def load_world(data_dir=None) -> dict:
    base = Path(data_dir) if data_dir else DEFAULT_DATA_DIR

    meta = _read(base / "meta.json")
    weapons_doc = _read(base / "weapons.json")
    items_doc = _read(base / "items.json")
    enemies_doc = _read(base / "enemies.json")
    rooms_doc = _read(base / "rooms.json")
    dialogue_doc = _read(base / "dialogue.json")
    endings_doc = _read(base / "endings.json")
    synonyms = _read(base / "synonyms.json")
    strings = _read(base / "strings.json")
    pronouns = _read(base / "pronouns.json")

    items: dict[str, dict] = {}
    for weapon in weapons_doc.get("weapons", []):
        weapon = dict(weapon)
        weapon["kind"] = "weapon"
        weapon.setdefault("takeable", True)
        items[weapon["id"]] = weapon
    for item in items_doc.get("items", []):
        item = dict(item)
        item["kind"] = "item"
        items[item["id"]] = item

    enemies = {e["id"]: e for e in enemies_doc.get("enemies", [])}

    npcs = {}
    for npc_id, npc in dialogue_doc.get("npcs", {}).items():
        npc = dict(npc)
        npc["id"] = npc_id
        npcs[npc_id] = npc

    endings = sorted(endings_doc.get("endings", []), key=lambda e: e.get("priority", 999))

    return {
        "meta": meta,
        "items": items,
        "enemies": enemies,
        "npcs": npcs,
        "dialogues": dialogue_doc.get("dialogues", {}),
        "rooms": rooms_doc.get("rooms", {}),
        "endings": endings,
        "synonyms": synonyms,
        "strings": strings,
        "pronouns": pronouns,
        "data_dir": base,
    }


def room_name(world: dict, room_id: str) -> str:
    return world["rooms"].get(room_id, {}).get("name", room_id)
