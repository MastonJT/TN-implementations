# wol-fixes

Packs for Wars of Liberty: each folder with an `apply_fix.py` changes a WoL folder (data, art, layouts) for a
feature of the DLL, with a backup and a `--restore`. They run from the console (`python apply_fix.py <WoL folder>`,
Python 3.12 or newer) or from Engine Ext Manager ([`tools/modder-tool`](../tools/modder-tool/README.md)), which
downloads them from the release. Each pack's `README.txt` says what it changes and why.

The other folders hold notes for the WoL team. The replies to it and the final checks up to 2026-12-18 are in the history:
[`wol-fixes` at `004004db`](https://github.com/Gorgorito12/things-new/tree/004004db9fd569046fd24b4dfe0a562a33179d96/wol-fixes).

## The file packs (`_common/zipfix.py`)

Twelve packs put files into the WoL folder, and the last four also edit the game's XML files: `maps-koth`, `maps`, `redbeach-terrain`, `building-bones`,
`homecity-models`, `paraguayan-works`, `campaign`, `campaign-historical`, `shoulder-rockets`, `cuetero-fire-lance`, `armoured-cannon` and `cuban-tents`. They share one applier,
`_common/zipfix.py`; each one's `apply_fix.py` holds only a `SPEC` (its sources: a fix zip, or a folder of loose files
at their game paths; a `--variant` choice; a list of old copies to take out) and loads it.

- `originals.json` lists every file it installs with the SHA-256 of WoL's own copy (`null`: a file WoL does not have)
  and every file it takes out. Apply refuses, writing nothing, when a file is neither WoL's nor the pack's (another
  pack or a hand edit changed it); `--force` writes it anyway, with the same backup. So the `*-originals.zip` of a
  folder is not downloaded: the backup comes from the WoL folder itself.
- The backup (`<name>-backup\` with `manifest.json`: `changed`, `added`, `removed`, `folders`, `variant`) is written
  before the first file; `--restore` puts everything back byte for byte and removes the folders it made.
- `edits` in a `SPEC` names the game's XML files that the pack edits in place, each with a function that takes the text
  and returns it edited. The rest of the file stays as it is, so other packs' edits are kept. An edit that does not find
  its place stops the apply before anything is written. List those files, and their `.xmb`, as `"edits"` in `pack.json`.
- `--check` prints `fixed: N of M` (and `edited: N of M`) and exits with 0 only when every file is the pack's.
- None of them writes a cfg key (`--no-cfg` is accepted and changes nothing). The keys of `armoured-cannon`, `shoulder-rockets` and `cuetero-fire-lance` are in
  their `pack.json` for Engine Ext Manager; from the console, add them by hand.
- A new file pack: write its `SPEC` in a copy of another one's `apply_fix.py`, generate `originals.json` with
  `zipfix.make_originals(SPEC, <pack folder>, <a WoL folder with its own files>)`, then the usual `pack.json`,
  `.gitattributes` line and `make_catalog.py`.

## The pack contract

Every pack must work in Engine Ext Manager, which downloads its files from the repository at a release's tag and
checks each one's SHA-256. `python -I tools/modder-tool/check.py --quick` checks the rules below; the full run also
applies and removes each pack on a scratch copy of the game files.

**A key must work when ticked: everything we ship that it needs is set up by the program.** A key whose guide row ("WoL also needs") names something we ship (a `wol-fixes/` pack, an `options.xml` field, the art folder, `dxvk`) has an entry in `NEEDS` of `tools/modder-tool/make_catalog.py`: the program sets it up (the art and `dxvk` boxes, the options-screen fields on Save, the offer to apply the pack) or the entry marks it `manual` with a link; check.py fails otherwise. A pack that a key needs is offered when the key is saved: "X needs the pack Y: apply it too?".

After any change to a pack's files or its `pack.json`, run `python -I tools/modder-tool/make_catalog.py`: it writes
the pack's `"hashes"` and `tools/modder-tool/packs-index.json` (the SHA-256 of every `pack.json`, which the program
checks first). A new pack folder also needs its line in `.gitattributes`, `/wol-fixes/<name>/** -text`, so git stores
its files byte for byte and GitHub serves the bytes that were hashed and tested.

### The script

- `apply_fix.py <WoL folder> [options]` applies, `--check` says what is applied and changes nothing, `--restore`
  puts the backed-up files back. A folder under `steamapps` is refused unless `--force` is given.
- Its own standard library only. It reads `sys.argv`; it ends with `sys.exit("apply_fix: <message>")` on an error,
  or with exit code 0. (The program runs it in its own process, with `runpy`, its output captured.)
- Before the first write, a backup of every file it changes goes to `<WoL folder>\<name>-backup\` (with a
  `manifest.json` of the files it changed and added), and `--restore` puts them back byte for byte.
- `--check` prints one line per thing it checks, with words such as `applied`, `present`, `missing`,
  `not applied`, or `N of M`; or it exits with 0 only when everything is applied (`"check_exit": true`).
- **`--no-cfg`**, in every script that writes a key to a cfg: with it, the script neither writes nor backs up nor
  restores any cfg file, and `--check` does not report the cfg. The program writes the keys of `pack.json` itself,
  in its own block of `engine-ext.cfg`. Without the flag, the script works as before for console users.

- **A pack that changes an official random map** (`RM4\<map>.xs`, `.xml` or a `.set`) must leave the maps' sums right in
  `data\resources.xml`, or every multiplayer match goes out of sync in seconds, on every map
  ([why](../docs/observer-mode.md#the-cause-the-list-of-map-sums)). `zipfix.py` does it by itself; another script calls
  `mapsums.sync(<WoL folder>)` of `_common/mapsums.py` after it applies and after it restores, `mapsums.report(...)` in its
  `--check`, and never puts that file in its backup. List `data/resources.xml` in `"edits"` and `_common` in `"depends"`.

### `pack.json`

```json
{
 "contract": 1,
 "name": "guerrilla",
 "title": "Spanish guerrilla",
 "description": "One line, plain words.",
 "version": "0.10.0",
 "files": ["apply_fix.py", "pack.json", "README.txt"],
 "backup": "guerrilla-backup",
 "no_cfg_flag": true,
 "options": [
  {"name": "nearby", "type": "number", "arg": "--nearby", "default": null, "min": 0, "min_exclusive": true,
   "max": 200, "label": "Nearby radius (metres)", "help": "What it does, in a sentence."}
 ],
 "keys": [{"line": "partisans"}]
}
```

| Field | What it holds |
|---|---|
| `name` | The folder's name. |
| `title`, `description` | What the Packs tab shows. |
| `version` | The repository's version (`make_catalog.py` writes it). |
| `hashes`, `size` | Written by `make_catalog.py`: the SHA-256 of every file the pack ships (each file of a folder entry), and their total size. The program downloads exactly these files and checks each one. |
| `files` | Only what the pack ships: the script, `pack.json`, README and the data it copies. A folder ends with `/`. Screenshots, PSDs and notes stay out. |
| `backup` | The backup folder in the WoL folder: the status reads it. (`trigger-names`: `backup_marker`, a glob of its `.names-orig` copies.) |
| `no_cfg_flag` | `true` when the script takes `--no-cfg`. |
| `options` | The form: `type` is `flag`, `number`, `integer`, `choice` (with `choices`), `text` or `folder`; `arg` is the script's option (`null`: an option of the program only, as a key to add); `default`, `min`, `max`, `min_exclusive`, `requires` (another option), `test_only`, `label`, `help`. |
| `keys` | The cfg lines the pack needs: `line`, `when` (an option that must be on) and `mode`: `single` (one line), `multi` (several lines, as techGadgets) or `merge` (one line for every pack, as turretArc, of which the DLL reads one). |
| `animations` | For a pack with a `.tactics` file: each unit's `unit`, `animfile` and `tactics` (paths in `files/`; `null` when the unit keeps WoL's own), and `not_needed`: the states it does without and why. `tools/anim_states.py` checks them ([unit-animations.md](../docs/unit-animations.md#the-check)). |
| `depends`, `conflicts` | Packs whose files it uses (oil-panel uses faith-panel's; the file packs use `_common`); packs it includes (removed first, then shown as "in <title>"). |
| `excludes` | Packs that replace the same files with another version (maps-koth and maps, `RM4\NEWLevant.xs`): one or the other; the program refuses the second until the first is removed. |
| `requires_applied` | Packs it goes on top of (campaign-historical on campaign): the program applies them first, and the reverse-order rule keeps them until it is removed. |
| `hidden` | Not a pack to apply (`_common`): downloaded as a dependency, never listed. |
| `replaces_whole_files` | The game files it replaces whole (the campaign packs, homecity-models; each must be one WoL has, in its `originals.json`). The program warns before applying it, names the packs that edit them and applies it before them in a batch. |
| `readme`, `manual` | Written by `make_catalog.py`: the pack's README (README.md, LEEME-README.txt or README.txt; every pack needs one) and its `MANUAL.md` (`tools/modder-tool/make_manual.py`, required for a pack with `replaces_whole_files`). The Packs tab links to both. |
| `edits` | The data files it changes in place (`data/techtreey.xml`), so the warning above can name it. The full `check.py` applies each pack and fails when a data file it changed is in neither list. |
| `check_exit`, `check_modes`, `status_ignore` | How its `--check` reads: an exit code; the option sets to try (a pack applied in another mode); check lines that are not a failure. |
| `requires_external` | What a console-only pack needs (fonts). |
| `notes`, `check_skip` | A note for the Packs tab; a reason to skip the round trip in `check.py`. |
| `check_needs` | `{"file", "text", "why"}`: `check.py` skips the round trip, and says the pack was not tested, while that file of its WoL folder lacks the text. For a pack that needs newer WoL data. |

## The card

`CARD.md`, in the pack's folder: what the unit, the building or the city already does well, so that nobody takes it away while
changing something else ([the rule](../AGENTS.md#before-a-change-and-after-it)). It is read before the work starts and written when
it ends; a pack gets its first one the next time it is changed. It is not shipped: leave it out of `files`.

```
# Armoured cannon

## What it does

| What | It depends on | See it |
|---|---|---|
| In tow, the horse bends its body into a turn | key `towTurn Fahrpanzer`; clips `Trot_left`, `Trot_right` | `armouredCannon-turn-wol` |
| The gunner goes inside to fire | clip `Bombard_unlimber` | `armouredCannon-wol` |

## How it was made

The tools and the clips it was made with, and what the next one can take from it.

## Changes

- 2026-12-31: what changed, what was checked again, and what went, with the day the user agreed.
```

- One row per thing that a player would miss. What no file says goes in too, such as a hat that sits low because the user likes it so.
- In "It depends on", a line or a clip that does two things is in two rows. That is what was missed on 2026-12-31.
- `tools/check.py` fails when a pack's `files/`, scripts, zips or `keys` changed since `main` and its card did not. It reads only that:
  whether the card is true is for who writes it. A change that leaves everything as it was still gets its line in "Changes".
