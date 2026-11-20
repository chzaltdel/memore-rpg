# Memore RPG

A terminal text adventure, written as the reference Python implementation for a
planned Java and C++ port. Gameplay is typed command input, ANSI colour text,
no saves, no audio, and one short run per playthrough.

## Run

```bash
python3 -m venv .venv
.venv/bin/pip install -r requirements-dev.txt   # optional: pytest only
.venv/bin/python -m proglang
```

Useful flags:

```bash
python -m proglang --no-color        # monochrome
python -m proglang --seed 1234       # reproducible RNG / dialogue shuffle
python -m proglang --width 100       # override wrap width
python -m proglang --validate        # check the content and exit
python -m proglang --runs-dir /tmp/runs
```

`--data <dir>` points at an alternate content directory.

### Java

Requires JDK 17+. From the repository root:

```powershell
# Compile
javac -encoding UTF-8 -d Java/build/classes Java/src/proglang/*.java

# Run directly from compiled classes (quote -D flags in PowerShell)
java "-Dfile.encoding=UTF-8" "-Dstdout.encoding=UTF-8" -cp Java/build/classes proglang.Main
```

Or run the pre-built JAR:

```powershell
java "-Dfile.encoding=UTF-8" "-Dstdout.encoding=UTF-8" -jar Java/memore-rpg.jar
```

On Windows, the launcher automatically switches interactive consoles to UTF-8 (`chcp 65001`) so symbols like `♥`, `•`, and `—` render properly. If you pipe output or still see garbled glyphs, run `chcp 65001` in your terminal first.

To rebuild `Java/memore-rpg.jar` (requires the JDK `bin` directory on `PATH` for `jar`, or invoke `<JDK>\bin\jar.exe`):

```powershell
jar --create --file Java/memore-rpg.jar --main-class proglang.Main -C Java/build/classes .
```

Or using `make` inside `Java/`:

```bash
cd Java
make run
```

All CLI flags (`--no-color`, `--seed`, `--width`, `--validate`, `--runs-dir`, `--data`) work identically:

```powershell
java "-Dfile.encoding=UTF-8" "-Dstdout.encoding=UTF-8" -cp Java/build/classes proglang.Main --validate
```

### C++

Requires C++17 and CMake 3.16+. From the repository root:

```bash
cd C++
cmake -S . -B build
cmake --build build
./memore-rpg
```

On Windows, run `.\memore-rpg.exe` instead. CLI flags work the same as Python and Java. The executable is built in `C++/`, not `build/`.

## Commands

| Command | Effect |
|---|---|
| `LOOK AROUND` | Describe the area; highlighted objects can be approached. |
| `GO TO <thing>` | Walk to a location or a highlighted object. |
| `USE <thing>` | Open a door, read a note, ready a weapon. |
| `USE <weapon> ON <enemy>` | Attack using the rock-paper-scissors weapon table. |
| `CHECK <thing>` | Brief description of an object or carried item. |
| `TAKE <item>` | Pick up an item. |
| `TALK TO <person>` | Enter dialogue; choose numbered replies. |
| `INVENTORY` | List carried items and hearts. |
| `HELP` | Show the command list. |

`USE` and `GO TO` are distinct: a closed door is opened with `USE door`, then
traversed with `GO TO <destination>`. Objects such as a well are approached
with `GO TO well`, then examined with `CHECK well`.

## Rules

- **Hearts:** 3 per run. A wrong weapon guess costs one heart; 0 hearts ends the
  run. Hearts never refill.
- **Combat:** `weapon.type == enemy.weakness`. Correct kills the enemy, wrong
  leaves it standing and costs a heart. No numbers, no crits, no RNG.
- **Death:** summary screen, run record written, return to the menu.
- **Endings:** three, chosen by priority rules over story flags. A catch-all
  ending guarantees a result.
- **Dialogue:** options are shuffled every conversation using the seeded RNG.
  `Leave` is itself an option. Leaving (or a wrong branch) on a one-shot NPC
  permanently loses that run's special reward.
- **Summary file:** written to `proglang/runs/` on both ending and death as
  `<timestamp>_<name>.txt`, UTF-8, LF, flags sorted alphabetically.

## Layout

```
proglang/
  __main__.py     entry point
  loop.py         menu, character creation, run loop
  game.py         command resolution, combat, dialogue, endings
  parser.py       pure verb-object parser
  state.py        run state dataclass
  loader.py       JSON -> world dictionary
  validate.py     dev-time content checks
  summary.py      run record construction and writing
  render.py       markup + ANSI rendering and word wrap
  ansi.py         style table and capability detection
  rng.py          PCG32, identical in every port
  names.py        ASCII name validation
  data/           shared content (JSON)
tests/            pytest suite
```

Core rules (`game.py`, `parser.py`, `state.py`, `rng.py`) do no terminal I/O.
Rendering and input live in `loop.py` / `render.py` / `ansi.py`.

## Data schema

All content is UTF-8 JSON. Every id is stable and independent of display text.

### `meta.json`
| Field | Meaning |
|---|---|
| `title` | Game name, used in the summary header. |
| `schema_version` | Content schema version. |
| `start` | Starting room id. |
| `hearts` | Maximum hearts. |
| `intro` | Text shown before the first prompt. Supports `[[style]]` markup. |

### `rooms.json` — `rooms` map
| Field | Meaning |
|---|---|
| `name` | Display name. |
| `desc` | Text shown by `LOOK AROUND`. |
| `items` | Item/weapon ids lying in the room. |
| `objects` | Scenery: see below. |
| `exits` | Open passages: `{ "to": room_id, "label": "east arch" }`. |
| `npcs` | Present NPC ids. |
| `enemies` | Present enemy ids. |
| `finish` | If true, entering the room immediately ends the run. |

Object fields:

| Field | Meaning |
|---|---|
| `id`, `name` | Stable id and display name. |
| `highlight` | Listed by `LOOK AROUND` as approachable. |
| `check` | Text shown by `CHECK` (or `USE` once approached). |
| `use` | `{ "type": "door" \| "ending" \| other, ... }` |
| `use.goto` | Destination room for a door. |
| `use.locked_by` | Item id required to open the door. |
| `use.blocked_by_enemy` | Enemy id that must be removed first. |
| `hidden_unless_flag` | Object only appears when this flag is set. |

### `items.json` / `weapons.json`
Items: `id`, `name`, `type`, `takeable`, `desc`, optional `text` (readable notes).
Weapons: `id`, `name`, `type`, `desc`. A weapon's `type` is matched against an
enemy's `weakness`.

### `enemies.json`
`id`, `name`, `weakness`, `desc`.

### `dialogue.json`
`npcs`: id -> `{ name, desc, dialogue, one_shot }`.
`dialogues`: id -> `{ start, nodes }`.
A node has `speaker`, `text`, and either `options` or `end`.
An option has `text` and `goto`; it may also carry `set` (flags) and `give`
(item ids). An ending node may carry `complete: true` (success) and the same
`set` / `give` effects. `Leave` is appended automatically as a numbered option.

### `endings.json`
`id`, `name`, `priority`, `requires_flags`, `text`. Lowest priority number wins;
the empty-requirements entry is the catch-all.

### `synonyms.json`
`verbs` (canonical -> aliases), `prepositions`, `noise` (words removed from
targets, e.g. "the").

### `strings.json`
`errors` (message templates using `{name}`, `{item}`, etc.) and `help` entries.

### `pronouns.json`
`sets`: each with `id`, `display`, `they`, `them`, `their`, `theirs`.

## Tests

Python:

```bash
.venv/bin/python -m pytest -q
```

Java:

```powershell
javac -encoding UTF-8 -cp Java/build/classes -d Java/build/test-classes Java/tests/proglang/TestMain.java
java -ea "-Dfile.encoding=UTF-8" "-Dstdout.encoding=UTF-8" -cp "Java/build/classes;Java/build/test-classes" proglang.TestMain
```

Or from `Java/` with `make test`.

The parser, RNG, name rules, summary format, validator, combat, dialogue
one-shot behaviour, navigation gating, and all three endings are covered.

C++:

```bash
ctest --test-dir C++/build -C Debug --output-on-failure
```

## Porting notes

- Copy the PCG32 implementation from `rng.py` literally; seeds must match.
- Keep game logic integer-only and free of floating point.
- Names are ASCII-only so `isalpha`-style checks agree across languages.
- The runtime JSON is the contract; the Python validator is a dev tool only.
- Style names, not escape codes, come out of the game logic.
