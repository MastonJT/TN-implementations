# AGENTS.md

Guidance for coding agents in this repository. This file is the only copy: `CLAUDE.md` just imports it. Keep here what
every session needs, and put detail in the doc that owns it.

## Purpose

things-new (GitHub: `Gorgorito12/things-new`, formerly `Unharcoded-AOE3--NEW`).

Reverse engineer Age of Empires III: The Asian Dynasties (`age3y.exe`) with REA, and build a **new `UHC.dll`** that drops into the existing loader. It succeeds the community patch ([danielpereira/AoE3UnHardcoded](https://github.com/danielpereira/AoE3UnHardcoded)). Before adding features, verify every site the original patches against the stock exe; that work is tracked in `docs/uhc-address-map.md`.

All binary analysis goes through the REA MCP server (`mcp__rea__*`, deferred tools: load them with ToolSearch). Load the `reverse-engineer-anything` skill before the first REA call. When the code or a test in the game does not settle a question, go to REA before more attempts: guessing at a closed binary has cost more time here than looking.

## Before a change, and after it

The user's rule (2026-12-31), for anything made or retouched: a unit, a building, a home city, the interface, a key.

1. **Before:** read its card (`CARD.md` in its pack; for a key, its section of the guide) and write down everything it does today: how it moves, turns, looks and sounds, and the key, clip, file or value each thing depends on. For each line or clip you are going to touch, find **all** it does, not only the part in the way. Film it as it is. Tell the user in a few lines what will change and what else it can reach; nothing it already does goes without their yes.
2. **After:** go through that list point by point, show before and after, and write the card: what it does now, what changed and when the user said yes, and how it was made, so that the next one starts from it.

On 2026-12-31 a line was taken out to make a gun turn faster, and the same line bent its horse: only the times were measured, and the user found it. `check.py` stops a commit that changes a pack without its card ([the form](wol-fixes/README.md#the-card)).

## Commands

CMake and MSVC come from Visual Studio 2026 and are not on PATH. `vswhere` finds them in any edition:

```
"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe" -latest -prerelease -find "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32   # must be Win32; x64 fails on purpose
cmake --build build --config Release                      # -> build\Release\UHC.dll and dinput8.dll
dumpbin -exports build\Release\UHC.dll                    # must list _UHCMain@0 (in Git Bash, "/exports" is mangled)
python -I tools/gen_sites.py "<Steam>\Age Of Empires 3\bin\age3y.exe"   # regenerates src/generated/sites.h
```

Add a site to the `SITES` list in `tools/gen_sites.py` and regenerate before a feature uses it. The script refuses any exe that is not the stock build.

Before the commit of every new key, changed `src/`, changed pack or new test video, and after every merge:

```
python -I tools/check.py --fix      # writes docs/porting-code/, the guide's dates, the catalog and the pack hashes, then checks
git config core.hooksPath tools/githooks    # once per clone: the same checks (without --fix) stop a commit that fails them
```

A new key goes in `PAGES` of `tools/porting_code.py`. Never edit by hand what these scripts write: change its source. `.claude/settings.json` denies it, and asks the user before every `git push`.

Before a release: `python -I tools/modder-tool/check.py` (the full run: every pack applied and removed byte for byte on a scratch copy of the game files, read from `C:\AoE3-UHC-WoLReal`); `make_release.py` runs it and builds nothing when it fails.

A merge conflict in a generated file or in the guide's dates is never solved by hand: take either side and run `check.py --fix`. In the guide, keep the text of both sides.

## Testing

There are no unit tests: a feature is tested in a copy of the game. A feature is done when it meets the checklist in [`docs/developer-guide.md`, section 4](docs/developer-guide.md#4-definition-of-done).

`python -I tools/testbed.py` plays a test with no clicks: `deploy`, `map`, `launch`, `scenario`, `skirmish`, `wait`, `log`, `units`, `shot`, `close`, `record` ([how to drive it](docs/developer-guide.md#driving-the-game-unattended)). A launch to a running fight takes about 3 minutes. `wait` ends by itself (exit code 3) when the game dies or its clock stands still for 60 s (`--hang`).

The copies differ per PC, so list them first (`C:\AoE3-UHC*`, `C:\WoL-Test`) and pass `--bed`; what each one holds, and how to make one, is in [section 2](docs/developer-guide.md#2-a-safe-test-bed). The usual ones are `C:\AoE3-UHC-WoLReal` (the real WoL with **our** DLL) and `C:\WoL-Test` (the control, with WoL's DLL).

- **Never modify the Steam install.** Test on copies only. `testbed.py safety check wol` checks Steam's WoL folder.
- **Always the minimized UI** in tests, screenshots and videos: `launch` refuses when the copy's profile has it off (`profile video restore`).
- **Read the log after every run:** `UHC.log` next to the exe, or `engine-ext\engine-ext.log` in a bed with an `engine-ext` folder (there `testbed.py` deploys `dinput8.dll` and leaves `UHC.dll` alone). It says `applied` / `FAILED`, and `hook reached: …` when `TRACE_ONCE` from `hooks/common.inc` is at the top of the hook, as in every new one.
- **`applied` is not `reached`:** beside WoL's DLL, `tech subtype lookup` at the old call 0x6206D7 was applied and never ran. Prefer the function's head or its callee over one call site: a call site covers only the screen that goes through it, and another DLL may detour it. The exception is a very hot head, which can cost performance: A/B it with `perfprobe.py`, as every hot-path key.
- **Check the AI after data or combat changes.** `XS: Error 0003: could not compile file 'aiLoaderStandard.xs'` means the AI is dead; `python -I tools/re/trace_xs.py <log>` shows the hidden error.
- **A new or changed unit** needs its card (every state in every mode), `anim_states.py` passing (part of `check.py`), and
  `testbed.py states <Proto>` run with every sheet looked at, before the user plays it ([section 4](docs/developer-guide.md#4-definition-of-done)).
- **A key that shows something in the UI** has siblings: the same datum is often built by several functions, so find them with REA and check each screen ([section 4](docs/developer-guide.md#4-definition-of-done), "Interface").
- **Video:** every new feature is filmed, with a control. When a change makes a video or picture wrong, the same commit re-films or deletes it. What a video must show: [test videos](docs/developer-guide.md#test-videos).
- **Other sessions share the PC.** Two games at once only with `multipleInstances background` in both cfgs, and beside another session's game only if it agreed. Such a copy ignores real input: `click`, `exec` and `record` work; a test that needs `rkey`, `drag` or `wheel` runs alone without `background`. Stop yours when one asks.
- Stop a tracer with Ctrl+C, never by killing it: the breakpoint it leaves behind crashes the game.

## Layout

- `src/`: the DLL. `dllmain.cpp` (host guard), `startup.*` (config load, the feature loop), `engineext*` (the `dinput8.dll` build), `config.*` (the cfg parser; keys are case-insensitive), `patch.*` (`VerifyAll` checks the stock bytes before any write), `features.h` (the registry and the handled keys), `features/*.cpp` (one apply function per key group), `hooks/*.asm` (MASM hooks), `generated/sites.h`.
- `docs/`:
  - `developer-guide.md`: build, test beds, adding a feature (section 3), definition of done, RE workflow, releases;
  - `shared-hooks.md`: every shared hook site and the helper that owns it;
  - `modding-guide.md`: for WoL's modders, private; a new key gets a row in its theme's table in section 5 and its section there, which starts with one line in italics saying in plain words what it does (`guide_dates.py` refuses a section without it);
  - `bug-fixes.md`: the same, private, for the keys that fix a bug of the game or of WoL's data and the performance keys;
  - `how-it-works.md`: the internals of each feature, exported;
  - `porting-to-another-dll.md` and `porting-code/*.md` (generated): adding the features to WoL's DLL;
  - `uhc-address-map.md`, `engine-symbols.md`, `binaries.md`: sites, names and hashes, with a status per row;
  - `wol-migration.md`, `wol-requests.md`, `wol-uhc-map.md`: WoL's progress, requests and DLL; pick the next item in the first two;
  - `de-parity.md`, `de-architecture.md`: how DE does it. Read-only install, no DE code or data in the repo or the DLL;
  - `performance.md`: what limits CPU and GPU use, the A/B measurements, the benchmark harness and the dev keys (`perfStats`, `perfAutoExec`, `perfExecFile`, `perfFileLog`), which are left out of `uhc.cfg` on purpose;
  - `unit-animations.md`: every animation of a unit, when each one plays and what cuts it. Read it before making or changing a unit;
  - `animation-script-guide.md`, and notes on one subject each: `observer-mode.md`, `unit-panel-catalog.md`, `nursery-design.md`, `wol-campaign.md`, `wol-maps.md`, `improvement-ideas.md` (2026-11-02, not revisited), `design-20261120.md`.
- `examples/Startup/uhc.cfg`: every implemented key, commented. The release template and Engine Ext Manager's catalog come from it.
- `wol-fixes/` (not exported): WoL's optional packs, with their contract in `wol-fixes/README.md`. Replies to its team and logs of final checks go in `rea/wol-archive/` (local), never here; the ones up to 2026-12-18 are also in git at `004004db`.
- `tools/`: usage in `tools/README.md`. `tools/modder-tool/` (not exported): Engine Ext Manager, the modders' program, with its own `README.md`.
- `REVIEW.md`: what a code review looks for here. `.github/workflows/checks.yml`: `check.py` and a Release build at every pull request.
- `README.md`: short. Key status lives in the modding guide and `docs/bug-fixes.md`.
- `reference/AoE3UnHardcoded/` (gitignored): the original. **It has no license:** read it for addresses and behavior, never copy its code. Zydis (MIT) is the only clearly reusable dependency.
- `rea/` (gitignored): snapshots and evidence, named `<target>-<sha8>`, and the video masters.
- **Version:** only in `project(UHC VERSION x.y.z)` in `CMakeLists.txt`. Releases: `docs/developer-guide.md`, section 7; the user uploads them. A new key also goes in the key list of `README.txt` inside `tools/package_release.py`.

## Hooks and keys

- **Read [`docs/shared-hooks.md`](docs/shared-hooks.md) before adding a hook or changing `kFeatures`.** Many sites already have a shared hook with an `Add…` function: add to it, never a second `jmp` at its site, which makes the other key fail.
- **Hooks never relocate instructions.** Each one re-executes or replaces the stock code itself and leaves through an explicit `jmp` to the verified continuation.
- **Order in `kFeatures` matters:** a key that writes bytes another key verifies goes after it. Each constraint is the comment above its entry in `src/features.h`; give a new key its own.
- **Every key and every pack must work in Engine Ext Manager:** a key must work when ticked, so everything we ship that it needs is set up by the program (the `NEEDS` map in `tools/modder-tool/make_catalog.py`). A new key is documented in `examples/Startup/uhc.cfg`; a new pack needs a `pack.json`, `--no-cfg` and its `-text` line in `.gitattributes`. `check.py` fails otherwise. A key joins the Recommended preset only with the user's approval, and only if it does not change the simulation.

## Two repos

This repo, `things-new`, is **public on purpose** (the user confirmed it on 2026-11-29): Engine Ext Manager downloads the DLL and the packs from its GitHub releases with no account. It holds everything, including the WoL material. The second public repo, `Gorgorito12/tad-engine-extensions`, gets an export of an allowlist of files with neutral text, never this history, and changes flow one way.

- The UHC team asked for discretion (fear of a cease and desist), so the text exported to `tad-engine-extensions` names no WoL, DE, upstream / AoE3UnHardcoded / UHC 1.10 or Knights and Barbarians, and links no doc that is not exported.
- `docs/modding-guide.md` is **not exported**: the public repo keeps the copy it has (`KEEP_IN_CLONE`).
- `python -I tools/export_public.py --check` must pass; `--out <public clone>` writes the export, then commit and push the clone by hand. Never push anything the user has not asked for, to either repo.
- In exported `.md` files, hide text with `<!-- private -->` (end of a line) or a line `<!-- private:begin -->` ... `<!-- private:end -->`, and add public text with `<!-- public: TEXT -->` or `<!-- public:begin` ... `public:end -->`. Code comments and `examples/Startup/uhc.cfg` have no markers: keep them neutral.

## Target

| | |
|---|---|
| Path | `C:\Program Files (x86)\Steam\steamapps\common\Age Of Empires 3\bin\age3y.exe` |
| SHA-256 | `b1a1dab7264d2db72e8f8ae1df1e419eecc223b40db00c9d1013a3bc77611d9d` (11,598,648 B) |
| Format | PE32 i386, TimeDateStamp `0x49EF86AC`, SizeOfImage `0xB22000`, EP VA `0x5876AC` |
| Layout | ImageBase `0x400000`; no ASLR, no NX, not Large-Address-Aware |

Without ASLR, static VAs are the runtime addresses. For `.text`, `.rdata` and `.data`, file offset = VA − `0x400000`. `.rsrc` is shifted by another `0x14000`.

## Loader contract

A loader exe is the stock exe with the Authenticode certificate stripped (hence 11,591,680 B) plus a byte patch. **The import table is unchanged.**

- The entry point is redirected to a stub at VA `0xB836BE`. The stub calls `LoadLibraryA("UHC.dll")`, then `GetProcAddress("_UHCMain@0")`, calls that function, then jumps to the original EP. If either step fails, it shows a MessageBox and exits.
- `UHCMain` therefore runs **before the game's own startup code**. It must be `extern "C" __declspec(dllexport) void __stdcall`.
- The config path is a wide string of at most 20 chars at VA `0xC65083`: `Startup\uhc.cfg`, or `Startup\wol.cfg` in WoL's exe.
- Fixed addresses are only valid in this build. `src/dllmain.cpp` checks ImageBase, TimeDateStamp, SizeOfImage and the `"UHC.dll"` string before touching any of them; keep that guard.
- **Beside another `UHC.dll`:** the target `EngineExt` builds the same sources as `dinput8.dll`, a proxy of the system DLL the exe imports. Its DllMain only moves the boot stub's last `jmp` (0xB836EC), so `EngineExtMain` runs after the loader's `UHCMain` and before the game's entry point; in the stock exe with no loader (`lanAutoStart`'s launcher), it hooks the entry point 0x5876AC itself (7 bytes, checked first). It reads and writes only `engine-ext\` (`engine-ext.cfg`, `engine-ext.log`, its data files), never 0xC65083, `Startup` or `data\uhc`, and has its own exe guard. A site the other DLL patched fails `VerifyAll`, so that key logs FAILED and writes nothing. `hostfiles.h` holds the paths that differ; `startup.cpp` is what both builds run. Not `version.dll`: it loads from System32 here. Key table: `docs/wol-uhc-map.md`.

Full byte layout: `docs/binaries.md`.

## Art and models

Any work on art (models `.gr2`, textures `.ddt`, anim files, `.dmg`, impact effects, icons, new buildings or units) goes through the sibling repo `..\aoe3-blender-tools` (read its CLAUDE.md): use its Granny, DDT and anim code and its tools, and add a missing tool there rather than here. When a bug lives in a mod's art, fix the file with such a tool as well as, or instead of, a DLL key. That repo is public: naming mods or teams there is fine, but no mod files or survey reports in it.

## REA

Setup: REA 7.0.0, Ghidra 12.2 at `C:\Tools\ghidra_12.2_PUBLIC`, JDK 25 at `C:\Tools\jdk-25.0.5.1+2`. Neither is on PATH. REA 7.0.0 accepts only Ghidra 12.2 or a newer 12.x. The env lives in `~/.claude.json` under `mcpServers.rea`; if the REA tools are missing or `binary_session` shows Ghidra unavailable, check that block first.

- Open the stock exe with `open_binary` and `provider_id: "ghidra"`. `open_binary` returns in seconds; the analysis runs on the first query and takes about 150 s (measured 2026-11-30): never cancel it. The Windows mode is read-only, and the project is deleted on `close_binary`, so record names and findings in `docs/`.
- Run REA calls sequentially in one session: they share one server and one target.
- For large results, use `detail: "summary"`, then page the Evidence with `inspect_analysis_view`.
- Before finishing: `export_evidence_bundle` to `rea/evidence/`, then `close_binary` with `snapshot_path` `rea/snapshots/age3y-b1a1dab7-rea7.json` (absolute). Pass the same path to `open_binary` later; REA 7 rejects older snapshots. The snapshot keeps the Evidence, not the analysis: the first query after a reopen still takes about 150 s.
- `docs/` tables: status `unverified` → `confirmed` / `mismatch`, with the Evidence ID and containing function. Keep observed facts, inferences and unknowns distinct. Pseudocode is analysis output, not source.

## Pitfalls

- `age3.exe` and `age3x.exe` sit next to `age3y.exe`. TAD data uses the `y` suffix (`protoy.xml`, `techtreey.xml`).
- Mod folders ship their own `age3y.exe`: check the SHA-256 before trusting an address (`docs/binaries.md`).
- WoL's `uhc.dll` has options that are not in the original; only its binary is available. Its exe patches `AI3`→`AI4`, `RM3`→`RM4`, `eso.com`→`age3.us`, and sets LAA.
- The original has known defects (`docs/uhc-address-map.md`). Don't reproduce them, notably the `customSyscalls` table overflow.
- Don't give a `.asm` file the same base name as a `.cpp`: `ml.exe` fails with A1000.
- A tactics file with LF line endings and a line break after a tactic name defines `cTacticNormal` twice, and the AI stops compiling.
