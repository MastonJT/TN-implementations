# Writing cases for `tools/mptest.py`

A case is one match between two copies that tests 1 to 6 keys. Read the docstrings of `Case`, `Data` and `Run` in
[`mptest.py`](../mptest.py) first, and `harness.py` as an example.

**What decides a key is right in multiplayer**
1. The two games stay equal (the tool compares them; nothing to write).
2. Its effect is there with the key on: `expect[key](run)` returns the evidence with numbers, or raises `Missing` through `run.need`.
   Evidence is something of the match (hit points, stockpiles, units, positions, from `run.units`, `run.hp`, `run.res`), never "applied"
   in the log. `run.reached("...")` (the "hook reached" line, in both copies) goes beside it, and stands alone only when the effect
   shows nowhere but on screen.
3. The effect is absent in the control (mode `off`: same data, map and orders, no keys). So the check must tell the two apart: compare
   with a marked and an unmarked unit in the same match when you can.
4. The same with the roles swapped. Write player numbers as `{me}` and `{op}` in the map and orders, `run.me` and `run.op` in checks.

**Rules**
- Read the key's section in `docs/modding-guide.md` (or `docs/bug-fixes.md`), its lines in `examples/Startup/uhc.cfg` and, when the effect is
  not clear, its `.cpp`. Reuse the section's own XML example, unit and measured numbers: they were tested in single player.
- Group keys that do not touch each other, about 5 per match, each with its own units in its own place of the map. A key that can end or
  distort the match goes alone. Short matches: 25 to 60 s of game time; over 90 s only when the key needs it, and say why in `note`.
- The test map is a circle (0.46 of its side from the middle at most). Give `size=`; without it the case thinks in 80 m and is
  played in the middle of a map of 120 m, at the same distances. A Town Center of each player stands at 0.23, 0.23 and 0.77, 0.77 so
  that the match goes on; `bare=True` leaves them out. WoL places no building nearer than 65 m to an enemy's first Town Center: the
  run says "not placed". The state at second 1 is `snap="start"`, before anything happens.
- Groups of 8 at most: the game leaves out what does not fit (the run says "9 of 10 ... on the map").
- Orders come from the player who would give them, never from both, unless that is the point. Keys driven by a click or a command are the
  ones most at risk: test the order itself (`uiTransformSelectedUnit(...)`, `uiTrain...`, `researchByID...`), given by one player.
- A key that only changes what one player sees (the guide's section 7 lists them) uses `modes=("mixed",)` plus `"on"`: on in one copy alone the
  match must stay in sync. Never use `mixed` for a rule of the match.
- Our 36 keys that WoL's own DLL already has are refused beside it (docs/wol-uhc-map.md): their case has `setup="uhc"`. The others use the default.
- Only WoL's public civilizations (no Incas, Tupi or Aztecs), and no Musketeer as the enemy. Proto names are WoL's, from its `protoy.xml`.
- `python -I tools/mptest.py check <theme>` must pass before you finish. It needs no game. Do not start any game.
