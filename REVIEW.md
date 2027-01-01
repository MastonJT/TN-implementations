# Reviewing a change to this repository

What a review should look for here. The rules themselves, with their reasons, are in [AGENTS.md](AGENTS.md) and
[docs/shared-hooks.md](docs/shared-hooks.md).

## Important

The DLL writes into a running game with fixed addresses, so these crash the game, put a multiplayer game out of sync, or
publish what must not be:

- **A write to the exe's memory** whose stock bytes `VerifyAll` did not check first.
- **A second `jmp` at a site that has a shared hook** (`docs/shared-hooks.md` lists them): the other key stops working.
- **A hook that relocates instructions**, leaves by anything but a `jmp` to its continuation, or changes a register, flag
  or x87 value that is live there.
- **A new `kFeatures` entry in the wrong place**, or without the comment that says what its order depends on.
- **A key that changes the simulation and reads what differs between players:** the local player, a real clock, unsynced
  randomness, or a container ordered by pointer or hash.
- **Code copied from `reference/AoE3UnHardcoded`**, which has no license, or from any other closed DLL.
- **A name that must stay out of the exported files**, in a comment or a string where `export_public.py` has no pattern
  for it (it checks the ones in its `BANNED` list).
- **Something a unit, a building or a city already did that is gone**, and its `CARD.md` does not say that the user agreed.
- **A document that says a feature was tested in the game** when the change shows no log, video or screenshot of it.

## Leave out

- `docs/porting-code/`, `src/generated/`, `catalog.json` and `packs-index.json`: scripts write them. Review the source.
- What `tools/check.py` or the build reports: stale generated files, dates, pack hashes, missing catalog entries.
- Wording and style, unless a sentence is wrong. At most five small remarks, the most useful ones.
