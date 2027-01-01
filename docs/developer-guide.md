# Developer guide

How to build the DLL, test it safely, add a feature, and reverse engineer `age3y.exe` the way
this project did. For using the DLL in a mod, see [modding-guide.md](modding-guide.md); for the
internals of each feature, [how-it-works.md](how-it-works.md).

## 1. Build

**Requirements:**
- Windows, with Visual Studio's "Desktop development with C++" workload: MSVC x86 tools and
  MASM (`ml.exe`). This project uses Visual Studio 2026; 2022 should work but was not tested.
- CMake 3.25 or later. The copy bundled with Visual Studio works:
  `<VS>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
- Python 3, for the tools. The capstone checks in [section 6](#6-reverse-engineering-workflow)
  also need `pip install capstone pefile`, preferably in a virtual environment.

**Commands**, from an "x86 Native Tools Command Prompt" or with full paths:

```
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32
cmake --build build --config Release
dumpbin /exports build\Release\UHC.dll
```

- The game is 32-bit, so configure with `-A Win32`; `CMakeLists.txt` stops an x64 configure on
  purpose. For Visual Studio 2022 the generator is `"Visual Studio 17 2022"`.
- The output is `build\Release\UHC.dll`, linked with the static C runtime, so it needs no
  redistributable, and `build\Release\dinput8.dll`, the same code for a game that keeps another `UHC.dll`
  ([how-it-works.md](how-it-works.md#beside-another-dll)).
- `dumpbin /exports` must list `_UHCMain@0`, the exact name the loader asks for.

### The checks

`python -I tools/check.py` runs the checks that need no game, in about 5 seconds; `--fix` writes the generated files
first. They run by themselves in two places:

- **At every commit and merge**, once this clone has `git config core.hooksPath tools/githooks` (its worktrees share
  it). A commit that fails them is stopped, whoever makes it: an agent, GitHub Desktop or you. They read the files in
  the folder, not only the staged ones. A clean merge that git stopped is finished with `check.py --fix`, `git add` and
  `git commit`.
- **At every pull request and on `main`**, in `.github/workflows/checks.yml`, with a Release build and its exports. The
  dates are left out there, since they need the whole history.

One of them compares this work with `main`: a pack that changed needs its [card](../wol-fixes/README.md#the-card) changed too.

**Layout:**

| Path | What |
|---|---|
| `src/dllmain.cpp` | Host guard; resolves the cfg path and calls `ApplyFeatures`. |
| `src/startup.*` | `ApplyFeatures`, what both builds run: the working directory, the cfg load, `menuOptions`, then the feature loop. |
| `src/config.*` | The `uhc.cfg` parser. |
| `src/patch.*`, `src/site.h` | Verify-then-patch helpers. |
| `src/features.h` | The feature registry (`kFeatures`) and the handled keys (`kHandledKeys`). |
| `src/features/*.cpp` | One apply function per key or key group. |
| `src/hooks/*.asm` | The MASM hooks; `common.inc` holds `TRACE_ONCE`. |
| `src/unittypes.*` | Extra abstract unit types requested by features. |
| `src/generated/sites.h` | Expected stock bytes, written by `tools/gen_sites.py`. Do not edit it. |
| `tools/` | `gen_sites.py`, the data tools and `re/` (tracers); see [tools/README.md](../tools/README.md). |
| `docs/` | This guide, the [modding guide](modding-guide.md) and the research notes. |
| `examples/` | A complete `Startup\uhc.cfg`. |

## 2. A safe test bed

Never modify the Steam install. Work on a copy:

1. **Copy the game folder**, e.g.
   `robocopy "<Steam>\steamapps\common\Age Of Empires 3\bin" C:\AoE3-UHC-Test /E`.
2. **Replace the copy's `age3y.exe`** with a UHC-patched exe
   ([modding guide, section 1](modding-guide.md#getting-an-exe-with-the-loader)).
3. **Copy `build\Release\UHC.dll`** next to it, and `examples\Startup\uhc.cfg` into its
   `Startup\` folder.
4. **Start it** any way you like: a double-click, or from PowerShell:

   ```powershell
   Start-Process -FilePath C:\AoE3-UHC-Test\age3y.exe
   ```

   The DLL makes the exe's folder the working directory, and the log's second line,
   `UHCMain: working directory …`, confirms it.

5. **Read `UHC.log`** next to the exe. Delete it before each run: it is appended.

**One copy per test, when several people or sessions test at once.** A copy is about 3.8 GB and
takes seconds to make: `robocopy C:\AoE3-UHC-Test C:\AoE3-UHC-Poison /E /XF UHC.log`. Give it its own
cfg and data. The `damageOverTime` test copy gets its data from `tools/dot_testdata.py`. Only one
`age3y.exe` should run at a time, so check `Get-Process age3y` before starting one.

**Shared profile.** The copy uses your normal user profile
(`Documents\My Games\Age of Empires 3\Users3\<profile>.xml`, a UTF-16 file). A first run of a
copy may reset the resolution there (`optiongrfxres`). Back the profile up before testing.

**Safety checks**, before and after a session:

```powershell
$root = "<Steam>\steamapps\common\Age Of Empires 3\bin"
function Listing { Get-ChildItem -LiteralPath $root -Recurse -File |
    ForEach-Object { "{0}`t{1}`t{2}" -f $_.FullName.Substring($root.Length), $_.Length, $_.LastWriteTimeUtc.ToString("o") } }
Listing | Set-Content steam-before.tsv                        # once, before working
Compare-Object (Get-Content steam-before.tsv) (Listing)       # later: must print nothing
(Get-FileHash "$root\age3y.exe" -Algorithm SHA256).Hash       # must be B1A1DAB7…11D9D
```

Use the same `Get-ChildItem` options both times: `-Force` adds hidden files and makes the two
listings differ. `python -I tools/testbed.py safety record` / `safety check` does the same.

### The test copies

Not every PC has all of these: list `C:\AoE3-UHC*` and `C:\WoL-Test` first. A missing one is made again with the
`robocopy` line of its entry.

`C:\AoE3-UHC-Test` is a robocopy of the Steam `bin\` folder, with two changes:
- `age3y.exe` is replaced by the Knights and Barbarians exe (stock + UHC loader, `d21d0173…`);
- `UHC.dll` is our build, next to `Startup\uhc.cfg`.

To test:
1. Copy `build\Release\UHC.dll` there.
2. Launch `age3y.exe` from any folder: the DLL makes the exe's folder the working directory (UHC 1.10 does the same), and `ignoreRegistryPath` makes the game read the copy's data. Loose files in the copy's `data\` override the archives (verified with `homecitylevels.xml`).
3. Read `UHC.log` next to the exe. It shows:
   - each feature as `applied` / `FAILED`;
   - the keys not implemented yet;
   - `hook reached: …` the first time the game runs each hook. Put `TRACE_ONCE` from `hooks/common.inc` at the top of every new hook.

**Shared profile.** The copy shares the user profile with the normal game: `Documents\My Games\Age of Empires 3\Users3\NewProfile3.xml`. This file is UTF-16.
- Its first run reset `optiongrfxres` to `800 x 600`. It was restored to `1920 x 1080` on 2026-10-28; the backup is `NewProfile3.xml.bak-uhc-20261028`.
- Check that setting if the resolution changes again.

**Test data.** `data\` holds both `protoy.xml` and the compiled `protoy.xml.XMB`. The game loads the XMB unless the XML is newer (FUN_00599A7D compares the file times; `docs/engine-symbols.md`, "Damage and poison"), so keep both in step. In the copy both carry `AbstractHealNonIdle` on `Surgeon`, `ypMonkIndian` and `ypMonkIndian2`:
- the XMB was edited with `python -I tools/xmbedit.py add-unittype <in.XMB> <out.XMB> <unit> AbstractHealNonIdle …` (it skips units that already have the type and warns about unknown unit names);
- the XML was edited by hand;
- the originals are `protoy.xml.uhc-orig` and `protoy.xml.XMB.uhc-orig`.

`tools/xmbedit.py from-xml <in.xml> <out.xmb> --compress` compiles an edited XML; compiling the stock `protoy.xml` gives the stock XMB document byte for byte (decompressed).

**More WoL copies.** `C:\AoE3-UHC-WoLReal2`, `3`, `4` and `5` are robocopies (12 GB each; 3 and 4 from `C:\WoL-Test`, 2026-11-05), to run tests beside `C:\AoE3-UHC-WoLReal`, up to four at once. Copies that share a My Games folder start one after another; with `profile isolate` in each, they start at the same time. `C:\WoL-Test` is in Spanish and has ReShade, so a copy made from it needs the English `data\stringtabley.xml` of another copy (the Spanish one stays as `.es-la`) and `d3d9.dll` renamed to `d3d9.dll.off`. Pass `--bed C:\AoE3-UHC-WoLReal3`. `C:\AoE3-UHC-WoLReal6`, `7` and `8` are robocopies of `5` (2026-11-20), so up to eight run at once. The last character of the folder picks the window's place on the test monitor: 2 top right, 3 bottom left, 4 bottom right, 5 centre, 6 top centre, 7 bottom centre, 8 middle left, 9 middle right, anything else top left (`place_window` in `tools/testbed.py`). Past the four corners the windows overlap; `shot` and `record` use PrintWindow, which works on a covered window, and clicks are posted, so that does no harm. A data edit in one copy does not reach the others. They share `My Games`, so the profile (`Users3`) is one, unless the copy has its own: `testbed.py --bed <copy> profile isolate` copies `My Games\Wars of Liberty` to `My Games\Wars of Liberty <copy name>` and points the copy there through string 42265 (cStringLuaFolder) of every `stringtabley.xml` in it (data, its saved translations and `translations\*`), so a language swap keeps it; `profile isolate off` points it back, byte for byte. Since 2026-11-20 copies 2 and 4 to 8 are isolated: a test there may change its profile (home city, resolution, model detail) while other games run. `C:\AoE3-UHC-WoLReal` and `3` use the shared profile: a test that edits it there runs with no other game on the shared profile open. A copy's `data\stringtabley.xml` therefore differs from `C:\WoL-Test`'s in that one string.

**WoL's `WoL.dll` in a copy (2026-11-17).** WoL loads it with its own `dinput8.dll` proxy, before `uhc.dll`. Two ways,
both in a WoL copy, with the copy's 4 KB `wol.dll` (2019, unused) kept aside, since `WoL.dll` takes its name:
- our `UHC.dll` beside their proxy: put the proxy (or a stand-in that only loads `<exe folder>\WoL.dll` in `DllMain`
  and forwards `DirectInput8Create`, kept out of the repo) and `WoL.dll` next to the exe; their keys go in `wol.cfg`;
- their `uhc.dll` beside our `dinput8.dll`: `preloadDll WoL.dll` in `engine-ext\engine-ext.cfg`
  ([modding-guide.md](modding-guide.md#preloaddll)).

`WoL.dll` logs to `Startup\wol_hc.log` (and `wol_deck.log` after a revolution). To see what it wrote, diff the live
`.text` against the exe file at the menu (ReadProcessMemory over the image) and compare with `src/generated/sites.h`;
the run of 2026-11-17 is in `wol-uhc-map.md`, "WoL.dll v1.33 with its real load order". A revolution can be forced
in a test map with `at40=Set Tech Status;PlayerID=1;TechID=tech:XPRevolutionWashington;Status=2`.

**Second test copy.** `C:\AoE3-UHC-Poison` is a robocopy of the test bed (2026-10-28) for `damageOverTime`, so tests do not disturb `C:\AoE3-UHC-Test`, which other sessions use:
- its cfg is the last test's (the poison tests ran with `ignoreRegistryPath` and `damageOverTime log`; read
  `Startup\uhc.cfg` before a test there);
- its `protoy.xml`, `techtreey.xml` and their XMB are regenerated by `python -I tools/dot_testdata.py C:\AoE3-UHC-Poison [--ai]` from the `.xml.dot-orig` files (the XMB is compiled from the result; the `.XMB.dot-orig` files are only backups): one attachment proto per weapon, from unit 1463 on (the Explorer's `UHCPoisonTest`: Lifespan 10, `Attaching` 20 Ranged every 1 s, `GAIAEnemy`; the Grenadier, Crossbowman, Falconet and Longbowman cases and the tech `UHCPoisonArrowUpgrade` are listed in `tools/README.md`; `--ai` adds a long poison to common units for AI-vs-AI games);
- `data\tactics\uhcpoisontest.tactics` (+ `.xmb`) declares the `Attaching` action. Keep `<tactic>Normal<action …>` on one line: in a tactics XML read without its `.xmb`, an LF line break after a tactic name defines the XS constant `cTacticNormal` twice, and the AI scripts stop compiling (`docs/modding-guide.md`, "Tactics files").

Launch it with `Start-Process C:\AoE3-UHC-Poison\age3y.exe -WorkingDirectory C:\AoE3-UHC-Poison` when no other `age3y.exe` is running.

**Benchmark copies.** `C:\AoE3-UHC-Perf` and `C:\AoE3-UHC-Perf2` are robocopies of the test bed (2026-10-28) with the
loader exe and our `UHC.dll`, for measurements, so that a benchmark does not share a folder with another test.
`C:\AoE3-UHC-Perf` is `tools/legacybench.py`'s default bed; its cfg holds `perfStats`, `perfExecFile` and
`multipleInstances background` ([performance.md](performance.md#benchmark-harness)). Both also hold `age3y-laa.exe`,
the large-address-aware copy that `tools/set_laa.py` writes.

**Launcher copies.** `C:\AoE3-UHC-LanChat` (the stock exe, with no loader) and `C:\AoE3-UHC-LanChatWoL` (a WoL copy
with WoL's own `uhc.dll`) carry our `dinput8.dll` with `lanAutoStart` in `engine-ext\engine-ext.cfg`, the line a mod
launcher adds there. They are for `lanAutoStart` with a launcher on one machine.

**Two copies in one match (2026-12-29).** Two copies on one PC join each other when each one has its own address. The
game's option `OverrideAddress` gives it, and the PC's own loopback addresses do, so nothing leaves the machine:
- both `engine-ext.cfg` with `multipleInstances background`, `perfExecFile` and `lanAutoStart host` in one,
  `lanAutoStart join 127.0.0.2` in the other; each copy with `profile isolate`, its own `optionskirmishnickname` and
  another `GUID` in its profile;
- start them as `age3y.exe +noIntroCinematics OverrideAddress="127.0.0.2"` and `…="127.0.0.3"`. With no address both
  bind the same ports on the same one and the join fails ([de-parity.md](de-parity.md), #59);
- the first time, each profile needs a home city: press Host Game, then Create. The lobby comes from the host's
  `MultiplayerGameSettings` (map, players, Observer mode, Record Game), and posted clicks do the rest;
- both games write a recording and, after `uhcSyncTrack()` in WoL's console, a `SyncTrack_*.sync` when the match goes
  out of sync: compare the two.

Both copies must have the same files. **A change to an official random map needs its sum in `data\resources.xml`**, or
every multiplayer match goes out of sync in seconds: `python -I tools/map_sums.py update <game folder>`
([why](observer-mode.md#the-cause-the-list-of-map-sums)).

**WoL Tier 2 copy.** `C:\AoE3-UHC-WoL` is a private copy for the WoL tests (Tier 2, then the Tier 1 and 3 features, 2026-10-29), with edited data; pass `--bed C:\AoE3-UHC-WoL` to `testbed.py`:
- `protoy`: `House`, `Outpost` and `Barracks` with `Lifespan` 20 and `PlaceAsFoundation`; `AlphaFadeLifespan` on `Barracks`; `AbstractLifespanAfterConstruction` on `House` and `Barracks`; `Deer` and `Bison` `Doppled`; `AbstractStartingTC` on `Market`; `AbstractOverheal` and `MaxHitpoints` 165 on `Musketeer`; `MaxHitpoints` 132 on `Pikeman` (the unmarked control);
- `techtreey`: `BuildingWorkRate` 4 on `BloodFactory` inside `YPHCBakufu`; the techs `UHCTestTypeCountCreate`, `UHCTestTypeCountDeath`, `UHCRenameTest` and `UHCInvTransformTest` (six `TransformUnit` effects for `transformInventory`) appended at the end (so stock tech indices are unchanged);
- loose `data\abilities\abilities.xml`, `data\DefaultKeyMapY.xml`, `data\tactics\firepit.tactics`, and `data\tactics\explorer.tactics.xmb` (the Explorer carries `UHCBwrAura`, an `AutoRangedModify` with `ModifyType` `BuildingWorkRate`, ×4, 40 m, on `BloodFactory`; delete the file to restore stock);
- for `decimalPopulation` (2026-10-29), written by `python -I tools/pop_testdata.py C:\AoE3-UHC-WoL` (`--restore` undoes it; the files before it are kept as `*.pop-before`): `PopulationCount` 1.5 on `Settler`, `Crossbowman` and `Hussar`, 0.5 on `Pikeman`, `PopulationCapAddition` 7.5 on `Manor`, and the techs `UHCPopCountTest`, `UHCPopCapTest`, `UHCPopCapBig` and `UHCPopPercentTest` (indices 2553–2556) appended;
- the originals are kept as `*.wol-orig` / `*.testdata-orig`.

**Spread copy.** `C:\AoE3-UHC-Spread` is the private `spreadAnyAccuracy` test copy (2026-10-30): its `protoy` carries `AbstractSpreadAnyAccuracy` and spread / area / bad values on Longbowman, Grenadier, xpAenna, ypChuKoNu, Musketeer, Skirmisher (and an `<AttachProtoUnit>` on Crossbowman), written by `tools/protoy_testdata.py`; `data\tactics\archer.tactics.xmb` sets `maxspread` 20 / `spreadfactor` 2. The originals are `*.spread-orig`. For WoL #5 (2026-10-30) the `*.spread-orig` files were restored, and `techtreey.xml` (+ XMB, compiled with `xmbedit.py from-xml --compress`) got three test techs appended: `UHCWr5Train` (TrainPoints x0.25 on Settler and Musketeer), `UHCWr5Research` (ResearchPoints x0.25 on PlacerMines, HuntingDogs, Gangsaw), `UHCWr5Bwr` (BuildingWorkRate x4 on TownCenter and Market); the originals are `techtreey.xml*.wr5-orig`. In such a scenario, `trainByID` trains nothing (its function reads four parameters, `docs/engine-symbols.md`, "Train points"): queue units with `uiLookAtAndSelectUnit(<id>)` + `trainInSelected("<Proto>", <n>)` (player 1 only); `researchByID(<tech>, <unit>, <player>)` works for any player; `trTechSetStatus` from the console does nothing (use an `at<s>=Set Tech Status` trigger). For WoL #14 (2026-10-30) the `*.wr5-orig` files were restored too (the copy now has no test techs), and the ceasefire tests used loose `data\abilities\abilities.xml` / `powers.xml` (+ `.xmb`), deleted afterwards (copies and scripts in `rea/evidence/age3y-b1a1dab7/ceasefire14/`). Cast an ability from the console with `uiLookAtAndSelectUnit(<id>)` + `ability(<record>, <id>, true)` (`record` counts `<ability>` entries over the whole `abilities.xml` from 0); `ability(<record>, <id>)` alone, with nothing selected, did nothing.

**Real WoL copy (2026-11-02).** `C:\AoE3-UHC-WoLReal` is a copy of the Wars of Liberty mod (from `C:\WoL-Test`) running **our** `UHC.dll`, for the WoL migration ([`docs/wol-migration.md`](wol-migration.md): bed, skirmish clicks, progress, key table). Pass `--bed C:\AoE3-UHC-WoLReal`:
- WoL's exe reads `Startup\wol.cfg` (not `uhc.cfg`), `AI4\`, `RM4\` and `My Games\Wars of Liberty`; `testbed.py profile` prints them and `deploy`/`map`/`scenario` follow them;
- Beside WoL's own DLL, `Startup\wol.cfg` must be WoL's whole file: with a short test cfg there, matches close the
  game at its start (0x7C252C, 8 of 9 on 2026-12-18), with any of our keys or none. Our keys go in `engine-ext.cfg`.
- With `skirmish --map uhcsheep` and a random AI, about 3 starts in 8 end at once ("Victory is yours!", the clock at 0):
  the same rate with 11 keys and with only `multipleInstances` and `perfStats` (2026-12-18, 8 starts each; cause not
  known). Start again; `mapsweep.py --ai <personality>` on a real map did not show it.
- WoL's DLL is kept as `uhc.dll.wol-orig`; `wolai.upl`/`wolPlugin.upl` are WoL's binaries, loaded by `customSyscalls` in the bed, never shipped;
- `C:\WoL-Test` is the control with WoL's own DLL (A/B runs, memory probes); never touch Steam's `Wars of Liberty` folder (`testbed.py safety check wol`);
- the profile is shared with the user's real WoL (backup `NewProfile3.xml.bak-uhc-20261102`); use ESOC maps in skirmishes (the `*NEW*` maps are broken).
- it runs in WoL's original English (2026-11-04: `data\stringtabley.xml` from `translations\_originals`, the user's Spanish one kept as `.es-la`); the profile has `optionminimizedui` on, so the exe skips the stat panel fill FUN_004D70ED: a feature that adds a row there must also cover the unit panel (see `showGatherRate`'s hook at 0x699456).

**A WoL copy in English, for captures (2026-11-18).** Everything sent to the WoL team, screenshots too, is in
English. Where a WoL copy's menu text comes from, checked in `C:\WoL-Test`:
- The menu strings (35898 "Single Player Skirmish", 41635 "Random Personality", 36146 "Game Rules") are in
  `data\stringtabley.xml` and nowhere else in the copy. In `C:\WoL-Test` that file is the Latin American Spanish
  translation ("Escaramuza para un Jugador", "Personalidad Aleatoria", "Reglas del Juego"): the mod's launcher
  (`AoE3-Mod-Launcher`) copies `translations\ES-LA\stringtabley.xml` over it when that language is chosen, and keeps
  WoL's English in `translations\_originals\` (`stringtabley.xml`, `unithelpstringsy.xml`). The Spanish file says
  `<Language name="English">` too: judge a table by a string, not by that tag.
- Not involved: `data\stringtable.xml` and `stringtablex.xml` (English in every copy); `Data\stringtable.xml-loc` in
  `data\Data.bar` (an English pseudo-localisation table, every string wrapped in 더미 markers, unused); the profile
  (it has no language setting; `optionlanguagefilter` is the chat filter); the registry
  (`HKLM\SOFTWARE\WOW6432Node\Microsoft\Microsoft Games\Age of Empires 3\1.0`: `langid` 3082 and `setuppath` Steam's
  TAD, whose own Spanish table says "Escaramuza de un jugador"; `ignoreRegistryPath` in `wol.cfg` keeps the copy on
  its own data); `My Games\Wars of Liberty` (no string table).
- **The game reads the tables once, when it starts.** In a copy started with the English table, the Spanish file
  copied back over it while the game ran changed nothing: the main menu, the home city page and the skirmish setup
  stayed English. A game shows the table that was in `data\` at its launch, and the files checked later say nothing
  about it. That is the only way found for the Spanish menus seen on 2026-11-17 in a copy whose tables were English
  (not reproduced): that game started before the swap, or something (the launcher, a restored snapshot) put the
  Spanish file back before the launch.

The recipe (`testbed.py lang` refuses to swap while the copy's game runs):

```
python -I tools/testbed.py --bed C:\WoL-Test close          # the tables are read at startup only
python -I tools/testbed.py --bed C:\WoL-Test lang en        # WoL's English originals in data\, the replaced files kept as *.lang-orig
python -I tools/testbed.py --bed C:\WoL-Test lang           # each table's string 35898 must read 'Single Player Skirmish'
python -I tools/testbed.py --bed C:\WoL-Test launch         # main menu "Single Player"; skirmish setup "Single Player Skirmish"
...                                                         # the captures
python -I tools/testbed.py --bed C:\WoL-Test close
python -I tools/testbed.py --bed C:\WoL-Test lang restore   # the copy's own tables back (the Spanish one in C:\WoL-Test)
python -I tools/testbed.py --bed C:\WoL-Test profile video  # the shared profile's video settings (below)
```

By hand it is the same: copy `data\stringtabley.xml` aside, copy `translations\_originals\stringtabley.xml` over it,
and copy it back after the game is closed. The `C:\AoE3-UHC-WoLReal*` copies already run in English, with the Spanish
table kept as `data\stringtabley.xml.es-la` (`lang` reports them as the English originals and changes nothing).
Checked on 2026-11-18: [main menu](media/testbed-lang-en-menu.jpg), [skirmish setup](media/testbed-lang-en-skirmish-setup.jpg).

**The shared profile holds the video settings.** Every WoL copy reads
`Documents\My Games\Wars of Liberty\Users3\NewProfile3.xml`, which holds the user's video settings:
`optiongrfxres` "1920 x 1080", `optiongrfxwindowmode` true, `optiongrfxaaquality` 2, `optiongrfxshadowdetail` 3. A game
writes the profile back when it exits, with what it loaded, so never change these for a test. After each of your
games closes, `testbed.py profile video` checks them (exit code 1 when one differs) and `profile video restore` writes
them back. **Every test, screenshot and video uses the minimized UI** (`optionminimizedui` true): the same command checks
and restores it, and `launch` refuses without it; `launch normal-ui` is for the extra check of the normal panel. One more
setting tests change, read at startup too: `LastSelectedSPHC` (`profile hc`; empty, the skirmish button opens "Create Your Home City" and the Play button stays
grey). Put them back as you found them, and remember that copies started while your edit was there loaded it as well
and will write it back when they exit.


### Test videos

Every new feature is filmed, and so is a control with the key off.
- **The feature shows on screen:** the units it acts on selected (`record --select`), a still camera (`--frame`),
  `--perf`, `normalZoom` set by console before the game loads, `--crop` at native pixels, `--master` into
  `rea/media-masters/`, and the GIF from `tools/make_gifs.py` (next section). Vary the civ, public civs only.
- **A change that makes a video or picture wrong replaces it in the same commit.** When a key's behaviour, tags, cfg
  options or look change (a rule, a removed tag, a new UI version), check every GIF, MP4 and picture of its section in
  the modding guide, `bug-fixes.md` and the packs' READMEs: re-film it, or delete it with its MP4, its `tools/gifs.txt`
  cut and its caption. A video kept on purpose (a "before" comparison, an option that still works) gets a caption that
  says when it was filmed and what changed. Then nothing outside `tools/gifs.txt` may name a deleted file (`git grep`),
  and no unreferenced copy is left in `docs/media`.
- **An aura is filmed with its ring,** the one of `tools/rings` (drawn by aoe3-blender-tools' `make_rings.py --folder
  uhc_rings`) copied to `art/effects/uhc_rings` in the bed and removed after, in a scene with a Town Center. The ring
  marks only what gets the effect: if a frame cannot show that, change the scene. Say in the control's caption when
  the ring is there with the key off.

### GIFs

Every GIF follows one standard: 800 px wide, 8 fps, at most 12 s and 4 MB. `tools/make_gifs.py` makes
them from the lossless masters of `record --master`, kept in `rea/media-masters/` (gitignored), with the
cut of each one in `tools/gifs.txt`. A new video: move its `.mkv` there, add a line to that table, run
`python -I tools/make_gifs.py <name>`. `--check` fails on any GIF out of the standard. A GIF over 4 MB is
retried with fewer frames and colours, then with a shorter cut, and the script names it: check that its
caption still holds. When the parts that must stay readable are too far apart for one 800 px area (a building, the
command buttons and the resource column), give several 800 px wide areas joined by `+` (`800:260:150:20+800:200:690:610`):
they are stacked top to bottom at native size. `record` repeats the last frame when PrintWindow returns a black
picture, which a background copy does now and then.

### Driving the game unattended

`tools/testbed.py` plays a test with no clicks: it starts the copy, builds a small map with the
units you name, loads it as a game, lets them fight, and reads the result from `UHC.log` and
from memory. Every feature test of `dodgeAnyUnit` was run this way. A full cycle:

```
python -I tools/testbed.py deploy test.cfg      # UHC.dll + Startup\uhc.cfg (adds perfExecFile)
python -I tools/testbed.py map uhcdodge p1=Explorer*1@0.45,0.48 p2=Musketeer*4@0.55,0.51 tech1=YPDodge
python -I tools/testbed.py launch               # +noIntroCinematics, waits for the main menu
python -I tools/testbed.py scenario uhcdodge    # generate, save, reload as a game, unpause
python -I tools/testbed.py wait 30              # 30 s of game time
python -I tools/testbed.py log --grep dodged
python -I tools/testbed.py units                # ID, player, proto, HP, position of every unit
python -I tools/testbed.py shot out.png 2       # works while the window is covered
python -I tools/testbed.py close                # also deletes the uhc-* scenarios it saved
```

`launch` to a running fight takes about three minutes. How it works, and what it took to get
there:
- **Commands reach the game only through `perfExecFile`** (`src/features/perf.cpp`): every 30
  frames the DLL runs each line of `<bed>\uhc-exec.txt` as a console command and deletes the
  file. Posted key presses never reach the console. `deploy` adds the key to the cfg. The
  console has no trigger or AI syscalls: `uiMessageBox("…")` works, but a command that calls
  `trPlayerGetPopulation`, `kbGetPop` or `trChatSend` does nothing (it does not compile there).
  Test XS syscalls in an AI skirmish or through a trigger. Two probes that work in a test copy
  (back the files up first): an effect added to `trigger3\typetest.xml` whose `<Command>` calls
  the syscalls and prints them with `trChatSend(0, "…" + value)`, run by a map's `at<s>=` spec;
  and, for `ai*` / `kb*` syscalls, a rule file included after `aiMain.xs` in
  `AI3\aiLoaderStandard.xs` that prints with `aiChat(1, "…")` every few seconds.
- **Every animation of a unit:** `testbed.py states <Proto> --out <folder>`, from the main menu, puts three copies of the
  unit through each state for real, in each of its modes (rest until bored, walk, run, the changes of mode, two battles won
  beside 24 friends, a death in each mode), and films it for about 3 minutes. It saves a sheet of eight pictures of each
  animation, with what each copy is playing written on it as read from the game's memory, and prints what of the unit's card
  it did not see. The card and the states: [unit-animations.md](unit-animations.md).
- **UI tests:** loose UI files in a test copy's `data` folder override the archives (`uimainnew.xml`
  plus its `.xmb`, compiled with `xmbedit.py from-xml`), so a data ref no stock UI shows can be put
  in a gadget's text or `mouseovertext`. String tables edited there are not read (neither `.xml`
  nor `.XMB`).
- **Post-game statistics:** `Menú` (client 2373, 27), `Claudicar` (2373, 353), `Sí` (1097, 799);
  then `Menú` again and `Resumen partida` (2373, 83). The `Línea cronológica` tab draws per-player
  curves, chosen in its `Mostrar` list (client 2395, 171).
- **The map** is a random map script written to the copy's `RM3` folder. `p<N>=Proto*count@x,z`
  places units of player N (x, z are fractions of the map side); `tech<N>=Name` (a trigger tech ID is the tech's
  index in `techtreey.xml`, not counting techs inside comments) adds a trigger
  that makes a tech active for player N. A trigger's tech parameter is the tech's **index in
  `techtreey.xml`**, which `map` looks up: a name such as `cTechYPDodge` compiles to tech 0 with
  no error. The game writes what the triggers compiled to in
  `Documents\My Games\Age of Empires 3\Trigger3\trigtemp.xs`, and a dump of the map script in
  `…\RM3\Age3RM<name>.dmp.txt`.
- **What a scenario's triggers can and cannot do** (checked 2026-10-29): Change Unit Type, Kill,
  Damage Unit, Unit Create, Set Tech Status, Grant Resources and Move From Area (`go<N>=`) work;
  `Unit Build Building` does nothing. `Unit Work` and `Move To Point` do work with single units
  (2026-11-21: `"at5=Unit Work;SrcObject=g0.0;DstObject=g6.0"` sent villagers to gather a mine, a Mill,
  a Plantation and a deer, and herdables to a pen; a whole group `g1` as the source works too, one
  effect per unit). Otherwise give orders with
  the real mouse: `exec 'uiLookAtAndSelectUnit(<id>)' 'uiLookAtUnit(<target id>)'`, then
  `rclick 1277 757 right` (the looked-at unit is at the centre of the view); to build, select the
  builder, `exec 'tis("<Proto>")'`, then `rclick <x> <y>`. The first real click after the window
  takes the focus is often lost: repeat it. Synthetic key presses (`rkey`) do not reach the
  game's hotkeys, not even the stock Delete.
- **Training and research from the console** (checked 2026-10-30): `exec
  'uiLookAtAndSelectUnit(<id>)' 'trainInSelected("Settler", 6)'` queues six units in player 1's
  building (one queue entry each); `researchByID(<tech index>, <unit id>, <player>)` starts a
  research for any player. `trainByID` trains nothing: its function reads four parameters for the
  three it registers. `trTechSetStatus` typed in the console does nothing; use a timed `Set Tech
  Status` trigger. To time a train or a research, read the building's actions from memory: the
  action list is `[[unit+58h]+1Ch]` (count `[[unit+58h]+14h]`), a Train action (vtable 0xB98388)
  has its points at `+64h` and its fraction at `+6Ch`, a Research action (0xB98078) its fraction at
  `+70h` ([engine-symbols.md](engine-symbols.md), "Train points").
- **The editor route finishes buildings:** a `PlaceAsFoundation` proto placed by the map is a
  complete building once the scenario is reloaded, so place a foundation in game (see above).
  Scenario players lack their civ's start techs: add `tech1=Age0British` (or the civ's own Age0
  tech) when a building is "not enabled". In these tests player 1 was Spanish and player 2 British.
- **Placement:** big buildings (BloodFactory) or tight clusters (`House*8`) may not be placed by
  the map at all; create them with `"at1=Unit Create;…;Location=pt:<x>,<z>"`. `p0=` places Gaia
  units (hunts), `sea=<SeaType>` makes a water map, `units --los` shows each unit's line of sight.
- **Timed events:** `"at<seconds>=<Effect>;<Param>=<value>;…"` runs any trigger effect listed in
  `trigger3\typetest.xml` once, that many seconds into the game, for example
  `"at20=Change Unit Type;SrcObject=g0;ProtoUnit=Grenadier"` (transform),
  `"at5=Set Tech Status;PlayerID=1;TechID=tech:YPDodge;Status=2"`, `Kill`, `Convert`,
  `Damage Unit`, `Unit Create`. `g<i>` stands for every unit of the i-th `p<N>=` group (counted
  from 0), `g<i>.<k>` for one of them, `tech:<Name>` for a tech's index, `pt:<x>,<z>` for a point.
- **The editor's own UI** (2026-11-21, `editorSearch`): `exec 'startRandomGame(true)'` opens the editor,
  `exec 'editMode("PlaceUnit")'` the Objects palette (spelt as `uieditormenu.xml` has it; one `placeunit` sent 15 s
  after opening did nothing, not checked further), `exec 'gadgetReal("ForbiddenUnitsTechsDlg")'` the Forbidden Units/Techs dialog; `click` reaches every
  editor gadget, and `chars` types in the field that has the focus.
- **The scenario route**, found during the performance work (performance.md, §8):
  `startRandomGame(true)` opens the editor, `startRandomGame2("<map>", 2, seed, "", false, 2, 1,
  0, false)` generates the map in it (two teams, so the players are enemies),
  `saveScenario("uhc-<map>")` writes `Documents\My Games\Age of Empires 3\Scenario\…`,
  `leaveGame()` returns to the menu and `loadScenario` plays it. The players have no AI, which
  keeps a test deterministic: units still attack enemies in range on their own.
- **The game pauses when it loses focus** unless `config("DontPauseWhenLosingFocus")` is set;
  `launch` and `scenario` send it, and `scenario` sends `pause(0)` after loading.
- **Signals, most reliable first:** a feature's own `log` option; `hook reached` lines; memory
  (`units`, or `tools/re/debugger.py`); screenshots. The game's own log is
  `Documents\My Games\Age of Empires 3\Age3Log.txt`.
- **Video:** once a feature works, `record <out.mp4> [seconds] [fps] [width]` films the window
  in real time (default 30 s, 10 fps, 1280 px wide), with the same PrintWindow capture as `shot`,
  so it works while the window is covered. It encodes H.264 with ffmpeg: `UHC_FFMPEG`, `PATH`, or
  the static build in `C:\Tools\ffmpeg\ffmpeg.exe` (taken from the PyPI package
  `imageio-ffmpeg`). Center the camera first, e.g. `exec 'uiFindType("Explorer")'`.
  Make the numbers visible: `--watch <IDs or proto names>` draws the game time and the live HP of
  those units on every frame, `--log <regex>` the latest matching `UHC.log` lines (the feature's
  own `log` output); select the key unit (`exec 'uiLookAtAndSelectUnit(<id>)'`) so its stat panel
  shows too. `scenario` sets `flashHitpointBarsOnDamage`, so damaged units show their HP bar.
- **Black pictures now and then, in a heavy scene,** are the capture, not the game: `PrintWindow` catches the window
  between its clearing and the next frame. At 2 ms a frame 10 shots of 10 were good, at 8 ms 3 of 10, at 15 ms one of
  about 80 (2026-12-25). Take the shot again until it is not black, and film with fewer units.
- **Black screenshots and videos** mean the game stopped drawing: it does so while another window
  has the foreground (`record` and real clicks bring it to the front; `focus()` falls back to a
  click on the title bar, since Windows refuses `SetForegroundWindow` to a background process) and
  when the monitor turns off from inactivity, after which its graphics device stays lost until
  the game restarts. For a long unattended session keep the display on first, e.g. a background
  `python -I -c "import ctypes,time; ctypes.windll.kernel32.SetThreadExecutionState(0x80000003);
  time.sleep(10800)"`, and restart the game if the frames are already black. That call does not wake a
  monitor that is already off: a zero-distance mouse event every 20 s does, without moving the
  cursor (`user32.mouse_event(1, 0, 0, 0, 0)`). Then restart the game. A window covering the
  game on its monitor (a terminal) has the same effect, and `focus()`'s title-bar click then lands
  on that window: run `front` after `launch` (it keeps the game above every window and focuses
  it). Do not move the game to a monitor with another DPI scale: its HUD still draws, but the 3D
  view stays black.
- **Camera, selection and bars:** in the scenario route `uiLookAtUnit` and
  `uiLookAtAndSelectUnit` select but may leave the camera off the map (a black world, the
  minimap frame at the edge); a real click on the minimap (`rclick` on the island) moves it, and
  `wheel <x> <y> <steps>` zooms (positive steps zoom in). Floating HP bars show only for selected
  or damaged units: `drag <x1> <y1> <x2> <y2>` box-selects. To read small bars, record at width
  2560 and crop in ffmpeg. A Surgeon heals idle damaged units nearby on its own, about 75 HP in
  10 s, so put damage triggers after the recording starts.
- **Test data:** `tools/protoy_testdata.py <bed> unittype Proto=Type …` adds marker types to the
  copy's `protoy.xml` and compiles the XMB from it; `reset` restores the files.
- **One game at a time.** Other sessions may be testing in their own copies (for example
  `C:\AoE3-UHC-Poison`) and may drive their game with real mouse input. `testbed.py` finds the
  process and window by the copy's exe path, never by title, and `launch` refuses while any
  `age3y.exe` runs. Ask before starting a game when another session says it is testing. The
  game itself refuses a second instance, even from another folder: it stops at a dialog ("Only
  one copy of the game can run at a time"), so sessions take turns.
- **Running beside another session's game** is possible with `multipleInstances background` in
  your copy's cfg ([modding guide](modding-guide.md#multipleinstances)):
  - the semaphore check no longer collides with copies in other folders;
  - your windows are created behind every other window, stay there and are never focused, so
    another session's real clicks and keys cannot reach your game.

  A copy without `background` does take the focus and can cover other windows when it starts, even
  when it is launched with `SW_SHOWNOACTIVATE`. `tools/legacybench.py` starts beside another game
  only when its copy's cfg has the key; `testbed.py launch` still refuses. Ask the other session
  first anyway: both games share the CPU and the `My Games` folder.
- **Closing:** `close` sends WM_CLOSE and kills the process after 30 s. Killing is safe unless a
  `tools/re` tracer is attached ([rule 2 below](#dynamic-analysis-hardware-breakpoint-tracers)).
- **Data is parsed once, at startup.** The editor route does not reload `protoy.xml` (a skirmish
  start does), so after a data edit run `close` and `launch` again. A skirmish start compiles the
  AI scripts before it reloads the data, so its AI sees the data of the previous load.
- **A skirmish against the AI:** `testbed.py skirmish` needs no cursor or focus ([the route](wol-migration.md#skirmish-route-for-videos-2026-11-04)). With
  real clicks instead (`rclick`, client coordinates for a 2560×1600 client area): main menu "Single player" (341, 1191), "Skirmish" (921, 1191), home city "Play"
  (239, 1527), setup "Play" (635, 1451). Wait about 5 s between the menu clicks and 8–12 s
  before each "Play". After a game, the home city screen sometimes ignores the first click on
  "Play": take a small screenshot (`shot out.png 4`) and click again. With a 2560×1440 client
  (`shot` prints the size) the same buttons are at (340, 1068), (920, 1068), (240, 1372) and
  (640, 1304) (2026-10-30). `startRandomGame2` does
  nothing from the main menu; it works only inside the editor.
- **A skirmish between two AIs** (for AI-only cases, such as `damageOverTime`'s army units): on
  the setup screen the player count list is at client (2317, 131) and "3 players" at (1911, 267);
  "No teams" (1935, 1459), speed "Fast" (2253, 1325). A player's portrait button opens the AI
  personality list (player 2's at (1003, 385), player 3's at (1003, 537)); `wheel 1677 695 30`
  scrolls it to the European leaders, the first row is at (1797, 575), the second at
  (1797, 695), and "Accept" at (1577, 931). Two Hard AIs had military from about minute 5.
- **Kill or Destroy.** The trigger `Kill` leaves a body that still answers to the unit's ID for a
  while; `Destroy` removes the unit at once. Use `Destroy` when a test needs the unit gone.
- **Scenario armies are not AI armies.** `Army Deploy` (`trArmyDispatch`) creates the units but
  does not put them in an engine army (no army flag 37h).
- **Reading a player's resources:** they are a resource list embedded at `[player+230h]`
  ([engine-symbols.md](engine-symbols.md), "Player resources"); entry 5 is XP, which also rises
  by a steady trickle, so compare a kill against that rhythm.
- **Filming sharp, with no mouse:** set `normalZoom` before the game loads, keep the units close
  together, and crop without enlarging: `exec 'configSetFloat("minZoom", 15)'
  'configSetFloat("normalZoom", 27)'`, then `scenario`, then `record … --frame ID --select … --crop
  960x640 --master x.mkv`. Make the GIF from the master, at native size. Enlarging a crop, or
  making a GIF from an MP4, is what makes a video look blurred. Keep the camera still: `--frame`
  for units that stay in place, `--follow` only for a unit that travels (it re-centers after 10 m,
  not on a timer).
- **Show the interaction in the picture, not only in the overlay text:** keep the units the
  feature acts on selected for the whole video (`record … --select Settler,NAnurse`), so their
  in-game HP bars show what happens. Check a frame from the middle of the video before sending it.
- **A test that does not disturb the user:** give the copy `multipleInstances background` and use
  `record --background`: the window stays behind the others, takes no focus, and `PrintWindow` still
  films it. The camera does not ease to a new `normalZoom` in the background, hence setting it
  first. Only real clicks and keys (`rclick`, `rkey`) need the window in front.
- **No sound effects in a background copy (2026-11-22):** with `multipleInstances background` the
  window is never activated, and the game's sound effects stay silent (the music still plays). A
  take that needs the sound (a sound set, a shot sound) runs with plain `multipleInstances` and the
  window brought to the front, alone or with the other sessions' agreement.
- **What works in a background copy, with no mouse (2026-11-05):**

  | Need | How |
  |---|---|
  | Focus the camera | `exec "uiLookAtUnit(<id>)"`; `record --frame` |
  | Select a unit | `exec "uiLookAtAndSelectUnit(<id>)"`; `record --select` |
  | Zoom | `normalZoom` by console **before the game loads**: `exec 'configSetFloat("normalZoom", 25)'`. It does not change a running game |
  | Crop the video | `record --crop` |
  | Click a button, open a tooltip | `click <x> <y>`; `hover <x> <y>` then `shot`; `record --hover` |
  | Unit orders and tech | triggers (`at<s>=...`) and `exec` |
  | Typing in a text field | `click` on the field, then `chars <text>` (posted `WM_CHAR`) and `key back` to erase (2026-11-21, the editor's `textField`s; a posted `key <letter>` types the letter too, since the game translates the key itself) |
  | Hotkeys, a box drag, the wheel | **Not in background:** `rkey`, `type`, `drag` and `wheel` are real input, which this copy ignores. Take `background` out of the cfg and run that test alone |
- **Edge scrolling moves the camera:** the game scrolls while the cursor sits at a screen edge
  (`ScrollSpeed`, `ScrollRateBase` and `ScrollMaxSpeed` at 0 do not stop it). `record` sets
  `cameraMovementLock`, which does, and `uiLookAtUnit` still works under it.
- **Shipments need a skirmish and real clicks.** Scenario players have no home city, so a test of
  shipments (`hcShipmentPointFallback`) runs in a skirmish. Send a card by clicking the home city
  flag (client 667, 1217 on a 2560×1600 client), then a card in its panel. The console cannot set
  a tech in a skirmish either: `trTechSetStatus` is a trigger syscall, and `editorSetTechStatus`
  needs the editor.
- **An error dialog outlives the game.** A game dialog, such as an XS error at game start, stays
  on screen through `leaveGame()` and the menus and eats the clicks meant for them. Click its
  button first (client 1282, 809 for the centered dialog).
- **Check that the AI plays** in any test of data or hooks that the AI could reach. Signs that it
  does: it gathers its starting crates (`units --player 2` shrinks) and it may greet in the chat.
  `XS: Error 0003: could not compile file 'aiLoaderStandard.xs'` at game start means it does
  not; `tools/re/trace_xs.py` logs the error behind it
  ([modding guide, "Tactics files"](modding-guide.md#tactics-files) has the case found so far).
- **Shared files it touches:** the scenarios (`close` removes the ones this copy saved, listed in
  `<bed>\uhc-scenarios.txt`, never another session's), `RecentFilesy.xml`,
  `Trigger3\trigtemp.xs` and the `RM3\*.dmp.txt` dumps in the user's `My Games` folder, and the
  profile (back it up first, see above).

## 3. Adding a feature, step by step

The worked example is `healNonIdle` (`src/features/heal.cpp`, `src/hooks/heal_hooks.asm`).

1. **Find the code.**
   - Start from strings and cross-references, then decompile ([section 6](#6-reverse-engineering-workflow)).
   - When static reading is not enough, trace the running game. For `healNonIdle`:
     - the hit points field (`unit+64h`) came from a write breakpoint while a monk healed;
     - its writer's call chain led to the heal tick FUN_009E0B53 and its "target busy" check at
       `0x9E0C79`;
     - the first in-game test showed that the tick hook never ran. An execute-breakpoint trace
       then found the automatic target search FUN_009CD865 and its idle test.
2. **Choose the site and check it.** It must be an instruction boundary, no branch may land
   inside the bytes you overwrite, and you must know what is live at the continuation
   ([section 6](#byte-level-checks-with-capstone)).
3. **Add the site** to `SITES` in `tools/gen_sites.py`, with a comment saying what the bytes
   are. Make the range cover the overwritten bytes and the continuation. Regenerate:

   ```
   python -I tools/gen_sites.py "<Steam>\steamapps\common\Age Of Empires 3\bin\age3y.exe"
   ```

   It only reads the exe, and refuses any exe that is not the stock build.
4. **Write the hook** in `src/hooks/<area>_hooks.asm`, following
   [how-it-works.md, section 3](how-it-works.md#3-hook-conventions):
   - `TRACE_ONCE` first;
   - continuations as data dwords;
   - a comment stating the registers on entry and what the hook may clobber.
5. **Write the feature** in `src/features/<area>.cpp`:
   - parse its arguments;
   - `VerifyAll(feature, {&sites::kYourSite, …})`, then `WriteJmp`;
   - log what it did, including `(every player needs the same line)` for simulation changes.

   Share values with the hook through `extern "C"` globals.
6. **Register it** in `src/features.h`: declare `Apply…`, then add it to `kFeatures` and its
   lowercase key to `kHandledKeys`.
7. **Add the files** to `CMakeLists.txt`. Give the `.asm` a base name that no `.cpp` uses
   (`heal_hooks.asm`, not `heal.asm`): otherwise MASM fails with error A1000.
8. **Build and test:**
   1. check the hook's bytes in the built DLL, with `dumpbin /disasm` or capstone;
   2. smoke test: `UHC.log` says `applied`;
   3. in-game test: the `hook reached` lines appear and the behavior changes;
   4. control test: without the key, the game behaves as in stock.
9. **Document it:**
   - a row in [uhc-address-map.md](uhc-address-map.md), "Beyond upstream";
   - the engine functions in [engine-symbols.md](engine-symbols.md);
   - in [modding-guide.md](modding-guide.md), section 5: a row in its theme's table, and its own section,
     whose first line is one line in italics saying in plain words what the key does (`guide_dates.py`
     refuses a section without it). A key that fixes a bug of the game or of WoL's data, or only makes the
     game faster, goes the same way in [bug-fixes.md](bug-fixes.md) instead ("Bug fixes", under the
     guide's theme, or "Performance");
   - its source files in `PAGES` of `tools/porting_code.py`, under a section named as its heading in
     section 4 of [porting-to-another-dll.md](porting-to-another-dll.md);
   - the key in the key list of `README.txt`, in `tools/package_release.py`;
   - a line in [examples/Startup/uhc.cfg](../examples/Startup/uhc.cfg), commented;
   - last, `python -I tools/check.py --fix`: it writes the porting pages, the feature's date in the guide, the key
     catalog and the pack hashes, then runs every check ([the checks](#the-checks)). Add what it changes to the same
     commit.

Test data goes in the test copy only. For example, add a marker unit type with
`tools/xmbedit.py add-unittype`.

## 4. Definition of done

Every new or changed feature meets this list before it is reported as done. Each item links to
where it is explained; the rules written nowhere else are spelled out here.

**Before and after**, for anything made or retouched ([the rule](../AGENTS.md#before-a-change-and-after-it)):
- [ ] **Before the first change:** everything it does today is written down and filmed, and the user knows what the change can reach.
- [ ] **At the end:** that list was gone through point by point, and the [card](../wol-fixes/README.md#the-card) is written.

**Analysis**
- [ ] **Every reader and writer** of the value the feature changes (HP, speed, a flag…) is listed,
  from REA cross-references ([static analysis](#static-analysis-rea-and-ghidra)) or a write
  breakpoint ([tracers](#dynamic-analysis-hardware-breakpoint-tracers)), with a decision for each:
  does the feature affect it? `healNonIdle`'s first hook did nothing because the automatic target
  search was a second path ([section 3](#3-adding-a-feature-step-by-step), step 1).
- [ ] **Every caller of a hooked function** is known (AI, triggers, UI, other players' units),
  with what each one expects from it.
- [ ] **What is live after each continuation** (registers, flags, x87 stack) is checked
  ([hook conventions](how-it-works.md#3-hook-conventions),
  [byte-level checks](#byte-level-checks-with-capstone)) and written in the feature's "Why it is
  safe" in [how-it-works.md](how-it-works.md#4-the-features).
- [ ] **Per-player copies:** protos, actions and techs exist per player; the code reads the right
  copy (the player's proto, FUN_0045311B, in
  [engine-symbols.md](engine-symbols.md#damage-and-poison-2026-10-28-for-damageovertime)).

**Tests** ([driving the game unattended](#driving-the-game-unattended))
- [ ] **Minimum matrix:**
  - the key absent: stock behaviour;
  - each argument;
  - an unmarked control unit;
  - bad arguments (an unknown type or tech, 0, negative or huge values): logged, the feature not
    applied, never a crash.
- [ ] **Combinations** with every key that shares a site, a pointer or a wrapper, for example
  `g_uhcBwrTrainGetter` ([buildingWorkRateAuras](how-it-works.md#buildingworkrateauras) and
  `noTrainNearEnemyTC`) or the world update wrapper of
  [damageOverTime](how-it-works.md#damageovertime).
- [ ] **Lifecycle:** a new game, a loaded game, a scenario, a data reload. The DLL's state is
  cleared ([data-load callbacks](how-it-works.md#3-hook-conventions)) and never leaks from one
  game into the next: what belongs to a match is kept with a `uhc::WorldRef` (`src/worldref.h`), not a
  world pointer; what saved games do not keep is documented
  ([modding guide, section 7](modding-guide.md#7-multiplayer-saved-games-and-replays)).
- [ ] **Performance:** a hook on a hot path (per unit, per tick, data load, script syscalls,
  per-frame UI) is O(1) or close: no allocation per tick, no walk over every unit of the world.
  Measured A/B, with and without the key, in the same scenario for 60–120 s with
  `tools/perfprobe.py` (the cfg carries `perfStats`): no measurable rise in frames over 50 ms or
  in main-thread CPU (about 1 % is noise), and data load (launch to menu, `loadScenario` to
  unpause) at most 5 % slower. The numbers go into the feature's doc, in the table format of
  [performance.md](performance.md#benchmark-harness) section 8.
- [ ] **Videos show performance:** every recording made for the user uses `testbed.py record
  --perf` (fps, longest frame, frames over 50 ms, simulation speed, main-thread CPU, memory on
  every frame), besides `--watch`, `--log` and `--follow` for the feature itself.
- [ ] **Vary the civilization:** tests and videos do not always use the same civ. Pick the civ and
  unit that fit the feature (poison on native archers, healing on a native healer, farm features
  on a plantation civ, two-hero features on a civ with monks); with no such fit, rotate European,
  native and Asian civs. The unmarked control unit stays from the same civ or a standard one, so
  the comparison is clean. The civ and unit of each test are noted in the feature's doc, so the
  next test picks another.
- [ ] **Regression:** after a change to a shared hook, the neighbouring features still log
  `applied` and their `hook reached` lines.
- [ ] **Unit tests:** there is no test target yet. Once there is one, pure C++ logic (cfg and
  argument parsing, calculations) gets unit tests that run without the game.
- [ ] **The AI still plays** after data or combat changes ([AGENTS.md](../AGENTS.md#testing),
  "Check the AI after data or combat changes").
- [ ] **Engine Ext Manager:** the key or pack appears and works in Engine Ext Manager (`check.py` passes): a key is
  documented in `examples/Startup/uhc.cfg` and `catalog.json` is regenerated
  (`python -I tools/modder-tool/make_catalog.py`, which also writes the pack hashes and `packs-index.json`); a pack
  has its `pack.json`, takes `--no-cfg` and has its `-text` line in `.gitattributes`
  ([the pack contract](../wol-fixes/README.md#the-pack-contract)). A key must work when ticked: what we ship that
  it needs (a pack, an `options.xml` field, the art folder, `dxvk`) is in `NEEDS` of `make_catalog.py`, set up by the
  program or marked `manual` with a link; `check.py` fails otherwise.

**Interface**, for every key that shows text, an icon or a datum in the UI:
- [ ] **Sibling functions:** search with REA every function that reads the same datum or builds the
  same text, and hook them all or their common callee. The key's docs list the sites checked, not
  only the one hooked. `quickArrivalCards` first missed "View All Cards": the card tree has its
  own rollover builder (FUN_00710991, hooked at 0x710F24 later).
- [ ] **Screens:** the key's docs list each screen where the player sees the datum, with a
  screenshot of each, or why it does not apply:
  - the game, in the normal and the minimised UI;
  - the home city;
  - the deck builder and "View All Cards";
  - the tech tree;
  - the observer.

  Check `hook reached` in the log per screen as well. It tells screens apart only when each has
  its own hook, as `TRACE_ONCE` logs once per hook: the proof is the screenshot.
- [ ] **A coverage fault is searched in the other keys:** when a key is reported not to work on one
  screen, check whether other keys use the same kind of site, and fix or list them too.

**Units and animations**, for every new unit and every change to one's animations ([unit-animations.md](unit-animations.md)):
- [ ] **The card first:** every state in every mode, filled in and approved before the first clip is made. A state it does
  without has its reason in the `"not_needed"` of the pack's `pack.json`.
- [ ] **The files:** `python -I tools/anim_states.py` passes (it is part of `check.py`).
- [ ] **The speed:** a unit with two modes goes slower in Bombard than in Limber (`<speedmodifier>` in its tactics file). Look at both
  before anyone plays it: the Plasencia gun reached the user with the same speed in both (2026-12-26). `Limber` is the first mode in the
  file: a unit born deployed goes at its full speed until its first change of mode.
- [ ] **The game:** `testbed.py states <Proto>` was run, every sheet was looked at, and what it did not see was played by hand.
  This comes before the unit is shown to anyone. The two camels were filmed idle, bored, firing and dying, and the first person to
  play them saw the gunner jump into the saddle to celebrate: no one had made them win a battle while deployed (2026-12-26).

**Home cities**, new or retouched, in this order (the user's rule, 2026-12-31; how each thing works is in the
[modding guide](modding-guide.md#madrid-the-spanish-home-city)):
- [ ] **A plan from straight above**, approved before anything is built: streets, pavements, rails, poles and the way of each vehicle.
  Madrid's tram line changed when it was already there, and its rails, wire, timetable and people were made again.
- [ ] **Nothing taken out that nobody asked for**, and what the game loads compared with our own model.
- [ ] **Textures** start from pieces of the game's own, and are shown inside the city.
- [ ] **No vehicle leaves its way or goes through people.** Where there are pavements, vehicles do not touch them and people wait on them.
- [ ] **The whole round of every vehicle** was watched, stops included, from straight above and from each tab.
- [ ] **Every unlock was pressed while things moved**, from Customize in the menu: a match has none.
- [ ] **A LAN match** was played with the city open in both copies for 60 s or more, each with other things unlocked, and its last
  pictures were looked at. 19 cities were black in multiplayer and right from the menu.
- [ ] **Triangles** were counted against the city it replaces. What no camera sees is taken out last: a camera moved later can show a hole.

**Multiplayer**, for every key that changes the simulation (details in
[how-it-works.md, section 5](how-it-works.md#5-rules-that-keep-multiplayer-deterministic)):
- [ ] no decision depends on the local player;
- [ ] no real clock: game time `[world+108h]` or the step count `[world+F8h]`;
- [ ] no randomness but the game's synced RNG;
- [ ] ordered containers (keyed by unit ID, never by pointer or hash order);
- [ ] logs never feed back into the game.

**Process**
- [ ] **Scope:** if a part turns out much more expensive than planned, deliver what works and
  document the rest as pending instead of stretching the task.
- [ ] **One commit per key;** each commit passes [the checks](#the-checks), builds and exports `_UHCMain@0`
  ([section 1](#1-build)).
- [ ] **Test data backed up** before any edit, with an `*.orig`-style suffix as the existing test
  copies do (`protoy.xml.uhc-orig`, `*.wol-orig`; [test data](#driving-the-game-unattended)).
- [ ] **Docs updated:** [section 3](#3-adding-a-feature-step-by-step), step 9, and the doc list in
  [AGENTS.md](../AGENTS.md#layout).
- [ ] **Status words** as already defined: `unverified` / `confirmed` / `mismatch`
  ([conventions](#5-conventions)), and in the feature tables `confirmed (single player)` and the
  like (the tables of the [modding guide](modding-guide.md#5-feature-reference)).
- [ ] **The final report** always has the same shape:
  1. what works;
  2. what was tested in game, and how;
  3. what was not tested;
  4. what is inferred without being observed.

## 5. Conventions

- **English** for code, comments and documentation.
- **No code from other projects in `src/`:**
  - the original UnHardcoded project has no license;
  - the Wars of Liberty DLL is closed.

  Use them for addresses and behavior only, and verify every address against the stock exe.
- **Opt-in:** every feature is off unless its key is in `uhc.cfg`.
- **Honest status:** each finding in the research docs carries a status (`unverified`,
  `confirmed`, `mismatch`) and its evidence. Observations, inferences and unknowns are kept
  apart.
- **Copies only:** never modify the Steam install.

## 6. Reverse-engineering workflow

### Static analysis: REA and Ghidra

This project used [REA](https://github.com/morluto/rea) (npm package `rea-agents`, 7.0.0) as an
MCP server, with Ghidra as its provider. Any disassembler or decompiler works the same way on
these addresses.

**Setup:**
- Ghidra 12.2 or a newer 12.x: REA 7 accepts nothing older.
- JDK 25. On Windows, REA finds Java only through `JAVA_HOME`.
- Environment for the REA server: `GHIDRA_INSTALL_DIR`, `JAVA_HOME`,
  `REA_ANALYSIS_PROVIDER=ghidra`, a long startup timeout (`REA_GHIDRA_STARTUP_TIMEOUT_MS`) and
  enough memory (`GHIDRA_HEADLESS_MAXMEM=8G`).

**Using it:**
- `open_binary` returns in seconds and the analysis of the 11.6 MB exe runs on the first query, about 150 s (measured
  2026-11-30). Do not cancel it: cancelling discards the database.
- On Windows the Ghidra mode is read-only: functions cannot be renamed, so record names in the
  docs.
- Useful operations: string search, cross-references, `resolve_containing_procedure`,
  pseudocode, assembly, batch decompile.
- Large results are saved to a file instead of being shown.
- Export evidence bundles and a snapshot before closing a session; a snapshot replays cached
  queries later.

**Reading the exe:**
- ImageBase is `0x400000`, with no ASLR, so the VAs in the docs are the runtime addresses.
- For `.text`, `.rdata` and `.data`, file offset = VA − `0x400000`.
- Ghidra's pseudocode is analysis output, not source. Check anything important in the assembly.

### Byte-level checks with capstone

Two checks back every patch site in this project. A short script with capstone and the file
bytes does both:
- **Instruction boundary:** decode from each of `site−1` … `site−48`. A correct site is where
  those decodes resynchronize.
- **No branch into the overwritten bytes:** scan the whole `.text` section for `E8`/`E9`/`0F 8x`
  (rel32) and `EB`/`7x` (rel8) branches whose target falls inside `[site, site+length)`.

```python
import struct, capstone
exe = open(r"<Steam>\...\bin\age3y.exe", "rb").read()
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
def code(va, n):                       # .text/.rdata/.data: file offset = VA - 0x400000
    return exe[va - 0x400000: va - 0x400000 + n]
site, length = 0x9CD9C7, 5
for back in (16, 24, 32):              # boundary: these decodes should all land on the site
    print(back, any(i.address == site for i in md.disasm(code(site - back, back + 8), site - back)))
for o in range(0x1000, 0x784000 - 6):  # .text is file 0x1000..0x784000
    va, b = o + 0x400000, exe[o]
    if b in (0xE8, 0xE9):                                   # call / jmp rel32
        target = va + 5 + struct.unpack_from("<i", exe, o + 1)[0]
    elif b == 0x0F and 0x80 <= exe[o + 1] <= 0x8F:          # jcc rel32
        target = va + 6 + struct.unpack_from("<i", exe, o + 2)[0]
    elif b == 0xEB or 0x70 <= b <= 0x7F:                    # jmp / jcc rel8
        target = va + 2 + struct.unpack_from("<b", exe, o + 1)[0]
    else:
        continue
    if site < target < site + length:  # a candidate: confirm it is real code in a disassembly
        print("branch into the site from", hex(va))
```

### Dynamic analysis: hardware-breakpoint tracers

`tools/re/` holds a small debugger, Python with ctypes and no packages. It attaches to the
running game, sets up to four hardware breakpoints and logs who hits them:
- `trace_writes.py`: who writes (or reads) a field;
- `trace_exec.py`: who runs an address, with the registers and a call chain;
- `trace_xs.py`: the XS compiler's errors, which the game hides behind `Error 0003`.

Usage is in [tools/README.md](../tools/README.md). The traces behind this project's features:

| Question | Command |
|---|---|
| What moves the shipment point when a Town Center dies? | `trace_writes.py gather.txt hc:1+0x18C hc:1+0x190 --rw` |
| Which code changes a unit's hit points? | `trace_writes.py hp.txt unit:Explorer+0x64` |
| What starts a heal, and does the command predicate run? | `trace_exec.py heal.txt 0x4C6D91=pred-0x41@esi 0x4C6DDD=pred-0x42@esi 0x9E0B53=heal-tick@[ecx+0x10]` |
| Why does the AI fail to compile after the `damageOverTime` test data loads? | `trace_xs.py xs.txt` (it was `Error 0014: 'cTacticNormal' is already defined.`) |

**Rules:**
1. Start the tracer, then start (or switch to) the game, then play the scenario.
2. Stop a tracer with **Ctrl+C**, or let it run out of time. **Never kill its process:** a
   hardware breakpoint left behind raises an exception nobody handles, and the game crashes.
   This happened once during testing.
3. Only one debugger can attach at a time.
4. A breakpoint on code that runs very often slows the game down while it is attached.
5. A data breakpoint stops after the access, so the logged `after=` address is the
   instruction that follows the writer.
6. The call chain is a heuristic, built from the return addresses found on the stack. Stale
   entries can appear.
7. The tracer reports second-chance exceptions, so a game crash is never mistaken for a normal
   exit.

### Reading game memory

`tools/re/debugger.py` also reads game objects without attaching, which is safe to do next to a
tracer:

```python
import sys; sys.path.insert(0, "tools/re")
import debugger as D
proc = D.Process(D.find_pid())
db = D.database(proc)                                    # [[0xC66234]+0x140]
levels, count = proc.u32(db + 0x60D0), proc.u32(db + 0x60D4)
print([proc.i32(levels + 12 * i + 4) for i in range(count)][:12])   # maxdecksize per HC level
```

`tools/re/inspect_unittypes.py` is a complete example: it walks the unit type table and the
proto bitsets.

**Finding an unknown field.** The hit points field was found by polling the memory of the units
while they fought and were healed, looking for a float that dropped when hit and rose in small
steps while the unit stood still. It was then confirmed with a write breakpoint on that offset.
The same method works for any field whose value you can make change in game.

### Recording evidence

The research notes cite their evidence:
- `ev_…` IDs are REA records, stored locally under `rea/` (not in the repository);
- `cs` means a capstone check on the file bytes;
- traces name the tool and the scenario.

Each entry gives the address, the function and the method, so anyone can rerun it with the
stock exe.

## 7. Making a release

Modders download a zip, so they never need a compiler. The version has a single source,
`project(UHC VERSION x.y.z)` in `CMakeLists.txt`. CMake writes it into `version.h`, which
`src/dllmain.cpp` and `src/version.rc` include. It appears as:
- the first line of `UHC.log`, `UHC.dll x.y.z`;
- the file's Properties → Details.

**In one command:** `python -I tools/make_release.py` does steps 2 and 3 from a clean checkout of `origin/main`
(`--ref <branch>` for a bump not merged yet) and puts the zip in `dist\` ([tools/README.md](../tools/README.md#make_releasepy)).
The steps by hand:

1. **Bump the version** in `CMakeLists.txt`:
   - the third number for fixes;
   - the second for new features;
   - the first for changes that break existing `uhc.cfg` files or data.
2. **Build:** `cmake --build build --config Release`. Then check the DLL:
   - `dumpbin /exports` lists `_UHCMain@0`;
   - `(Get-Item build\Release\UHC.dll).VersionInfo` shows the new version.
3. **Package:** `python -I tools/package_release.py`. Before writing anything, it checks the DLL:
   - it is 32-bit;
   - it exports `_UHCMain@0`;
   - it carries the version in `CMakeLists.txt`;
   - it is newer than `CMakeLists.txt` and every file in `src/`.

   It then writes `dist\UHC-x.y.z.zip`:

   ```
   UHC-x.y.z\
       UHC.dll
       Startup\uhc.cfg     examples/Startup/uhc.cfg with every key commented out
       beside-another-dll\ dinput8.dll and engine-ext\engine-ext.cfg, for a game that keeps another UHC.dll
       art\effects\uhc_rings\  tools/rings: the aura rings and icons, the range rings (every size, dashed,
                               filled) and the rank marks
       art\ui\uhc\health_overheal.ddt  the portrait bar's overheal end, of tools/bars (aoe3-blender-tools' make_bar.py)
       art\ui\uhc\pie\     tools/pie: the 32 frames of nurseryFactor's small progress pie (make_pie.py)
       art\ui\uhc\badges\  tools/badges: cardCountBadges' card badges x3 to x9 (tools/make_badges.py)
       art\ui\uhc\pages\   tools/pages: the two arrows of commandPages
       dxvk\d3d9.dll, dxvk\LICENSE.txt   DXVK 3.1.1 (x32) and its zlib license, for rendererOption
       README.txt          the modder's quick start
       LICENSE.txt
   ```

   DXVK is not in git. Put its files in `rea\vendor\dxvk-3.1.1\` (gitignored) first, or pass `--dxvk <folder>`:
   `d3d9.dll` from the `x32` folder of `dxvk-3.1.1.tar.gz` (github.com/doitsujin/dxvk, release v3.1.1) and `LICENSE`
   from the same tag. The script stops if either is missing, or if the DLL's SHA-256 is not `265888c3…f01497fa`, the
   build `rendererOption` was tested with.

   It prints the SHA-256 of the zip and of the DLL, and refuses to replace an existing zip
   unless given `--force`. The game exe is never included: it is Microsoft's binary, and each
   modder patches their own copy.

   `--dinput8-only` writes `dist\dinput8-x.y.z.zip` instead, a package without `UHC.dll`. Its top folder `dinput8-x.y.z\`
   holds `dinput8.dll`, `engine-ext\engine-ext.cfg` (the same template), the same `art`, `dxvk` and `LICENSE.txt`,
   and its own `README.txt`: copy `dinput8.dll` and `engine-ext` next to the exe. It needs no loader or patcher. With
   the stock exe, it hooks the entry point itself (`src/engineext.cpp`). Beside another loader's `UHC.dll`, it runs
   after that DLL. Only `build\Release\dinput8.dll` is checked. Test it the same way, in a copy with the stock exe
   (such as `C:\AoE3-UHC-LanChat`): the first line of `engine-ext\engine-ext.log` is `dinput8.dll x.y.z`.
4. **Test the zip as a modder would:**
   1. unzip it somewhere, then copy the **contents** of its `UHC-x.y.z\` folder into a test copy
      that has a patched exe, replacing its `UHC.dll` and `Startup\uhc.cfg` (the zip's top
      folder is not a game folder);
   2. delete the old `UHC.log`, since the log is appended;
   3. enable a few keys;
   4. start the game, from any folder;
   5. check the log: its first line shows the new version, the next one is
      `UHCMain: working directory <the copy>`, and every enabled key says `applied`.
5. **Publish it by hand** on the repository's GitHub Releases page:
   - a tag `vx.y.z`;
   - the zip as the release asset;
   - notes listing the new and changed keys, with their in-game status from the modding guide;
   - the two SHA-256 values.

When a key is added, update the release material too:
- `examples/Startup/uhc.cfg`: the template in the zip comes from it, and so does Engine Ext Manager's key list
  (`python -I tools/modder-tool/make_catalog.py`);
- the key list in `README.txt`, inside `tools/package_release.py`.

### The release with Engine Ext Manager

Since 0.11.1 a release has three assets: `UHC-x.y.z.zip`, `EngineExtManager.exe` and `UHC-x.y.z-offline.zip` (up to
0.11.8 the exe was `EngineExtManager-x.y.z.exe`; from 0.11.9 its name has no version, so it stays right after a
self-update, and the window's title bar shows the version).
The packs and the key list are not assets: the program takes them from the repository at the release's tag. After
the DLL zip, `make_release.py` (unless `--no-tool`):

1. runs **`tools/modder-tool/check.py`**, the full run, in the clean worktree, before anything is built: every key of
   `kHandledKeys` in the catalog, the pack hashes and the index up to date, every pack folder stored byte for byte,
   every `pack.json` well formed, every pack applied and removed byte for byte on a scratch copy of the game files
   (from `--check-source`, default `C:\AoE3-UHC-WoLReal`, only read). When it fails, nothing is built;
2. builds **the exe**, `tools/modder-tool/build_exe.py`: `EngineExtManager.exe`, one file of about 12 MB, made
   with PyInstaller from `tools/modder-tool/.venv` (ignored by git; the first run makes it and installs PyInstaller
   there; the system Python is not touched);
3. runs **`tools/package_offline.py`**, which writes `dist\release-x.y.z\` with the three assets and prints their
   SHA-256 for the release notes. The offline zip holds `release.json` (the tag, the version, and the SHA-256 of the
   DLL zip and of the exe), the DLL zip, the exe, and the repository's files the program downloads, read from the release commit as
   git stores them: `tools/modder-tool/packs-index.json`, `tools/modder-tool/modder_tool/catalog.json` and every
   pack's files, laid out like the repository.

**How the program gets the files.** It makes one call to the GitHub API,
`https://api.github.com/repos/Gorgorito12/things-new/releases/latest` (the repository is public: no account), which
gives the tag and the three assets, each with GitHub's `digest` (`sha256:…`). The DLL zip is used only when its
SHA-256 matches that digest; an asset without a digest is refused. The rest comes from
`https://raw.githubusercontent.com/Gorgorito12/things-new/<tag>/<path>`, which is not the API and does not count
against its limit of 60 calls an hour:
- `tools/modder-tool/packs-index.json`, **the trust root**: it is taken as it comes, over HTTPS, at the pinned tag,
  and checked against nothing more. It gives the SHA-256 of the catalog and of every `pack.json`. (A tag can in
  principle be moved on GitHub; the index is then whatever the tag points at. That is the limit of the chain.);
- `tools/modder-tool/modder_tool/catalog.json`, checked against the index; used when the release is newer than the
  program, so an older program shows the new keys;
- `wol-fixes/<pack>/pack.json`, checked against the index (all of them at start, so the Packs tab lists them);
- every file of a pack, when it is applied, checked against its `pack.json`'s `"hashes"`.

A file that does not match is deleted and refused. The cache is keyed by tag and path
(`%LOCALAPPDATA%\EngineExtManager\cache\<tag>\`), so a second start makes only the one API call. A tag's cache is
complete only when its `release.json` is there, written last, after the index and every `pack.json` are in and
checked; a start that is interrupted leaves no such mark, and an incomplete cache is not used. With no internet, the
offline zip (or a complete cache) gives the same files through the same code.

**The network.** raw.githubusercontent.com sometimes drops a connection (WinError 10054), and each file there takes
about 0.7 s. Every request (the API call, raw files, assets) is tried up to 5 times, with waits of 0.5, 1, 2 and 4 s,
on a dropped connection, a timeout, a 5xx or a 429; never again on a 404 or a SHA-256 mismatch. Each retry is a line
in the log. A 403 or 429 from the API is reported as GitHub's limit of 60 calls an hour. The 24 `pack.json` are
fetched 6 at a time at start, a pack's files 8 at a time. When the release cannot be reached, the window says so,
with "Try again", and "Use a zip..." stays available. `ENGINE_EXT_MANAGER_TAG=<tag>` makes the program ask the API
for that tag's release instead of the latest: a new program can be tried against a published release before its own
is published.

**What keeps it true.** `python -I tools/modder-tool/make_catalog.py` writes the catalog, each `pack.json`'s
`"hashes"` (the SHA-256 of each file it ships) and `packs-index.json`; `check.py` fails when one of them is stale.
GitHub serves the bytes git stores, so every pack folder, the catalog and the index are `-text` in `.gitattributes`
(stored byte for byte, never with their line ends converted): the hashes, taken from the working folder, are then the
hashes of what GitHub serves, and the packs get the bytes they were tested with. A new pack gets its line there;
`check.py` says so.

Before publishing:
- scan the exe with Windows Defender:
  `"%ProgramData%\Microsoft\Windows Defender\Platform\<version>\MpCmdRun.exe" -Scan -ScanType 3 -File <exe>`;
- try it without publishing: `python -I tools/modder-tool/tests/fakerelease.py --assets dist\release-x.y.z --tag
  x.y.z --git . --ref <the release commit> --port 8765` serves the latest-release API (with digests) and the raw files
  at the tag (the bytes git stores), and the program goes there with `ENGINE_EXT_MANAGER_API=http://127.0.0.1:8765`
  and `ENGINE_EXT_MANAGER_RAW=http://127.0.0.1:8765/raw`. `--corrupt <asset or path>` serves one file with a byte
  changed and `--no-digest <asset>` drops a digest: the program must refuse both. `--drop-rate 0.2` drops a share of
  the connections at random (`--drop-first N` the first N tries of every path), as raw.githubusercontent.com does:
  the program must retry and get through. `GET /stats` counts the requests and the drops;
- run it from a folder with a clean `PATH` (no Python) against a test copy: install, Recommended, a pack, the game to
  the menu, Restore everything, the copy byte for byte as before.
- the self-update: `build_exe.py --version <x.y.z+1>` builds the same program under the next number; serve it with
  `fakerelease.py --tag <x.y.z+1> --rate 2500000` (its assets: that `EngineExtManager.exe` and a
  `UHC-<x.y.z+1>.zip`), and run the release's exe from a
  copy with a clean `PATH`: the bar shows, Update now replaces the exe, the new window shows the new number and
  deletes `EngineExtManager.exe.old`, and the file is still `EngineExtManager.exe`; `--corrupt` on the exe is refused, and a folder denied writing (`icacls <dir> /deny
  <user>:(WD,AD)`) leaves the exe as it was.

Publish the three files of `dist\release-x.y.z\` with the tag `x.y.z` (the tag must be the release commit: the
program reads the packs at that tag). The release notes name `EngineExtManager.exe` and list the SHA-256 of the
three files. The program tells the
modder when a newer release is out; from 0.11.9 on, Update now downloads the release's exe, checks it against
its digest and puts it in place of the running one (`tools/modder-tool/modder_tool/selfupdate.py`). It finds the
exe asset by name: `EngineExtManager.exe`, else the older `EngineExtManager-x.y.z.exe` (the unversioned name wins
when both are there). So the asset must keep that name and its digest.
