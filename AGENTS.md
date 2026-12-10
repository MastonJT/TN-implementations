# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Purpose

things-new (GitHub: `Gorgorito12/things-new`, formerly `Unharcoded-AOE3--NEW`; the local folder keeps its old name, because Claude's memory, the worktrees and `.claude/workflows/` depend on that path).

Reverse engineer Age of Empires III: The Asian Dynasties (`age3y.exe`) with REA, and build a **new `UHC.dll`** that drops into the existing loader. It succeeds the community patch ([danielpereira/AoE3UnHardcoded](https://github.com/danielpereira/AoE3UnHardcoded)). Before adding features, verify every site the original patches against the stock exe; that work is tracked in `docs/uhc-address-map.md`.

All binary analysis goes through the REA MCP server (`mcp__rea__*`, deferred tools: load them with ToolSearch). Load the `reverse-engineer-anything` skill before the first REA call.

**Rule:** when something cannot be solved or found with the code or by trying it in the game, go to REA at once, before more blind attempts and before calling it blocked.

## Commands

CMake and MSVC come from VS 2026 (`C:\Program Files\Microsoft Visual Studio\18\Insiders`) and are not on PATH. Use a VS x86 developer prompt, or call `Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe` by full path.

```
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32   # must be Win32; x64 fails on purpose
cmake --build build --config Release                      # -> build\Release\UHC.dll and dinput8.dll
dumpbin -exports build\Release\UHC.dll                    # must list _UHCMain@0 (in Git Bash, "/exports" is mangled)
python -I tools/gen_sites.py "<Steam>\Age Of Empires 3\bin\age3y.exe"   # regenerates src/generated/sites.h
```

Add a site to the `SITES` list in `tools/gen_sites.py` and regenerate before a feature uses it. The script refuses any exe that is not the stock build.

Before the commit of every new key, changed `src/` or new test video:

```
python -I tools/guide_dates.py      # the day, date and time of each feature in the modding guide (a new video counts as new)
python -I tools/porting_code.py     # docs/porting-code/*.md from src/; a new key goes in its PAGES
python -I tools/export_public.py --check
python -I tools/modder-tool/check.py --quick   # every key in Engine Ext Manager's catalog, every pack.json well formed
```

Before a release: `python -I tools/modder-tool/check.py` (the full run: every pack applied and removed byte for byte on a scratch copy of the game files, read from `C:\AoE3-UHC-WoLReal`); `make_release.py` runs it and builds nothing when it fails.

## Testing

There are no unit tests. Every copy of the game, with its data and how to drive it, is in [`docs/developer-guide.md`, section 2](docs/developer-guide.md#2-a-safe-test-bed). The main ones:

- `C:\AoE3-UHC-WoLReal`: the real WoL with **our** DLL (`--bed C:\AoE3-UHC-WoLReal`), and `C:\AoE3-UHC-WoLReal2` to `8`, copies to run beside it, one per agent (each window has its own place on the test monitor; they may overlap, `shot` and `record` use PrintWindow). Copies 2 and 4 to 8 have their own profile (`testbed.py profile isolate`), so a test there may change the home city, resolution or model detail while others run; `C:\AoE3-UHC-WoLReal` and `3` share the normal WoL profile. `C:\WoL-Test` is the control with WoL's DLL.
- `C:\AoE3-UHC-Test`, and private copies per feature (`-Poison`, `-WoL`, `-Spread`).

`python -I tools/testbed.py` plays a test with no clicks: `deploy`, `map`, `launch`, `scenario`, `skirmish`, `wait`, `log`, `units`, `shot`, `close`, `record`. `skirmish` uses posted clicks, so it needs no cursor or focus ([`docs/wol-migration.md`, "Skirmish route"](docs/wol-migration.md#skirmish-route-for-videos-2026-11-04)). Put a `timeout` on every `wait`: when a game ends the clock stops and `wait` never returns.

Rules:
- **Read `UHC.log` next to the exe** (`engine-ext\engine-ext.log` in a bed with an `engine-ext` folder, where `testbed.py` deploys `dinput8.dll` and leaves `UHC.dll` alone): `applied` / `FAILED`, and `hook reached: …`. Put `TRACE_ONCE` from `hooks/common.inc` at the top of every new hook.
- **`applied` is not `reached`:** hook the callee or the head rather than a call site another DLL may detour; beside WoL's DLL, `tech subtype lookup` at the old call 0x6206D7 was applied and never ran. Prefer the function's head or its callee over one call site: a call site covers only the screen that goes through it. The exception is a very hot head, which can cost performance: A/B it.
- **Every test video shows the feature on screen:** the units it acts on selected (`record --select`), a still camera (`--frame`), `--perf`, `normalZoom` set by console before the game loads, `--crop` at native pixels, `--master` into `rea/media-masters/`, and the GIF from `tools/make_gifs.py` (800 px, 8 fps, 12 s, 4 MB; cuts in `tools/gifs.txt`). Vary the civ, public civs only, and film a control with the key off. A/B every hot-path key with `perfprobe.py`.
- **A change that makes a video or picture wrong replaces it in the same commit.** When a key's behaviour, tags, cfg options or look change (a rule, a removed tag, a new UI version), check every GIF, MP4 and picture of its section in the guide, `bug-fixes.md` and the packs' READMEs: re-film it, or delete it with its MP4, its `tools/gifs.txt` cut and its caption. A video kept on purpose (a "before" comparison, an option that still works) gets a caption that says when it was filmed and what changed. Then nothing outside `tools/gifs.txt` may name a deleted file (`git grep`), and no unreferenced copy is left in `docs/media`.
- **An aura is filmed with its ring,** the one of `tools/rings` (drawn by aoe3-blender-tools' `make_rings.py --folder uhc_rings`) copied to `art/effects/uhc_rings` in the bed and removed after, in a scene with a Town Center, and the ring marks only what gets the effect: if a frame cannot show that, change the scene. Say in the control's caption when the ring is there with the key off.
- **Check the AI after data or combat changes.** `XS: Error 0003: could not compile file 'aiLoaderStandard.xs'` means the AI is dead; `python -I tools/re/trace_xs.py <log>` shows the hidden error.
- **A key that shows something in the UI** checks the sibling functions with REA, lists its screens with a screenshot each, and has a coverage fault searched in the other keys: [`docs/developer-guide.md`, section 4](docs/developer-guide.md#4-definition-of-done), "Interface".
- **Definition of done:** the checklist in [`docs/developer-guide.md`, section 4](docs/developer-guide.md#4-definition-of-done), before a feature is reported as done.
- **Two games at once:** only with `multipleInstances background` in both cfgs, and another session's game only if it agreed. Such a copy ignores real input: `click`, `exec` and `record` work; a test that needs `rkey`, `drag` or `wheel` runs alone without `background`. Stop yours when one asks. Stop a tracer with Ctrl+C, never by killing it.
- **Never modify the Steam install.** Test on copies only. `testbed.py safety check wol` checks Steam's WoL folder.

## Layout

- `src/`: the DLL. `dllmain.cpp` (host guard), `startup.*` (config load, the feature loop), `engineext*` (the `dinput8.dll` build), `config.*` (the cfg parser; keys are case-insensitive), `patch.*` (`VerifyAll` checks the stock bytes before any write), `features.h` (the registry and the handled keys), `features/*.cpp` (one apply function per key group), `hooks/*.asm` (MASM hooks), `generated/sites.h`.
- **Hooks never relocate instructions.** Each one re-executes or replaces the stock code itself and leaves through an explicit `jmp` to the verified continuation.
- **Shared hooks: add to them, never a second `jmp` at their site:**
  - `AddWorldTick` (`worldtick.*`, 0x481A57);
  - `AddActionTagHandler` (`actiontags.*`, 0x5FA11E);
  - `AddModifyType` (`modifytypes.*`, 0x5FE6D7);
  - `AddTechSubtype`, `AddTechActionSubtype` and `AddTechTypeSubtype` (`techsubtypes.*`, all three on the same sites: the name lookup's head 0x61FF5D, the call 0x6206B2 that reads the attribute's subtype, and the apply and unapply switches 0x8F978D and 0x8FB051); `AddTechPlayerSubtype` adds a player Data subtype at the player Data switch's `ja` 0x8D843E (`shipmentCounts`' `FreeHomeCityUnitByShipmentCount`); `AddTechProtoSubtype` (same files and sites) is a ProtoUnit Data subtype whose key reads the effect's XML itself: techs changing a building's custom tag per player (on the player's proto copies); `garrisonConvert`'s `GarrisonConvert*` Data subtypes; `AddTechTechSubtype` (same files) is a subtype on a Tech target: the tech node's Data switch defaults 0x94BC7A and 0x94BD53, and the dispatcher's load-pass skip 0x7F7FE0, which it opens for those subtypes only (`techAgeRequirement`'s `AgeRequirement`, with the stock `AllowedAge` as alias; `cardAge`'s `CardAge`; `techIcon`'s `TechIcon`, which also has a parse callback that keeps a value in the effect's `+10h`; a handler can be told it runs in the pass after a load);
  - `PrivateTechDefinition` (`techdefcopy.*`, no hook): a player's private copy of a tech's definition, one per player and tech; `techRenameEffect` (texts) and `techAgeRequirement` (prerequisites) write it. A key that changes a tech for one player uses it, never a copy of its own;
  - `InstallCardPanelPlacement` (`agefiveshipments.cpp`, `hooks/agefive_hooks.asm`): the card panels' row and column hooks 0x9A5A22 / 0x9A5A7C (the in-game home city panel), 0x9A0489 / 0x9A04B0 and 0x9A77BE / 0x9A77E5 (the deck screens); `ageFiveShipments`, and `cardAge`, which places each card by its own age;
  - `AddProtoTagHandler` (`prototags.*`, 0x51DB0F);
  - `AddCivTagHandler` (`civtags.*`, the civs.xml unknown-tag path 0x52BB07; `civFirstTC` (or its alias `firstTC`), `sharedBuildLimit`, `killSpawn` and `shipTechLimit` read their civ tags there; `AddCivTagNodeHandler`, same files, also passes the XML node, for attributes: `partisans` reads `<PartisanNearby cooldown>`);
  - `AddTransformObserver` (`transformcalls.*`, the seven calls of 0x9C754C); a key's own transform calls `TransformUnit`; `AddTransformEffectReader` (same files: the TransformUnit effect's SetData and Apply slots 0xB96B64 and 0xB96B9C; `transformInventory`, `transformSpan`) reads an attribute of that effect, and `SetTransformEffectWrapper` (one key at most: `transformSpan`) takes the effect's call 0x7FBC79;
  - `AddUnitPanelRow` (`unitpanel.*`, 0x699456), and `AddUnitPanelTail` (same files, the selection panel fill's tail 0x4C8281, both interfaces; `minUIStats`);
  - `AddStatPanelRow` (`statpanelrows.*`, `hooks/statpanelrows_hooks.asm`): the normal interface's stat panel row after the HP row, 0x4D76DB; `overhealHitpointBars` (`stat`), then `nurseryFactor`;
  - the type 17h command's per-unit execute head 0x7D64F7 (`hooks/nurserycmd_hooks.asm`): `nurseryFactor`'s commands travel as that command with `'NR' << 16` in `[cmd+8Ch]`; a key that needs its own command extends that hook with another magic;
  - `AddDataRef` (`datarefs.*`, `hooks/datarefs_hooks.asm`): new `{name}` texts for `formatText` gadgets, appended to the game's table by the redirected call 0x5D3229 of its registration; `minUIStats` adds its `{uhc...}`, `incomeRates` its `{uhcIncome(...)}`;
  - `AddDeathObserver` (`deathobservers.*`, the kill queue drain's call 0x493D8F of the kill handler; `detonationDeath` and `annexFacing` observe every death there; `AddDestroyObserver`, its second list, is the trigger `Destroy`'s call 0x9828E7 of the unit removal, which skips the kill queue: `annexFacing` only);
  - `AddGhostObserver` (`ghostobservers.*`, `hooks/ghostobservers_hooks.asm`): the placement ghost's update 0x96E4E7, each frame of a placement; `displayedRange` (rings on the ghost's model `[ghost+34h]`), then `annexFacing` (turns the ghost);
  - `AddGarrisonObserver` (`garrisonobservers.*`, `hooks/garrisonobs_hooks.asm`): the success tail 0x9C26E1 of the load of a unit into another, FUN_009C24B5 (all eleven callers: garrison, load, triggers, map placement); `garrisonConvert`, `nurseryFactor`'s `<NurseryFactorGarrisonUnit>`. An observer only queues: it acts after the world update;
  - `AddKillObserver` (`killobservers.*`, `hooks/killobservers_hooks.asm`: TakeDamage's cold kill path 0x4D4F37, the killing blow with the attacker unit, its player and proto; `veterancyBonus`, then `killSpawn`);
  - `AddSyscall` (`syscalls.*`, the group sites);
  - `AddResearchPayer` (`researchpay.*`: the research payment calls 0x9E67E1 and 0x9D54CF and the refund copies 0x9E68A0 and 0x9D5548; `nextResearchFree`, then `researchGrants`, claim a research with a share of its cost; `shipTechLimit` counts with a claim that never claims); `AddResearchRefundObserver` (same files: the refund calls 0x9E6167 and 0x9D56B5 of a cancelled research);
  - `AddCanResearchFilter` (`canresearch.*`, `hooks/canresearch_hooks.asm`): the head of the can-research test 0x4C6968, asked by the command panel and the research start; `shipTechLimit`, `homeCityTechsInUnits`;
  - `InstallRolloverCiv` and `RolloverHomeCityCiv` (`rolloverciv.*`, `hooks/rolloverciv_hooks.asm`): the six calls of the home city rollover builders (cards 0x9A0714, 0x9A61B7, 0x9A7A1E, card tree 0x9A23EF, home city techs 0x710FC4, 0x69C4DF) keep the home city's civ while they run; `civSpecificTechText` and `perCivEffects` (which hides another civ's `onlyciv` effect lines at 0x7100EC, the rollovers' one effect line call) read it. A key that changes a rollover by civ asks it;
  - `AddButtonCornerText` (`buttoncorners.*`, `hooks/buttoncorners_hooks.asm`): the three panels' button points 0x4625D3 (the command panel, which also passes the button's ID `[esp+2Ch]`, a tech button's tech ID | 20000000h), 0x9AE07D and 0x9B7EBF, and the button gadget's draw slot 0xB90A40 (vtable 0xB90A30 `+10h`): a short text in a button's top-left corner; `showButtonHotkeys` (train and build buttons), then `researchLimit` (research buttons). Never write that slot elsewhere;
  - `AddTechRolloverLine` (`techrollover.*`, `hooks/techrollover_hooks.asm`): the only exit 0x4C78F3 of the tech rollover builder 0x4C737C, so the command, native and trade route panels all get the lines (each panel's button overlay found by the return address); `researchGrants`' price, then `shipTechLimit`'s count;
  - `AddPanelButtonFilter` (`panelbuttons.*`, `hooks/panelbuttons_hooks.asm`): the command panel's button site 0x462317, each button with its command; `nativePreview`, then `transformChecks` (greyed buttons and their reason), then `nurseryFactor`;
  - `OnTechNode` and `AddTechTagHandler` (`techtags.*`, `hooks/techtags_hooks.asm`): the tech parser's per-`<Tech>` node loop 0x61FDB8; `dataLint` observes each node, `politicianEnablesTech` reads `<PoliticianEnablesTech>`. The stock parser drops unknown `<Tech>` children silently;
  - `AddTechFlagHandler` (`techflags.*`, `hooks/techflags_hooks.asm`): the head 0x620C2F of the tech `<Flag>` reader; `hcTargetTechs` (HCTargetEnemy, HCTargetAll), then `quickArrivalCards` (QuickArrival). A key that verifies `TechFlagHead` itself fails once another key has written it;
  - `AddCardTagHandler` (`cardtags.*`, `hooks/cardtags_hooks.asm`): the home city loader's commit of each `<card>` (the call 0x630017 of the append to `hc+204h`), with the card node; `resendableCards` reads `<resendeveryage>` there. The stock loader drops unknown card tags silently;
  - `AddPoliticianPlaceObserver` (`features.h`, in `politicianplaces.cpp`'s hook 0x81A45A of the European age-up builder): each accepted politician and the place it is about to fill; `politicianPlacesFix`'s check, then `politicianEnablesTech`;
  - the effect parse's success tail 0x6205EF and the heads of the effect apply dispatcher 0x7F7E97 and of the effect removal 0x7F8168, hooked by `perCivEffects` (`percivfx_hooks.asm`): every tech effect is made at the first and reaches or leaves each receiving player through the other two (the pass after a load too), so a key that needs one of them extends that hook;
  - `AddTakeDamageHandler` and `AddTakeDamageObserver` (`takedamage.*`, `hooks/takedamage_hooks.asm`): TakeDamage's entry 0x49B3D9; `damagePropagation` deals the hit as a handler, `damageOverTime` attaches as an observer; `TakeDamageStock` is the trampoline for damage a key deals itself;
  - `AddPreLaunchObserver`, `AddPostLaunchObserver` and `SetLaunchProjectileCountProvider` (`launchhook.*`, `hooks/launchhook_hooks.asm`): the attack step's call 0x48F88D of the launch; `numberOfShots` gives the projectile count, `multiLaunchpoint` observes each shot;
  - the attack applier's head 0x49BE95, hooked by `spreadAnyAccuracy` (`spread_hooks.asm`): every projectile hit and landing goes through it, so a key that needs that site extends that hook;
  - `d3d9hooks.*`: the IAT slot 0xB84164 of `Direct3DCreate9` and the CreateDevice / Reset / Present vtable entries. `ReplaceDirect3DCreate9` (only `rendererOption`, before any observer) swaps the D3D9 the game gets; `AddD3D9Observer` (`perfStats`, `rendererOption`, `lanAutoStart`, `editorSearch`, `techGadgets`, `editorAutosave`, `selectFattened`; 8 slots, `kMaxObservers`) watches the device. Never write the slot or those vtable entries elsewhere;
  - `AddGrannySampleObserver` (`grannyhooks.*`): the IAT slot 0xB847AC of `GrannySampleModelAnimations`, every pose the game samples (the four sample sites 0x40768B, 0x4DB727, 0xADCC34 and 0xADCE4F), seen between the sampling and the world pose; `turretArc` turns its gun bone there. Never write that slot elsewhere;
  - `AuraClaim` (`aurastacking.h`): a take that replaces the aura update asks it, as the filter 0x9D0633 does not see it: one payer per target for an aura with `<ModifyExclusive>`, with `auraStacking` on or off;
  - `AddMenuOption` (`menuoptions.*`, `hooks/menuoptions_hooks.asm`): the options menu's virtual options, the name lookup's not-found return 0x9322A1 and the out-of-range returns 0x6B794B, 0x6B7676 and 0x518B26, plus the CheckBox accessors' 0x6B77B6 and 0x518CC2 and the in-match flag test's 0xA41710; `rendererOption` owns one, `menuOptions` one per key it names (a new on/off key: one line in `kMenuSwitches`; a live one, applied at once like `displayedRange`, is always installed and asks `FollowMenuSwitch`). The choices go to `uhc-options.cfg`;
  - `AddRofFilter` (`rofreads.*`, `hooks/rofreads_hooks.asm`): the five reads of an attack's tactics ROF, 0x48A821, 0x48A99A and 0x48EA0C (after an attack that did not fire), 0x48F8B5 (after a shot) and 0x4A1189 (a cycle begins); `containedUnitsROF` and `numberOfShots` filter them, each with its gate (`SetRofGate`), and `retargetInAction` logs the shots there with `log`;
  - `AddFloatingBarQueued` and `AddFloatingBarKind` (`floatingbars.*`, `hooks/floatingbars_hooks.asm`): the HP bar queue's exit 0x45FB6C (after a unit's bar, with the Alt state in BL), the renderer's count 0x45C4B9 and its per-record end 0x45CB72; an added bar is a record with a negative player ID whose high three bytes are its kind (`overhealHitpointBars` segment 804F56xxh, `inventoryBars` 80494Exxh);
  - `AddAutoGatherRateFilter` (`autogatherrate.*`): the head of the AutoGather rate getter 0x49EBE4, which the AutoGather update and both unit panels read; `autoGatherScaleByContained`, then `nurseryFactor`, each multiply the rate. With no filter that applies, the stock getter runs unchanged;
  - `AddTrainEnqueueObserver`, `AddTrainEntryCancelObserver`, `AddTrainActionCancelObserver` and `AddTrainPointsFilter` (`trainqueue.*`, `hooks/trainqueue_hooks.asm`): the Train enqueue's tail 0x9EB2F6, the head of the one-entry cancel 0x9EB363 and the refund of a whole Train action 0x9EB56B; `liveBuildingWorkRate`'s refresh of a Train action's points asks the filters; `roundRobinTrain`, then `increasingTrainBlocks`. The block count lookup 0x8D175D is hooked at its head by `increasingTrainBlocks`: a key that needs it extends that hook;
  - `floatingtext.*`, `modifiers.h` (the read-only walk over a unit's modifiers), `unitmodels.*` (a model hung on a unit), `unittypes.*` (extra abstract types);
  - `uigadgets.*` (no hook): the gadget calls for a key that reads the interface (a gadget by handle and type mask 0x40423C, a child by name 0x433812, a `textField`'s typed text, `[[field+160h]+170h]`); `editorSearch`, `politicianEnablesTech` and `techGadgets` use it, a new UI key should too (older keys still declare their own). `editorSearch` owns the editor's list adds 0x7F537D (Objects palette), 0x9991D0 and 0x999547 (Forbidden Units/Techs), the trigger type list's sets 0x8258A0 and the trigger parameter lists' calls 0x8289D5, 0x828A27, 0x828A4E: a key that filters those lists extends its hooks;
  - `CountIncome` (`income.h`): `incomeRates` counts the game's income at the add 0x49A98A (it writes its head); a key that pays a player through that add from the DLL calls `CountIncome` after it, with the same player, resource and amount (`unitResourceAuras`, `resourceBounty` / `killBountyTechs`, `pillageGold`);
  - `InstallDanceGates` and `AddDanceCivs` (`features.h`, `features/dance.cpp`): the four fire pit dance gates (train rate, XP trickle, gather rate, regeneration); `danceBonusCivs` installs them, `nativeCivs` adds its civs (and installs them when that key is off). `AddFirstTcShipmentPoint` (`features/shipments.cpp`): puts FirstTC in `hcShipmentPointFallback`'s list, for `firstTC`;
  - `savedmarkers.h`: a key's state that must survive a saved game, as a marker modifier on the unit; its header lists the stat IDs taken (60h to 6Ah): a new key picks a free one and adds it there;
  - `unitinfo.h` (no hook): what other keys know about a unit, read-only, as text for `minUIStats`; a key whose state that panel shows adds its function there;
  - `OnUnknownModifyType` (`modifytypes.*`) and `OnUnknownTechSubtype` (`techsubtypes.*`): a name nothing knows, while the data loads; `dataLint` observes them.
- **Order in `kFeatures` matters:** `customAbstractTypes` first, `customSyscalls` last; `noTrainNearEnemyTC` after `liveBuildingWorkRate`; `buildingWorkRateAuras` last of the WoL keys (the two share `g_uhcBwrTrainGetter`); `civFirstTC` after `startingTC` (they share the hook at 0x506B3B; `firstTC` is read by both) and after `hcShipmentPointFallback` (`firstTC` adds FirstTC to its list); `resourceGatherAuras` after `showGatherRate`; `resourceDebt` after both (it writes inside what they verify); `overhealSources` and `overhealDecay` after `overhealHitpointBars`; `decimalPopulation` after `basePop`/`extraPop`; `spreadAnyAccuracy` after `damageOverTime`; `cantBeSlowed` after `damageOverTime` and `snareOnlyHitUnit`, which verify its site; `snareValues` after `cantBeSlowed` (its hook continues at 0x4DD207); `detonationDeath` after `overhealDecay` (it extends the add-HP hook that `overhealSources` verifies raw); `annexFacing` after `detonationDeath` (their death observers run in that order); `killSpawn` after `veterancyBonus` (their kill observers run in that order); `linkedResource` after `resourceDebt` (it writes the heads that `unitResourceAuras` and `transformInventory` verify); `orPrereqsQty` after `techPrereqRecheck` (it writes the evaluator head that key verifies); `researchGrants` after `nextResearchFree` (their claims on the shared research payment are asked in that order); `shipTechLimit` after `researchGrants` (its rollover line follows the price). `numberOfShots` after `containedUnitsROF` (its ROF filter runs on that key's result); `multiLaunchpoint` after `numberOfShots` (it reads that key's projectile count on the shared launch hook); `inventoryBars` after `overhealHitpointBars` (their observers of the shared bar queue run in that order). `nurseryFactor` after `overhealHitpointBars` (their rows of the shared stat panel hook, `statpanelrows.*`, in that order). `minUIStats` after `showGatherRate` and the overheal keys (it mirrors the stat panel rows they add). `menuOptions` is not in `kFeatures`: `ApplyFeatures` runs it before the first key, since it edits the cfg the keys see. `rendererOption` before `perfStats` (it replaces the `Direct3DCreate9` that perfStats then observes, `d3d9hooks.*`). `dataLint` after the keys that verify what it writes, and a new tag a key reads goes in its `kKnownTags`. Hook the callee where `maintainWaitForPop` verifies the call 0x6AB264. `politicianEnablesTech` after `politicianPlacesFix` (it observes that key's hook). `perCivEffects` after `techRenameEffect` (that key verifies the effect parse 0x6205C7..0x6205F3, whose tail this one writes). `retargetInAction` after `numberOfShots` (it asks that key whether a burst has shots left). `nativeCivs` after `danceBonusCivs` (it adds its civs to the dance gates that key installs). `farmingRadius` after `enableFarmAnim` (its indices count that key's entries). `incomeRates` after `resourceDebt`, `linkedResource`, `unitResourceAuras` and `pillageGold` (they verify the add 0x49A98A whose head it writes). `multiplierDecimals` and `attackTypeIcons` before `minUIStats` (it mirrors the attack rows they write). `lanAutoStart`, `editorSearch` and `techGadgets` after `rendererOption` (they observe the Present of whichever `Direct3DCreate9` the game gets). `dataLint` before the plugins (a plugin may read its log). `nurseryFactor` after `autoGatherScaleByContained` (their filters of the shared AutoGather rate getter run in that order). `betterfreedynamicunit` after `shipmentCounts`: it writes at 0x8D8C88, inside the bytes 0x8D8C62..0x8D8D23 that `shipmentCounts` verifies, so the other order makes `shipmentCounts` FAIL. `garrisonConvert` after `nurseryFactor` (their garrison observers run in that order). `cardAge` after `ageFiveShipments` (it shares that key's panel hooks and reads whether it is on).
- `docs/`:
  - `modding-guide.md`: for WoL's modders, private; a new key gets a row in its theme's table in section 5 and its section there, which starts with one line in italics saying in plain words what it does (`guide_dates.py` refuses a section without it);
  - `bug-fixes.md`: the same, private, for the keys that fix a bug of the game or of WoL's data and the performance keys; the guide's "Latest changes" lists both;
  - `porting-to-another-dll.md` and `porting-code/*.md` (generated): adding the features to WoL's DLL;
  - `how-it-works.md`: the internals of each feature, exported;
  - `developer-guide.md`: build, test beds, adding a feature, RE workflow;
  - `uhc-address-map.md`, `engine-symbols.md`, `binaries.md`: sites, names and hashes, with a status per row;
  - `wol-migration.md`, `wol-requests.md`, `wol-uhc-map.md`: WoL's progress, requests and DLL; pick the next item in the first two;
  - `de-parity.md`, `de-architecture.md`: how DE does it. Read-only install, no DE code or data in the repo or the DLL;
  - `performance.md`: what limits CPU and GPU use, the A/B measurements, the benchmark harness;
  - `observer-mode.md`: the observer mode in legacy, WoL's DLL and DE (notes, 2026-11-06);
  - `unit-panel-catalog.md`: what the minimized UI could show (request #67, `minUIStats`);
  - `wol-campaign.md`, `wol-maps.md`: WoL's campaign diagnosis and its random map crash hunt;
  - `improvement-ideas.md`: working notes of 2026-11-02 on improving the keys of then, not revisited;
  - `design-20261120.md`: the design notes for WoL requests #70 to #73.
- `wol-fixes/` (not exported): WoL's optional packs (each a `README.txt`, an `apply_fix.py`, a `pack.json` and its files), the final checks and the replies to its team. The pack contract is in `wol-fixes/README.md`: `pack.json` (title, the files it ships and their hashes, its options as a form, the cfg keys it needs, its dependencies), `--no-cfg` (the script writes, backs up and restores no cfg; Engine Ext Manager writes the keys), and a `-text` line in `.gitattributes` per pack folder.
- `tools/modder-tool/` (not exported): Engine Ext Manager, the modders' program (Python + tkinter, an exe built with PyInstaller from its own `.venv`): installs our `dinput8.dll`, writes the options in a managed block of `engine-ext.cfg`, applies the packs, and undoes all of it with "Restore everything". It finds the release with one GitHub API call (the DLL zip checked against the asset's digest) and takes the packs and the catalog from the repository at the release's tag (raw.githubusercontent.com), each file checked against `tools/modder-tool/packs-index.json` and the pack's `pack.json` `"hashes"`. `make_catalog.py` writes the catalog (from `examples/Startup/uhc.cfg`), the hashes and the index; `check.py` keeps them in step. A release has three assets: the DLL zip, the exe and the offline zip (`tools/package_offline.py`). Usage in its `README.md`.
- **Every key and every pack must work in the Engine Ext Manager:** a key must work when ticked: everything we ship that it needs is set up by the program (the `NEEDS` map in `tools/modder-tool/make_catalog.py`; check.py fails otherwise); a new key is documented in `examples/Startup/uhc.cfg` (the tool's catalog comes from it); a new pack in `wol-fixes/` needs a `pack.json`, `--no-cfg` and its `-text` line in `.gitattributes`. After a change to a key's documentation or a pack's files, run `python -I tools/modder-tool/make_catalog.py` (catalog, pack hashes, index). A key joins the Recommended preset only with the user's approval, and only if it does not change the simulation.
- `examples/Startup/uhc.cfg`: every implemented key, commented; the release template is generated from it. The dev keys `perfStats`, `perfAutoExec`, `perfExecFile` and `perfFileLog` are not in it: they are documented in `docs/performance.md`, "Benchmark harness" (other docs only mention them in passing).
- `README.md`: short. Key status lives in the modding guide and `docs/bug-fixes.md`.
- `AGENTS.md`: a copy of this file, for other agents; keep the two the same.
- `tools/`: usage in `tools/README.md`.
- `reference/AoE3UnHardcoded/` (gitignored): the original. **It has no license:** read it for addresses and behavior, never copy its code. Zydis (MIT) is the only clearly reusable dependency.
- `rea/` (gitignored): snapshots and evidence, named `<target>-<sha8>`.
- **Version:** only in `project(UHC VERSION x.y.z)` in `CMakeLists.txt`. `python -I tools/package_release.py` builds `dist/UHC-x.y.z.zip`; the user uploads it (`docs/developer-guide.md`, section 7). A new key also goes in the key list of `README.txt` inside that script.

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

**Rule:** any work on art (models `.gr2`, textures `.ddt`, anim files, `.dmg`, impact effects, icons, new buildings or units) goes through the sibling repo `C:\Users\Jeison\Documents\GitHub\aoe3-blender-tools` (read its CLAUDE.md): use its Granny, DDT and anim code and its tools, and add a missing tool there rather than here. When a bug lives in a mod's art, fix the file with such a tool as well as, or instead of, a DLL key. That repo is public: naming mods or teams there is fine, but no mod files or survey reports in it.

## REA

Setup (2026-11-30): REA 7.0.0, Ghidra 12.2 at `C:\Tools\ghidra_12.2_PUBLIC`, JDK 25 at `C:\Tools\jdk-25.0.5.1+2`. Neither is on PATH. REA 7.0.0 accepts only Ghidra 12.2 or a newer 12.x. Ghidra 12.1.4 and JDK 21 stay in `C:\Tools` for a rollback. The env lives in `~/.claude.json` under `mcpServers.rea`; if `binary_session` shows Ghidra unavailable, check that block first.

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
