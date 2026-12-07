# Engine Ext Manager

A program for modders that puts our `dinput8.dll` into a mod's game folder, turns its options on, and applies the
WoL packs of `wol-fixes/`. It needs no Python: download `EngineExtManager.exe` from the
[latest release](https://github.com/Gorgorito12/things-new/releases/latest) and run it.

**Windows SmartScreen.** The exe is not signed, so the first time Windows may say "Windows protected your PC".
Click **More info**, then **Run anyway**. To be sure the file is ours, compare its SHA-256
(`Get-FileHash EngineExtManager.exe` in PowerShell) with the one in the release notes (GitHub also shows
each file's SHA-256 on the release page).

Work on **a copy of the game** (the folder you ship in your installer), never on the Steam install. Every change the
program makes is recorded, and **Restore everything** puts the folder back exactly as it was, byte for byte.

**The start.** A small picture shows while the exe unpacks itself (about a second), then the window opens with the
last game folder. The packs of the last release you used are listed at once from the cache; meanwhile a line at the
bottom says "Checking GitHub for the latest release..." and, the first time, "Loading the pack list (12 of 33)...".
Nothing waits for it: the Game tab works at once, and the list changes only when a newer release is out.

**Light or dark.** The program starts in Dark. The **Theme** list at the bottom right picks Dark (the default),
Light or System (it follows Windows' app theme, and switches when Windows does). The choice is kept for the next
start; a choice saved by an older version stays as it was. Dark colours every part of
the window, its dialogs and the Windows title bar. The windows Windows draws itself (the folder and zip pickers)
follow Windows' own theme.

![The Packs tab in dark](media/packs-dark.png)

## In four steps

The Game tab says what to do next; a step is ticked when it is done.

![The Game tab](media/game.png)

1. **Choose the game folder**: the folder with `age3y.exe`. The program says what it holds: the exe, the mod's own
   `uhc.dll` (left as it is), our `dinput8.dll` and its version.
2. **Install the DLL.** The program downloads the release's DLL zip (or takes it from a zip you choose), checks it,
   and copies `dinput8.dll` next to the exe and `engine-ext\engine-ext.cfg` (every key off) beside it.
3. **In Options, press Recommended, then Save.** The four performance keys that change no game rule
   (`bufferedFileReads 64`, `fastVertexFill`, `fastLastInLine`, `modelCacheLimit 0`) are written to the cfg.
4. **In Packs, tick the packs you want and press Apply.** Missing files download first; each pack's options are a
   form.

Then start the game: `engine-ext\engine-ext.log` says `applied` for each key.

## Options

![The Options tab](media/options.png)

**Search.** The box at the top left finds an option without guessing its group (**Ctrl+F** goes there from
anywhere in the window; **Esc** or the × clears it). Type a few words: every word must match, in any case and
with or without accents, and a name is read in its parts, so "last line" finds `fastLastInLine`. It looks in the
names and their aliases, the summaries, the groups, the descriptions and the packs a key needs. **Search results
(N)** lists the keys it found, the name matches first, each with its group; they are the same rows as in the groups,
so a tick there is saved by Save. The groups that hold results show how many ("Performance (2)"); a click on a group
leaves the search. When nothing matches, **Search packs** runs the same words in the Packs tab.

![Search results](media/search.png)

**A key must work when ticked: everything we ship that it needs is set up by the program.** A key whose guide row ("WoL also needs") names something we ship (a `wol-fixes/` pack, an `options.xml` field, the art folder, `dxvk`) has an entry in `NEEDS` of `tools/modder-tool/make_catalog.py`: the program sets it up (the art and `dxvk` boxes, the options-screen fields on Save, the offer to apply the pack) or the entry marks it `manual` with a link; check.py fails otherwise.

**What a key needs** shows under its line: "Needs the pack Y: not applied", with the pack's page and **Tick it in
Packs**; "Works with the pack Y" for a pack that helps but is not required; the art folder, the `dxvk` folder or an
entry of the game's options menu, which the program sets up. When you Save keys whose pack is not applied, one window
asks "X needs the pack Y: apply it too?": **Apply** saves the keys, then applies the packs as from the Packs tab (in
the usual order, with the whole-file warning when one gives it); **Save only** saves the keys and their lines keep
saying the pack is not applied. `faithResource` cannot work without the Faith pack: Save refuses it unless the pack
is applied or chosen there. `menuOptions` adds an entry to the game's options menu (Graphics Options) for each
performance key it names, and takes it out again when the key is no longer named, entry by entry.

![A key's needs line](media/needs-row.png)

The keys are grouped as in the modding guide. Each has a line on what it does, and says whether every player needs
the same setting. **Advanced: arguments** shows a field for a key's arguments, with an example and its full
description. A key set by hand in the cfg, outside the program's block, is shown and left alone.

**Docs ↗** at the end of a key's line opens its section of the guide on GitHub, at the tag of the release the program
uses, so the page matches the key list; four keys (`bufferedFileReads`, `fastVertexFill`, `fastLastInLine`,
`rendererOption`) also have **Measured ↗**, their measurement in `docs/performance.md`. A link takes the keyboard
too: Tab reaches it, Enter opens it.

The program writes its lines between `# --- modder tool ---` and `# --- end ---` in `engine-ext.cfg`. Every other
line of the file stays as it is. **Save** shows in the log each line it added or removed.

**Vulkan** writes `rendererOption`, copies the `dxvk` folder (DXVK's `d3d9.dll`) with its box, and adds the
Renderer entry to the game's menu: the `OptionRenderer` field in `data\options.xml`, after Anti-alias Quality, in the
file's own line ends and encoding (a backup is kept for Restore everything). Players start on DirectX 9 and pick
Vulkan in Options → Graphics Options → Renderer; it is used from the next start, and the start-up screen's spinning
coin shows with Vulkan since 0.11.8. Untick and Save: the entry goes again, when this program added it (a field added
by hand stays, and so does the options-menu pack's check box in the same file, in whichever order they came). A
file that is not the game's `options.xml` is refused, with nothing changed.

![The Renderer entry in the game](media/renderer-entry.png)

**The art folder** (aura rings, the HP bar's orange end, the progress pie) is ticked by itself when a key that draws
it is on (`displayedRange`, `veterancyBonus`, `overhealHitpointBars`, `nurseryFactor`); the note under it says
which. Every player needs that folder. You can untick it.

## Packs

![The Packs tab](media/packs.png)

Each pack shows its status (not applied, applied, partial, not downloaded), its size and the keys it needs.
**Apply** downloads it (and the packs it uses), runs it, and writes its keys to the cfg, marked with its name
(`partisans  // pack: guerrilla`). **Remove** undoes it and takes out the keys no other pack or option needs.

To install the **Cuban Leather Cannon**, select it in Packs and press **Apply**. Then place **Leather Cannon**
in the WoL Scenario Editor. The pack configures its quick rammer transitions along with its art and unit data.

**Search.** The box above the list keeps only the packs whose title, name, description or keys match (Esc shows
them all). A ticked pack the search hides stays ticked: the line says "3 ticked (2 hidden by the search)", and Apply
acts on it too. **Select all** during a search asks whether to tick only the packs shown, or all of them.

**Several at once.** Tick packs in the first column (a click on the box, or the space bar on the selected rows;
Ctrl+click and Shift+click select several rows). **Select all**, **Select none** and **Not downloaded** tick
them in one go; the line beside them counts the ticked packs and their size. The buttons then act on the ticked packs
(with none ticked, on the selected row, as before):
- **Download (N)** fetches their files in parallel, the progress bar and the file below the list;
- **Apply (N)** first downloads what is missing, then applies them in order: a pack goes after the packs it uses or
  goes on top of (the Campaign fix before its historical version, added when it is not ticked). Two ticked packs that
  replace the same files (King of the Hill maps and the Levant start fix) are refused before anything is written;
- **Remove (N)** removes them the last applied first.

Before it starts, one window lists the packs in their order with the options each one gets: the values of its form
(click a pack to change them), or its defaults when its form was never opened. OK starts; **Cancel** under the
progress bar stops after the pack in progress. A summary ends it: done, skipped and failed, with the reason. One pack
that fails does not stop the others, unless a later pack needs it.

![Applying several packs](media/batch-confirm.png)

- A pack that was applied shows the options it was applied with; remove it to apply it with others.
- Two packs that change the same file are removed in reverse order: the program names the one to remove first.
- The Oil panel uses the files of the Faith panel; with its faith row it includes that pack, which then shows as
  "in Oil panel".
- The Extended fonts pack needs aoe3-blender-tools and stays console only.
- King of the Hill maps and the Levant start fix replace the same map (`RM4\NEWLevant.xs`): one or the other.
- Campaign, historical version goes on top of the Campaign fix, which the program applies first.
- **Packs that replace whole game files** (the two campaign packs, Home city models) show "⚠ replaces whole files" in
  the list, an amber line in their pane and beside them in a batch. Before they are applied, one warning names the
  files, the packs that edit them (marking those applied now), and what happens: changes in those files are lost
  until the pack is removed; the program refuses files that are not WoL's own; in a batch the pack goes first and the
  others can follow; after a WoL update of those files, remove it and apply it again; Remove puts the exact previous
  files back. It ends with **Apply anyway** or **Cancel**. From the console, `apply campaign` prints the same warning
  and goes on only with `--yes`.

![The warning](media/whole-files-warning.png)
- The pane of each pack links to its pages on GitHub at the release's tag: **Pack page ↗** (its folder),
  **Read me ↗** (its README) and, for the packs that replace whole files, **How to add it by hand ↗**: a page
  (`MANUAL.md`) with each change the pack makes, so a modder can make them in his own files instead. The warning has
  the same link, **Add by hand instead ↗**, and the console prints its address.
- The art and map packs (King of the Hill maps, Levant start fix, Red Beach terrain, Building model bones, Home city
  models, Paraguayan works, the two campaign packs) only copy files; their downloads go from 0.1 MB to 60 MB (Home
  city models).

## Restore everything

![After Restore everything](media/restored.png)

It undoes every change of the program, the last first: packs, cfg lines, the art and dxvk folders, the DLL. The
folder is then byte for byte as before the first change. The record is kept in
`%LOCALAPPDATA%\EngineExtManager\journals\`, outside the game folder, and is deleted when everything is undone.

## Safety

![The game running](media/game-running.png)

- While the game runs from the folder, nothing can be changed.
- A folder under `steamapps` is refused until you tick "I understand".
- Every downloaded file is checked (SHA-256): the DLL zip against the release's digest, the packs and the key list
  against the repository at the release's tag (`packs-index.json`, then each `pack.json`). A file that does not match
  is deleted and refused.

## Updates

![A newer release is out](media/update-bar.png)

**The program updates itself from 0.11.9 on.** An exe of 0.11.8 or older only shows a link: download the new exe
from the release page once, and from then on it updates itself. From 0.11.9 on the file is `EngineExtManager.exe`,
with no version in its name (it stays right after an update, and shortcuts keep working); the window's title bar
shows the version.

When a newer release is out, a blue bar across the top of the window says so: "Engine Ext Manager 0.12.0 is out (you
have 0.11.9)", with **What's new** (the release's page), **Update now**, **Later** (the bar comes back at the next
start) and **Skip this version** (it is not offered again; a newer one is). The program looks at each start, and
every four hours while it is open, with the same single call to GitHub. The Game tab keeps the same line, also after
Later or Skip.

**Update now** downloads the new exe and checks its SHA-256 against the release; a file with no SHA-256 or a wrong
one is refused and nothing changes. The new exe then takes the place of the one you run (the same file name and
folder), opens with the same game folder, and the old window closes. The new one deletes the old copy it leaves
(`EngineExtManager.exe.old`). If anything fails (a folder you cannot write in, an antivirus that holds the file), the old exe
stays as it was, and the bar says why, with the release's page to download it by hand. While packs are being applied
or another task runs, the update waits, and is offered again when the task ends.

When the game folder has our `dinput8.dll` and the release has a newer one, the bar also says "Your game has
dinput8.dll 0.11.8; 0.11.9 is out", with **Update**: the same as the Update button of the Game tab, which keeps
`engine-ext.cfg`.

## No internet

Download `UHC-<version>-offline.zip` once: it holds the program, the DLL zip, every pack and the manifest. Put it
next to the exe (the program finds it when there is no connection), or choose it with **Use a zip...**. A plain
`UHC-<version>.zip` also works for the DLL.

A newer release's key list (`catalog.json`, from the repository at the release's tag) is used at once, so the
Options tab shows the new keys before you update the program.

**Where the files come from.** One call to GitHub's API gives the latest release (the anonymous limit is 60 calls an
hour; the program makes one per start, and one every four hours while it is open). The DLL zip is that release's asset. The packs and the key list come from the
repository at the release's tag, through raw.githubusercontent.com, which is not the API. They are cached by tag in
`%LOCALAPPDATA%\EngineExtManager\cache\`, so a pack downloads once. A dropped connection is tried again (the log
says so); when GitHub cannot be reached at all, the window says why, with **Try again**, and **Use a zip...** works
with no internet.

## From the console

The same exe takes commands (and prints them to `%LOCALAPPDATA%\EngineExtManager\last-run.log`):

```
EngineExtManager.exe <folder> status --online
EngineExtManager.exe <folder> install --online
EngineExtManager.exe <folder> recommended
EngineExtManager.exe <folder> apply guerrilla nearby=30 cooldown=60 --online
EngineExtManager.exe <folder> restore-all
EngineExtManager.exe update
```

`--offline <UHC-<version>-offline.zip>` instead of `--online` works with no internet. `status` also says whether a
newer release is out, and whether the folder's `dinput8.dll` is older than it. `update` updates the exe itself, as
Update now does (the old copy is deleted at the next start).

## For developers

From the source code, `python -m modder_tool` in this folder runs it (`--packs <folder>` for packs; by default the
repository's `wol-fixes`).

| File | What it does |
|---|---|
| `modder_tool/app.py` | The window (tkinter). |
| `modder_tool/manager.py` | The rules: the journal, the game-running and steamapps guards, the packs' keys. |
| `modder_tool/fetch.py` | The release (one API call), the repository's files at its tag (raw.githubusercontent.com), the cache, the offline zip, the SHA-256 checks. |
| `modder_tool/packs.py` | Runs a pack's `apply_fix.py` in the program (runpy), reads `pack.json`, turns `--check` into a status. |
| `modder_tool/cfgfile.py` | The managed block of `engine-ext.cfg`. |
| `modder_tool/journal.py` | The record behind Restore everything. |
| `modder_tool/dll.py`, `game.py`, `catalog.py` | The DLL zip, what the folder holds, the key list. |
| `make_catalog.py` | Writes `modder_tool/catalog.json` from `examples/Startup/uhc.cfg`, `kHandledKeys` and the guides, the `"hashes"` of every pack's `pack.json`, and `packs-index.json`. |
| `packs-index.json` | Generated: the path and SHA-256 of the catalog and of every `pack.json`; the trust root of the downloads. |
| `check.py` | Keeps the program in step with the project (below). |
| `build_exe.py` | The exe, with PyInstaller from `.venv` here (ignored by git). |
| `screenshots.py` | Drives the window from a list of steps and saves PNGs (the exe: `--drive`). |
| `make_splash.py` | Draws `media/splash.png`, the picture the exe shows while it unpacks itself. |
| `modder_tool/links.py` | The addresses of the pages the program links to, at the release's tag. |
| `make_manual.py` | Writes `wol-fixes/<pack>/MANUAL.md` for the packs that replace whole files (`--check`: up to date). |
| `check_links.py` | Checks every link: in the repository before publishing (`--ref` or `--worktree`), on GitHub after (`--github --tag <tag>`). |
| `modder_tool/search.py` | The search boxes: the words (case, accents and camelCase folded), the score and the ranking of the keys, the pack filter (`tests/test_search.py`). |
| `modder_tool/selfupdate.py` | The self-update: the download checked against the release, the exe replaced and put back on a failure, the restart, the `.old` copy deleted. `build_exe.py --version 0.11.10` builds a newer-numbered copy for its test against `tests/fakerelease.py` (`--rate` slows the download for screenshots). |
| `modder_tool/theme.py` | Light and dark: the palettes, the ttk styles, the title bar, the tick boxes, Windows' app theme. |

The text colours of both themes and their contrast (WCAG AA asks 4.5:1 for body text; the light colours are the ones
the program always had):

| Text | Light | Dark |
|---|---|---|
| Body text | `#000000` on `#f0f0f0` 18.4:1, on `#ffffff` 21.0:1 | `#e6e6e6` on `#202020` 13.1:1, on `#2b2b2b` 11.3:1 |
| Muted text | `#555555` on `#f0f0f0` 6.5:1, on `#ffffff` 7.5:1 | `#a8a8a8` on `#202020` 6.9:1, on `#2b2b2b` 6.0:1 |
| Link, busy line | `#0b5cad` on `#f0f0f0` 5.9:1 | `#6cb4ff` on `#202020` 7.5:1 |
| Applied (green) | `#1e7d32` on `#ffffff` 5.2:1 | `#6fcf73` on `#2b2b2b` 7.3:1 |
| Partial (orange) | `#b26a00` on `#ffffff` 4.2:1 | `#f0a742` on `#2b2b2b` 7.0:1 |
| Failed (red) | `#a00000` on `#ffffff` 8.4:1 | `#ff8a8a` on `#2b2b2b` 6.2:1 |
| Warning bar | `#5c3c00` on `#fff4ce` 9.1:1 | `#ffe08a` on `#3a3115` 10.0:1 |
| Error bar | `#8a0000` on `#fde7e9` 8.5:1 | `#ffb4b9` on `#45242a` 8.1:1 |
| Update bar | `#00315c` on `#e5f1fb` 11.5:1, link `#0b5cad` 5.8:1 | `#d6eaff` on `#15324e` 10.7:1, link `#8cc4ff` 7.2:1 |
| Selected row | white on the Windows accent | `#ffffff` on `#1f4f80` 8.4:1 |
| `tests/` | `python -m unittest discover -s tests`; `fakerelease.py` serves a stand-in for GitHub's API and raw files locally. |

**`check.py`.** `python -I tools/modder-tool/check.py --quick` belongs before every commit of a new key, a changed
`src/` or a changed pack: it checks the catalog against the sources and every `pack.json`. The full run, before a
release (`make_release.py` runs it and stops when it fails), also applies and removes every pack on a scratch copy of
the game files it reads, from `C:\AoE3-UHC-WoLReal` (only read), and checks that every file comes back byte for byte.

The pack contract (`pack.json`, `--no-cfg`) is in [`wol-fixes/README.md`](../../wol-fixes/README.md).
