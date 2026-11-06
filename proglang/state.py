"""Run-scoped game state. No I/O."""

import time
from dataclasses import dataclass, field


@dataclass
class GameState:
    player_name: str
    pronoun_id: str
    hearts: int
    room: str
    inventory: list[str] = field(default_factory=list)
    flags: set[str] = field(default_factory=set)
    turns: int = 0
    approached: str | None = None
    taken: set[str] = field(default_factory=set)
    defeated: set[str] = field(default_factory=set)
    spared: set[str] = field(default_factory=set)
    opened: set[str] = field(default_factory=set)
    start_time: float = field(default_factory=time.monotonic)
    last_damage_source: str | None = None
    outcome: str | None = None
    ending_id: str | None = None

    def has_flag(self, flag: str) -> bool:
        return flag in self.flags
