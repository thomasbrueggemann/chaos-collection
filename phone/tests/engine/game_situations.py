"""The game's calls as the engine receives them: a copy of src/sim/situations.cpp, kept in situations.json.

`python3 phone/tests/engine/game_situations.py` lists openings that the game has changed since."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[2] / "src/sim/situations.cpp"


def load():
    return json.loads((HERE / "situations.json").read_text(encoding="utf-8"))


def callers(situation):
    """Everyone phoneFits() and phoneRing() in src/sim/phonecall.cpp let ring for a situation, the usual one first."""
    usual = load()[situation]["character"]
    neighbours = ["bathrobe_bob", "gladys", "pool_pete", "yoga_yvonne", "griller_gary", "kite_kid", "mr_binoculars", "grandma"]
    return [usual] + [c for c in neighbours if c != usual and situation in ("stuck_in_bin", "gnome_missing")]


if __name__ == "__main__":
    source = SOURCE.read_text(encoding="utf-8")
    for ident, call in load().items():
        opening = call["opening"]["en"].replace("It's Bob!", "It's {name}!")
        print("same   " if opening in source else "CHANGED", ident, [o["id"] for o in call["options"]])
