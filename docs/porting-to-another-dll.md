# Porting the features to WoL's DLL

How to add these features to Wars of Liberty's own `uhc.dll`, with their code. WoL's DLL has features
this project does not have yet, so WoL keeps its DLL and takes the code of the features it wants. For
what each feature does in WoL (the `wol.cfg` line, the data, the log, the videos), see the
[modding guide](modding-guide.md#5-feature-reference). For the engine internals, see
[how-it-works.md](how-it-works.md).

This page covers every key the modding guide marks **new**, 110 keys in all:

| Theme | Keys | Code |
|---|---|---|
| Game files | `bufferedFileReads`, `fastVertexFill`, `fastLastInLine`, `rendererOption`, `xsErrorLog` | [game-files](porting-code/game-files.md) |
| Population | `decimalPopulation` | [population](porting-code/population.md) |
| Data and scripting | `dataLint`, `customHotkeyContexts`, `techRenameEffect` | [data](porting-code/data.md) |
| Civs | `danceBonusCivs`, `startingTC`, `civFirstTC`, `scenarioCivs`, `ageUpBuildings`, `politicianPlacesFix`, `politicianEnablesTech` | [civs](porting-code/civs.md) |
| Healing and hit points | `healNonIdle`, `smartHealTargets`, `overhealHitpointBars`, `overhealSources`, `overhealDecay`, `healHitpointBars` | [healing](porting-code/healing.md) |
| Combat | `dodgeAnyUnit`, `dodgeChance`, `dodgeSoundSet`, `criticalSoundSet`, `damageOverTime`, `shieldAuras`, `spreadAnyAccuracy`, `containedUnitsROF`, `accuracyTechs`, `veterancyBonus`, `pillageGold`, `broadsideMuzzleLimit`, `snareOnlyHitUnit`, `cantBeSlowed`, `snareValues`, `stealthTargeting`, `directionalAttack`, `killBountyTechs`, `resourceBounty`, `teamKillBounty`, `auraStacking`, `detonationDeath`, `impactBoneFix`, `customImpactTypes`, `numberOfShots`, `retargetInAction`, `handReachCharge`, `handChargeRetarget`, `attackOrderApproach`, `powerShots`, `turretArc`, `desperateFight`, `lowHitpointHeal`, `passiveAbilities`, `attackTargetLock` | [combat](porting-code/combat.md), `movingAttack` |
| Gathering | `showGatherRate`, `displayedRange`, `workRateByAbstractType`, `autoGatherScaleByContained`, `cratePriority`, `unitResourceAuras`, `linkedResource`, `resourceGatherAuras`, `resourceDebt`, `autoGatherFrom`, `buildingGather`, `gatherBoth`, `herdWalkAwayFix`, `faithResource` | [gathering](porting-code/gathering.md) |
| Buildings and training | `liveBuildingWorkRate`, `buildingWorkRateAuras`, `costEscalationTechs`, `randomCost`, `unitTypeTechs`, `trainBatchSize`, `maintainWaitForPop`, `noTrainNearEnemyTC`, `lifespanAfterConstruction`, `gaiaSocketsOnly`, `hcShipmentPointFallback`, `sharedBuildLimit`, `ifTechObtainableOverLimit`, `doNotQueue`, `inventoryByHitpoints`, `researchOnTheMove`, `nextResearchFree`, `researchGrants`, `shipTechLimit`, `homeCityTechsInUnits`, `annexFacing`, `customWalls` | [buildings](porting-code/buildings.md) |
| Techs and transforms | `techPrereqRecheck`, `transformUpdatesLOS`, `transformInventory`, `transformSpan`, `hcTargetTechs`, `perCivEffects`, `resendableCards`, `quickArrivalCards` | [techs](porting-code/techs.md) |
| Interface | `abilitySlots`, `wonderPanelSkipAuras`, `nativePreview`, `noCorpseDopples`, `steadyHitpointBars`, `inventoryBars`, `minUIStats`, `playerIcon`, `cardCountBadges`, `sliderArt`, `wheelScrollsText`, `matchPortraitFix`, `randomMapPick`, `randomCivLobby` (with `civlessPlayerGuard`), `autoScout` | [interface](porting-code/interface.md) |
| What they all use | the site table, patching, the log, shared hooks | [helpers](porting-code/helpers.md) |

The code pages are the code itself, C++ and MASM, generated from `src/` with `tools/porting_code.py`, so
they cannot drift from what ran in the videos. They are separate pages because GitHub stops showing a
Markdown file of about 512 KB. The code is under the [MIT license](../LICENSE): copy it into WoL's DLL,
keeping the license notice.

**What has not been done:** none of this has been built inside WoL's DLL. We only have its binary, not
its source, so what this page says about `remod` and `IUHCConfig` comes from reading the binary. Every
feature ran on WoL's exe and data with this project's DLL in place of WoL's
([section 7](#7-what-is-not-verified)). Next to WoL's own code, they run from a separate `dinput8.dll`
([section 8](#8-beside-wols-dll-without-porting)), with no port.

Contents:
1. [Check that you can use the sites](#1-check-that-you-can-use-the-sites)
2. [What to copy](#2-what-to-copy)
3. [Building the hooks in WoL's DLL](#3-building-the-hooks-in-wols-dll)
4. [Each feature's contract](#4-each-features-contract)
5. [Integration rules](#5-integration-rules)
6. [Data and testing](#6-data-and-testing)
7. [What is not verified](#7-what-is-not-verified)
8. [Beside WoL's DLL, without porting](#8-beside-wols-dll-without-porting)

## 1. Check that you can use the sites

All addresses are virtual addresses in WoL's `age3y.exe` (`0a277f14…`), which are the same as in the
stock Steam exe (`b1a1dab7…`): WoL's exe is the stock exe plus the loader, LAA and four string patches
([binaries.md](binaries.md#extra-patches-in-the-wars-of-liberty-exe)), and none of those patches falls
inside the ranges below.

**The ranges.** Each hook writes a 5-byte `jmp` (NOP-padded where it covers more), the rel32 of a
`call`, or a single constant, and relies on stock code around it: the instructions it
re-executes, the code it jumps back to, and the stock code its C++ side mirrors or calls (for
example the search block of `hcShipmentPointFallback`, or the population test of
`maintainWaitForPop`). Rows with "—" in the Written column are such verify-only ranges.
**Nothing else may patch these ranges**, neither WoL's DLL nor any other tool, unless the section below
says so:

| Site | VA | Length | Written | Stock bytes at the written VA | Role |
|---|---|---|---|---|---|
| `GatherFallbackExit` | `0x669E2E` | 10 B | 5 B at `0x669E2E` | `5D 5F 5E 33 C0` (`pop ebp; pop edi; pop esi; xor eax,eax`) | "nothing found" exit of FUN_004C6B9E; hcShipmentPointFallback hook |
| `GatherFallbackStore` | `0x4C6CB2` | 12 B | — | — | store-and-return path the hook jumps to |
| `GatherFallbackBlock` | `0x6698B4` | `0x20` B | — | — | stock FortFrontier search block, up to its proto ID load; the hook repeats its logic, so it must be unchanged |
| `GatherFallbackBlockTail` | `0x6698DA` | `0x8A` B | — | — | the rest of that block, after the 6-byte proto ID load at `0x6698D4`, which is not checked: the hook loads its own IDs, and another DLL may rewrite that load |
| `GatherPointValid` | `0x85302C` | `0x38` B | — | — | stock stored-point check, `bool thiscall(hc, unit)`, `ret 4`; the FirstTC helper calls it |
| `HealIdleCheck` | `0x9E0C79` | `0x2C` B | 5 B at `0x9E0C79` | `8B 4F 58 85 C9` (`mov ecx,[edi+58h]; test ecx,ecx`) | busy test of each heal tick (FUN_009E0B53) |
| `HealAutoSearchIdle` | `0x9CD9C0` | `0x15` B | 5 B at `0x9CD9C7` | `E8 DB 17 A8 FF` (`call 44F1A7h`) | idle test of the automatic heal search (FUN_009CD865) |
| `SmartHealRange` | `0x9CDA21` | `0x1E` B | 5 B at `0x9CDA36` | `E8 F2 F4 E2 FF` (`call 7FCF2Dh`) | the heal search's range test; smartHealTargets |
| `SmartHealLoopEnd` | `0x9CDA3F` | `0x40` B | 5 B at `0x9CDA58` | `5E 5B 5F 32 C0` (`pop esi; pop ebx; pop edi; xor al,al`) | the search's loop step, no-target exit and accept path; smartHealTargets |
| `SmartHealLoop` | `0x9CD923` | `0x5F` B | — | — | the search's loop head (verified only); smartHealTargets |
| `AbstractTypesEnd` | `0x51BA2F` | 9 B | 5 B at `0x51BA31` | `5F 5E B0 01 5B` (`pop edi; pop esi; mov al,1; pop ebx`) | epilogue of the abstract unit type registration (FUN_0051A5DC) |
| `DotProtoActionTag` | `0x5FA10F` | `0x1B` B | 8 B at `0x5FA11E` | `85 C0 0F 84 C7 33 00 00` (`test eax,eax; je 5FD4EDh`) | unknown-tag fall-through of the action parser FUN_005F98A0; the shared action tag hook (`actiontags.cpp`: damageOverTime, spreadAnyAccuracy) |
| `DotProtoActionCall` | `0x5FA20E` | 5 B | — | — | the `<ProtoAction>` handler's `call 5F98A0h`; the tag hook checks its return address 0x5FA213 |
| `TacticsActionCall` | `0x5FA60A` | `0x19` B | — | — | a tactics `<action>`'s parse in FUN_005FA5B3, up to its `call 5F98A0h`; the tag hook checks its return address 0x5FA623 |
| `SpreadHitRoll` | `0x499890` | `0x17` B | 9 B at `0x499890` | `83 FB 02 0F 84 E2 56 03 00` (`cmp ebx,2; je 4CEF7Bh`) | the projectile launch after the precalculated roll; spreadAnyAccuracy hit hook (continuation 0x499899 `mov [esi+20h],ebx` and the reloads after it) |
| `SpreadMissStub` | `0x4CEF7B` | `0x11` B | 7 B at `0x4CEF7B` | `8D 44 24 28 50 8B CE` (`lea eax,[esp+28h]; push eax; mov ecx,esi`) | the miss stub (`call 4CEF8Ch; jmp 499899h`); spreadAnyAccuracy miss hook |
| `SpreadRadius` | `0x4CF00B` | `0x2C` B | 27 B at `0x4CF00B` | `D8 0D EC 0A BA 00 D9 54 24 0C D8 1D F8 0A BA 00 DF E0 F6 C4 41 0F 84 BD 3C 01 00` (`fmul [0BA0AECh]; fst [esp+0Ch]; fcomp [0BA0AF8h]; fnstsw ax; test ah,41h; je 4E2CE3h`) | the radius of the miss offset FUN_004CEF8C; spreadAnyAccuracy radius hook (continuation 0x4CF026, the `r > 1e-6` test) |
| `SpreadDraws` | `0x4CF037` | `0x40` B | — | — | the offset's two random draws, which the radius hook leaves to the stock code |
| `SpreadPrecalcGate` | `0x4997AE` | 8 B | 8 B at `0x4997AE` | `84 C0 0F 84 F1 00 00 00` (`test al,al; je 4998A7h`) | the launch's test of the cfg var `ballisticPrecalcHits`; spreadAnyAccuracy precalc hook (continuations `0x4997B6`, `0x4998A7`) |
| `SpreadGroundStore` | `0x4C4DEC` | 12 B | 7 B at `0x4C4DEC` | `C7 46 20 03 00 00 00` (`mov dword [esi+20h],3`) | where a `TargetGround` shot leaves its lead, up to the `jmp 4998A7h` after it; spreadAnyAccuracy ground hook (continues at that `jmp`, `0x4C4DF3`) |
| `SpreadInstantMode` | `0x4A9455` | 12 B | 7 B at `0x4A9455` | `C7 46 20 01 00 00 00` (`mov dword [esi+20h],1`) | the `InstantBallistics` branch of the launch, up to the `jmp 4998A0h` after it; spreadAnyAccuracy instant hook (continues at `0x4998A0`) |
| `SpreadApplierHead` | `0x49BE95` | 12 B | 6 B at `0x49BE95` | `81 EC D8 01 00 00` (`sub esp,1D8h`) | head of the attack applier FUN_0049BE95, which every projectile hit and landing calls; spreadAnyAccuracy applier hook (continues at `0x49BE9B`), a shared hook |
| `SpreadInstantLaunch`, `SpreadInstantArrival` | `0x4A958F`, `0x49C151` | `0x16`, `0x28` B | — | — | the instant launch that copies the impact point to `[projectile+70h]`, and the instant arrival's call of the applier |
| `DotTakeDamageEntry` | `0x49B3D9` | 14 B | 6 B at `0x49B3D9` | `81 EC 8C 00 00 00` (`sub esp,8Ch`) | entry of TakeDamage FUN_0049B3D9; damageOverTime hit hook |
| `DotWorldUpdateEntry` | `0x481A57` | 8 B | 5 B at `0x481A57` | `83 EC 0C 53 55` (`sub esp,0Ch; push ebx; push ebp`) | entry of the world update FUN_00481A57; the shared tick wrapper (`worldtick.cpp`: damageOverTime, overhealDecay) |
| `HpSetter` | `0x4820A1` | `0x22` B | — | — | the HP setter overhealDecay calls (verified only) |
| `DodgeProtoCheck` | `0x49ACE5` | 12 B | 6 B at `0x49ACE5` | `8B 46 5C 8B 40 04` (`mov eax,[esi+5Ch]; mov eax,[eax+4]`) | proto test of the dodge FUN_0049ACAA; dodgeAnyUnit hook |
| `DodgeTechCheck` | `0x6A249C` | 10 B | — | — | the stock dodge path the hook enters (`push "ypDodge"; call 600BE1h`) |
| `DodgeCall` | `0x49B023` | 7 B | 5 B at `0x49B023`, only with `log` | `E8 82 FC FF FF` (`call 49ACAAh`) | the damage function's call to the dodge; dodgeAnyUnit log wrapper |
| `DodgeTest`, `DodgeRollPath`, `DodgeCaller` | `0x49ACAA`, `0x6A249C`, `0x49AF98` | `0x6E`, `0x1B5`, `0x92` B | — | — | the dodge test's frame and exits, its roll path and feedback, the caller's EDI = damage info; dodgeChance (verified only) |
| `SyncRandom`, `TechActive`, `TechByName`, `DamageTypeLoad` | `0x407CE7`, `0x94AF27`, `0x600BE1`, `0x52D454` | `0x40`, `0x33`, `0x10`, `0x51` B | — | — | the synced RNG, the tech test, tech by name and the damage type list loader; dodgeChance (verified only) |
| `DodgeSound` | `0x6A2628` | 8 B | 5 B at `0x6A2628` | `68 E0 74 BD 00` (`push "PowerEvade"`) | the dodge's sound set; dodgeSoundSet hook |
| `CriticalSound` | `0x6A2A9A` | 8 B | 5 B at `0x6A2A9A` | `68 18 75 BD 00` (`push "PowerCriticalStrike"`) | the critical hit's sound set; criticalSoundSet hook |
| `SingleInstanceSemaphore` | `0x55A185` | 6 B | — (the IAT slot `0xB843F0` instead) | `FF 15 F0 43 B8 00` (`call [CreateSemaphoreW]`) | the single-instance check; multipleInstances knows this call by its return address `0x55A18B` |
| `LanConsoleExecute` | `0x433D0D` | 7 B | — (verified only) | `56 8B F1 80 7E 69 00` | the console command runner, `thiscall(console = [0xC672E4], command, source)`, ret 8; lanAutoStart runs `doMPSetup(false)` through it |
| `LanDoMpSetupLan` | `0x6F0C09` | `0x24` B | — (verified only) | `6A 36 E8 CD B2 D5 FF 85 C0 74 19 C7 …` | `doMPSetup(false)`: the SkirmHomeCity screen (36h) next screen `[+3Ch]` = 2Eh, then a switch to 36h; lanAutoStart |
| `LanScreenLookup` | `0x44BEDD` | `0x21` B | — (verified only) | `8B 51 08 53 55 56 33 F6 33 C0 85 D2 …` | the screen lookup FUN_0044BEDD: count `[+8]`, array `[+4]`, ID `[+0Ch]`, which lanAutoStart walks itself; lanAutoStart |
| `LanLoginDescriptorHandle` | `0x8BCEB5` | 9 B | — (verified only) | `8B 47 04 3B 05 E8 72 C6 00` | a screen descriptor holds its screen handle at `[+4]`; lanAutoStart |
| `LanScreenResolve` | `0x40439A` | `0x1C` B | — (verified only) | `A1 44 62 C6 00 8B 54 24 04 8B 48 64 …` | `screen* cdecl(handle)`, the screen of a descriptor handle; lanAutoStart |
| `LanLoginScreenInit` | `0xB957D0` | 4 B | — (verified only) | `08 D4 8B 00` | MPLoginScreen's vtable `0xB95788`, slot 18 = its init `0x8BD408`; lanAutoStart |
| `LanLoginScreenBrowser` | `0x8BD4DF` | 3 B | — (verified only) | `89 5E 54` | the init stores the MPLanBrowserDialog handle at `[screen+54h]`; lanAutoStart |
| `LanGadgetLookup` | `0x40423C` | `0x0A` B | — (verified only) | `8B 54 24 04 3B 15 C0 72 C6 00` | `gadget* thiscall(manager = [[0xC66244]+44h], handle, type)`, ret 8; lanAutoStart |
| `LanGadgetShownFlag` | `0x447BBF` | 8 B | — (verified only) | `8A 87 A4 00 00 00 A8 01` | a gadget is shown when bit 0 of `[+0A4h]` is set; lanAutoStart |
| `LanBrowserHostGadget` | `0x8BB0E7` | 6 B | — (verified only) | `89 86 74 01 00 00` | MPLanBrowserDialog's Host button at `[dlg+174h]`; lanAutoStart |
| `LanBrowserIpGadget` | `0x8BB138` | 6 B | — (verified only) | `89 86 7C 01 00 00` | its Direct IP edit box at `[dlg+17Ch]`; lanAutoStart |
| `LanBrowserSession` | `0x8BBAB3` | 6 B | — (verified only) | `89 86 AC 01 00 00` | its activation creates the LAN browser `[dlg+1ACh]`; lanAutoStart |
| `LanBrowserSetText` | `0x8BBB06` | `0x0F` B | — (verified only) | `8D 86 44 01 00 00 50 8B CF FF 92 80 …` | a gadget's set-text slot, vtable `+80h`, given a string; lanAutoStart |
| `LanBrowserClickHost` | `0x8BC555` | 5 B | — (verified only) | `6A 00 8B CF E8` | the click switch's Host case: `push 0; mov ecx,edi; call`; the call's rel32 at `0x8BC55A` is left out because another DLL may point it at its own wrapper (WoL's does), and the key calls whatever it targets; lanAutoStart |
| `LanBrowserClickHostNext` | `0x8BC55E` | 2 B | — (verified only) | `EB 1D` | the jmp after that call; lanAutoStart |
| `LanBrowserClickJoinIp` | `0x8BC569` | 7 B | — (verified only) | `8B CF E8 A0 F1 FF FF` | the click switch calls `0x8BB710(dlg)` for Join IP; lanAutoStart |
| `LanBrowserHost` | `0x8BBD88` | `0x16` B | — (verified only) | `81 EC 84 06 00 00 A1 28 62 C6 00 53 …` | Host: `thiscall(dlg, 0)`, ret 4; lanAutoStart |
| `LanBrowserJoinIp` | `0x8BB710` | `0x11` B | — (verified only) | `53 56 8B F1 57 8B BE 7C 01 00 00 57 …` | Join IP: `thiscall(dlg)`, reads the Direct IP box; lanAutoStart |
| `LanBrowserRulesGadget` | `0x8BB1A4` | 6 B | — (verified only) | `89 96 90 01 00 00` | MPLanBrowserDialog's Game Rules dropdown at `[dlg+190h]`; lanAutoStart |
| `LanBrowserNameGadget` | `0x8BB096` | 6 B | — (verified only) | `89 86 64 01 00 00` | the init stores the game name box at `[dlg+164h]`; with the boxes and dropdowns it recognises the dialog when another DLL replaced its vtable; lanAutoStart |
| `LanBrowserModeGadget` | `0x8BB0B1` | 6 B | — (verified only) | `89 96 68 01 00 00` | the init stores the Game Type dropdown at `[dlg+168h]`; as above; lanAutoStart |
| `LanDropdownSelect` | `0x5C36AE` | `0x0A` B | — (verified only) | `53 8B D9 57 8B BB 64 01 00 00` | a dropdown's select, `thiscall(index, 0)`, ret 8; lanAutoStart |
| `LanBrowserRulesFill` | `0x8BA863` | `0x0B` B | — (verified only) | `6A 00 6A 00 8B CE E8 40 8E D0 FF` | the rules fill selects its first entry with it; lanAutoStart |
| `LanDropdownCurrent` | `0xAC0D1B` | `0x0D` B | — (verified only) | `57 8B B9 64 01 00 00 3B 3D C0 72 C6 …` | a dropdown's current index, `thiscall()`; lanAutoStart |
| `LanGameClock` | `0x402DFF` | `0x0D` B | — (verified only) | `80 3D C8 72 C6 00 00 0F 85 95 A0 2B …` | the game clock, `cdecl()`; lanAutoStart |
| `LanBrowserJoinRequest` | `0x8BB749` | `0x0E` B | — (verified only) | `85 C0 89 86 B0 01 00 00 76 1E 6A 00 …` | Join IP stores the wait in `[dlg+1B0h]` (0 = refused at once); lanAutoStart |
| `LanBrowserJoinStart` | `0x8BB762` | 6 B | — (verified only) | `89 86 B4 01 00 00` | and the clock at the press in `[dlg+1B4h]`; lanAutoStart |
| `LanBrowserCountdown` | `0x8BA87A` | `0x11` B | — (verified only) | `E8 80 85 B4 FF 8B 8E B4 01 00 00 03 …` | the countdown shows their sum minus the clock; lanAutoStart |
| `BuildingWorkRateGetter` | `0x9BFE33` | `0x15` B | 5 B at `0x9BFE33` | `8B 41 68 85 C0` (`mov eax,[ecx+68h]; test eax,eax`) | the BuildingWorkRate getter, including the tail `0x9BFE3E` the hook continues at; liveBuildingWorkRate |
| `WorkRateTrainCall` | `0x9EA410` | `0x14` B | 8 B at `0x9EA410` (`jmp` + 3 NOP), noTrainNearEnemyTC only | `8B 4E 10 E8 1B 5A FD FF` (`mov ecx,[esi+10h]; call 9BFE33h`) | the Train update's getter call (FUN_009EA28B), up to its first write of EAX; liveBuildingWorkRate verifies it, noTrainNearEnemyTC hooks it (continuation `0x9EA418`) |
| `BwrTrainCall` | `0x9EA410` | 8 B | 5 B at `0x9EA413` (a `call` to the wrapper), buildingWorkRateAuras, only while all 8 bytes are stock | `E8 1B 5A FD FF` (`call 9BFE33h`) | the same call, checked on its own: with noTrainNearEnemyTC on, buildingWorkRateAuras leaves it to that key's hook |
| `WorkRateResearchCall`, `WorkRateCommandResearchCall`, `WorkRateMaintainCall` | `0x9E65F4`, `0x9D58D1`, `0x6AB23C` | `0x0D`, `0x0D`, `0x14` B | 5 B each at `0x9E65F7`, `0x9D58D4`, `0x6AB23F` (a `call` to the wrapper), buildingWorkRateAuras only | `E8 37 98 FD FF`, `E8 5A A5 FE FF`, `E8 EF 4B 31 00` (`call 9BFE33h`) | the getter's other three callers, each up to its first write of EAX (the hooks return another EAX); liveBuildingWorkRate verifies them |
| `TrainFrac`, `MaintainFrac` | `0x9EA1FA`, `0x9E27E4` | `0x45` B each | 9 B at each (`jmp` + 4 NOP) | `D9 41 64 D8 1D 5C 75 C3 00` (`fld [ecx+64h]; fcomp [0C3755Ch]`), `D9 41 6C D8 1D 68 74 C3 00` (`fld [ecx+6Ch]; fcomp [0C37468h]`) | the Train and Maintain fraction functions, `void thiscall(action)`, one caller each (0x9EA4B3, 0x6AB264); liveBuildingWorkRate TrainPoints hooks (continuations `0x9EA203`, `0x9E27ED`) |
| `TrainPointsProto`, `TrainPointsSet`, `MaintainPointsProto`, `MaintainPointsSet` | `0x9EAC3D`, `0x9EB19F`, `0x9E28BD`, `0x9E2A05` | `0x29`, `0x43`, `0x11`, `0x3D` B | — | — | the stock rule the TrainPoints refresh repeats (the player's proto by 0x45311B, flag 9Eh by 0x44D063, the base proto by 0x45316E, `+6Ch`, × count for Maintain); liveBuildingWorkRate |
| `TechPrereqDirtyCheck` | `0x491A18` | 10 B | 10 B at `0x491A18` (`jmp` + 5 NOP) | `80 7F 10 00 0F 85 B2 7C 07 00` (`cmp byte [edi+10h],0; jne 5096D4h`) | dirty test of a player's tech tree (FUN_004919CE); techPrereqRecheck |
| `TechPrereqNoPass`, `TechPrereqPassEntry`, `TechPrereqPassLoop`, `TechPrereqEntryUpdate`, `TechPrereqListEval`, `TechPrereqListLoop`, `TypeCountCtor`, `PrereqBaseCtor`, `TypeCountEval`, `TechTemplateFallback`, `TechTemplateLoop`, `TechNameById`, `TechStatusUpdateCall`, `WorldStepCount` | `0x491A22`, `0x5096D4`, `0x5095A1`, `0x5094EB`, `0x5094B4`, `0x50946A`, `0x8EE860`, `0x6201AA`, `0x8EE8E7`, `0x48050F`, `0x61FE63`, `0x5C400B`, `0x481D3D`, `0x481A87` | 10, 9, `0x77`, `0x51`, `0x24`, `0x4A`, `0x10`, `0x16`, `0x34`, `0x1B`, `0x3C`, `0x19`, `0x19`, `0x0F` B | — | — | the two continuations, the stock re-check and evaluator the check mirrors and calls, the TypeCount layout, the template records, the tech names, the world update's call and step count |
| `MaintainSpawn` | `0x6AB27D` | `0x2C` B | 6 B at `0x6AB27D` | `8B 56 68 8B 46 64` (`mov edx,[esi+68h]; mov eax,[esi+64h]`) | cycle-complete path of the Maintain update FUN_00492F3E; maintainWaitForPop (continues at `0x6AB283`) |
| `MaintainCycleDone`, `MaintainRestart`, `MaintainNotDone`, `MaintainEpilogue`, `MaintainSpawnSetup`, `MaintainSpawnPopTest`, `MaintainSpawnPopTest2`, `MaintainGroupPopTest` | `0x6AB264`, `0x6AB2D1`, `0x6AB180`, `0x493039`, `0x9E2E35`, `0x9E2F79`, `0x9E3110`, `0x9E2B69` | `0x19`, `0x0F`, 6, 7, `0xBA`, `0x6D`, `0x19`, `0x71` B | — | — | the ≥ 1.0 test, the restart a held cycle skips, the "not complete" exit and the epilogue, and the spawn's population tests the predicate repeats |
| `TransformSetProto` | `0x9C763F` | 14 B | 5 B at `0x9C763F` | `E8 AF 0B AD FF` (`call 4981F3h`) | setProto in the transform in place FUN_009C754C; transformUpdatesLOS (continues at `0x9C7644`) |
| `TransformProtoLookup`, `TransformPushProto`, `TransformVisRemove`, `TransformVisAdd`, `LosBuildCopyRead`, `LosBuildCopyWrite`, `LosGetter` | `0x9C754C`, `0x9C763C`, `0x9C756A`, `0x9C772A`, `0x6A20B2`, `0x6A20ED`, `0x48207E` | 22, 3, 11, 11, 8, 16, `0x20` B | — | — | the new proto in EBP and at `[esp]`, the visibility remove and add around the hook, and the LOS layout (build completion's copy, the getter) |
| `BroadsideMuzzleCap` | `0x5033CF` | `0x11` B | 5 B at `0x5033D5` | `BE 06 00 00 00` (`mov esi,6`) | the stock limit of 6 muzzles per side in FUN_0050339A; broadsideMuzzleLimit |
| `BroadsideMuzzleClampL` | `0x5034E2` | 12 B | 6 B at `0x5034E2`, only with `log` | `3B C6 89 44 24 1C` (`cmp eax,esi; mov [esp+1Ch],eax`) | the MuzzleL clamp; broadsideMuzzleLimit log hook |
| `BroadsideInitHead`, `BroadsideMuzzleClampR`, `BroadsideMuzzleReload`, `BroadsideSingleUseCap`, `BroadsideClampCold` | `0x50339A`, `0x503447`, `0x5034B3`, `0x6A8236`, `0x6A8247` | `0x35`, 12, 13, 17, 22 B | — | — | the set-up up to the Ship test, the MuzzleR clamp, the limit reload, the `SingleUsePlayer` block and the cold clamps |
| `AbilitySlotCopies` | `0x695BB6` | `0x4C` B | 4 B at `0x695BD3` | `05 00 00 00` (imm32 of `mov edi,5`) | page-11 copy loop of the command panel refresh FUN_0046188E; abilitySlots |
| `AbilityButtonCost` | `0x696C70` | 11 B | 5 B at `0x696C70`, only with `log` | `E8 C2 81 DC FF` (`call 45EE37h`) | first instruction of GetNth's true path; abilitySlots log hook |
| `AbilityPage11Branch`, `AbilityNthCall` | `0x4C5AEB`, `0x696C0B` | `0x10`, `0x65` B | — | — | the only entry of the copy loop, and the GetNth call frame the log hook reads |
| `WonderPanelAbilityCall` | `0x69EE5D` | `0x2D` B | 5 B at `0x69EE5D` (a `call` to the hook) | `E8 6A F7 04 00` (`call 6EE5CCh`) | the wonder power panel's ability request and the stock re-check after it; wonderPanelSkipAuras (returns to `0x69EE62`) |
| `WonderPanelAbilityArgs`, `NthVisibleAbility`, `AbilityByIndex` | `0x69EE37`, `0x6EE5CC`, `0x44E702` | `0x26`, `0x14`, `0x1D` B | — | — | the arguments the hook re-pushes, and the two functions it calls |
| `LifespanTick` | `0x483EEC` | 12 B | 10 B at `0x483EEC` | `D9 44 24 0C D8 1D E4 4B B8 00` (`fld [esp+0Ch]; fcomp [0B84BE4h]`) | start of the lifespan tick's cold part; lifespanAfterConstruction tick hook (continues at `0x483EF6`) |
| `FadeTimerCommit` | `0x482A1A` | 12 B | 6 B at `0x482A1A` | `75 0A 8B 4C 24 10` (`jne 482A26h; mov ecx,[esp+10h]`) | store of the fade timer in FUN_004829FA; lifespanAfterConstruction fade hook (continues at `0x482A20` or `0x482A26`) |
| `LifespanTickHead`, `LifespanTickReturn`, `FadeUpdateHead`, `FadeDispatch`, `FadeOutTimerTest`, `IsBuilt`, `IsBuiltFalse`, `IsA`, `IsATrue` | `0x482BF6`, `0x482C20`, `0x4829FA`, `0x482A26`, `0x4A174A`, `0x44DDB4`, `0x69F904`, `0x44D7FA`, `0x44F139` | `0x2A`, 5, `0x20`, `0x63`, `0x15`, `0x1F`, 3, `0x69`, 5 B | — | — | the frames the hooks read, the exit a held unit takes, the fade branches, and the isBuilt and is-a functions the hooks call |
| `GaiaSocketFound` | `0x508CC1` | 10 B | 5 B at `0x508CC1` | `C6 44 24 37 01` (`mov byte [esp+37h],1`) | "socket found" in PLACE (FUN_0050703D); gaiaSocketsOnly (continues at the `jmp 50757Eh` at `0x508CC6`) |
| `GaiaSocketMatch`, `GaiaSocketLoopNext`, `GaiaSocketMissing` | `0x508BE6`, `0x50757E`, `0x509215` | `0xDB`, `0x11`, `0x15` B | — | — | PLACE's socket test (frame and registers the hook relies on), its next entry, and its "no socket" failure |
| `HotkeyFindCall` | `0x5C1778` | 10 B | 5 B at `0x5C1778` (a `call` to the hook) | `E8 2E FF FF FF` (`call 5C16ABh`) | keymap find in FUN_005C16EA; customHotkeyContexts registration wrapper |
| `HotkeyDeactivateLast` | `0x79F1A5` | 7 B | 5 B at `0x79F1A5` (a `call` to the hook) | `E8 49 30 CA FF` (`call 4421F3h`) | last switch-off (`WonderAccel`) in FUN_0079EF9C; customHotkeyContexts switch-off wrapper |
| `HotkeyUnitContext` | `0x79F897` | 14 B | 6 B at `0x79F897` | `8B BE 78 01 00 00` (`mov edi,[esi+178h]`) | the selected unit's context in FUN_0079F851; customHotkeyContexts context hook |
| `HotkeyTrainerBuildFlag` | `0x64A034` | 7 B | 5 B at `0x64A034` | `C6 44 24 13 01` (`mov byte [esp+13h],1`) | BuildAccel byte for a trainer that is not a building; customHotkeyContexts trainer hook |
| `HotkeyFindContext`, `HotkeyRegisterContext`, `HotkeyUnitActivate`, `HotkeyDeactivateById`, `HotkeyTrainerQualified` | `0x5C16AB`, `0x628FC0`, `0x79F9BF`, `0xAB397F`, `0x64A05A` | `0x3F`, `0x2F`, `0x26`, 14, 4 B | — | — | the find and register functions the wrapper calls, the code that turns EDI on, the switch-off by ID, and the Building path the trainer hook enters |
| `SnareGroupPace` | `0x4FD3FD` | `0x1D` B | `0x1A` B at `0x4FD3FD` (`jmp` + NOPs to `0x4FD417`) | `8B 17 8B CF 8B 42 34 E8 41 C3 FA FF D8 5E 7C DF E0 F6 C4 05 0F 8B 23 01 00 00` (`mov edx,[edi]` … `jnp 4FD53Ah`) | member velocity compare of the group recompute FUN_004FD289; snareOnlyHitUnit pace hook |
| `SnareSlotWait` | `0x4FA172` | `0x15` B | 6 B at `0x4FA17D` | `8B 46 04 80 08 80` (`mov eax,[esi+4]; or byte [eax],80h`) | straggler bit of the member step FUN_004FA03B |
| `SnarePathWait` | `0x6AA510` | `0x0D` B | 6 B at `0x6AA514` | `8B 43 04 80 08 80` (`mov eax,[ebx+4]; or byte [eax],80h`) | straggler bit for a member with its own path |
| `SnarePathCheck` | `0x6AA537` | `0x3E` B | 6 B at `0x6AA56A` | `8B 40 04 80 08 80` (`mov eax,[eax+4]; or byte [eax],80h`) | the same path's distance check, up to the `jmp 4F9F99h` it continues at |
| `SnareGroupPaceStore`, `SnareCreate`, `SnareModifierInit`, `SnareCollector`, `SnareModifierSum`, `SnareModifierSumEnd`, `SnareModifierSumTactic`, `SnareVelocityGetter`, `SnareVelocityRecord`, `SnareUnitById` | `0x4FD53A`, `0x4DD201`, `0x4B3D44`, `0x49F34B`, `0x4B3C48`, `0x4E2A8E`, `0x6A88D6`, `0x487E27`, `0x488612`, `0x4F9EB7` | `0x14`, `0x2C`, `0x5A`, `0x79`, `0xB7`, `0x1B`, `0x22`, `0x4D`, `0x1E`, `0x44` B | — | — | the stock store the pace hook leaves to, and the stock code the helpers mirror (the snare's parameters, the modifier layout, the collector, the velocity sum, the getter, the unit lookup) |
| `TechRenameRegister` | `0x524CAA` | `0x1C` B | 7 B at `0x524CB5` | `83 BE 04 35 00 00 00` (`cmp dword ptr [esi+3504h],0`) | after the last stock effect type registration in FUN_0052277E; techRenameEffect registration hook |
| `TechRenameFactoryDefault` | `0x62146F` | `0x13` B | 5 B at `0x62146F` | `68 1F 05 00 00` (`push 51Fh`) | default case of the effect factory FUN_00620535; techRenameEffect factory hook |
| `TechRenameTypeByName`, `TechRenameFactoryHead`, `TechRenameEffectParse`, `TechRenameEffectCtor`, `TechRenameEffectVtable`, `TechRenameApplyCall`, `TechRenameLocalTechNode` | `0x61FF1B`, `0x620535`, `0x6205C7`, `0x620B8F`, `0xB965C0`, `0x7F80FD`, `0x8D0005` | `0x10`, `0x0F`, `0x2D`, `0x1D`, `0x44`, `0x17`, `0x27` B | — | — | the type lookup, the factory head and the parse around the hook, the BEffect ctor and vtable (`.rdata`) the effect copies, the apply dispatcher's call and the player's tech node function |
| `AnnexForwardSite` | `0x7D7CF1` | 7 B | 6 B at `0x7D7CF1` | `8D 87 A8 00 00 00` (`lea eax,[edi+0A8h]`) | the build command's executor FUN_007D79D6, before the right vector; annexFacing forward hook (continues at `0x7D7CF7`) |
| `AnnexCreateCall` | `0x7D80CF` | 5 B | 5 B at `0x7D80CF` (a `call` to the wrapper) | `E8 F8 09 CC FF` (`call 498ACCh`) | the executor's unit creation; annexFacing link |
| `AnnexGhostSite` | `0x96E4E7` | 11 B | 5 B at `0x96E4E7` | `A1 34 62 C6 00` (`mov eax,[0C66234h]`) | the placement ghost's update FUN_0096E062, before its placement test; the shared ghost hook of annexFacing and displayedRange (continues at `0x96E4EC`) |
| `AnnexAiPlaceSite` | `0x73D7D2` | 8 B | 5 B at `0x73D7D2` | `8D 5C 24 38 53` (`lea ebx,[esp+38h]; push ebx`) | an AI build plan's placement test FUN_0073D62B, before PLACE at `0x73D7E3`; annexFacing (continues at `0x73D7D7`) |
| `AnnexAiScanSite` | `0x87DB9F` | 9 B | 6 B at `0x87DB9F` | `D9 E0 D9 5C 24 60` (`fchs; fstp [esp+60h]`) | the AI's scan of candidate spots, before its PLACE `call [esi+14h]`; annexFacing (continues at `0x87DBA5`) |
| `DetonationKillCall` | `0x493D8F` | 5 B | 5 B at `0x493D8F` (a `call` to the wrapper) | `E8 DC 11 02 00` (`call 4B4F70h`) | the kill queue drain's call of the kill handler; the shared death observer (`deathobservers.cpp`: detonationDeath, annexFacing) |
| `DestroyRemoveCall` | `0x9828E7` | 5 B | 5 B at `0x9828E7` (a `call` to the wrapper) | `E8 C6 FD AE FF` (`call 4726B2h`) | trUnitDestroy's call of the unit removal; the shared Destroy observer (`deathobservers.cpp`: annexFacing) |
| `UnitCreate`, `UnitRemoveHead`, `KillQueueAsk` | `0x498ACC`, `0x4726B2`, `0x4B4DC2` | 9, 6, 8 B | — | — | the heads of the unit creation and removal the wrappers call, and the kill queue's ask annexFacing calls |
| `ImpactBoneFrame1`, `ImpactBoneFrame2` | `0x4BE21E`, `0x4BE88D` | 13 B each | 5 B at each | `E8 4F 90 F4 FF`, `E8 E0 89 F4 FF` (`call 407272h`) | the two calls of the bone frame getter in the visual's dummy attachment update; impactBoneFix (continue at `0x4BE223`, `0x4BE892`) |
| `BoneFrameGetter` | `0x407272` | 8 B | — | — | the bone frame getter's head, called by the impactBoneFix hooks |
| `ImpactTypeNotFound` | `0x59F464` | 7 B | 5 B at `0x59F464` | `5F 5E 83 C8 FF` (`pop edi; pop esi; or eax,-1`) | the not-found end of the impact type by name FUN_0059F436; customImpactTypes (the hook ends with the stock pops and `ret`) |
| `ImpactEffectAdd` | `0x5FEC74` | 24 B | 21 B at `0x5FEC74` | `8B 54 24 20 8D` (`mov edx,[esp+20h]; …`) | the `.impacteffect` loader's add of an entry to its type's list; customImpactTypes (continues at `0x5FEC89`) |
| `ImpactEffectWeights` | `0x5FEC99` | 11 B | 7 B at `0x5FEC99` | `8B CB E8 2D FC` (`mov ecx,ebx; call 5FE8CDh`) | the loader's call of the weights; customImpactTypes (continues at `0x5FECA0`) |
| `ImpactSpawnUnit`, `ImpactSpawnTerrain` | `0x49D86E`, `0x4CB30D` | 6 B each | 5 B at each | `E8 72 E9 FF FF`, `E8 D3 0E FD FF` (`call 49C1E5h`) | the two calls of the impact spawn; customImpactTypes (continue at `0x49D873`, `0x4CB312`) |
| `StringCompareW`, `ImpactSpawn` | `0x443C10`, `0x49C1E5` | 7, 12 B | — | — | the string compare and the spawn's head, called by the customImpactTypes code |
| `NoCorpseDoppleCreate` | `0x49534D` | `0x24` B | 8 B at `0x49534D` | `8B 44 24 2C 8B 4C 24 54` (`mov eax,[esp+2Ch]; mov ecx,[esp+54h]`) | dopple creation in the unit visibility update FUN_0048679A, through `call 4DB3D0h` and `jmp 486A30h`; noCorpseDopples |
| `NoCorpseDoppleGaiaCheck`, `NoCorpseDoppleSkip`, `NoCorpseDoppleAliveCall` | `0x4F1088`, `0x486A30`, `0x4868FA` | `0x11`, `0x17`, `0x15` B | — | — | the second way into the site, the "no dopple" exit the hook takes, and the stock virtual isAlive call it imitates |
| `DanceTrainGate`, `DanceXpGate`, `DanceGatherGate`, `DanceRegenGate` | `0x8D47A6`, `0x4E0DFA`, `0x4ECD4E`, `0x490486` | 13, 13, 13, 17 B | 6 B each at `0x8D47AB`, `0x4E0DFF`, `0x4ECD53`, `0x49048B` | `3B 05 50 FB C6 00` (`cmp eax,[0C6FB50h]`) at each | the first native civ compare of the four dance readers; danceBonusCivs. Each range covers the civ load before it and the `je` after it |
| `DanceTrainBranch`, `DanceXpBranch`, `DanceGatherBranch`, `DanceRegenBranch` | `0x8D47CF`, `0x4E0E29`, `0x4ECD7D`, `0x679E66` | 13, 10, 10, 13 B | — | — | the native branches the hooks enter |
| `FirstTcGate` | `0x49880A` | `0x16` B | 13 B at `0x49880A` (`jmp` + 8 NOP) | `83 BE F0 04 00 00 00 0F 8C 13 E3 06 00` (`cmp dword ptr [esi+4F0h],0; jl 506B2Ah`) | FirstTC gate at the end of Player::addUnit FUN_0049874F, with the exit `0x498817` both startingTC hooks continue at; startingTC gate hook |
| `FirstTcProtoCheck` | `0x506B3B` | `0x11` B | 6 B at `0x506B3B` (`jmp` + 1 NOP), once for startingTC and civFirstTC | `3B 81 08 5E 00 00` (`cmp eax,[ecx+5E08h]`) | the TownCenter test of addUnit's cold chunk; the FirstTC proto hook both keys share |
| `FirstTcChunk`, `FirstTcSet`, `FirstTcRuleLookup`, `SetLifespanArm`, `UnitAliveSlot` | `0x506B2A`, `0x67ABD4`, `0x8CE597`, `0x48DCB9`, `0xB9355C` | `0x11`, `0x0E`, `0x44`, `0x28`, 4 B | — | — | the registers the proto hook is entered with, the FirstTC store both hooks leave through, the rule's unit lookup the helper mirrors, the lifespan bit, and the unit vtable's alive slot (`.rdata`); startingTC (also `IsA`). civFirstTC verifies `FirstTcChunk`, `FirstTcSet` and `UnitAliveSlot` too; `FirstTcSet` is also verified by hcShipmentPointFallback when `FirstTC` is listed |
| `CivTagUnknown` | `0x52BAFA` | `0x20` B | 8 B at `0x52BB07` (`jmp` + 3 NOP) | `33 FF 39 BB 80 00 00 00` (`xor edi,edi; cmp [ebx+80h],edi`) | the unknown-tag path of the `<civ>` child loop in the civs.xml parser FUN_0052A590, with the last tag compare before it and the `jle 52B43Dh / jmp 52C066h` after it (continuation `0x52BB0F`); civFirstTC tag hook |
| `RmPlaceCall` | `0x925F45` | `0x0E` B | 5 B at `0x925F4C` (a `call` to the wrapper) | `E8 E5 F9 FF FF` (`call 925936h`) | the only call of objectDef::place, in FUN_00925F11, which every `rmPlaceObjectDef*` reaches; civFirstTC placement wrapper (returns to `0x925F51`) |
| `TownStartQuery` | `0x679AC1` | `0x15` B | 6 B at `0x679AC8` (`jmp` + 1 NOP) | `8B 99 08 5E 00 00` (`mov ebx,[ecx+5E08h]`) | the TownCenter proto the town starting units' query (FUN_0049039A) looks for; civFirstTC town hook (continues at `0x679ACE`) |
| `CivTagNextNode`, `CivById`, `CivOfPlayer`, `ProtoByName`, `ProtoById`, `RmPlace`, `RmItemFootprint`, `RmNomadStart`, `TownStartSpawn`, `TownStartColonyLoop` | `0x52B43D`, `0x405C2E`, `0x4539D3`, `0x5A2346`, `0x45316E`, `0x925936`, `0x924B1D`, `0x90B683`, `0x679B50`, `0x7C2407` | `0x14`, `0x18`, `0x10`, `0x20`, `0x1E`, `0x6F`, `0x9E`, `0x19`, `0x1A`, `0x31` B | — | — | the next-child step the tag hook jumps to, the civ by ID and a player's civ ID, the two proto lookups, the head of objectDef::place up to its `Special_StartingUnits` test, addItem's footprint, rmGetNomadStart, the spawn and request clear after the query, and the spawn's colony test the helper repeats; civFirstTC (also `ProtoFlag`, `FirstTcChunk`, `FirstTcProtoCheck` while it is stock, `FirstTcSet`, `PlayerById`, `UnitById`, `UnitAliveSlot`) |
| `ScenarioCivsEnd` | `0x52B47A` | `0x14` B | 5 B at `0x52B485` (`jmp`) | `68 80 EE BC 00` (`push 0BCEE80h`) | the end of the civs.xml loader's walk over the root's elements (also the target of the `jle` at `0x52A68C`); scenarioCivs hook: loads `scenariocivs.xml` into the loader's reader and walks it again from `0x52A62B`, else re-executes the `push` and continues at `0x52B48A` |
| `ScenarioCivsLoad`, `ScenarioCivsAppend`, `CivFlagVisible`, `CivFlagEditor`, `XmlReaderLoad` | `0x52A607`, `0x52A4DB`, `0x52D302`, `0x52BE78`, `0x599A7D` | `0x39`, `0x13`, `0x3E`, `0x40`, `0x25` B | — | — | the loader's own load of civs.xml and the root read the hook jumps back to, the civ append's list `[db+24h]`/`[db+28h]`, the two flag handlers (bits 0 and 1 of `[civ+128h]`) and the reader's load; scenarioCivs |
| `TransformInvHook` | `0x9C7625` | `0x17` B | 7 B at `0x9C7625` (`jmp` + 2 NOP) | `8B 46 58 85 C0 74 10` (`mov eax,[esi+58h]; test eax,eax; je 9C763Ch`) | action manager test in the transform in place FUN_009C754C; transformInventory (continues at `0x9C762C` or `0x9C763C`) |
| `TransformKbRemove`, `TransformKbReAdd`, `InventorySeed`, `InventoryRecreate`, `InventoryFree`, `ResListCopy`, `ResListScale`, `ResListTotal` | `0x9C75CF`, `0x9C766F`, `0x67DE0D`, `0x9BFE5A`, `0x4BA757`, `0x480A73`, `0x480B94`, `0x58EF02` | `0x56`, `0x23`, `0x1E`, `0x6E`, `0x50`, `0x49`, `0x7E`, `0x81` B | — | — | the knowledge-base remove and re-add around the hook, creation's inventory recipe, the engine functions the helper calls, and the list encoding it decodes; transformInventory (also `TransformProtoLookup`, `TransformPushProto`, `IsA`) |
| `TrainUpdateTrainer`, `TrainRateScale`, `FirstTcRuleLoop`, `FirstTcRuleFilter`, `PlayerById`, `PlayerByIdNull`, `UnitById`, `UnitByIdNull`, `PlayerIsEnemy` | `0x9EA2B2`, `0x9EA424`, `0x8CE9BE`, `0x8CEB45`, `0x44CB21`, `0x4649E1`, `0x44CC6D`, `0x4E2A35`, `0x484D2D` | `0x0B`, `0x13`, `0x68`, `0x37`, `0x1E`, 5, `0x3A`, 5, `0x20` B | — | — | the Train action's registers, the code after the continuation, the placement rule's FirstTC loop and player filter the helper mirrors, and the three functions it calls; noTrainNearEnemyTC (also `WorkRateTrainCall`, `IsA`, `IsATrue`, `NoCorpseDoppleAliveCall`); `PlayerById(Null)` and `UnitById(Null)` are also verified by hcShipmentPointFallback when `FirstTC` is listed, and `PlayerById` and `UnitById` by civFirstTC |
| `UnitsNearPoint`, `TypeRuleQuery` (+ `IsBuilt`) | `0x4A1C55`, `0x8CEA69` | `0xF8`, `0x22` B | — | — | noTrainNearEnemyTC with a `near` type: the world's spatial query the helper calls (`int thiscall(world, point, radius, 1, IdList*)`, `ret 10h`) and the placement rule's call of it |
| `DodgeFloatingText`, `FloatingTextAdd`, `UnitVisibleTo`, `ConfigInt` (+ `BStringFromWide`, `BStringFromId`, `BStringFree`) | `0x6A24FC`, `0x8023AE`, `0x4818F4`, `0x46A144` | `0x10D`, `0xC4`, `0x45`, `0x3F` B | — | — | the shared floating text (`src/floatingtext.cpp`), for noTrainNearEnemyTC's warning (unless `nowarn`) and damageOverTime's tick text: the dodge's floating text block it repeats, the text add (`ret 24h`), the visible-to test and the cfg int reader |
| `SnareTargetCheck`, `SnareApply` (+ `SnareCreate`) | `0x4DD1DE`, `0x4DD22D` | `0x23`, `0x82` B | — | — | damageOverTime's `AttachSnare`: the stock snare's "can move" test (`vtbl+90h`) and the modifier creator it calls (`ret 28h`) |
| `OverhealBarRatio` | `0x45FAA7` | `0x11` B | 5 B at `0x45FAAF` | `E8 E1 F7 FF FF` (`call 45F295h`) | floating HP bar fill in the unit visual update's bar chunk; overhealHitpointBars |
| `OverhealGroupRatio` | `0x4C5012` | `0x0F` B | 5 B at `0x4C5014` | `E8 7C A2 F9 FF` (`call 45F295h`) | selection group average in FUN_004C4FB5 |
| `OverhealPanelMax` | `0x698B18` | `0x26` B | 5 B at `0x698B35` | `E8 CE 78 DE FF` (`call 480408h`) | unitHitPointsValue max |
| `OverhealStatMax` | `0x4D7560` | `0x51` B | 6 B at `0x4D7575` | `8B 81 B4 00 00 00` (`mov eax,[ecx+0B4h]`) | the max HP getter inlined in the 'Hit Points' stat row; the rest of it (to `0x4D75AC`) becomes dead code |
| `OverhealStatBase` | `0x4D75DA` | `0x45` B | 6 B at `0x4D7615` | `D9 80 98 00 00 00` (`fld [eax+98h]`) | the stat row's base |
| `OverhealInfoBase` | `0x9AFA07` | `0x2D` B | 6 B at `0x9AFA2A` | `D9 81 98 00 00 00` (`fld [ecx+98h]`) | ObjectInfo base (FUN_009AF31A) |
| `OverhealInfoMax` | `0x9AFA34` | `0x23` B | 5 B at `0x9AFA4E` | `E8 B5 09 AD FF` (`call 480408h`) | ObjectInfo max |
| `OverhealSegmentQueue` | `0x45FB3F` | `0x32` B | 5 B at `0x45FB6C` | `E9 42 1B FF FF` (`jmp 4516B3h`) | after the floating bar is queued; `segment` |
| `HpBarRenderStart` | `0x45C4AF` | `0x3F` B | 6 B at `0x45C4B9` | `8B 9D D4 08 00 00` (`mov ebx,[ebp+8D4h]`) | the renderer's count, before the vertex lock; `segment` |
| `HpBarRenderLoop` | `0x45C60B` | `0x587` B | 6 B at `0x45CB72` | `83 C0 01 83 C1 1C` (`add eax,1 / add ecx,1Ch`) | the whole per-record loop (the vertex layout the hook relies on) and its end; `segment` |
| `OverhealTextStat`, `OverhealTextStatSplit` | `0x4D7647`, `0x69A9B0` | `0x15`, `0x1B` B | 5 B at `0x4D7651`, `0x69A9C0` | `68 54 20 BA 00`, `68 54 4A C3 00` (`push` format) | the stat row's HP text formats; `segment` |
| `OverhealPortraitTail` | `0x4C82E6` | `0x102` B | 9 B at `0x4C83DF` | `8D 4C 24 70 E8 E2 8C F3 FF` (`lea ecx,[esp+70h]; call 4010CAh`) | the portrait bar's tail; `segment` (also `OverhealPortraitColours` 0x69A614, `HealthBarGadgets` 0x9BAEE5, verify only) |
| `OverhealStatRow` | `0x4D76DB` | 9 B | 9 B at `0x4D76DB` | `BF 02 00 00 00 89 7C 24 2C` (`mov edi,2; mov [esp+2Ch],edi`) | the row after the HP row; `stat` (also `GroupHealthRow` 0x69A9D3, verify only) |
| `GadgetByName`, `ProgressGadget`, `GadgetRelease`, `ProgressFill`, `GadgetShow`, `GadgetHide`, `GadgetRef`, `BStringFromWide`, `BStringSet` | `0xAB7C2F`, `0x44B8B8`, `0x40431B`, `0x590772`, `0x447F7B`, `0x448F13`, `0x4C519C`, `0x401A12`, `0x40196F` | — | — | — | the UI functions the portrait bar and the Overheal row call (verified only) |
| `RegenAddHp`, `DanceRegenAddHp` | `0x49087C`, `0x67A036` | `0x12`, `0x15` B | 5 B at `0x490881`, `0x67A03B` | `E8 1D 1B FF FF`, `E8 63 83 E0 FF` (`call 4823A3h`) | the regeneration adds; overhealDecay |
| `OverhealAddEntry` | `0x4823A3` | `0x0A` B | 8 B at `0x4823A3` | `51 56 8B F1 83 7E 08 08` | entry of the add-HP function FUN_004823A3; overhealSources |
| `HealTickMax` | `0x9E0BA5` | `0x29` B | 5 B at `0x9E0BBB` | `E8 48 F8 A9 FF` (`call 480408h`) | the heal tick's HP < max test; overhealSources |
| `HealTickAdd` | `0x9E0CCF` | `0x26` B | 5 B at `0x9E0CE9` | `E8 B5 16 AA FF` (`call 4823A3h`) | the heal tick's heal; overhealSources |
| `HealTickTotal` | `0x9E0CEE` | `0x10` B | 7 B at `0x9E0CEE` (`jmp` + 2 NOP) | `D9 44 24 10 D8 46 68` (`fld [esp+10h]; fadd [esi+68h]`) | the heal tick after its add; healHitpointBars |
| `FlashHitpointBar` | `0x49AEBF` | `0x21` B | — | — | the HP bar flash healHitpointBars calls (verified only) |
| `HealSearchRatio` | `0x9CD982` | `0x18` B | 5 B at `0x9CD984` | `E8 0C 19 A9 FF` (`call 45F295h`) | the heal search's first ratio; overhealSources |
| `HpBarQueue`, `DynamicVbLock`, `DynamicVbFull` | `0x45FB71`, `0x40A6A2`, `0x40A689` | `0x6F`, `0x45`, `0x19` B | — | — | the queue the segment hook calls, and the vertex buffer's size check; `segment` |
| `SteadyBarBone` | `0x45FAE2` | `0x5D` B | 8 B at `0x45FB24` (`jmp` + 3 NOP) | `84 C0 0F 84 07 0B 00 00` (`test al,al; jz 460633h`) | the floating bar chunk, after the HITPOINTBAR tag lookup `call 45F22Dh`; steadyHitpointBars |
| `SteadyBarFallback`, `BoneLocalPosition` | `0x460633`, `0x45F22D` | `0x49`, `0x5F` B | — | — | the stock position without the tag, and the tag lookup; steadyHitpointBars |
| `ClothFillLoop` | `0x40D523` | `0x136` B | 8 B at `0x40D523` (`jmp` + 3 NOP) | `8B 4C 24 18 8B 54 24 4C` (`mov ecx,[esp+18h]; mov edx,[esp+4Ch]`) | the cloth flag draw's two fill loops, up to their exit `0x40D655`; fastVertexFill replaces them |
| `ClothFillUnlock` | `0x40D659` | `0x24` B | 6 B at `0x40D659` (`jmp` + 1 NOP), only with `verify` | `8B 0D 44 60 C6 00` (`mov ecx,[0C66044h]`) | before the vertex buffer's Unlock; fastVertexFill's compare |
| `ClothFillSetup`, `ClothFillBackScale` | `0x40D4EB`, `0xB856B8` | `0x38`, 4 B | — | — | the lock and the half count the hook's entry state comes from, and the float −1.0 the routine reads; fastVertexFill |
| `LastInLineHead` | `0x4918A8` | `0x1A` B | 9 B at `0x4918A8` (`jmp` + 4 NOP) | `51 83 7C 24 08 00 55 8B E9` (`push ecx; cmp dword ptr [esp+8],0; push ebp; mov ebp,ecx`) | the head of the LastInLine recompute FUN_004918A8; fastLastInLine returns or re-executes it and goes on at `0x4918B3` |
| `LastInLineScan` | `0x68FB0C` | `0x146` B | 5 B at `0x68FC1B`, only with `verify` | `A1 34 62 C6 00` (`mov eax,[0C66234h]`) | its cold chunk, the loop the key replaces; `verify` compares at the loop's exit and goes on at `0x68FC20` |
| `ProtoTechHasActivePrereq`, `PrereqListGet`, `PlayerCanObtainTechHead` | `0x94BC1D`, `0x4C5DBD`, `0x4C5725` | `0x4C`, `0x1D`, `0x16` B | — | — | the two tests the loop and the key call; fastLastInLine |
| `OptionNameLookup` | `0x932264` | `0x46` B | 5 B at `0x9322A1` | `5F 83 C8 FF 5E` (`pop edi; or eax,-1; pop esi`) | the option name lookup's not-found return, before `pop ecx; ret 4` at `0x9322A6`; rendererOption |
| `OptionTypeGetter`, `OptionTypeRange` | `0x553028`, `0x6B794B` | `0x1C`, 5 B | 5 B at `0x6B794B` | `32 C0 C2 04 00` (`xor al,al; ret 4`) | the option type getter and its out-of-range return (reached only from `0x55302F`); rendererOption |
| `OptionIntGetter`, `OptionIntGetRange` | `0x402E6A`, `0x6B7676` | `0x3A`, 5 B | 5 B at `0x6B7676` | `32 C0 C2 08 00` (`xor al,al; ret 8`) | the option int getter and its out-of-range return (reached only from `0x402E73`); rendererOption |
| `OptionIntSetter` | `0x518AE0` | `0x4D` B | 5 B at `0x518B26` | `5F 32 C0 5E C2` (`pop edi; xor al,al; pop esi; ret 8`, its first byte) | the option int setter's failure return (from `0x518AEB` and `0x518B15`); rendererOption |
| `OverhealInfoProto`, `MaxHitpointsGetter`, `HealthRatio`, `InitialHitpointsTag`, `MaxHitpointsTag` | `0x9AF33B`, `0x480408`, `0x45F295`, `0x5F5CE3`, `0x5F5D39` | `0x19`, `0x26`, `0x48`, 6, 6 B | — | — | where ObjectInfo stores the database proto, the getter the hooks call, the ratio the helper mirrors, and the stores that put InitialHitpoints / MaxHitpoints at `[proto+9Ch]` / `[proto+98h]`; overhealHitpointBars (also `IsA`, `IsATrue`) |
| `GatherTickRate` | `0x4ED02A` | `0x26` B | 8 B at `0x4ED044` (`jmp` + 3 NOP) | `D8 4C 24 30 D9 54 24 14` (`fmul [esp+30h]; fst [esp+14h]`) | the gather tick's rate per second in ST0 (FUN_004ECD87); showGatherRate record hook (continues at `0x4ED04C`) |
| `GatherTickHead`, `GatherTickPushEbp`, `GatherTickPushEbx`, `GatherTickGatherer`, `GatherTickPlayerRate`, `GatherTickPlayerBlock`, `GatherTickAddResource` | `0x4ECD87`, `0x4ECDCC`, `0x4ECE16`, `0x4ECE6D`, `0x4ED130`, `0x4ED1A4`, `0x4ED1E1` | `0x14`, 7, `0x0A`, `0x15`, `0x2A`, `0x14`, `0x12` B | — | — | the tick's frame and ESI, the non-null gatherer and player, and the multiplier, shrine and defeated tests and the add that the record and its reader mirror |
| `StatPanelAfterAutoGather` | `0x4D7834` | `0x0B` B | 7 B at `0x4D7834` (`jmp` + 2 NOP) | `8B 74 24 38 8B 4E 5C` (`mov esi,[esp+38h]; mov ecx,[esi+5Ch]`) | join point after the stat panel's AutoGather row (FUN_004D70ED); showGatherRate panel hook (continues at `0x4D783B`) |
| `StatPanelAgLoop` | `0x69AFE0` | `0x4A` B | 6 B at `0x69AFE0` (`jmp` + 1 NOP) | `8B 0D 34 62 C6 00` (`mov ecx,[0C66234h]`) | start of the AutoGather resource loop; showGatherRate row value hook (continues at `0x69AFE6`, or `0x69B02A` for the new row) |
| `UnitPanelAfterRate` | `0x699456` | 6 B | 6 B at `0x699456` (`jmp` + 1 NOP) | `8B 7C 24 54 8B CF` (`mov edi,[esp+54h]; mov ecx,edi`) | join point after the unit panel's AutoGather rate: the minimized interface's rate gadgets |
| `GatherRateStringRef` | `0x5D2D38` | 8 B | 4 B at `0x5D2D3C` (imm32) | `49 DE 5F 00` (`5FDE49h`) | provider of data ref 68h `currentUnitGatherRateString` in FUN_005CFA7C; showGatherRate |
| `StatPanelAutoGatherGate`, `StatPanelRowWriter`, `StatPanelRowFormat`, `DataRefStub`, `DataRefStringEval`, `CurrentUnitRef`, `ProtoFlag`, `IsAbstractIndex`, `ResourceNameId`, `BStringFromId`, `BStringAssign`, `BStringFree` | `0x4D76FF`, `0x69AF7C`, `0x69B02A`, `0x5FDE49`, `0x44A635`, `0x6F49B1`, `0x45EE02`, `0x44CAC4`, `0x60782A`, `0x58EA52`, `0x443BB8`, `0x4010CA` | `0x135`, `0x64`, `0x15D`, 5, `0x64`, `0x41`, `0x35`, `0x46`, `0x22`, `0x19`, `0x0F`, `0x1F` B | — | — | the gate the panel hook mirrors, the row writer and formatter it reuses, the stub and the string evaluator, the current-unit lookup, and the functions the C++ side calls; showGatherRate (also `IsBuilt`, `IsA`) |
| `ModifyTypeNameTail` | `0x5FE6C7` | `0x1B` B | 6 B at `0x5FE6D7` (`jmp` + 1 NOP) | `F7 D8 1B C0 24 F1` (`neg eax; sbb eax,eax; and al,0F1h`) | tail of the ModifyType parser FUN_005F5645, through the `pop esi; add eax,0Eh; ret` at `0x5FE6DD`; buildingWorkRateAuras name hook |
| `ModifyTypeNameCompare`, `BwrTrainCallNext`, `BwrGetterTail`, `BwrGatherRateRecord`, `BwrGatherRateRule` | `0x443C10`, `0x9EA418`, `0x9BFE38`, `0x4ECFE9`, `0x69FE53` | `0x10`, `0x0C`, `0x10`, `0x14`, `0x1C` B | — | — | the head of the name compare the hook calls, the Train call's continuation up to its first write of EAX, the getter after its first two instructions, and the GatherRate reader whose rule the factor mirrors; buildingWorkRateAuras (also `SnareCollector`, `SnareModifierSum`, `SnareModifierSumEnd`, `SnareModifierSumTactic`, and the getter head `BuildingWorkRateGetter`, which must be stock or liveBuildingWorkRate's `jmp`) |
| `PopCountParse`, `PopCapAddParse` | `0x5FB92E`, `0x5FD719` | `0x1E` B each | 5 B at each (call rel32) | `E8 …` (`call 59A71Dh`) | the `%d` parse of `<PopulationCount>` / `<PopulationCapAddition>`; decimalPopulation |
| `PopCountEffect`, `PopCapAddEffect` | `0x8FA835`, `0x8FA8CF` | `0x1D`, `0x1A` B | 5 B at each (call rel32); 4 B at `0x8FA84A` (imm32, K) | `E8 …` (`call 7F899Bh`); `01 00 00 00` | the int effect calls of the PopulationCount / PopulationCapAddition proto effects, and PopulationCount's floor `mov eax,1`; decimalPopulation |
| `PopCapEffectAdd`, `PopCapEffectRemove` | `0x8D87AB`, `0x8D20AB` | 8 B each | 8 B at each (`jmp` + 3 NOP) | `D9 44 24 34 D9 7C 24 34`; `D9 44 24 20 D9 7C 24 20` (`fld [esp+X]; fnstcw [esp+X]`) | the amount of the player effect PopulationCap and of its removal; decimalPopulation (continues at `0x8D87B3` / `0x8D20B3`) |
| `TeamPopCap` | `0x679694` | `0x26` B | `0x24` B at `0x679694` (`jmp` + NOPs) | `3D C8 00 00 00` (`cmp eax,0C8h`) | getCap's shared-team path; decimalPopulation (continues at `0x6796B8`) |
| `StartPopBonus` | `0xA0D2D1` | 9 B | 8 B at `0xA0D2D1` (`jmp` + 3 NOP) | `03 C3 03 86 20 03 00 00` (`add eax,ebx; add eax,[esi+320h]`) | the game-start cap bonus; decimalPopulation (continues at `0xA0D2D9`) |
| `Xs*` (19: `XsAiGetAvailableEconomyPop` … `XsTrPlayerGetPopulation`) | see `tools/gen_sites.py` | `0x0A` B each | 4 B at each `+1` (the impl imm32 of `push impl`) | the stock impl addresses | the XS registrations of the population syscalls; decimalPopulation |
| `RefPopReg`, `RefPopCapReg`, `RefFuturePopReg`, `RefTotalPopReg` | `0x5D0B47`, `0x5D0BC3`, `0x5D0C3F`, `0x5D0CBB` | `0x2B` B each | 4 B at `+4` (provider imm32) and 4 B at `+20h` (`push 3; pop eax; nop`) | the stock provider; `8B 44 24 1C` (`mov eax,[esp+1Ch]`) | the registration of the data refs pop, popcap, futurepop, totalpop; decimalPopulation |
| `ColorizePopArg`, `ColorizePopFormat` | `0x6F576F`, `0x6F580C` | 8, `0x0C` B | 5 B at each (call rel32) | `E8 …` (`call 6F2A1Dh`, `call 444EFBh`) | colorizePop's argument parse and its print; decimalPopulation |
| `PopFormatHelp`, `PopFormatHelp2`, `PopFormatCost`, `PopFormatCost2`, `PopFormatCost3`, `PopFormatCapLine`, `PopFormatCap` | `0x63F98D`, `0x70FF3A`, `0x63FEC5`, `0x70F58F`, `0x710651`, `0x6F2DB5`, `0x6F2E34` | 8 B each | 5 B at each (call rel32) | `E8 …` (`call 444EFBh`) | the sprintf calls that print a population; decimalPopulation (**WoL redirects `0x710651`**) |
| `RefPopProvider`, `RefPopCapProvider`, `RefFuturePopProvider`, `RefTotalPopProvider`, `IntEffect`, `BStringFormat`, `PopLimit` | `0x6F2274`, `0x458244`, `0x44CE3A`, `0x45809D`, `0x7F899B`, `0x444EFB`, `0x4581F3` | `0x0A` ×4, `0x23`, `0x14`, `0x50` B | — (`PopLimit`: basePop's cap hook, see below) | — | the stock functions the wrappers call, and the cap hook decimalPopulation scales; decimalPopulation |

The full expected bytes of every range are in [`src/generated/sites.h`](../src/generated/sites.h),
generated from the stock exe by [`tools/gen_sites.py`](../tools/gen_sites.py). Two features write
inside ranges that others verify, and the order in [`src/features.h`](../src/features.h) handles
both: noTrainNearEnemyTC writes `WorkRateTrainCall`, and buildingWorkRateAuras the four getter
calls, all of which liveBuildingWorkRate verifies first; buildingWorkRateAuras comes last and
leaves the Train call to noTrainNearEnemyTC when that key owns it
([section 5](#5-integration-rules)). startingTC and civFirstTC share one write, the proto hook at
`0x506B3B`: whichever applies first writes it, and civFirstTC then verifies `FirstTcChunk` instead
of `FirstTcProtoCheck`. No other write falls inside another feature's range (checked with a script
over `tools/gen_sites.py` and the written addresses, 2026-10-29, again after civFirstTC and
`GatherPointValid` were added), so any combination of keys can be enabled together.
decimalPopulation and basePop/extraPop share the cap hook (`PopLimit`): it is written once, by
basePop/extraPop when they are set, otherwise by decimalPopulation, which is applied after them
and only sets the scale the hook reads.

**Status for WoL's DLL (2026-11-04).** `rea/evidence/wol-uhc-c070d138/wol-memdiff.txt` lists the 287 ranges
WoL's DLL had changed in the running game, 30 s after start, with WoL's own `wol.cfg`. Every site of the
new keys was compared with that list:

| Key | Overlap | What to do |
|---|---|---|
| `decimalPopulation` | `PopFormatCost3`: WoL patches `0x710652` (4 B), the `call` at `0x710651`. This is `DoubleShipmentsInspectFixFeature`, which also marks `0x71063C`. | Chain them: call WoL's wrapper from the population text wrapper. Also scale WoL's basePop hook at `0x4581F3` (see the contract). |
| `techRenameEffect` | `TechRenameEffectParse` (`0x6205C9`, 4 B) and `TechRenameRegister` (`0x524CB1`, 4 B): WoL's own `SetTechName` and `RandomTech`. | Don't install a second hook. Change WoL's effect (see the contract). |
| Extra abstract unit types | WoL patches `0x51BA2B` (4 B), just before `AbstractTypesEnd`. The hook itself, at `0x51BA31`, is not touched. | The range now starts at `0x51BA2F`, so nothing to do. Or use WoL's own registration (see the contract). |
| Tech subtypes | WoL replaces `0x6206BF`..`0x6206CF` with its own call and a `jmp 0x6206DC`, so the stock lookup call at `0x6206D7` never runs. | Our hook is now on the head of the lookup, `0x61FF5D`, and on the attribute read at `0x6206B2`; both are stock. |
| `hcTargetTechs` | WoL wraps the flag reader's call at `0x620C23`. | Our hook is now on the reader's head, `0x620C2F`, which WoL's wrapper calls for the flags it does not know. |

No other new key overlaps: none of their sites, and none of the addresses their code writes directly,
is in the list. That covers `transformInventory`, `noTrainNearEnemyTC`, the overheal keys,
`techPrereqRecheck`, `transformUpdatesLOS`, `abilitySlots`, `lifespanAfterConstruction`,
`snareOnlyHitUnit`, `civFirstTC`, `showGatherRate` and the unit panel row. Checked against the same list on
2026-11-08: the sites of `containedUnitsROF`, `nativePreview`, `annexFacing`, the death observers and spreadAnyAccuracy's
hooks at `0x4997AE`, `0x4C4DEC`, `0x4A9455` and `0x49BE95` are not in it either, nor (2026-11-09) steadyHitpointBars'
`0x45FB24` and the ranges it verifies, `0x45FAE2`..`0x45FB3E`, `0x460633`..`0x46067B` and `0x45F22D`..`0x45F28B`, nor (2026-11-10)
fastVertexFill's `0x40D4EB`..`0x40D67C` (the list has nothing between `0x4099BC` and `0x415587`), nor rendererOption's
`0x538B60`..`0x538B6B` (the list has `0x538A3E` and `0x538A59`, WoL's loading picture count, outside it),
`0x932264`..`0x9322A9`, `0x553028`..`0x553043`, `0x6B794B`..`0x6B794F`, `0x402E6A`..`0x402EA3`, `0x6B7676`..`0x6B767A` and
`0x518AE0`..`0x518B2C`; its import slot `0xB84164` holds the system `d3d9.dll`'s address in that list, so WoL's DLL does not
wrap it. `bufferedFileReads` writes in
the import table, which the list shows as a whole because Windows fills it at load: check that no other
code wraps those six imports.

The list has limits:
- it shows what was patched 30 s after start, so a patch WoL's DLL applies later, in a game, is not in
  it;
- it shows bytes, not meaning. A feature can avoid every patch and still depend on what a WoL patch
  changes.

Three such dependencies are known:
- `buildingWorkRateAuras` and `snareOnlyHitUnit`: WoL's `ModifyActionFix` retypes the tactics-driven
  modifier class (`0x9E36D0`: 2Ch → 46h) and replaces the collector call at `0x49F251`, so inside WoL's DLL
  the walk over modifiers must take types 2Ch **and** 46h (see the contract). This does not show on this
  DLL, which lacks that fix;
- `liveBuildingWorkRate`: WoL owns the effect pipeline that writes `[proto+D0h]`. If it moves
  BuildingWorkRate elsewhere, the getter reads the wrong field;
- `danceBonusCivs`: WoL's `NativeCivs` caves at `0x4904B5`, `0x4ECD6B` and `0x8D47C9` end before these
  ranges, and its `danceCiv` key is interface only. They do not overlap, but read the two side by side.

**The reliable check is at runtime.** Port the `VerifyAll` step ([helpers](#helpers-you-need)) and run it
after WoL's DLL has applied all its own patches. A range that another patch changed then makes the feature
log a mismatch and refuse to apply, instead of corrupting the game.

## 2. What to copy

Each key's page has the code of every file below, the helpers it needs and its sites.

| Files | What they are | Needs |
|---|---|---|
| [`src/unittypes.h`](../src/unittypes.h), [`src/unittypes.cpp`](../src/unittypes.cpp), [`src/hooks/unittype_hooks.asm`](../src/hooks/unittype_hooks.asm) | Registers extra abstract unit type names on every data load. | site `AbstractTypesEnd`, `VerifyAll`, `WriteJmp`, `Log`, `TRACE_ONCE` |
| [`src/features/heal.cpp`](../src/features/heal.cpp), [`src/hooks/heal_hooks.asm`](../src/hooks/heal_hooks.asm) | `healNonIdle`. | unittypes, sites `HealIdleCheck` and `HealAutoSearchIdle`, your cfg reader |
| [`src/features/shipments.cpp`](../src/features/shipments.cpp), [`src/hooks/shipment_hooks.asm`](../src/hooks/shipment_hooks.asm) | `hcShipmentPointFallback`. | sites `GatherFallback*` and `GatherPointValid`; with `FirstTC` also `FirstTcSet`, `PlayerById`, `PlayerByIdNull`, `UnitById`, `UnitByIdNull`; your cfg reader |

| [`src/features/lanautostart.cpp`](../src/features/lanautostart.cpp) (no `.asm`) | `lanAutoStart`. | sites `Lan*`, `BStringFromWide`, `BStringFree`, `VerifyAll`, `AddD3D9Observer` (`d3d9hooks.*`), `Log`, your cfg reader |
| [`src/features/instances.cpp`](../src/features/instances.cpp) (no `.asm`) | `multipleInstances`. | site `SingleInstanceSemaphore`, `VerifyAll`, `WriteDword`, `Log`, your cfg reader |
| [`src/features/workrate.cpp`](../src/features/workrate.cpp), [`src/hooks/workrate_hooks.asm`](../src/hooks/workrate_hooks.asm) | `liveBuildingWorkRate`. | sites `BuildingWorkRateGetter`, `WorkRate*Call`, `TrainFrac`, `MaintainFrac`, `TrainPoints*`, `MaintainPoints*`, your cfg reader |
| [`src/features/techprereq.cpp`](../src/features/techprereq.cpp), [`src/hooks/techprereq_hooks.asm`](../src/hooks/techprereq_hooks.asm) | `techPrereqRecheck`. | sites `TechPrereq*`, `TypeCount*`, `PrereqBaseCtor`, `TechTemplate*`, `TechNameById`, `TechStatusUpdateCall`, `WorldStepCount`; `OnDatabaseLoad` (unittypes); your cfg reader |
| [`src/features/maintain.cpp`](../src/features/maintain.cpp), [`src/hooks/maintain_hooks.asm`](../src/hooks/maintain_hooks.asm) | `maintainWaitForPop`. | unittypes (and `OnDatabaseLoad` for `log`), sites `Maintain*`, your cfg reader |
| [`src/features/transform.cpp`](../src/features/transform.cpp), [`src/hooks/transform_hooks.asm`](../src/hooks/transform_hooks.asm) | `transformUpdatesLOS`. | sites `Transform*` and `Los*`, your cfg reader |
| [`src/features/broadside.cpp`](../src/features/broadside.cpp), [`src/hooks/broadside_hooks.asm`](../src/hooks/broadside_hooks.asm) | `broadsideMuzzleLimit`. | unittypes (only with a UnitType), sites `Broadside*`, your cfg reader (`Config::All`) |
| [`src/features/abilityslots.cpp`](../src/features/abilityslots.cpp), [`src/hooks/abilityslot_hooks.asm`](../src/hooks/abilityslot_hooks.asm) | `abilitySlots`. | sites `Ability*` (not `AbilityByIndex`), `WriteDword`, your cfg reader (`Config::Int`) |
| [`src/features/wonderpanel.cpp`](../src/features/wonderpanel.cpp), [`src/hooks/wonderpanel_hooks.asm`](../src/hooks/wonderpanel_hooks.asm) | `wonderPanelSkipAuras`. | sites `WonderPanel*`, `NthVisibleAbility`, `AbilityByIndex`, `WriteCall`, your cfg reader |
| [`src/features/nativepreview.cpp`](../src/features/nativepreview.cpp), [`src/hooks/nativepreview_hooks.asm`](../src/hooks/nativepreview_hooks.asm) | `nativePreview`. | prototags, unittypes (`RequestAbstractUnitType`, `OnDatabaseLoad`), sites `Np*`, `SocketOccupant`, `IsA`, `PlayerProtoEntry`, `ProtoByName`, your cfg reader |
| [`src/features/lifespan.cpp`](../src/features/lifespan.cpp), [`src/hooks/lifespan_hooks.asm`](../src/hooks/lifespan_hooks.asm) | `lifespanAfterConstruction`. | unittypes (and `OnDatabaseLoad` for `log`), sites `Lifespan*`, `Fade*`, `IsBuilt*`, `IsA*`, `WriteBytes`, your cfg reader |
| [`src/features/sockets.cpp`](../src/features/sockets.cpp), [`src/hooks/socket_hooks.asm`](../src/hooks/socket_hooks.asm) | `gaiaSocketsOnly`. | unittypes (only with a UnitType), sites `GaiaSocket*`, your cfg reader |
| [`src/features/hotkeys.cpp`](../src/features/hotkeys.cpp), [`src/hooks/hotkey_hooks.asm`](../src/hooks/hotkey_hooks.asm) | `customHotkeyContexts`. | sites `Hotkey*`, `WriteCall`, your cfg reader |
| [`src/features/snare.cpp`](../src/features/snare.cpp), [`src/hooks/snare_hooks.asm`](../src/hooks/snare_hooks.asm), [`src/modifiers.h`](../src/modifiers.h) | `snareOnlyHitUnit`. `modifiers.h` holds the read-only walk over a unit's modifier actions (`WalkModifiers`, `ModifierList`), shared with `buildingWorkRateAuras`. | sites `Snare*`, your cfg reader |
| [`src/features/techrename.cpp`](../src/features/techrename.cpp), [`src/hooks/techrename_hooks.asm`](../src/hooks/techrename_hooks.asm) | `techRenameEffect`. | sites `TechRename*`, your cfg reader |
| [`src/features/impactbones.cpp`](../src/features/impactbones.cpp), [`src/hooks/impactbone_hooks.asm`](../src/hooks/impactbone_hooks.asm) | `impactBoneFix`. | sites `ImpactBoneFrame*`, `BoneFrameGetter`, your cfg reader |
| [`src/features/impacttypes.cpp`](../src/features/impacttypes.cpp), [`src/hooks/impacttype_hooks.asm`](../src/hooks/impacttype_hooks.asm) | `customImpactTypes`. | sites `ImpactTypeNotFound`, `ImpactEffect*`, `ImpactSpawn*`, `StringCompareW`, your cfg reader |
| [`src/features/dopples.cpp`](../src/features/dopples.cpp), [`src/hooks/dopple_hooks.asm`](../src/hooks/dopple_hooks.asm) | `noCorpseDopples`. | unittypes, sites `NoCorpseDopple*`, your cfg reader |
| [`src/features/steadybars.cpp`](../src/features/steadybars.cpp), [`src/hooks/steadybar_hooks.asm`](../src/hooks/steadybar_hooks.asm) | `steadyHitpointBars`. | unittypes (only with a UnitType), sites `SteadyBar*`, `BoneLocalPosition`, `IsA`, your cfg reader |
| [`src/features/vertexfill.cpp`](../src/features/vertexfill.cpp), [`src/hooks/clothfill_hooks.asm`](../src/hooks/clothfill_hooks.asm) | `fastVertexFill`. | sites `ClothFill*`, your cfg reader |
| [`src/features/renderer.cpp`](../src/features/renderer.cpp), [`src/menuoptions.h`](../src/menuoptions.h), [`src/menuoptions.cpp`](../src/menuoptions.cpp), [`src/hooks/menuoptions_hooks.asm`](../src/hooks/menuoptions_hooks.asm), [`src/d3d9hooks.h`](../src/d3d9hooks.h), [`src/d3d9hooks.cpp`](../src/d3d9hooks.cpp) | `rendererOption`. `d3d9hooks.*` owns the `Direct3DCreate9` import slot and the device's CreateDevice / Reset / Present entries; if WoL's DLL hooks them too, keep one owner. | sites `Option*`, `ExeFolder`, `kOptionsFile` (the file the choice goes to), your cfg reader |
| [`src/features/dance.cpp`](../src/features/dance.cpp), [`src/hooks/dance_hooks.asm`](../src/hooks/dance_hooks.asm) | `danceBonusCivs`. | sites `Dance*`, your cfg reader (`Config::All`) |
| [`src/features/startingtc.cpp`](../src/features/startingtc.cpp), [`src/hooks/startingtc_hooks.asm`](../src/hooks/startingtc_hooks.asm) | `startingTC`, and the FirstTC proto hook it shares with `civFirstTC` (`InstallFirstTcProtoHook`, `UhcStartingTcProtoHook`). | unittypes, sites `FirstTcGate`, `FirstTcChunk`, `FirstTcProtoCheck`, `FirstTcSet`, `FirstTcRuleLookup`, `SetLifespanArm`, `UnitAliveSlot`, `IsA`, `WriteBytes`; the data symbol `g_uhcCivFirstTcOn` and the function `UhcCivFirstTcMatches` (defined in `civfirsttc.cpp`; without that feature, define the global as 0 and a stub that returns false); your cfg reader |
| [`src/features/civfirsttc.cpp`](../src/features/civfirsttc.cpp), [`src/hooks/civfirsttc_hooks.asm`](../src/hooks/civfirsttc_hooks.asm) | `civFirstTC`. | the startingTC files above for the shared proto hook; sites `CivTagUnknown`, `CivTagNextNode`, `CivById`, `CivOfPlayer`, `ProtoByName`, `ProtoById`, `ProtoFlag`, `RmPlaceCall`, `RmPlace`, `RmItemFootprint`, `RmNomadStart`, `TownStartQuery`, `TownStartSpawn`, `TownStartColonyLoop`, `FirstTcChunk`, `FirstTcProtoCheck`, `FirstTcSet`, `PlayerById`, `UnitById`, `UnitAliveSlot`; `WriteCall`, `UhcTraceHook` (the wrapper's trace line is written from C++); your cfg reader |
| [`src/features/transforminv.cpp`](../src/features/transforminv.cpp), [`src/hooks/transforminv_hooks.asm`](../src/hooks/transforminv_hooks.asm) | `transformInventory`. | unittypes (only with a UnitType), sites `TransformInvHook`, `TransformProtoLookup`, `TransformKbRemove`, `TransformPushProto`, `TransformKbReAdd`, `Inventory*`, `ResList*`, `IsA`, your cfg reader |
| [`src/features/notrainneartc.cpp`](../src/features/notrainneartc.cpp), [`src/hooks/notrainneartc_hooks.asm`](../src/hooks/notrainneartc_hooks.asm) | `noTrainNearEnemyTC`. | unittypes (and `OnDatabaseLoad` for `log`), sites `WorkRateTrainCall`, `TrainUpdateTrainer`, `TrainRateScale`, `FirstTcRuleLoop`, `FirstTcRuleFilter`, `PlayerById*`, `UnitById*`, `PlayerIsEnemy`, `IsA`, `IsATrue`, `NoCorpseDoppleAliveCall`; the data symbol `g_uhcBwrTrainGetter` (defined in `bwrauras.cpp`; define it yourself as `0x9BFE33` without that feature); your cfg reader (`Config::All`) |
| [`src/features/overheal.cpp`](../src/features/overheal.cpp), [`src/hooks/overheal_hooks.asm`](../src/hooks/overheal_hooks.asm) | `overhealHitpointBars`. | unittypes, sites `Overheal*`, `MaxHitpointsGetter`, `HealthRatio`, `InitialHitpointsTag`, `MaxHitpointsTag`, `IsA`, `IsATrue`, your cfg reader |
| [`src/unitpanel.cpp`](../src/unitpanel.cpp), [`src/unitpanel.h`](../src/unitpanel.h), [`src/hooks/unitpanelrow_hooks.asm`](../src/hooks/unitpanelrow_hooks.asm) | The row of the minimized interface, shared by `showGatherRate` and `overhealHitpointBars stat`; the code is in [section 4](#unit-panel-row-the-minimized-interface). | |
| [`src/datarefs.cpp`](../src/datarefs.cpp), [`src/datarefs.h`](../src/datarefs.h), [`src/hooks/datarefs_hooks.asm`](../src/hooks/datarefs_hooks.asm) | New `{name}` data refs, appended after the game's registration (call 0x5D3229 redirected). | sites `DataRefParserCtor`, `DataRefRegister`, `DataRefArrayGrow`, `DataRefFloatEval`, `BString*` |
| [`src/features/minuistats.cpp`](../src/features/minuistats.cpp), [`src/hooks/minuistats_hooks.asm`](../src/hooks/minuistats_hooks.asm) | `minUIStats`. | unitpanel (`AddUnitPanelTail`), datarefs, unittypes (types filters), sites `UnitPanelTail`, `UnitPanelMinBlockBack`, `MinBlockChoice`, `StatFillHead`, `StatFillMinGate`, `MinResistsUnitGate`, `Gadget*`, `BString*`, `CurrentUnitRef`, `MaxHitpointsGetter`, `LosGetterHead`, `MaxContained`, `IsA`, the verify-only `MinResistsArmorTest`, `AbilityAvailableTest`, `PowerUnitActionStore` and `PowerUnitActionVtable`, `unitinfo::Armors` (multiarmor), `unitinfo::HitpointsText` (overheal), your cfg reader and `ReadDataListFile` |
| [`src/features/gatherrate.cpp`](../src/features/gatherrate.cpp), [`src/hooks/gatherrate_hooks.asm`](../src/hooks/gatherrate_hooks.asm) | `showGatherRate`. | unittypes (only with a UnitType), sites `GatherTick*`, `StatPanel*`, `GatherRateStringRef`, `DataRef*`, `CurrentUnitRef`, `ProtoFlag`, `IsAbstractIndex`, `ResourceNameId`, `BString*`, `IsBuilt`, `IsA`, `WriteDword`, your cfg reader |
| [`src/features/decimalpop.cpp`](../src/features/decimalpop.cpp), [`src/hooks/decimalpop_hooks.asm`](../src/hooks/decimalpop_hooks.asm), and the cap hook in [`src/features/limits.cpp`](../src/features/limits.cpp) / [`src/hooks/limit_hooks.asm`](../src/hooks/limit_hooks.asm) | `decimalPopulation`. | sites `PopCountParse`, `PopCapAddParse`, `PopCountEffect`, `PopCapAddEffect`, `IntEffect`, `PopCapEffect*`, `TeamPopCap`, `StartPopBonus`, `Xs*`, `Ref*`, `ColorizePop*`, `BStringFormat`, `PopFormat*`, `PopLimit`; `WriteCall`, `WriteDword`, `WriteBytes`, `UhcTraceHook`; your cfg reader |
| [`src/features/bwrauras.cpp`](../src/features/bwrauras.cpp), [`src/hooks/bwraura_hooks.asm`](../src/hooks/bwraura_hooks.asm), [`src/modifiers.h`](../src/modifiers.h) | `buildingWorkRateAuras`. | sites `ModifyTypeName*`, `Bwr*`, `WorkRateResearchCall`, `WorkRateCommandResearchCall`, `WorkRateMaintainCall`, `SnareCollector`, `SnareModifierSum*`, `BuildingWorkRateGetter`; liveBuildingWorkRate's `UhcBwrGetterHook` symbol for the getter-head check (or drop that check); `WriteCall`, `Matches`; your cfg reader |

### Helpers you need

Every feature uses a few small helpers, all in the [helpers page](porting-code/helpers.md). They depend on
nothing else, so you can copy them as they are. Or keep WoL's own, as the table says. The functions in the
right column come from reading the binary: the names may differ in the source, and this mapping was not
compiled.

| This project | What it does | In WoL's DLL |
|---|---|---|
| `Site`, `sites.h` | Name, address and expected stock bytes of each range. | Nothing like it: copy the table, or the entries of the features you port. |
| `VerifyAll` | Compares live memory with the expected bytes, logs a mismatch and refuses. | Nothing like it was seen. **Keep it,** and call it before every write. |
| `Matches` | Checks one site without logging. | The same. |
| `WriteJmp` | Writes `jmp rel32`, and NOPs up to the length. | `remod::trackable_memory_patch` writes bytes: `VirtualProtect`, then `memcpy`. Build the 5 bytes, `E9` and `target - (va + 5)`, and the NOPs. |
| `WriteCall` | Writes a 5-byte `call rel32`. | The same, with `E8`. |
| `WriteDword`, `WriteBytes` | Write a constant. | `BasicMemoryPatch<int>` / `<char>`. |
| `Log`, `UhcTraceHook` | Printf-style log, and the `hook reached` line. | spdlog. `Log` takes wide strings, so point it at your logger. |
| `TRACE_ONCE` (`common.inc`) | The `hook reached` line of each hook. | Optional: delete those lines if you don't want them. |
| `Config::First`, `All`, `Int` | The key's first line, every line, or an integer. | `IUHCConfig`. `broadsideMuzzleLimit`, `noTrainNearEnemyTC`, `danceBonusCivs` and the dodge sound keys read every line; `abilitySlots` an integer. |
| `Apply…` returning `Outcome` | One function per key. | `BaseFeature`: put the body in the feature's install method. |
| `RequestAbstractUnitType`, `OnDatabaseLoad` | Registers a type, and calls a feature on every data load. | [See below](#extra-abstract-unit-types). |
| `AddWorldTick`, `AddActionTagHandler`, `FloatingText`, `AddUnitPanelRow`, `AddDeathObserver`, `AddDestroyObserver`, `AddKillObserver`, `AddResearchPayer`, `AddTechFlagHandler`, `AddCardTagHandler` | The hooks several features share. | Nothing like them. Copy them once: never add a second `jmp` at their sites. |

A `trackable_memory_patch` restores its bytes when it is destroyed, so keep the patch objects alive for the
life of the game.

## 3. Building the hooks in WoL's DLL

- **x86 only.** The game is a 32-bit process.
- **MASM.** The hooks are `.asm` files for `ml.exe`, with `.model flat, c`. The C++ side declares
  every shared symbol `extern "C"`:
  - the hook procedures, such as `UhcHealNonIdleHook`;
  - the globals, such as `g_uhcHealNonIdleType`;
  - the `__stdcall` callbacks, such as `UhcRegisterAbstractUnitTypes`;
  - for `damageOverTime` and `damagePropagation`, the two `__fastcall` wrappers, which the hooks reach through the
    pointer variables `g_uhcTakeDamage` (the shared TakeDamage wrapper of `takedamage.cpp`) and `g_uhcWorldUpdate`
    (the shared world update wrapper of `worldtick.cpp`), so MASM never needs their decorated names. The trampolines
    `UhcTakeDamageStock` and `UhcWorldUpdateStock` go the
    other way: C++ casts their addresses to function pointers. `customHotkeyContexts` reaches its
    two `__fastcall` wrappers the same way (`g_uhcHotkeyFindContext`,
    `g_uhcHotkeyDeactivateAll`);
  - for `techRenameEffect`, no MASM is involved in the effect's methods: they are `__fastcall`
    C++ functions in a vtable the DLL fills;
  - one data symbol links two features: `g_uhcBwrTrainGetter`, defined in `bwrauras.cpp` and
    called by `notrainneartc_hooks.asm` (`call g_uhcBwrTrainGetter`, an indirect call through the
    variable);
  - startingTC and civFirstTC are linked both ways: `startingtc_hooks.asm` reads
    `g_uhcCivFirstTcOn` and calls `UhcCivFirstTcMatches` (stdcall), both defined in
    `civfirsttc.cpp`, and `civfirsttc.cpp` calls `InstallFirstTcProtoHook` and
    `FirstTcProtoHookInstalled` from `startingtc.cpp`;
  - civFirstTC's map placement wrapper `UhcRmPlaceObjectDef` is a `__fastcall` C++ function that
    `WriteCall` targets directly; no MASM is involved.
- **Build setup:** WoL's DLL is built with MSVC 14.16 (VS 2017 15.9):
  - a Visual Studio project: enable **Build Dependencies → Build Customizations → masm**, then add the
    `.asm` files;
  - CMake: `project(... LANGUAGES CXX ASM_MASM)`, as in this repository's `CMakeLists.txt`.
  - With `/SAFESEH` (the x86 default), pass `/safeseh` to `ml.exe` too.
- **Object names.** With CMake, don't give a `.asm` file the same base name as a `.cpp`: the object goes in
  a subfolder that `ml.exe` doesn't create, and the build fails with A1000.
- **Inline assembly instead of MASM** also works (`__declspec(naked)` functions; MSVC x86 only).
  Keep two things:
  - continuations and engine calls go through absolute addresses stored in data
    (`jmp dword ptr [label]`, `call dword ptr [label]`);
  - each hook re-executes the stolen instructions exactly as the `.asm` comments say.
- **A relocatable DLL is fine:** WoL's uses DYNAMIC_BASE. The exe has no ASLR, so its addresses are fixed,
  and the DLL's own symbols are relocated by the loader.

## 4. Each feature's contract

What each hook expects and must preserve. The `.asm` files repeat this in their comments; the reasoning is
in [how-it-works.md](how-it-works.md#4-the-features). Each section starts with a link to its code.

### Extra abstract unit types

Code: [helpers](porting-code/helpers.md#extra-abstract-unit-types).

- **Why:** the exe registers a fixed list of abstract unit types, compiled into it. Any other `<UnitType>`
  in `protoy.xml` is dropped silently. `healNonIdle` needs its marker
  (`AbstractHealNonIdle` by default) to exist as a type, and so does every other key that takes a
  `<UnitType>` when it is given a new name.
- **API:** `RequestAbstractUnitType(name, &id)`. The first call installs the hook at `0x51BA31`.
  Call it from `UHCMain`, before the game loads its data.
- **The hook** runs at the end of FUN_0051A5DC, on every data load, with EDI = database:
  - for each requested name it looks the name up (`0x58E685` hash bucket, `0x40295B` find);
  - if the name is missing, it adds it with `0x5E3549(table, name, &id)`, where
    `table = database+190h` and `id = [database+194h]`. IDs must be dense;
  - it writes the ID to the caller's variable on every load;
  - it then re-executes `pop edi; pop esi; mov al,1; pop ebx` and jumps to `0x51BA36`.
- **In WoL's DLL:** it reads `data\uhc\customabstracttypes.xml` always, through a patch at `0x51BA2B`, just
  before this hook. So:
  - the hook can stay: its `jmp` at `0x51BA31` does not touch WoL's patch, and it runs after it;
  - or use WoL's registration, and skip this one. Then add each marker name to that file. Two conditions:
  - the name must be registered before the protos load, so the proto loader sets its bit;
  - its ID must reach the feature's variable (`g_uhcHealNonIdleType`, `g_uhcLifespanType`, …) on
    every data load.

### healNonIdle

Code: [healing](porting-code/healing.md#healnonidle).

- **Global:** `g_uhcHealNonIdleType`, the marker's unit type ID. It may also hold a proto ID.
  While it is -1, both hooks run the stock code.
- **Is-a test:** `0x44D7FA`, `bool thiscall(proto, typeId)`. The healer's proto is
  `[unit+5Ch]`. The result is in AL only.
- **Heal tick hook** at `0x9E0C79`, in FUN_009E0B53:
  - entry state: EDI = target, ESI = heal action, healer at `[esi+10h]`. ECX is free, since the
    stolen `mov ecx,[edi+58h]` overwrites it;
  - marked healer: jump to `0x9E0C9F`, the heal path;
  - any other healer: re-execute `mov ecx,[edi+58h]; test ecx,ecx`. Jump to `0x9E0C9F` if ECX is
    zero, else to `0x9E0C80`, the stock busy tests.
- **Automatic search hook** at `0x9CD9C7`, in FUN_009CD865. It replaces `call 44F1A7h`:
  - entry state: ECX = the candidate's action manager, ESI = candidate, healer at `[ebp+4]`;
  - marked healer: AL = 1;
  - any other healer: AL from the stock call, with ECX unchanged;
  - both continue at `0x9CD9CC` (`test al,al`).
  - **Both hooks are needed.** With the tick hook alone nothing changes: the search never starts a
    heal on a busy unit, so the tick hook is never reached.

### smartHealTargets

Code: [healing](porting-code/healing.md#smarthealtargets).

- **Globals:** `g_uhcSmartHealTypes[8]` (type or proto IDs, -1 until the data loads),
  `g_uhcSmartHealTypeCount`; the search state (healer, best and first candidate, count) is private
  to `smartheal.cpp`.
- **Range hook** at `0x9CDA36` (5 B, `call 7FCF2Dh`): ECX = healer, `[esp]` = candidate,
  `[esp+4]` = range; ESI = candidate, EBP = owner (healer at `[ebp+4]`). Call 0x7FCF2D (thiscall,
  `ret 8`); if AL: `UhcSmartHealConsider(healer, candidate)` with every register kept; then jump
  to `0x9CDA3F` (never to the accept path).
- **Pick hook** at `0x9CDA58` (5 B, `pop esi / pop ebx / pop edi / xor al,al`): `UhcSmartHealPick
  (healer)`; a unit: ESI = it, jump to `0x9CDA62`; none: re-execute the four instructions, jump to
  `0x9CDA5D`.
- **Score** (smallest wins, compared in this order): index of the first listed type the unit's
  proto is of (0x44D7FA; none: the type count), the stock ratio 0x45F295, (Δx² + Δz²) between
  `[unit+14h]`/`[unit+1Ch]` and the healer's, the unit ID `[unit+10h]`. Never a pointer.
- **Coexists** with `healNonIdle` (0x9CD9C7, same loop, other site).

### dodgeAnyUnit, dodgeSoundSet and criticalSoundSet

Code: [combat](porting-code/combat.md#dodgeanyunit-dodgesoundset-and-criticalsoundset).

- **Global:** `g_uhcDodgeType`, the marker's unit type ID (or a proto ID). While it is -1 the
  proto hook runs the stock code.
- **Proto hook** at `0x49ACE5`, in FUN_0049ACAA (`bool thiscall(unit)`, the dodge test):
  - entry state: ESI = the unit hit, ECX = database, EBX = its player, EDI = `[world+7Ch]`;
  - marked unit (`0x44D7FA([esi+5Ch], type)`): restore ECX and jump to `0x6A249C`, the stock dodge
    path (tech `ypDodge`, 15 % roll, floating text, sound);
  - any other unit: re-execute `mov eax,[esi+5Ch]; mov eax,[eax+4]` and jump to `0x49ACEB`, the
    stock compares with the three `ypMonkJapanese` IDs. ECX must still hold the database.
- **Log wrapper** (only with `log`): the `call 49ACAAh` at `0x49B023` is redirected to a function
  that calls `0x49ACAA` with the same ECX, logs the unit when AL = 1 and returns AL. The caller
  continues at `0x49B028` (`test al,al`).
- **Sound hooks** replace a `push imm32` of a sound set name and push another name instead:
  - `0x6A2628`, ESI = the unit that dodged; continue at `0x6A262D`;
  - `0x6A2A9A`, EBX = the attacking unit (non-null there); continue at `0x6A2A9F`;
  - preserve ECX (the game object, used by the call `0x4AA24C` that follows); EAX and EDX are
    free. The pushed pointer must stay valid until the call returns; the rules' strings live as
    long as the DLL.
- **Marker registration:** through the abstract unit types above. The sound rules register
  their type names the same way, which returns the existing ID for a proto or stock type.
- **dodgeChance** uses the same proto hook. At `0x49ACE5`, `[esp]` is the caller's EDI (saved by
  `push edi` at `0x49ACDD`), which at the only call, `0x49B023`, is the action's damage info
  `[ebp+24h]`; its byte `+5` is the hit's damage type (`Hand` 0, `Ranged` 1 in stock, by name in
  `[db+44h]`, count `[db+48h]`, name at `[entry+4]`). The hook saves ECX, calls the decision and
  leaves:
  - no rule matches: as above (the marker's path or the stock compares);
  - a rule matches: its tech must be active (`0x94AF27([world+7Ch], [[esi+44h]], tech)`), then
    `0x407CE7(0C66588h, 2, 999)` < percent × 10; dodged → `0x6A24FC` (ESI, EBX and the frame as at
    the hook; EDI is reloaded there), hit → `0x49AD0F`.
  - Resolve tech names (`0x600BE1`) and damage type names after each data load, never per hit by
    name, and draw only for chances strictly between 0 and 100 %, so every machine draws the same.

### hcShipmentPointFallback

Code: [buildings](porting-code/buildings.md#hcshipmentpointfallback).

- **Globals:** `g_uhcGatherFallbackTypes[64]` (proto IDs; -1 = skip, -2 = `FirstTC`) and
  `g_uhcGatherFallbackCount`.
- **Name resolution:** on the first call of the hook, through `0x5A2346`
  (`thiscall(database, name)` → proto ID), with database = `[[C66234h]+140h]`. `FirstTC` (any
  case) becomes -2 before any lookup, also when the database is null. This happens once per
  process, so every game in a run must use the same data.
- **The hook** at `0x669E2E` sits on the "nothing found" exit of FUN_004C6B9E, after the stock
  search of its ten fixed types (TownCenter at `0x4C6BF1`, then nine in the cold chunk
  `0x669804..0x669E2C`).
  - Entry state: ESI = the unit query object, `[esp+10h]` = home city, `[esp+18h]` = store
    flag. EBX, EBP and EDI are free, because the epilogue pops them.
  - An entry of -2 is tested before -1 and before any query: `push [esp+10h]` (the home city),
    `call UhcGatherFirstTcUnit`; a non-null result goes to EDI and the hook jumps to `0x4C6CB2`;
    null goes to the next entry.
  - For each configured proto it repeats the stock block at `0x6698B4..0x669963`:
    - the same query calls (`0x453618`, `0x45356D`, `0x4532B4`, `0x453484`, `0x453A36`);
    - the same unit lookup in the world;
    - the same three checks: `vtbl+A4h`, `0x44DDB4`, `0x4802C6 != 1`.
  - Found: EDI = the unit, then jump to `0x4C6CB2`. That stock path stores the unit's ID in
    `[hc+18Ch]` when the store flag is 1, and returns the unit.
  - Nothing found: re-execute `pop ebp; pop edi; pop esi; xor eax,eax` and jump to `0x669E33`.
- **`const char* __stdcall UhcGatherFirstTcUnit(const char* hc)`** (C++, changes EAX, ECX and
  EDX only):
  - world = `[[C66234h]+13Ch]`; null world or null `[hc+8]` → null;
  - player ID = `[[hc+8]]`; player = `0x44CB21(world, id)`; null → null;
  - FirstTC = `[player+4F0h]`; < 0 → null; unit = `0x44CC6D(world, FirstTC)`; null → null;
  - owner `[unit+44h]` null or `[[unit+44h]]` != player ID → null (a converted FirstTC);
  - `0x85302C(hc, unit)` false → null; else the unit.
  - It writes no game state: the store = 0 callers (the command panel) may call it every frame.
    Its log line is written only when the chosen unit changes for that player (a log-only array
    of 32 IDs, reset when the world pointer changes).
- **Dependency:** `FirstTC` finds something new only when a non-`TownCenter` unit can be FirstTC
  (`startingTC` or `civFirstTC`); without either line in the cfg the DLL logs a warning and still
  applies the key.

### detonationDeath

Code: [combat](porting-code/combat.md#detonationdeath). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags), and `AddDeathObserver`, in the
[helpers](porting-code/helpers.md#death-observers).

- **Sites:** a `call` at `0x493D8F` (to `0x4B4F70`), the kill queue drain's call of the kill handler. It is written once by
  `deathobservers.cpp`, which runs every key's observer (`AddDeathObserver`, in `kFeatures` order) before the stock
  handler; `annexFacing` adds its observer there too. Check it against your DLL first.
- **The blast on screen:** no site is written. After the area damage the key calls the terrain impact `0x4CB11C`
  (`thiscall(projectile, point)`, `ret 4`) with a zeroed record of 70h bytes holding the action at `+10h` and the point
  at `+64h`; for `<DetonationImpactEffect>` it reads the effect with `0x58F017` (`thiscall([[0C66234h]+0BB8h], &text)`,
  the node's text field `[node+14h]`) at the data load and passes a stand-in action whose `+70h` is that ID. A unit with
  an obstruction radius (`[proto+88h]` or `[proto+8Ch]`) of 1.5 m or more gets one call per point of a grid over its
  footprint (`round(2r / 3)` per side, 2 to 3, within ±0.75 r along `[unit+38h]` and `[unit+20h]`). The area damage's
  ninth argument is 1, so its victims play no hit or pain sound; the damage does not read it.
- **The delete calls:** `0x7CD0CF` (HP setter `0x4820A1`) and `0x7CD0DC` (kill queue `0x4B4DC2`) are `call`s to the
  asm hooks of `detonation_hooks.asm`: each pushes ECX (the unit), then EDI (the delete command) and ECX for the
  helper, pops ECX and `jmp`s to the stock callee. Bit 3 of the command's flag bits (`[[cmd+58h]] & 8`, size
  `[cmd+5Ch]`) marks the trigger `Kill`. A knockout is proto flag 123 (`[[proto+50h]+0Fh] & 8`).
- **Test:** the tag on a proto: when one dies, what stands around it takes the action's damage, and the action's impact
  effect (or the tag's) plays there.

### lowHitpointHeal

Code: [combat](porting-code/combat.md#lowhitpointheal), with the hit point losses, the world tick, the saved markers, the
proto tags and the tech subtypes of the [helpers](porting-code/helpers.md#hit-point-losses).

- **No site of its own:** the shared add-HP hook (`0x4823A3`, 8 B), which calls the loss observers for a negative amount,
  and the world tick (`0x481A57`). Never heal inside the first: the loss is not applied yet.
- **The heal:** `0x4820A1` (`thiscall(unit, float, 0)`), after the step, for a unit with hit points above 0.
- **The cooldown:** a marker of stat 72h, word 0 `0x4C484801`, word 1 the game time of the last heal, word 2 the uses (low
  byte) and the tenths of a second kills took off (the rest), word 3 a spread heal's hit points as a float. The transform
  in place (`0x9C754C`) drops it: copy the words before and write them after.
- **`survive`:** the stock cap argument of TakeDamage (`0x49B3D9`, the 7th) lowered to the unit's hit points less 1.
- **`killReduces`:** the killing blow at `0x4D4F37`, with the attacker.
- **Test:** `Damage Unit Percent` 95 on a Halberdier: back to 100 % in the same step; again 5 s later: it stays at 5 %.

### passiveAbilities

Code: [combat](porting-code/combat.md#passiveabilities), with the hit point losses, the kill, death and transform observers,
the ROF reads, the world tick, the saved markers, the proto tags and the tech subtypes of the
[helpers](porting-code/helpers.md#hit-point-losses).

- **Site:** the `call 49B323h` at `0x49B146` (5 B) calls our function instead, with the same frame (`ECX` = the unit, two
  stack arguments, `ret 8`, the armor in `ST0`). It calls the getter and applies the two armor stats.
- **Markers:** stat 74h; modifiers of ours: stats 4Ah, 4Bh and 4Ch. No other code may use them.
- **Test:** `stat="Damage" below="0.5"` 1.5 on a Halberdier, `Damage Unit Percent` 60: its hits on a House go from 36 to 54.

### movingAttack

Code: [combat](porting-code/combat.md#movingattack), with the world tick, the proto tags, the tech subtypes and the ROF
filters of the [helpers](porting-code/helpers.md#hit-point-losses).

- **No site of its own:** the world tick (`0x481A57`). Everything else is called.
- **The shot:** `0x499422` (`bool thiscall(unitAction, unit, target, float unread, byte, launchData)`) with a zeroed unit
  action of your own: `+4` the tactics action, `+8` = -1, `+10h` the unit, `+14h` the target's ID, `+58h` = -1; no launch data.
- **Which units:** the current action `[[unit+58h]+24h]` of type 8 or 9 (`+60h`): a move order, alone or in a group.
- **The wait:** read `[[unit+58h]+0B8h]` and `+0BCh`, write them with `0x48FA69`. Without it, a unit that stops fires twice.
- **The rider's gesture:** the attached models `[visual+24h]` (count `+28h`) that show the unit's animation get the attack's,
  `[action+58h]`, with `0x4264C3`; then `GrannySetControlRawLocalClock` (`[0xB8486C]`) on the control that is new in the
  model instance `[[piece+1Ch]+24h]` sets its place. Start it before the shot by the horse's own `Attack` tag: animation entry
  `0x4226D6(file, animation)`, its clips (vtable `0xB9A788`), the clip's tags (`+34h`, count `+38h`: type `+0` = 5, share
  `+4`), its length `0x422CAD(entry, clip file)`. Keep every choice of a shot apart from the gesture: it is only drawn.
- **The search `0x4A1C55` counts from the unit's centre,** the range from its edge: search some metres further than the range.
- **Test:** a mounted unit with a pistol rides past enemies: they lose hit points and it does not stop. Then a horse archer: the
  bow is drawn before the arrow leaves.

### broadsideAim

Code: [combat](porting-code/combat.md#broadsideaim), with the world tick, the action tags and the cfg reader of the
[helpers](porting-code/helpers.md#world-tick).

- **Sites:** the `push` at `0x4CEBA1` (5 B, `68 6C 1D BA 00`), shared with `broadsideMuzzleEffect`: one hook serves both. The
  Granny sample slot `0xB847AC`, shared with `turretArc`. The rest is called: `0x48A9EF`, `0x4A1C55`, `0x489ECC`.
- **Only drawing:** never write the muzzle the hook gets at `[esp+0ACh]`: the launch reads it afterwards. The matrix at
  `[esp+1Ch]` is a copy and may be moved.
- **Linked bodies:** take `[visual+6Ch]` for the forward when it is not zero, or the guns point wrong while the unit turns. To
  ease the unit's turn, turn that vector and the matrices at `[visual+7Ch]` with it, or the body and its team come apart.
- **Test:** with `log`, an enemy walks past: the angle follows it and stops at the tag's degrees, and every shot leaves within
  2 cm of the muzzle at rest.

### impactBoneFix

Code: [combat](porting-code/combat.md#impactbonefix).

- **Sites:** the two `call 407272h` at `0x4BE21E` and `0x4BE88D` become `jmp`s to the hooks. Each hook calls
  `0x407272` itself with the arguments already pushed (it is `thiscall`, `ret 1Ch`), then, if AL is not 0, calls
  `UhcFixDummyAxes(type, esp, firstAxis)` with EAX, ECX and EDX saved; the type is EDI at the first site and EBX at
  the second, the axes at `[esp+24h]`/`[esp+20h]`, `[esp+30h]` and `[esp+40h]` after the call. Then `jmp` to
  `0x4BE223` / `0x4BE892` (the stock `test al,al`).
- **The impact dummy type:** `[[0D6F678h]]`, read at each call (it is set at data load).
- **Test:** a model with impact bones scaled by 100 and an impact element whose `particleset` names an `.xml`: the
  splinters show at the building's size.

### customImpactTypes

Code: [combat](porting-code/combat.md#customimpacttypes).

- **Names:** the hook at `0x59F464` replaces `pop edi / pop esi / or eax,-1 / pop ebx / ret`; EBX is the name's
  string object, compared with `0x443C10` (`thiscall(string, const wchar_t*, 0, -1)`, 0 when equal).
- **Entries:** at `0x5FEC74`, EBX = the type, `[esp+20h]` = the impact effect, `[esp+14h]` = the entry; a stock type
  runs the stock add, a custom one goes to the DLL's list. Continue at `0x5FEC89`.
- **Weights:** at `0x5FEC99` (EBX = the effect; `0x5FEBE1` jumps there too), the stock `call 5FE8CDh`, then the DLL's
  sums. Continue at `0x5FECA0`.
- **Spawn:** at `0x49D86E` and `0x4CB30D`, ECX = the effect and the 8 arguments pushed, the type 4th. A custom
  type is spawned by `UhcSpawnCustomImpact(effect, args)`, which lends the list to slot 14 for one stock call; the
  hook then drops the 8 arguments (`add esp,20h`). Continue at `0x49D873` / `0x4CB312`.
- **Test:** a custom name in a `.dmg` and an element of that name in the compiled `.impacteffect.xmb`: its particle
  set plays on the hit.

### damageOverTime

Code: [combat](porting-code/combat.md#damageovertime).

- **State, all in `damageovertime.cpp`:**
  - the attachments read from the data, keyed by (attacker proto ID, action name index): X's
    name, then its proto ID, the stack limit (1..100, default 1), the snare factor (none by
    default) and the tick colour (none by default);
  - the running poisons, keyed by (unit ID, attachment proto ID, attacker player): attacker unit
    ID, next tick, end, the stacks (end times in expiry order) and the last hit's options;
  - the "Attaching" name index.

  The poisons live in a `std::map`, so every machine walks them in the same order.
- **Tag hook** at `0x5FA11E`, in FUN_005F98A0, over `test eax,eax; je 5FD4EDh`, shared with
  spreadAnyAccuracy (`actiontags.cpp`, written once by `AddActionTagHandler`):
  - re-execute the test: on EAX = 0 (the `ModifyExclusive` compare matched), jump to `0x5FD4ED`;
  - otherwise, only when `[esp+C0h]` is `0x5FA213` (a `protoy` `<ProtoAction>`) or `0x5FA623` (a
    `.tactics` `<action>`), call `UhcActionTag(tagName = ESI, node = EDI, proto = [esp+C4h],
    action = [esp+C8h], returnAddress = [esp+C0h])` inside `pushad`/`popad`, which calls each
    handler with the tag name, the child's text (the UTF-16 string at `[node+14h]`), the proto,
    the action and the source;
  - then jump to `0x5FA126`, the next child. damageOverTime's handler takes only `<ProtoAction>`
    tags: `AttachProtoUnit`, `AttachMaxStacks`, `AttachSnare` and `AttachTickText`
    (case-insensitive).
- **TakeDamage hook** at `0x49B3D9`, a `jmp` to the shared wrapper `UhcTakeDamage` (`takedamage.cpp`, written once
  by the first key that adds a handler or an observer):
  - `float __fastcall(unit, unused, 13 stock arguments)`, so it pops 34h bytes and returns in
    st0, exactly like the stock thiscall function;
  - it asks the handlers (`damagePropagation`), else calls the stock function through `UhcTakeDamageStock`
    (`sub esp,8Ch; jmp 49B3DFh`), then calls the observers with the damage dealt;
  - damageOverTime's observer: when damage was dealt, it adds a stack to the poison (dropping expired stacks, then the
    oldest at the limit) and, for a new poison with `AttachSnare`, snares the unit. Projectile and
    area damage reach it with the launcher's proto ID and action, one call per damaged unit.
- **World update hook** at `0x481A57`, a `jmp` to the shared wrapper `UhcWorldUpdate`
  (`worldtick.cpp`, written once by `AddWorldTick`, whichever key comes first):
  - `bool __fastcall(world, unused, int, int deltaMs)`, `ret 8`, result in AL;
  - it calls the stock update through `UhcWorldUpdateStock` (`sub esp,0Ch; push ebx;
    push ebp; jmp 481A5Ch`), then each registered tick in kFeatures order; damageOverTime's
    applies the due ticks when `world == [[C66234h]+13Ch]`;
  - each tick calls the **stock** TakeDamage (the trampoline, not the wrapper) with multiplier =
    the stacks alive at the tick's time (TakeDamage scales the computed damage by it) and p8..p13
    = `0, 0, 1, 1, -2, 1`, but with p11 = 0 when the attacking unit is gone (its ID no longer
    gives a unit; a dead unit's body keeps it). With p11 = 1, TakeDamage's army code (0x6A3253)
    reads the attacking unit with no null check, so a tick on an AI army unit would crash;
  - after a tick that is not the last, `AttachSnare F` calls
    `0x4DD22D(unit, 0, F, -1f, -1f, 0, 2, ROF + 250, -1, -1, 1)` when `vtbl+90h` says the unit can
    move; `AttachTickText` shows `-N` through `floatingtext.cpp` (interface only, off with
    `noticktext`);
  - another game drops every poison: a jump of the world's step count `[world+F8h]` (normally +1
    per update), game time going back, another world pointer, or a new data load.
- **Engine calls:** `0x5A2346` (proto ID by name), `0x45311B` (a player's copy of a proto), unit
  `vtbl+A4h` (alive), `vtbl+90h` (can move), `0x4DD22D` (the snare), the floating text of
  `floatingtext.cpp`; for the log only, `vtbl+34h` (speed) and the army flag 37h. The layouts read (unit, world, player, action set, action, the
  action-name table) are listed in [engine-symbols.md](engine-symbols.md), "Damage and poison".
- **If WoL's DLL already hooks TakeDamage or the world update,** call this feature's logic from
  your own wrapper instead of installing a second `jmp` at the same entry: `VerifyAll` would
  refuse the second patch anyway.

### spreadAnyAccuracy

Code: [combat](porting-code/combat.md#spreadanyaccuracy).

- **State, all in `spread.cpp`:** the values read from the data, a `std::map` keyed by (proto ID
  `[proto+4]`, action name index `[action+4]`) of `SpreadFactor` and `MaxSpread` (default 0.25 and
  5.0), cleared by `OnDatabaseLoad`; the marker type ID; two globals `g_uhcSpreadFactor` /
  `g_uhcSpreadMax` that hold the stock values except during the miss hook's call.
- **Tag handler** on the shared tag hook (see damageOverTime): `MaxSpread` (0..100) and
  `SpreadFactor` (0..10), case-insensitive, from both sources; an action whose name index is still
  -1 (a tag before `<name>` in a tactics file) or a value that does not parse is logged and ignored.
- **Hit hook** at `0x499890` (9 B: `cmp ebx,2; je 4CEF7Bh`). EBX = the roll's result (1 also for
  `PerfectAccuracy`), ESI = the projectile, EDI = the tactics action, `[esp+0E8h]` = the shooting
  unit. EBX = 2 jumps to the miss hook. Otherwise `bool __stdcall UhcSpreadForceMiss(shooter,
  action)` (inside `pushad`/`popad`) tests the shooter's proto `[unit+5Ch]` for the marker
  (0x44D7FA); true sets EBX = 2 and jumps to the miss hook, false jumps to `0x499899`.
- **Miss hook** at `0x4CEF7B` (7 B over the stub). Both entries (`0x499893`, now the hit hook, and
  `0x6A4BCA`, a failed lead) have the launch's frame and EBX = 2. It calls
  `UhcSpreadSelect(unitAction = [esp+18h], shooter = [esp+0E8h])`, which puts the action's values in
  the globals; then `lea eax,[esp+28h]; push eax; mov ecx,esi; call 4CEF8Ch` as the stub did; then
  `int __stdcall UhcSpreadDone()`, which restores the globals and returns the result to store: 2,
  or 3 (a ground shot, the `TargetGround` mode, which deals the attack where it lands) for a
  marked shooter. The hook writes it into `popad`'s EBX slot and jumps to `0x499899`
  (`mov [esi+20h],ebx`).
- **Radius hook** at `0x4CF00B` (27 B) in FUN_004CEF8C, ST0 = d: `fmul [g_uhcSpreadFactor]; fst
  [esp+0Ch]; fcomp [g_uhcSpreadMax]; fnstsw ax`; if r > MaxSpread, `[esp+0Ch] = MaxSpread`; jump to
  `0x4CF026` (the stock `r > 1e-6` test and the two draws). The x87 stack is empty on leaving.
- **Ground hook** at `0x4C4DEC` (7 B: `mov [esi+20h],3`), where a `TargetGround` shot leaves its lead with no roll, in the
  launch's frame. It re-executes the store; for a marked shooter (`UhcSpreadMarkedGround(shooter = [esp+0E8h])`) it calls
  `UhcSpreadSelect`, FUN_004CEF8C on the impact point `[esp+28h]` and `UhcSpreadDone`, all inside `pushad`/`popad`. The
  shot stays a ground shot (3). It continues at the stock `jmp 4998A7h` at `0x4C4DF3`.
- **Precalc gate** at `0x4997AE` (8 B: `test al,al / je 4998A7h`, the test of the cfg var `ballisticPrecalcHits`, EBX = the
  unit action). It re-executes the test: AL ≠ 0 continues at `0x4997B6`; otherwise a marked shooter
  (`UhcSpreadIsMarked`) goes on into the block at `0x4997B6` too, and any other unit skips it at `0x4998A7`.
- **Instant hook** at `0x4A9455` (7 B: `mov [esi+20h],1`, before the stock `jmp 4998A0h`), where an `InstantBallistics`
  shot leaves the precalculated block (the `jne` at `0x499801` is the only branch to it). It re-executes the store;
  `UhcSpreadInstantSelect(projectile, unitAction, shooter, target)` returns AL = 1 for a marked shooter with a target,
  and then the hook calls FUN_004CEF8C on `[esp+28h]` and `UhcSpreadInstantDone(projectile, point)`, which remembers the
  shot by its projectile unit's ID and puts the stock values back. It continues at `0x4998A0`; the instant launch
  `0x4A958F` (verify only) copies the point to `[projectile+70h]`. The mode stays 1.
- **Applier hook** at `0x49BE95` (6 B: `sub esp,1D8h`), the head of the attack applier FUN_0049BE95,
  `thiscall(projectile, targetId, point)`, `ret 8`, which every projectile hit and landing calls.
  `UhcSpreadApply(projectile, &targetId, &point)`, inside `pushad`/`popad`, may rewrite both arguments and the mode
  `[projectile+20h]`; the hook then re-executes `sub esp,1D8h` and continues at `0x49BE9B`:
  - a remembered instant shot of a live marked shooter whose point `[projectile+70h]` is inside the target's
    obstruction is a stock hit; otherwise, with `<DamageArea>`, mode 3, target -1 and a copy of the point (the area
    damage lands there), and without it, the target becomes the unit at the point, or -1 (no damage);
  - **a stray shot without `<DamageArea>`:** a ground shot (mode 3) of a marked shooter with no live target hits the
    unit whose obstruction holds the point where it lands, if any; the stock body damages it through TakeDamage.

  This head is a shared hook: a key that needs it extends this hook, never a second `jmp`. Verify only the instant
  arrival's call of the applier at `0x49C151`.
- **The unit at a point:** FUN_004A1C55 with a radius of 0.01 and `precise`, then the units at obstruction distance 0
  (vtable slot B8h); not the shooter or the projectile unit, alive (slot A4h), not of proto flag 0Ah (`0x45EE02`), not
  a Gaia unit of the type `Resource`; of several, the nearest centre in x and z, then the lowest ID.
- **World tick** (`AddWorldTick`): another game (a step count that jumps, or the game time going back) clears the
  remembered instant shots; so does every data load.
- **Engine calls:** 0x44D7FA (is-a), the stock FUN_004CEF8C, 0x4A1C55 (the spatial query), 0x44CC6D (unit by ID) and
  0x45EE02 (proto flag); reads the action-name table for the log.
- **If WoL's DLL already reads action tags at 0x5FA11E,** add these two tags to your handler instead
  of a second hook; if it changes the launch at 0x499890, the miss offset or the applier's head 0x49BE95, merge the
  logic there.

### containedUnitsROF

Code: [combat](porting-code/combat.md#containedunitsrof).

- **State, all in `containedrof.cpp`:** a `std::map` keyed by (proto ID `[proto+4]`, action name index `[action+4]`) of the
  actions with `target="ROF"`, cleared by `OnDatabaseLoad`, and its size in `g_uhcContainedRofCount`, which the hooks test
  before calling C++.
- **Tag hook:** an 8-byte `jmp` at `0x5FEE0C` (`83 7C 24 10 01 8B 45 64`: `cmp dword ptr [esp+10h],1; mov eax,[ebp+64h]`)
  in the stock `ScaleByContainedUnits` handler. EDI = the tag's node, EBP = the action, `[esp+0C4h]` = the proto,
  `[esp+0C0h]` = the parser's return address (0x5FA213 or 0x5FA623). `UhcContainedRofTag` reads the attribute with
  0x598F37 / 0x402733; it returns 0 (re-execute both instructions, continue at `0x5FEE14`) or 1 (bits 17 and 18 already
  written; continue at `0x5FA126`). This tag is a stock one, so the unknown-tag hook at 0x5FA11E never sees it.
- **ROF hooks:** five `jmp`s over a read of `[tacticsAction+34h]` and the instruction after it, each re-executed around
  `int __stdcall UhcContainedRofScale(unitAction, rof)` (inside `pushad`/`popad`): `0x4A1189` (6 B, `8B 58 34 8B 46 6C`,
  continue `0x4A118F`, unit action ESI), `0x48F8B5` (5 B, `8B 40 34 3B C3`, continue `0x48F8BA`, EBP), `0x48A821` and
  `0x48A99A` (5 B, `8B 7F 34 85 FF`, continue +5, ESI), `0x48EA0C` (5 B, `8B 76 34 85 F6`, continue `0x48EA11`, EBP).
- **No range of WoL's DLL overlaps** any of these sites (its 287 patched ranges, `wol-memdiff.txt`).

Check it in the game: put `<scalebycontainedunits target="ROF"></scalebycontainedunits>` on a Blockhouse's `RangedAttack`:
empty, it does not fire; with 2 settlers inside it fires every 1.5 s instead of 3 s.

### desperateFight

Code: [combat](porting-code/combat.md#desperatefight), with the ROF reads, the proto tags and the tech subtypes of the
[helpers](porting-code/helpers.md#rof-reads).

- **No site of its own:** a filter of the five ROF reads of `containedUnitsROF` (`0x4A1189`, `0x48F8B5`, `0x48A821`,
  `0x48A99A`, `0x48EA0C`). It divides the interval by the factor of the unit's share of hit points, `[unit+64h]` over the
  `float` of `0x480408`.
- **The tag** goes through the proto tag hook (`0x51DB0F`), the subtypes `DesperateFight`, `DesperateFightFactor` and
  `DesperateFightBelow` through the tech subtype hooks; the value of a tech is kept per player's copy of the proto and computed with `0x7F892A`.
- **Ships:** a 12-byte `jmp` at `0x4CEE84` (`8B 8E 84 00 00 00 DB 86 84 00 00 00`: `mov ecx,[esi+84h] / fild dword ptr
  [esi+84h]`, ESI the broadside's unit action), continue at `0x4CEE90` with ECX and the FPU's top holding the new ROF in ms.
- **Test:** a Skirmisher at 20 % of its hit points shoots a building every 2 s instead of 3.

### numberOfShots

Code: [combat](porting-code/combat.md#numberofshots). It needs the ROF filters of `rofreads.*` (the five reads above) and
`AddActionTagHandler`.

- **Projectiles** (option `projectiles`): a 5-byte `jmp` over `call 499422h` at `0x48F88D`, continue at `0x48F892`.
- **No reload between the burst's shots (2026-11-21):** a 6-byte `jmp` at `0x4976CB` (`83 EC 08 56 8B F1`: `sub esp,8 /
  push esi / mov esi,ecx`, the head of the reload animation's start, `thiscall(unitAction)`, AL the result), continue at
  `0x4976D1`. For a shot that does not end its burst, swap `[ua+84h]` / `[ua+88h]` for the idle animation
  `[[ua+4]+60h]` and its index `0x471D24(unit [ua+10h], anim)` (`thiscall`, `ret 4`, −1 when the model lacks it), call the
  function (its head re-executed, then `0x4976D1`), put the two words back and return its AL. Change no state: both callers
  (0x497813, 0x49A3E6) go on as stock.
- **Test:** Skirmishers with 3 shots: between the quick shots they hold the aiming pose; the third shot reloads; the shot
  times are those of the key without this hook.

### retargetInAction

Code: [combat](porting-code/combat.md#retargetinaction). It needs `AddActionTagHandler` for `<RetargetInAction>`, and
`AddRofFilter` only for its `log`.

- **Hook** at `0x487838`, in the attack unit action's update FUN_0048A330, 5 bytes (`8A 46 61 3C 19`: `mov al,[esi+61h] /
  cmp al,19h`), the branch the update takes when its target `[esi+14h]` is no unit, dead or inside another unit (jumps
  from 0x48A3D3 by way of 0x48782F, 0x48A3EA and 0x48A409; none lands inside). Entry: ESI = the unit action, EBX = 0, the
  update's saved EDI on top of the stack.
- **Retarget:** for a tagged action in state 1 (`[esi+61h]`, its attack animation) whose target ID is ≥ 0, pick the
  nearest unit within `[esi+24h]` (the range, a float) that the update itself would accept (`0x489ECC(tactic, unit,
  target, 1, !flag 0Dh, 0, 0, range)` equal to `[[esi+4]+0]`, in range by the unit's vtable `+CCh(target, range)`, seen by
  `0x48A9EF(target, player)`, alive, not inside a unit, of the tactic's `[tactic+174h]` type when it has one), write its
  ID to `[esi+14h]`, `pop edi` and `jmp 48A359h` (the update's target read, which checks it again). Otherwise re-execute
  the two instructions and `jmp 48783Dh` (`je 48A40Fh`).
- **Must preserve:** EAX, ECX and EDX on the stock path (the hook saves them around its call); one retarget per action
  and game time, so a target the update refuses cannot loop.
- **No range of WoL's DLL overlaps** 0x487838..0x48783C or 0x48A359 (its 287 patched ranges, `wol-memdiff.txt`).
- **Test:** WoL's Maxim gun with the tag against a line of infantry: after a kill the next Attack tag of the same burst
  hits another soldier (the log: `lost its target ... new target`); with the tag at 0 the burst stops at the kill.
- **An attack launched by a power** (`[esi+6Ch]` not 0, 2026-11-26): instead of 0x489ECC and the `<autoattacktype>`,
  a candidate needs a rate above 0 in the action, `0x487C45([esi+4], target)` (`float thiscall`, `ret 4`), not an ally,
  `0x484E01(the unit's player, target's player ID)` (`bool thiscall`, `ret 4`), and unless flag 0Dh an enemy
  (`[player+1D4h+4*ID]` = 2). The update itself skips the tactic test for such an attack (0x48A4C2 -> 0x4F6F61).

### handReachCharge and handChargeRetarget

Code: [combat](porting-code/combat.md#handreachcharge-and-handchargeretarget). No shared hook of this DLL; both keys use
the hook at 0x48D8A6, installed once.

- **A hand attack** is a tactics action with `<handlogic>1`: bit 9 of its flag bytes `[action+64h]` (bit count
  `[action+68h]`), set by the tactics parser at 0x5FACB3. The attack unit action (vtable 0xB96278) holds it at `[ua+4]`,
  its max range at `[ua+24h]`, its min range at `[ua+28h]` (copied at 0x4B3188..0x4B319A), its target ID at `[ua+14h]`.
- **Hook** at `0x4B2B89` (handReachCharge), 7 bytes (`8B 56 24 89 54 24 0C`: `mov edx,[esi+24h] / mov [esp+0Ch],edx`), in
  the attack's setState(0) (case 0x4B2B07), followed by `jle 4B7602h` on the flags of `cmp [esi+50h],0` at 0x4B2B85
  (keep the flags). `[esp+0Ch]` is the tolerance of the approach Move that 0x4B7474 / 0x4B3770 create next. For a hand
  attack whose `[esi+24h]` is above the threshold and whose target is ≥ 0, write the approach (`[esi+28h]` when above
  0, else 1.75, never above `[esi+24h]`) instead; `jmp 4B2B90h`.
- **Hook** at `0x48D8A6` (both keys), 9 bytes (`80 FB 01 0F 84 EC AC 01 00`: `cmp bl,1 / je 4A859Bh`), in the attack
  update FUN_0048A330's state 0 (case 0x48D878). Entry: ESI = the unit action, BL = 1 when the target is in range
  (vtable `+CCh`, 0x48A5C8). Exits: `jmp 4A859Bh` (strike), `jmp 48D8AFh` (stock not-in-range path), `jmp 48A728h` (the
  update's epilogue `pop edi / pop esi / pop ebx / add esp,8 / ret`: end this update). EAX, ECX and EDX are free: every
  exit loads them first.
- **handReachCharge, in range:** a hand attack above the threshold, engine distance (the unit's vtable `+BCh(target)`)
  above the approach: keep walking (epilogue) unless the unit moved less than 0.5 m in the last 0.5 s of game time
  (`[world+108h]`; its position `[unit+14h]`, `[unit+1Ch]`), then strike.
- **handChargeRetarget, not in range:** a hand attack whose unit moved less than 0.5 m in 1 s: query the units within
  20 m (0x4A1C55), count for each the player's units whose current action `[[u+58h]+24h]` is of type 4 or 0Fh
  (`[cur+60h]`) and targets it (`[cur+14h]`); take the nearest enemy within 12 m with `0x489ECC(tactic, unit, other, 1,
  !flag 0Dh, 0, 0, range)` equal to `[[ua+4]+0]`, seen (0x48A9EF), alive (vtable `+A4h`), and fewer attackers than
  π × ((r_target + r_unit) × √2 + reach) / (2 × r_unit × √2) (radii `[proto+88h]`/`+8Ch`); keep the old target when it
  is nearer and has room. Then `[ua+14h]` = the new ID, setState(0) (vtable `+34h`, a new approach Move), epilogue.
- **Must preserve:** the flags at 0x4B2B89; the per-attack progress record is kept by the DLL, keyed by the unit action.
- **No range of WoL's DLL overlaps** 0x4B2B89..0x4B2B95, 0x48D8A6..0x48D8B3, 0x4A859B or 0x48A728 (`wol-memdiff.txt`).
- **Test:** 20 Nowkar (4 m) charging 20 infantry: key off, every rider strikes from 3.99 m; with handReachCharge the
  first rank walks in to 1.75 m and the riders behind strike over it. 20 Hussars: with handChargeRetarget the blocked
  ones switch target (`handChargeRetarget: ... new target`).

### attackOrderApproach

Code: [combat](porting-code/combat.md#attackorderapproach). It needs `AddWorldTick`
([world tick](porting-code/helpers.md#world-tick)).

- **Sites:** one dword, the order plan's update slot `0xB866D8` (stock `CD 3A 94 00`, i.e. FUN_00943ACD): point it to a
  function that runs the pass before the stock update and then calls `0x943ACD` with the plan in ECX. If WoL's DLL already
  wraps that slot, call its function instead. Called functions, verify only: `0x943ACD`, `0x4F8607` (the plan's target),
  `0x9421EB` (the plan's completion), `0x4EFCB2` (the action manager's work order), `0x4A8E30` (the work range),
  `0x4A1B04` (a unit's line of sight), `0x4A1C55` (units near a point), `0x48A9EF` (seen by a player), `0x489ECC` (the
  attack a tactic has for a target), `0x50E36A` (the action manager's move), `0x44D7FA` (is-a: only units of the
  configured abstract types, `AbstractArtillery` by default, are handled; it needs `RequestAbstractUnitType`).
- **What it writes:** the plan's per-update start counter `[plan+6Ch]` (zeroed before its pass, as the stock update
  does at its start), the plan members' states, only through the plan's own setter (vtable `+3Ch`), and the plan's end
  (setState 0Dh); new attacks only through `0x4EFCB2` and moves only through `0x50E36A`; the leash anchor
  `[[unit+58h]+7Ch..84h]` of a unit it sends to a new target (its position).
- **A limbered `turretArc` unit that stands in state 0** out of its range gets the plan's setter with state 0 again, or a
  move (`ResumeHalted`). For what such a unit can attack, verify `0x488945` (`bool thiscall(tactic, target)`, `ret 4`),
  `0x487C45` (`float thiscall(action, target)`, `ret 4`) and `0x44CAC4` (`bool thiscall(proto, abstract type index)`, `ret 4`).
- **With `turretArc`:** `src/turretunits.h` asks it whether a unit is deployed and whether it must turn for a target. Without
  `turretArc`, make `TurretStanceOf` return `kNone`: every such rule then does nothing.
- **Test:** ten Falconets in Bombard in a line, one attack order on a wagon 3 m beyond their range: every cannon rolls to
  its range and fires within a few seconds, none slides into a formation; when the wagon dies, the order ends (`log`) and
  the cannons take the nearest wagons in sight. Ten Musketeers with the same order: no switch logged, as without the
  key. Ten Falconets and ten Musketeers with one order: the Falconets switch (all ten, also when the infantry was set
  first: the start counter), and the order goes on as stock when the wagon dies.

### powerShots

Code: [combat](porting-code/combat.md#powershots). It needs `AddActionTagHandler` for `<PowerShots>`.

- **Hook** at `0x4B7766`, 8 bytes (`84 C0 0F 85 83 80 FD FF`: `test al,al / jne 48F7F1h`), followed by `jmp 48CF7Bh`;
  reached only by the jmp at 0x48EA9D, after an Attack tag of a power-launched attack asked the power manager
  `0x6EDB7E(unit ID, ability record, &a, &b)` whether the ability is ready (AL). Entry: EBP = the attack unit action,
  EBX = 0, the event handler's frame intact.
- **Decision:** AL ≠ 0, `jmp 48F7F1h` (the shot). Else, for an action of the unit's proto with `<PowerShots>N`, a power
  use `[ebp+6Ch]` ≠ 0, state `[ebp+61h]` 1 and a shot count `[ebp+68h]` from 1 to N − 1: `jmp 48F7F1h`; otherwise
  `jmp 48CF7Bh` (no shot).
- **Must preserve:** EAX, ECX and EDX around the call (the hook saves them); nothing else is live but the frame.
- **No range of WoL's DLL overlaps** 0x4B7766..0x4B7772, 0x48EA3D..0x48EAA1, 0x48F7F1 or 0x48CF7B (`wol-memdiff.txt`).
- **Test:** the explorer's "Hammer Fanning" (`SharpshooterAttack`, three Attack tags) on a 5000 HP guardian: 2250 damage
  a use with `<PowerShots>3`, 750 without; with `retargetInAction` three 270 HP guardians fall in one use.

### attackTargetLock

Code: [combat](porting-code/combat.md#attacktargetlock). It needs `AddActionTagHandler` for `<TargetLock>`.

- **Hook 1** at `0x48A585`, 8 bytes (`3B 01 0F 85 B9 AD 05 00`: `cmp eax,[ecx] / jne 4E5346h`), in the attack update
  FUN_0048A330. Entry: EAX = the name index of the attack the tactic would use now, ECX = the action under way, ESI = the
  unit action, EDI = the target, EBX = 0. The same index: `jmp 48A58Dh`. Another one: `jmp 48A58Dh` too for a tagged
  action in state `[esi+61h]` 1 with flag 15h set (its shot not fired yet), else `jmp 4E5346h`. Save EAX, ECX and EDX.
- **Hook 2** at `0x48A5CD`, 6 bytes (`83 7E 34 01 8A D8`: `cmp dword ptr [esi+34h],1 / mov bl,al`), after the range
  question of vtable `+CCh`. The hook moves AL to BL; for a "no" on a tagged action in state 1, 0Ch or 15h it asks the same
  function with `[esi+24h]` + M: a "yes" sets BL = 1; a "no" in state 1 with flag 15h set leaves through `jmp 48BFC7h`
  (setState(0) and the update's epilogue). Otherwise it does the compare again and `jmp 48A5D3h`, where a `jbe` reads its
  flags.
- **Must preserve:** EBX, ESI, EDI and the frame; after hook 2, EAX, ECX and EDX are dead.

### groupKeepsPace

Code: [combat](porting-code/combat.md#groupkeepspace). It needs `OnDatabaseLoad`, `AddEvenPace`
([even pace](porting-code/helpers.md#even-pace)) and `InTow` of `towbend.cpp`.

- **Test:** every live member of the group is of a listed proto, and its current tactic (`[manager+0A8h]`) is named `Limber`, or it has
  none of that name (`towbend::InTow` in `src/features/towbend.cpp`). A group: member IDs `[group+98h]`, count `[group+9Ch]`; a
  formation: `[formation+8]`, `[formation+0Ch]`. An ID is looked up in the world (`[[0xC66234]+13Ch]`: units `[world+0Ch]`,
  count `[world+10h]`, index `id & 0x3FFFF`, `[unit+10h]` must be the same ID).
- **Pace hook** at `0x4FAAA5` (10h bytes: `fld [esp+4] / fmul [0BA0BD4h] / fstp [esi+80h]`), continuing at `0x4FAAB5`: ESI =
  group. All listed: skip the three.
- **Ahead hook** at `0x6A9DAF` (6 bytes, `fmul [0C29E30h]`), continuing at `0x6A9DB5`: ESI = group, ST0 = the pace. All
  listed: multiply by 0.7f. The test must leave ST0 alone.
- **Slots handed out:** the call at `0x4FB50F` (5 bytes, stock target 0x4FB634, ECX = ESI = group, the result is not read)
  goes to a function that calls 0x4FB634 and then `UhcGroupNearSlots(group)`.
- **Slots put in place:** `0x4FBBED` (5 bytes, `jmp 4F961Bh`): call `UhcGroupNearSlots(group)` with ESI = group, then
  `jmp 4F961Bh`. EAX, ECX, EDX and the flags are dead there.
- **Hold hook** at `0x9DF2FD`, the head of FUN_009DF2FD (`void thiscall(group, int memberId, float seconds)`, `ret 8`), 8 bytes
  (`53 57 8B 7C 24 0C 8B D9`: `push ebx / push edi / mov edi,[esp+0Ch] / mov ebx,ecx`), re-executed, continuing at
  `0x9DF305`. ECX = group. All listed: write 0.1f over the seconds, `[esp+8]` at entry.
- **Attack hook** at `0x943E3A` (0Eh bytes: `fld [esp+18h] / fsub [0B856C8h] / fstp [esp+20h]`), continuing at `0x943E48`: EDI = the
  unit. A listed one with one tactic (`[[proto+44h]+14h]` = 1): skip the three. EAX, ECX, EDX and the flags are dead there.
- **What `UhcGroupNearSlots` writes:** the member IDs in the planned slots `[group+0B4h]` and the placed ones
  `[group+0C0h]` (counts `[+0B8h]` and `[+0C4h]`, 3Ch bytes a slot, `+0` the ID), and the places `+18h` and `+20h` of the
  placed ones. It returns when both arrays do not hold the same IDs yet.
- **With `towTurn`:** when the team of a member that is not deployed stands more than 1 m ahead of it, the function also runs for a group that is not all listed,
  and only moves its rows apart there, along the group's way `[group+20h]`, `[group+28h]` (`SpreadRows`).
- **`inTow <ahead> <behind>`** at the end of a line does the same for its units.
- **Test in game:** 12 `GatlingCamelDeployed` in a line, ordered to a point 90° to one side: they walk on as a column, none
  walks round the others, and the group stays at its full pace.

### hitchToMove

Code: [combat](porting-code/combat.md#hitchtomove).

- It needs `AddWorldTick` ([world tick](porting-code/helpers.md#world-tick)).
- **Hook** at `0x6AA3AA` (6 bytes, `fld [0C01BFCh]`), in FUN_004F9E05: ESI = the member, EBP = the group, ST0 = the metres it
  has left. For a listed unit whose tactic has no speed, and that was not deployed by a later order than the group's: `fld` 2.0f and go on at `0x6AA3C8`. Otherwise the stock load and `0x6AA3B0`.
  EAX, ECX, EDX and the flags are dead at both. The test must leave ST0 alone.
- **In range already:** before loading 2.0f, ask 0x489ECC (`int thiscall(tactic, unit, target, 1, 1, 0, 1, -1.0f)`, `ret 1Ch`) with
  the first target of the unit's order; 0 or more: the stock load.
- **Pointer:** the call at `0x5967D6` (5 bytes, `call 47C884h`: `int thiscall(unit actions, id, proto, player, vector*, bool within
  range, 0, 0)`, `ret 1Ch`; the unit is `[ECX+4]`) goes to a function with the same arguments. For a listed unit whose answer is
  not an attack, it asks again with 0 for "within range" and gives that answer only when it is 15.
- **Test in game:** a `Fahrpanzer` in Bombard ordered to attack a House 34 m away: it hitches up, goes to 29.5 m and fires. In Bombard,
  the pointer shows the sword over a House 100 m away.

### keepModeChange

Code: [combat](porting-code/combat.md#keepmodechange).

- **Time hook** at `0x4F6D1D` (9 bytes, `01 46 68 8B 46 68 3B 46 6C`: `add [esi+68h],eax / mov eax,[esi+68h] / cmp eax,[esi+6Ch]`),
  in the update of a change of tactic, FUN_004F6CA5; ESI = the action. All three are re-executed, the note is taken after the
  first, and the flags of the `cmp` must reach the continuation `0x4F6D26`. ECX and EDX are dead.
- **Show hook**, shared with `hitchBehind` (`modechange.*`), at `0x4F7D0E` (10 bytes, `8B 4E 10 56 50 E8 ...`: `mov ecx,[esi+10h] / push esi / push eax /
  call 48713Ch`), in its first update; ESI = the action, EAX = its animation, `[esi+70h]`. It continues at `0x4F7D18`, or at `0x4F7D3A` when the clip goes on. EAX, ECX, EDX
  and the flags are dead at both.
- **Test in game:** a `Fahrpanzer` in Bombard, eight right clicks on a House 80 m away in one second: it leaves 4 s after the first one.

### modeCheer

Code: [combat](porting-code/combat.md#modecheer).

- **Replaced call** at `0x6AAD29` (5 bytes, `E8 A6 2F DF FF`: `call 49DCD4h`, verified from `0x6AAD13`); ECX = the unit, one argument on the
  stack, the string `Cheer`, `ret 4`. The new function asks `0x49DCD4` for `<tactic>_cheer`, then for the stock name when that
  gives -1. The tactic's name: `[unit+58h]+0A8h` its number, `[[unit+5Ch]+44h]+10h` the unit's tactics, `+8` of the tactic the index in
  the names at `[[0C66234h]+140h]+1FF0h`.
- **Test in game:** six `Falconet` in Bombard that kill nine enemies worth 12 points each while ten or more of theirs live: they show
  `Bombard_cheer`, not `Cheer`.

### hideInactiveMode

Code: [combat](porting-code/combat.md#hideinactivemode).

- **Row hook** at `0x996A2D` (10 bytes, `83 7D 58 00 0F 84 ...`: `cmp [ebp+58h],0 / je 996FEDh`); EBP = the unit. Re-executed; to `0x996A37`,
  or to the function's end at `0x996FED` when no tactic of the unit is active. EAX, ECX and EDX are dead at both.
- **Button hook** at `0x996C0F` (6 bytes, `85 DB 74 15 85 C0`: `test ebx,ebx / je 996C28h / test eax,eax`); EBX = 0 for the mode in use, EAX =
  its tactic or 0, EBP = the unit. To `0x996C17` (another mode, with a tactic), `0x996C28` (shown) or `0x996F9C` (left out). ECX and EDX
  are dead at the three, EAX at the last two.
- **Test in game:** choose a `Falconet`, then a `Cohete` whose tactic `Limber` has `<active>0</active>`: the row `Tactics` goes.

### fadeAttached

Code: [combat](porting-code/combat.md#fadeattached). It needs `AddWorldTick`.

- **Hook** at `0x40E52D` (5 bytes, `E8 FD EB FF FF`: `call 40D12Fh`), in the loop that draws the models hung on a model; ECX = EDI = the hung
  model's visual, EBX = its place in the list, EBP = the visual it hangs on, and two arguments on the stack, which the call takes
  off. It continues at `0x40E532`. EAX, ECX and EDX are dead there; EBX, EBP and EDI are not.
- **Test in game:** a `Fahrpanzer` goes to Bombard near the camera: its horse fades as it goes off, and nothing else does.

### hitchBehind

Code: [combat](porting-code/combat.md#hitchbehind). It needs `AddWorldTick`, the Granny sample hook of `grannyhooks.cpp`, and `InTow` and `Placed` of
`towbend.cpp`. With a third value it needs the show hook of [`keepModeChange`](#keepmodechange) too (`modechange.*`): there it writes the other clip to `[action+70h]`.

- **Replaced call** at `0x4F7513` (5 bytes, `call 4F7389h`, verified from `0x4F7509`), where a change of tactic ends; ECX = the unit's actions, one
  argument on the stack, the new tactic, `ret 4`. Call the stock function first.
- **Called, verify only:** `0x48CE2D` (`void thiscall(unit, const float place[3])`, `ret 4`) and the unit lookup by ID; with a third value the
  string calls and the animation lookup `0x49DCD4`, as `fadeAttached` does.
- **Test in game:** an `IMPlasenciaCannon` with the pack's clips, from Bombard to Limber: the gun does not move, and at the end the unit is 1.74 m
  farther back and looks to the rear. Then the Bombard button: the same, back to its first place. Hitched up again, an attack order on something
  ahead swings the gun round to it, and the unit does not turn.

### turretArc

Code: [combat](porting-code/combat.md#turretarc). It needs `AddWorldTick`, and `grannyhooks.*` (in the same section):
the owner of the `GrannySampleModelAnimations` import slot.

- **Facing hook** at `0x48AA9F`, the head of FUN_0048AA9F (`bool thiscall(unit, Vector* point)`, `ret 4`, the unit turns
  to face a point), 6 bytes (`83 EC 18 56 8B F1`: `sub esp,18h / push esi / mov esi,ecx`), re-executed, continuing at
  `0x48AAA5`. When the key keeps the facing: `mov al,1 / ret 4`.
- **Launch hook** at `0x4995D5`, in the projectile launch FUN_00499422 where every way of finding the shot's start meets,
  9 bytes (`D9 44 24 28 68 00 00 A0 40`: `fld dword [esp+28h] / push 40A00000h`), re-executed, continuing at `0x4995DE`.
  Entry: EBX = the attack unit action, EDI = the unit, the start (world) at `[esp+1Ch]`, the aim point at `[esp+28h]`.
- **IAT slot** `0xB847AC` (`GrannySampleModelAnimations`): written only if it still holds what `GetProcAddress` gives
  for `_GrannySampleModelAnimations@16` (WoL's DLL leaves it alone in `wol-memdiff.txt`: that range only shows the
  loader's resolved imports). If WoL's DLL wraps that import, chain the two.
- **Must preserve:** ECX and EDX at the facing head (saved around the call; EAX is the return value when the facing is
  kept), every register at the launch (`pushad` / `popad`).
- **Deploy hook** at `0x4F6CDB`, in the update of a change of tactic (unit action type 2Ah), 6 bytes (`8B 0D 34 62 C6 00`:
  `mov ecx,[0C66234h]`), re-executed, continuing at `0x4F6CE1`; while the unit turns on its feet it leaves at `0x4F6D30`
  (`pop esi / add esp,8 / ret`). ESI = the action; EAX, ECX, EDX and the flags are dead at both places.
- **No range of WoL's DLL overlaps** 0x48AA9F..0x48AAA4 or 0x4995D5..0x4995DD (its 287 patched ranges, `wol-memdiff.txt`).
- **Data:** `<Turret tracking="always" maxTurnAnglePerSecond="240">90</Turret>` on the attack, and the aim file of the
  model (aoe3-blender-tools' `make_gun_camel.py`).
- **Test:** the gatling camel pack: a target 45 degrees to one side turns the gun, not the camel (the log: `aims at
  45.0 degrees (arc 90): the gun turns`), the tracers leave the turned muzzle; a target behind turns the camel.

### bufferedFileReads

Code: [game-files](porting-code/game-files.md#bufferedfilereads).

- **IAT hooks:** six KERNEL32 slots of the exe: `CreateFileA` `0xB842A4`, `CreateFileW` `0xB84304`, `ReadFile`
  `0xB8424C`, `SetFilePointer` `0xB84244`, `CloseHandle` `0xB84330`, `DuplicateHandle` `0xB843A0`. Each slot
  must still hold the address `GetProcAddress` gives for that function, or nothing is written. If WoL's DLL
  wraps one of these imports, chain the two.
- **What is buffered:** a handle opened for reading only, without `FILE_FLAG_OVERLAPPED` or
  `FILE_FLAG_NO_BUFFERING`, on a disk file. Every other handle passes through.
- **Must preserve:** the game receives the same bytes, and the position it sees is the one it asked for. The
  `verify` argument checks this against the file.
- **Why it can differ between players:** it changes how the bytes are fetched, not which bytes.
- **The design:** [how-it-works.md](how-it-works.md#bufferedfilereads).

### fastVertexFill

Code: [game-files](porting-code/game-files.md#fastvertexfill).

- **Hook** at `0x40D523`, in the cloth flag draw FUN_0040D25B, 8 bytes (`jmp` + 3 NOP) over `mov ecx,[esp+18h] / mov
  edx,[esp+4Ch]`. It replaces the two fill loops that follow, up to `0x40D654`:
  - entry state: EAX = half the vertex count of the lock, ESI = the flag manager, EDI = the source buffer's index,
    `[esp+14h]` rows (above 0), `[esp+18h]` columns, `[esp+4Ch]` the locked pointer, `[esp+50h]`, `[esp+54h]`,
    `[esp+58h]` the U scale, V scale and V offset (floats), `[esp+70h]` the byte "front side only"; the x87 stack is
    empty;
  - call `void __stdcall UhcClothFillRecords(front = [esp+4Ch], back = front + EAX*20h, src = [esi+edi*4+3Ch], pitch =
    [esi+14h], columns, rows, uv = esp+50h, frontOnly)`;
  - `jmp 40D655h` with EBX, ESI and EDI as they were; EAX, ECX, EDX and EBP are free.
- **The routine:** per row and column, the source vertex `src + (pitch*row + column)*20h` (8 dwords) gives the front
  vertex (dwords 0 to 5 copied; `fld uv[0] / fmul [src+18h]`; `fld uv[1] / fmul [src+1Ch] / fsub uv[2]`) and, unless
  `frontOnly`, the back vertex (dwords 0 to 2 copied; dwords 3 to 5 `fld [src+k] / fmul [0B856B8h] / fstp`; the U and V
  results stored a second time from the same register).
- **Must preserve:** the bytes in the lock. Keep the float operations on the x87 stack, in that order: with SSE, or
  with `a*b - c` reordered, the last bit can differ from stock. Never read the locked pointer.
- **`verify`:** hook `0x40D659` (6 bytes, `mov ecx,[0C66044h]`, continue at `0x40D65F`; it is also the target of the
  `jle` at `0x40D51D`), keep the stock loops (re-execute the two instructions and `jmp 40D52Bh`), and compare.
- **Why it can differ between players:** it writes vertex data only; the bytes are the stock ones.
- **The design:** [how-it-works.md](how-it-works.md#fastvertexfill).

### menuOptions

Code: [game-files](porting-code/game-files.md#menuoptions).

- **What it adds:** an Off / On entry of the options menu per key named on its line (`bufferedFileReads`,
  `fastVertexFill`, `fastLastInLine`), through the same registry and hooks as `rendererOption` (below); fields
  `OptionBufferedReads`, `OptionFastVertexFill` and `OptionFastLastInLine` in `data\options.xml`, the snippet in the [modding guide](bug-fixes.md#menuoptions).
- **When:** after the cfg is read and before any key applies: for each named key, the stored choice (`<key> on|off` in
  `uhc-options.cfg`), else the key's own line (present: on, absent: off), removes the key's lines (off) or adds an empty
  one (on without a line). The keys then apply as usual. In a DLL whose keys read the cfg each on their own, do the same
  before they run.
- **A live switch** (`displayedRange`, field `OptionDisplayedRange`, a CheckBox; `overlappingGroups` and `filledDecals` are others): never removed from the cfg; the key
  applies and reads the choice, and the setter hook calls it on each new one, so the rings come or go at once. In
  `displayedRange`, a flag read first by the world tick and the ghost observer: off, they take down what they hung and
  draw nothing.
- **Why it can differ between players:** only keys that change nothing of the simulation can be named.

### filledDecals

Code: [interface](porting-code/interface.md#filleddecals).

- **What it adds:** the selection circle of every player's unit is always drawn, and a selected unit shows it filled. A
  live switch of `menuOptions` (field `OptionFilledDecals`, a CheckBox); without it, always on when the key is in the cfg.
- **Two calls redirected** to one hook, `0x45D272` and `0x4BD225` (`call 44E641h`, ECX = the selection, one stack
  argument, `ret 4`, the answer in AL). There EBP is the unit and EDI its decal. With the switch off, jump to `0x44E641`.
  Else call it, and for a unit that has a circle write a texture handle to `[[EDI+84h]]` and answer 1:
  - not selected: `[def+18h]`, with def = `[[[unit+60h]+0A8h]+38h]`; def null or a handle below 0: the stock answer;
  - selected: the handle of `<name>_filled`, with the name at `[[[0C66044h]+6A8h+4]+4*handle]+4` and the handle from
    `0x58E3EB(manager, name, 0, 0, -1)`. Look for `art\<name>_filled.ddt` first: the function never fails.
- **Who has a circle:** owner `[unit+44h]` with ID over 0, hit points `[unit+64h]` over 0, a proto (`[unit+5Ch]`) with flag
  0Ch, of type `UnitClass`, `AbstractWagon` or `Herdable` and not `Building` (`0x44D7FA(proto, type)`). Keep the answer per
  proto: the hook runs for every unit in view in every frame.
- **The pictures** are new files (`wol-fixes/filled-decals`, made by a tool from the stock ones).

### overlappingGroups

Code: [interface](porting-code/interface.md#overlappinggroups).

- **What it adds:** a unit can be in several control groups. A live switch of `menuOptions` (field
  `OptionOverlappingGroups`, a CheckBox); without it, always on when the key is in the cfg.
- **Three calls redirected**, each hook with the arguments and the return of the function it stands for:
  - `0x931A50` (`call 4716FCh`, ECX = the selection, one stack argument, `ret 4`): the group is the caller's second
    argument, `[esp+24h]` at the hook's entry. Point `[selection+48h]` at an array of ten lists of which only the
    group's own is real and the rest are empty (`{0, 0, 0}`), call `0x4716FC`, put the pointer back.
  - `0x8EB846` (`call 92FC1Ah`, `ret 0Ch`): call it, and remember which of the ten lists have the unit's ID.
  - `0x8EB8E7` (`call 93197Bh`, `ret 8`): call it; if the group's list now has the new unit, append its ID to the other
    lists remembered (`0x401F74(list, &id)`).
- **Why it can differ between players:** the lists are local, and the network commands of the three functions are sent as
  in the stock game.

### rendererOption

Code: [game-files](porting-code/game-files.md#rendereroption).

- **The menu's option:** WoL's `data\options.xml` gets a DropDown field whose `<name>` is `OptionRenderer`, with two
  `<value>` lines (DirectX 9 first, Vulkan second); the snippet is in the
  [modding guide](bug-fixes.md#rendereroption). The options menu's registry (`menuoptions.*`, shared with
  `menuOptions`) gives each registered name an ID beyond the 93 options of the exe's table (`0x55480001` + its slot)
  and serves it from the DLL with four hooks; each tests `ID - 0x55480001 < count` as one unsigned compare:
  - `0x9322A1` (5 B, `jmp`): EDI = the name (may be null), ESI = settings+234h; call
    `int __stdcall UhcMenuOptionLookup(name, settings)` (the option's ID for a registered name when `[settings+24h]` = 1,
    else -1) with EAX as its result, `pop edi`, `pop esi`, `jmp 9322A6h`;
  - `0x6B794B` (5 B): EAX = the ID; for an option `mov al,2; ret 4`, else `xor al,al; ret 4` with EAX as it came;
  - `0x6B7676` (5 B): ECX = the ID, `[esp+8]` = out; for an option store its value in `*out`, `mov al,1; ret 8`, else
    `xor al,al; ret 8` with ECX as it came;
  - `0x518B26` (5 B): EDI = the ID, `[esp+10h]` = the value; for an option call `UhcMenuOptionSet(slot, value)`, then
    `pop edi; mov al,1; pop esi; ret 8`, else the stock `pop edi; xor al,al; pop esi; ret 8`.

  For CheckBox fields and the in-match flag (2026-11-25), three more, each 5 bytes, in their own group:
  - `0x6B77B6` (the bool getter 0x402CE9's out-of-range return): ECX = the ID, `[esp+8]` = a byte out; for an option
    mark it as a CheckBox, write 0 or 1, `mov al,1; ret 8`, else `xor al,al; ret 8` with ECX as it came. The type hook
    then answers 5 (bool) for a marked option instead of 2;
  - `0x518CC2` (the bool setter 0x518C7C's failure return, the same frame as 0x518B26): `UhcMenuOptionSet(slot, low
    byte of [esp+10h] != 0)`, then as above;
  - `0xA41710` (the flag test 0xA41707's out-of-range return): EAX = the ID, `[esp+8]` = the mask; for an option
    `al = ((flags & mask) & 0F0h) != 0`, `ret 8`, the flags 40h for a live option; else `xor al,al; ret 8` with EAX
    as it came.
- **The store:** the choice goes to a file of the DLL (`uhc-options.cfg`, a line `renderer dx9|vulkan`) at once, not to
  the profile. If WoL's DLL has its own settings file, it can keep it there.
- **The switch:** in the DLL's start function, before the game's entry point: with Vulkan, set `DXVK_LOG_PATH`,
  `LoadLibraryExW("<exe folder>\dxvk\d3d9.dll", LOAD_WITH_ALTERED_SEARCH_PATH)` by full path, and put its
  `Direct3DCreate9` (behind a wrapper that falls back to the stock one on null) in the import slot `0xB84164`, which
  must still hold `GetProcAddress(GetModuleHandle("d3d9.dll"), "Direct3DCreate9")`. The wrapper sets `DXVK_CONFIG`
  before it calls DXVK: nothing when `fastVertexFill` replaced the cloth fill loops in this run
  (`FastVertexFillActive()`), `d3d9.cachedWriteOnlyBuffers = True` when it did not, or the key's `conf=`.
- **The start-up screen's coin:** when DXVK's `Direct3DCreate9` answers, write `31 D2 90 90 90 90 90 90 90 90 90 90`
  (`xor edx,edx` + 10 `nop`) over the 12 bytes at `0x538B60` (stock `8B 57 30 C1 E2 07 81 C2 84 00 00 00`, checked at
  apply and again just before the write; anything else: log and leave it). That is the size of the loading screen's
  vertex buffer Lock in 0x538B14: 0 locks the whole buffer, so DXVK uploads the coin's quad, which the game writes past
  the stock range. 0x538B14 runs once per start. In WoL's exe this is file offset `0x138B60`; WoL's DLL changes
  `0x538A3E` and `0x538A59` (the loading picture count), not these bytes.
- **The safety net:** write a marker file before Vulkan is used; delete it at the first `Present`; a marker found at the
  next start means that start never drew a frame: store and use DirectX 9.
- **Must preserve:** the game's own option IDs go through the stock instructions; the profile is not touched.
- **Why it can differ between players:** it changes which library draws, not what the game computes; the x87 control
  word of the main thread stays as with stock Direct3D 9.
- **The design:** [how-it-works.md](how-it-works.md#rendereroption).

### modelCacheLimit

Code: [game-files](porting-code/game-files.md#modelcachelimit).

- **Sites:** the imm32 `1C9C380h` (30,000,000) of the two `cmp dword [esi+306Ch],1C9C380h`, at `0x46C043` (the
  instruction at `0x46C03D`, then `ja`) and `0x6E017A` (the instruction at `0x6E0174`, then `jbe`). The DLL checks
  the ten bytes of each instruction and writes the number of bytes (`MB × 1,000,000`), or `0FFFFFFFFh` for no limit.
  No hook. In WoL's exe these are file offsets `0x6C043` and `0x2E017A` (the `.text` section, file offset = VA −
  `0x400000`).
- **Log option:** a world tick reads the cache's loaded bytes `[[0C66240h]+910Ch]` (`mgr+306Ch`, mgr =
  `[0C66240h]+60A0h`, the `ecx` of FUN_0041CA8F's only call at `0x4056EA`) and logs each new 50 MB step.
- **Must preserve:** the compares stay unsigned; a budget below 30 MB is refused.
- **Why it can differ between players:** what the cache holds already differs between players in the stock game (it
  follows each one's camera); the key only changes when the local machine frees a model file.
- **The design:** [how-it-works.md](how-it-works.md#modelcachelimit).

### dmgPartBoneFix

Code: [game-files](porting-code/game-files.md#dmgpartbonefix).

- **Site:** `0x658C18` in the part declaration FUN_004F0187, after its "Invalid bone name" error: `84 DB` (`test
  bl,bl`), `74 1E` (`je 658C3Ah`), then the reload's argument setup and the call `0x658C35` of the model loader
  FUN_0046D7C3 on the loaded model. Verify the 34 bytes up to `0x658C3A`.
- **Without log:** one byte, `74` → `EB` at `0x658C1A` (the `je` becomes `jmp`). In WoL's exe that is file offset
  `0x258C1A`.
- **With log:** a 5-byte `jmp` at `0x658C18` to a hook that, when `bl` is set, reads the bone text `[[esp+44h]+4]` and
  the model name `[edi+4]` (UTF-16 game strings), logs them, and leaves through `jmp 658C3Ah`; with `bl` clear it goes
  there at once. Preserve every register around the log call (`pushad`).
- **Must preserve:** the continuation `0x658C3A` (it frees the error string and jumps back to `0x4F0246`, which
  reloads `ebx` and clears `ebp`).
- **Why it can differ between players:** it changes when a model file is loaded again and whether a damage part
  finds its bone: drawing state, which already differs between players (model detail, what each camera drew, the
  order the bone names were met). Inferred, not traced: no simulation value reads a model's bone map.
- **The design:** [how-it-works.md](how-it-works.md#dmgpartbonefix).

### xsErrorLog

Code: [game-files](porting-code/game-files.md#xserrorlog).

- **Sites:** a 6-byte `jmp` at `0x43A3A4` (`81 EC 04 08 00 00`: `sub esp,804h`), the head of the reporter FUN_0043A3A4,
  `void cdecl(log, file, line, format, ...)`, continue at `0x43A3AA`; and a 6-byte `jmp` at `0xA5667F` (the same bytes),
  the head of FUN_00A5667F, `void cdecl(log, format, ...)`, which carries Error 0003, continue at `0xA56685`. Verify only
  the stock formatter `0x435D99` (`51 8B 44 24 0C 57`), which the C++ side calls.
- **The hooks:** both reporters are cdecl, so EAX, ECX and EDX are free at the head. Each hook passes the address of the
  first argument to `UhcXsReport` / `UhcXsMessage` (stdcall), which format the message with `0x435D99` into a 1 KB buffer
  and write it to the log, then re-executes `sub esp,804h` and jumps to the continuation. The stock body still runs: it
  prints only through the callback at `[log]`, which the shipped game leaves empty.
- **Changes:** nothing in the game; at most `maxLines` lines (default 200), then one line that says it stopped. Neither
  reporter runs in a clean game.
- **Test:** an XS file with an error: the log shows the file, the line and the message.

### dataLint

Code: [data](porting-code/data.md#datalint). It needs `AddActionTagHandler`, `OnUnknownModifyType` and
`OnUnknownTechSubtype`, in the [helpers](porting-code/helpers.md) (action tags, modify types, tech subtypes), and
`OnDatabaseLoad`.

- **Sites,** all on code that runs only while the data loads. Each hook does what the stock code there does and only
  records a name:
  - a 5-byte `jmp` at `0x5FCB61` (`68 B4 0E 00 00`: `push 0EB4h`), the failure of the `<UnitType>` handler `0x5F62D4`:
    EDI = the name (0 for an empty node), `[esp+14h]` = the proto; re-execute the push, continue at `0x5FCB66`;
  - an 8-byte `jmp` at `0x5F62A2` (`84 C0 74 16 8B 54 24 14`: `test al,al / je / mov edx,[esp+14h]`), after the proto tag
    table's find in the proto parser `0x5F611D`: a found tag continues at `0x5F62AA`; an unknown one (ESI = its name,
    EBX = the proto) is recorded and goes to the next child at `0x5F62BC`;
  - a 6-byte `jmp` at `0x5FA202` (`0F 84 89 26 00 00`: `je 5FC891h`), a `<ProtoAction>` whose action is not in the
    proto's set: recorded, then `0x5FC891`; an existing action continues at `0x5FA208`;
  - the `call` at `0x61FE4A` (`E8 B3 FE FF FF`, of the tech parser `0x61FD02`), the last thing the data load reads: the
    hook swaps only the return address, calls the parser, then writes the summary and returns;
  - the shared `<Tech>` node hook (`OnTechNode` in `src/techtags.*`): a 7-byte `jmp` at `0x61FDB8`
    (`8B F0 8B CE 8B 51 18`), the tech parser's loop over the tree's nodes, which calls each observer with the node
    (EAX), re-executes the three instructions and continues at `0x61FDBF`; dataLint keeps the node to name the tech;
  - a 6-byte `jmp` at `0x6205E9` (`0F 84 DB 18 00 00`: `je 621ECAh`, setData false in the effect parse): recorded with
    the node EDI, then `0x621ECA`; otherwise `0x6205EF`. This range is inside `TechRenameEffectParse`, which
    `techRenameEffect` verifies, so dataLint is applied after it;
  - a 5-byte `jmp` at `0x65BC56` (`68 12 05 00 00`: `push 512h`, an unknown effect type): recorded, then the push, and
    continue at `0x65BC5B`.
- **Shared sources:** the action tag hook, the ModifyType name hook and the Data subtype hook. Each can fail beside
  another DLL that holds its site; the key still applies with the rest and logs how many of the three it has.
- **Changes:** nothing in the game. Each name is kept once, with its count and the first proto or tech; at the end of the
  load the log gets at most 40 lines per kind (all of them with `log`), and with `file` the whole report goes to
  `dataLint.txt`, next to the log.
- **Known tags:** a new tag that a key reads goes in `kKnownTags`, or dataLint reports it as unknown.

### multipleInstances

A tool for testing: WoL's players don't need it, so it has no code page. Its code is `src/features/instances.cpp`.

- **IAT hook** on `CreateSemaphoreW`, slot `0xB843F0`. The slot must hold the `GetProcAddress`
  address when the feature applies; if WoL's DLL also wraps that import, chain the two.
- **Only the call with return address `0x55A18B`** (the single-instance check, stock name
  `Global\Age3`) gets `-` and an FNV-1a hash of the exe's lowercase folder appended. Every other
  call passes through unchanged.
- **`background`** installs a `WH_CBT` hook for the calling thread. It must run on the game's main
  thread, before the game creates its first window: the loader's `UHCMain` does. A DLL that
  initializes elsewhere must target the main thread's ID instead. The hook creates top-level windows
  with `hwndInsertAfter = HWND_BOTTOM`, wraps their window procedure to keep that z-order, and
  refuses every `HCBT_ACTIVATE`.

### lanAutoStart

Its code is `src/features/lanautostart.cpp` ([code page](porting-code/game-files.md#lanautostart)). It writes
nothing in the exe, so it needs no hook of its own, only a per-frame callback on the main thread.

- **A callback after each D3D9 `Present`**, on the game's main thread (`AddD3D9Observer` here). A DLL
  with its own present hook calls `AfterPresent` from it; a timer thread would not do, the UI is not
  thread safe.
- **The action** comes from the command line (`+uhcLanHost`, `uhcLanJoin="<address>"`,
  `uhcLanRules=N`) when the cfg line has no argument. Read it at start with `GetCommandLineW`.
- **The join wait** reads the dialog's own pending answer (`[dlg+1B0h]`, `[dlg+1B4h]`, the game clock
  0x402DFF) so it never presses Connect while the game is still waiting for the last one.
- **It calls only stock routines**, each verified first (sites `Lan*`, `BStringFromWide`,
  `BStringFree`), and checks the vtables of the login screen (`0xB95788`) and the LAN dialog
  (`0xB8CE10`) before it touches them. If WoL's DLL changes the LAN screen's code, those checks fail
  and the key does nothing.

### liveBuildingWorkRate

Code: [buildings](porting-code/buildings.md#livebuildingworkrate).

- **Global:** `g_uhcBwrLog`, 1 with `log`. Without `log` the hook calls nothing.
- **Getter hook** at `0x9BFE33`, the entry of `float thiscall(unit)`:
  - entry state: ECX = the unit, `[esp]` = the return address into one of the four callers, x87
    stack empty;
  - with `log`, call the logger inside `pushad` / `popad` (it compares `[[ecx+68h]+28h]` with
    `[[ecx+5Ch]+0D0h]` as dwords and changes no game state);
  - re-execute `mov eax,[ecx+68h]; test eax,eax` (for EFLAGS) and jump to `0x9BFE3E`
    (`mov eax,[ecx+5Ch]; fld dword ptr [eax+0D0h]; ret`);
  - on return: ST0 = the proto's rate, EAX = the proto (stock: the building data, when there is
    one), every other register and EFLAGS as in stock.
- **Callers' contract:** each of the four callers writes EAX before reading it (sites
  `WorkRate*Call`). A caller you add that reads EAX after the call gets the proto.
  `buildingWorkRateAuras` and `noTrainNearEnemyTC` later redirect or replace these calls, but their
  hooks still call the getter, so this hook keeps running.
- **Without a hook:** `74 04` → `EB 04` at `0x9BFE38` gives the same result with no log.
- **TrainPoints hooks** at `0x9EA1FA` (Train) and `0x9E27E4` (Maintain), the heads of the two
  fraction functions, `void thiscall(action)`:
  - entry state: ECX = the action, `[esp]` = the return address (0x9EA4B8 / 0x6AB269), x87 stack
    empty; the caller reuses ECX after the call;
  - `pushad`, call the refresh (stdcall, the action), `popad`; re-execute `fld [ecx+64h]; fcomp
    [0C3755Ch]` (Train) or `fld [ecx+6Ch]; fcomp [0C37468h]` (Maintain); jump to `0x9EA203` /
    `0x9E27ED` (`fnstsw ax`);
  - the refresh, Train: skip when the entry count `[a+74h]` ≤ 0; trainer `t = [a+10h]`, player
    `[t+44h]`, proto ID `[[a+70h]]`; `p = 0x45311B(player, id)` (thiscall), skip when null; points
    = `[p+6Ch]`; when `0x44D063(t, 9Eh)` (`YPForceTrainAtBaseTrainPoints`) and the database
    `[[0C66234h]+140h]` gives `b = 0x45316E(db, [p+8])` non-null, points = `[b+6Ch]`; write
    `[a+64h]` when the bits differ;
  - Maintain: proto ID `[a+64h]`, count `[a+68h]` (skip when ≤ 0), points = (float)(count ×
    `[p+6Ch]`) rounded once, or `[b+6Ch]` not multiplied with the flag; write `[a+6Ch]`.
  - Keep the progress (`[a+68h]` / `[a+70h]`) as it is: a unit already past the new points
    finishes on that tick, as research does in stock.
  - `maintainWaitForPop` verifies the Maintain call 0x6AB264 as stock bytes, so hook the callee,
    not the call.

### transformSpan

Code: [techs](porting-code/techs.md#transformspan). It needs `AddWorldTick`, in the [helpers](porting-code/helpers.md#world-tick).

- **Sites:** the vtable slots `0xB96B64` (value `0x622822`) and `0xB96B9C` (value `0x7FBBAF`), and the `call` at `0x7FBC79`
  (`E8 CE B8 1C 00`). Check them against your DLL first: a key that wraps the same call must share it.
- **Saved games:** stats 60h and 61h carry the markers, and `veterancyBonus` uses 62h. A key of yours that uses them must take other numbers.
- **Test:** a tech with the attribute: the units return at the end, and in a saved game too.
### hcTargetTechs

Code: [techs](porting-code/techs.md#hctargettechs).

- **Sites:** a 5-byte `jmp` at `0x620C2F` (`56 8B 74 24 08`), the head of the flag reader, through the shared
  `AddTechFlagHandler` ([tech flags](porting-code/techs.md#tech-flags), since 2026-11-23: `quickArrivalCards` reads
  its flag there too); a `call` at `0x94D0AE` (to
  `0x94DAE1`); a 6-byte `jmp` at `0x94DCB2` (`53 55 8B 6C 24 0C`) and a 7-byte one at `0x94DDEA`
  (`53 55 57 8B 7C 24 10`). Check them against your DLL first.
- **Test:** a tech with the flag: the enemy's units change, the owner's do not.

### perCivEffects

Code: [techs](porting-code/techs.md#perciveffects).

- **Sites:** a 5-byte `jmp` at `0x6205EF` (`8B C6 5E 5F C3`), the success tail of the effect parse, which the hook
  re-executes (`mov eax,esi / pop esi / pop edi / ret`); 6-byte `jmp`s at the heads of the apply dispatcher `0x7F7E97`
  and of the effect removal `0x7F8168` (both `64 A1 00 00 00 00`, `mov eax,fs:[0]`). Verify only: `0x6204B1` (the
  parse's call in the `<Effect>` handler, which fixes the frame the hook reads the tech from).
- **Beside your DLL:** your `uhc.dll` writes `0x6205C9` (the factory call) and the Data effect's vtable slots, not
  these. A DLL that verifies `0x6205C7..0x6205F3` as stock (as our `techRenameEffect` does) must apply first.
- **Test:** a shared tech with `onlyciv="Spanish"` on one effect, researched by a Spanish and a German player: only
  the Spanish player gets that effect; a team tech: each member is checked on its own.

### techPrereqRecheck

Code: [techs](porting-code/techs.md#techprereqrecheck).

- **State, all in `techprereq.cpp`:** N, `full`, `log`; the IDs of the techs with a TypeCount
  prerequisite (ascending), rebuilt on the first check after each data load (`OnDatabaseLoad`);
  the log counters.
- **The hook** at `0x491A18`, in FUN_004919CE (`thiscall(tree, Player*)`, `ret 4`), over
  `cmp byte [edi+10h],0; jne 5096D4h` (10 bytes):
  - entry state: EDI = the player's tree, EBP = the player (non-null); the flags are dead;
  - `pushad`, `UhcTechPrereqMaybeMark(tree = EDI, player = EBP)` (stdcall), `popad`;
  - re-execute `cmp byte [edi+10h],0`; set → `jmp 0x5096D4`, clear → `jmp 0x491A22`.
- **The check** may only set `[tree+10h]` = 1; never write `[tree+11h]`.
  - Skip when the byte is set, when the world or database is null, or when `[player+80h]` (the
    KB) is null.
  - The player's turn: N = 1, or (`[world+F8h]` + `[player]`) % N = 0.
  - For each listed tech ID below `[tree+8]` whose entry `e = [[tree+4]+4·id]` has a definition
    `[e]`, a bit array `[e+4]` and a bit count `[e+8]` > 3:
    `met = 0x5094B4([e]+1Ch, player, [e+8] > 21 && (byte [[e+4]+2] & 20h))`; when `met` differs
    from `byte [[e+4]] & 8`, set the byte and stop.
- **The tech list:** template records `[[db+5D9Ch]+0Ch]`, 24h bytes, count `[[db+5D9Ch]+10h]`;
  keep the IDs whose definition (record `+0`) has a prerequisite with byte `[p+5]` = 0 in
  `[def+1Ch][0..byte def+20h)`.

### kothTimer

Code: [techs](porting-code/techs.md#kothtimer).

- **The hook** at `0x9F02DD` (`A1 34 62 C6 00`, `mov eax,[0C66234h]`), the head of the King of the Hill time,
  `int thiscall(settings)`, plain `ret`; one caller, 0x948F95. Return the seconds in EAX with `ret`, or re-execute the
  load and jump to `0x9F02E2`.
- **The counts:** players 1 .. `[world+5Ch]` − 1 of `[world+58h]`, teams the distinct `[player+10h]` among them.
- **Data only:** the stock formula's four tags in `DefaultVP.xml` already give a linear time by players and teams.
- **Test:** a King of the Hill game with 2 and 3 players: the panel shows the table's times.

### kothBaseProtection

Code: [techs](porting-code/techs.md#kothbaseprotection), and the TakeDamage wrapper in
[combat](porting-code/combat.md#damageovertime) (`takedamage.h`, `takedamage.cpp`, `takedamage_hooks.asm`).

- **The hook** is that wrapper's, at `0x49B3D9`. The key has none of its own: `AddTakeDamageGuard` adds a test before the
  stock call; true returns 0.
- **The mode:** look for the hill, a unit whose `[[unit+5Ch]+4]` is `[db+5F88h]`. Do not read `[0xCF07BD]`: a loaded game
  does not set it.
- **The base:** the unit `[player+4F0h]`, of the owner and of the owner's allies.
- **Test:** in a match with the hill, cavalry on a house 35 m from the enemy's Town Center deals nothing, and destroys it
  once that Town Center is gone.

### shipmentCounts

Code: [techs](porting-code/techs.md#shipmentcounts). It needs the Player target of the shared tech subtypes
(`AddTechPlayerSubtype`, in the [helpers](porting-code/helpers.md)) and `AddSyscall`.

- **The count:** a `call` at `0x8584FF` (`E8 23 4A 0F 00`, `call 94CF27h`) in the card shipment FUN_00858299. Entry:
  ECX = EDI = the card tech's status entry, ESI = the home city, `[esp+4]` the player, five arguments, `ret 14h`;
  `[esp+3Ch]` is FUN_00858299's argument, the queue entry being shipped. Note the player ID and the age of that entry's
  card: `card = 0x85FFCE(hc + 228h, [entry+0])` (`thiscall(list, index)`, `ret 4`, 0 for a bad index), its `<age>` is
  `[card+18h]` (cAge1 = 0, −1 for a card with no `<age>`: count it in Age I). Run the activation with the stack as it is
  (keep the return address aside), then add one to that player's count of that age. The card's effects run inside the
  activation: `includeself` adds the card being shipped.
- **Saved games:** keep the counts on a living unit as saved markers (stat modifiers no code reads, whose save copies
  four dwords; `savedmarkers.h`), rewritten from a world tick after a change and moved when that unit dies; read them
  back when a new or loaded world appears.
- **The subtype:** a 6-byte `jmp` over `ja 8D878Fh` at `0x8D843E` (`0F 87 4B 03 00 00`) in the player Data apply
  FUN_008D842B. Entry: EBP = subtype, EAX = subtype − 0Ah, the flags of `cmp eax,5Ah`, ESI = the player, the field
  `[esp+2Ch]` (the effect's `+10h`), the amount `[esp+34h]`. A stock ID continues at `0x8D8444`. For the new ID, write
  the proto into the field and `amount × count` into the amount, set EBP and `[esp+28h]` to 37h and EAX to 37h − 0Ah,
  and jump to `0x8D8444`: the stock `FreeHomeCityUnit` delivers the units. A count of 0: `mov al,1 / jmp 8D8D23h`.
- **The parse:** the subtype's name goes through your subtype lookup; while the effect is read, keep its node (the
  `call` at `0x6206B2` has it in EBP and the effect in ESI) to read `unittype`, `age` (one digit 0 to 4, Age I to V
  as in a card's `<age>`, or two digits `NM` for a range, N <= M: `13` is Ages II to IV) and `includeself`, and pack
  them into the effect's `+10h`.
- **The syscalls:** `int xsGetShipmentCount(int playerID, int age)` and `int xsGetShipmentCountRange(int playerID, int
  firstAge, int lastAge)` in the XS group.
- **Test:** a card with the effect and `includeself`: it brings one unit; a tech after two cards of Age I with
  `age='0'`: two units; `age='2-4'` (the old form): dropped, logged; a card of Age II (`<age>1</age>`) sent in Age III counts in Age II; save, load in a new process:
  the same counts.

### freeUnitsPerBuilding

Code: [techs](porting-code/techs.md#freeunitsperbuilding). It needs only the Player target of the shared tech subtypes
(`AddTechPlayerSubtype`, in the [helpers](porting-code/helpers.md)), as `shipmentCounts`. In WoL's DLL, its own
ExtendedDataSubtypes wrapper of the call 0x7F8777 (handler 0x10079360) already calls 0x8D842B first with the same
arguments, so the subtype can be added in that wrapper's fallback or in the stock function, as ours does.

- **The parse:** while the effect is read (the `call` at `0x6206B2`: EBP the node, ESI the effect), read `unittype` (a
  proto), `building` (a proto or an abstract type: any ID of the unit type table), `per` (default 1), `max` (optional)
  and check `amount` > 0; keep them in a table and put its index into the effect's `+10h`.
- **The subtype:** in the player Data apply FUN_008D842B (the `ja 8D878Fh` at `0x8D843E`, as for `shipmentCounts`): walk
  the world's units (`[world+0Ch]`, count `[world+10h]`), counting those of the player (`[[unit+44h]]`), alive (vtable
  `+A4h`), not dying (state bit 11), fully built (`0x44DDB4`) and of the type (`0x44D7FA` on `[unit+5Ch]`). Units =
  `floor(count / per) x amount`, then `max`. Write the proto into `[esp+2Ch]` and the units into `[esp+34h]`, set EBP and
  `[esp+28h]` to 37h, EAX to 37h - 0Ah, and jump to `0x8D8444`: the stock `FreeHomeCityUnit` delivers them. None:
  `mov al,1 / jmp 8D8D23h`.
- **Saved games:** nothing to keep: the pass after a load skips Player effects (0x7F7FAA).
- **WoL's dynamic count:** WoL's DLL rewrites 0x8D8C6F..0x8D8CBC; a positive amount passes through it (tested).
- **Test:** 7 `SpanishHouse`, `per='3'`, `amount='2'`: 4 units at the Town Center; `AbstractHouse`, `amount='3'`,
  `max='4'`: 4; save and load: no new units; `per='0'`, an abstract `unittype`, no `building`, `amount='-1'`: dropped,
  logged.

### ageFiveShipments

Code: [techs](porting-code/techs.md#agefiveshipments). No shared hook.

- **The deck:** at `0x63022E` (`83 F8 04`, `cmp eax,4` in FUN_006301DE, the build of the game's card list from the deck,
  one pass per age) write 5 over the immediate: the cards of `<age>4</age>` join the game's deck, after those of age 3.
- **The rows:** three 5-byte `jmp`s over `mov eax,[esi+18h]` and the `cmp` after it, each to code that loads the card's
  age, turns 4 into 3, re-runs the `cmp` and jumps back: `0x9A5A22` (`8B 46 18 3B C7`, the in-game shipment panel,
  back to `0x9A5A27`), `0x9A0489` (`8B 46 18 3B F8`, the home city's deck builder, back to `0x9A048E`) and `0x9A77BE`
  (`8B 46 18 3B D8`, the `homeCityDeck` dialog, back to `0x9A77C3`). ESI is the card in all three. Leave
  `[card+18h]` alone: the panel greys the card and the send refuses it until the player's age reaches 4.
- **The columns (Age V at the right, 2026-11-22):** a second jump in each fill, once the row and column are set and
  before the slot `row × 11 + column` is computed: `0x9A5A7C` (`8B 4C 24 28 8B 54 24 14`, 8 bytes, the panel; back to
  `0x9A5A84`), `0x9A04B0` (`8B 54 24 14 8B 44 24 28`, 8 bytes, the deck builder; back to `0x9A04B8`) and `0x9A77E5`
  (`8B 4C 24 30 8D 04 5B`, 7 bytes, the dialog; back to `0x9A77EC`). Entry: ESI the card; the card list at `[esp+2Ch]`
  (panel) or in EBP (the two others), entries of 28h at `[list+1Ch]`, `[list+20h]` of them; the column at `[esp+28h]`,
  `[esp+14h]`, `[esp+1Ch]`. When the list holds Age V cards (age 4), give an Age V card column 11 − (Age V cards) + its
  rank among them, and an Age IV card its rank among the Age IV cards, or skip it when that column is the Age V
  cards' (jump to `0x9A620B`, `0x9A076C`, `0x9A7A73`; in the panel also lower `[panel+4D0h+4×row]`, `[esp+14h]` = the
  panel, which the fill raised for it). Write the column back and re-run the replaced instructions. Nothing else is
  needed: the button, its card link (`+1F0h` / `+228h`) and its overlays all take the slot from that column.
- **Test:** three cards given `<age>4</age>` in a deck with six Age IV cards: Age IV in columns 1 to 6 and Age V in 9 to
  11, in both panels and the deck chooser; the rollover and a click (a send, a removal from the deck in "Build a
  Deck") of each give the card shown; greyed until the Imperial Age, refused before, sent in it.

### resendableCards

Code: [techs](porting-code/techs.md#resendablecards). It needs `AddCardTagHandler`
([card tags](porting-code/techs.md#card-tags)).

- **The tag:** a `call` at `0x630017` (`E8 AB FB FF FF`, `call 62FBC7h`), the home city loader's commit of a card into
  the home city's array (ECX = `hc+204h`, `[esp+4]` the card on the stack, `ret 4`, the new index in EAX; EBX = the
  `<card>` node). Call the append, then walk the node's children (`[node+8]`, count `[node+0Ch]`; a child's name
  `[[child+4]+18h][[child+18h]]`, its text `[child+14h]`) for `resendeveryage`, and set bit 1 (02h) of the new card's
  byte `+24h` (`[array] + index × 28h`). The game copies the byte into each player's card list and into saved games.
- **The reset:** a 5-byte `jmp` at `0x8D502F` (`A1 34 62 C6 00`, `mov eax,[0C66234h]`) in the age setter FUN_008D4E01,
  the join after the new age is written. ESI = the player, the byte `[esp+13h]` = 1 when it is not an advance. On an
  advance, for each card of `[player+84h]` + 228h (records `[hc+244h]`, count `[hc+248h]`, 28h each) with the bit and
  `[card+4]` ≥ 0: `[card+20h]` = `[card+4]`. Then re-execute the load and `jmp 0x8D5034`.
- **The rollover's cost:** a 6-byte `jmp` at `0x710804` (`83 78 50 04 75 59`): `[eax+50h]` = 4 → `0x71080A`; else the
  card EBP with the bit → `0x71080A`; else `0x710863`.
- **Check against your DLL first:** the three sites; if your DLL hooks the age setter or the home city loader, add to
  that hook instead.
- **Test:** a tagged card sent in Age II is sendable again in Age III; not sent in Age III, it has one send (not two)
  in Age IV; an untagged card stays sent; a save loaded after a send keeps it sent until the next age-up.

### quickArrivalCards

Code: [techs](porting-code/techs.md#quickarrivalcards). It needs `AddTechFlagHandler`
([tech flags](porting-code/techs.md#tech-flags)).

- **The flag:** at the head of the flag reader `0x620C2F` (shared with `hcTargetTechs`): keep the tech ID
  `[[record]+0]` of each `QuickArrival` and return without the stock reader.
- **The line:** a 6-byte `jmp` at `0x710909` (`8B 0D F0 F6 D6 00`, `mov ecx,[0D6F6F0h]`) in the card rollover builder
  FUN_007103CE, before the advanced info: the rollover is `[esp+44h]`, the tech `[esp+4Ch]`, the list mode `[esp+58h]`.
  For a flagged tech append `<ttf><ttb>` and the text with the BString append `0x443960` (`thiscall(str, text, -1,
  -1)`), then re-execute the load and `jmp 0x71090F`.
- **The card tree ("View All Cards"):** its rollovers come from a second builder, FUN_00710991; the same 6-byte `jmp`
  at `0x710F24` (`8B 0D F0 F6 D6 00`), with the rollover `[esp+3Ch]`, the tech `[esp+44h]`, the list mode `[esp+50h]`,
  then the load and `jmp 0x710F2A`.
- **Test:** the rollover of an infinite and a once card with the flag, in the shipment panel, in "Build a Deck" (the
  deck and the inventory) and in "View All Cards": the line after the send-limit line; a card without the flag
  unchanged.

### orPrereqsQty

Code: [techs](porting-code/techs.md#orprereqsqty).

- **State:** a table by tech ID of {definition, N}, filled while the techtree is read; an entry counts only when its
  definition is the one being evaluated.
- **The `<Flag>` handler:** write your handler's address over the immediate at `0x6237E8` (the instruction at
  `0x6237E4` is `C7 44 24 10 F1 0B 62 00`, `mov dword ptr [esp+10h], 620BF1h`). Your handler is `cdecl(node, record)`:
  call `0x620BF1(node, record)`, then read `qty` with `0x598F37(node, "qty", &value)` (thiscall on the node) and the
  flag's text with `0x402733(node+14h)`; the tech ID is `[[record]]`. If your DLL already replaces this handler or
  hooks the flag setter `0x620C2F` (as `hcTargetTechs` does, at its head), the two compose: this one only wraps the
  handler.
- **The hook** at `0x5094B4` (`53 8A 5C 24 0C`, `push ebx / mov bl,[esp+0Ch]`), the head of the prerequisite list
  evaluator, `bool thiscall(list = def+1Ch, Player*, bool or)`, `ret 8`:
  - entry state: ECX = the list, `[esp+4]` = the player, `[esp+8]` = the OR flag (its low byte);
  - for OR, and N ≥ 2 for the tech `[list−1Ch]`: count the non-null `[list][i]` (i below byte `[list+4]`) whose vtable
    slot +8, `thiscall(p, player)`, returns true; return `count ≥ N` in AL with `ret 8`;
  - otherwise re-execute the two instructions and jump to `0x5094B9`.
- **Order:** `techPrereqRecheck` checks the stock bytes of `0x5094B4`, so apply it first.
- **Test:** a tech with three `TypeCount` prerequisites and `qty='2'`: it activates with the second unit, not the
  first.

### maintainWaitForPop

Code: [buildings](porting-code/buildings.md#maintainwaitforpop).

- **Global:** the marker's unit type ID (or a proto ID), set on each data load; while it is -1 the
  predicate answers "not blocked".
- **Hook** at `0x6AB27D`, in the cold chunk of the Maintain update, 6 bytes (`jmp` + NOP):
  - entry state: the cycle is complete; ESI = the action, ECX = ESI (`this` of the spawn call),
    EBX pushed by the chunk, FPU stack empty;
  - call the predicate with every register preserved (`pushad` / `push esi` / `call` /
    `test al,al` / `popad`);
  - not blocked: re-execute `mov edx,[esi+68h]; mov eax,[esi+64h]` and jump to `0x6AB283`;
  - blocked: `mov eax,[esi+6Ch]; mov [esi+70h],eax` and jump to `0x6AB180`.
- **Predicate** (read-only; any failed step answers "not blocked"): owner `[a+10h]` and player
  `[owner+44h]` non-null, `[a+68h]` ≥ 1; `0x44D7FA([owner+5Ch], marker)`; the proto ID `[a+64h]`,
  replaced by `[db+609Ch]` when byte `[player+50Ah]` ≠ 0 and the ID is `[db+5E1Ch]`, `[db+6054h]`,
  `[db+6050h]` or `[db+6058h]`; `proto = 0x45311B(player, id)` non-null; not `0x44CAC4(proto, 5Dh)`;
  `pop = [proto+D8h]` > 0; not `0x45EE02(proto, A3h)`; `used = [player+78h] + 0x45805C(player)`,
  `cap = 0x4581A1(player)` (32-bit wrap); blocked = `(int)(cap − used) <= 0` with
  `0x45EE02(proto, 9Fh)`, else `(int)cap < (int)(used + pop)`.
- **Requirement:** nothing else may patch the spawn's population test (the verify-only ranges),
  or the predicate and the engine disagree. A DLL that changes that test must change the
  predicate the same way.

### transformUpdatesLOS

Code: [techs](porting-code/techs.md#transformupdateslos).

- **Hook** at `0x9C763F`, replacing `call 4981F3h` (setProto, `thiscall(unit, Proto*)`, `ret 4`):
  - entry state: ESI = ECX = the unit, `[esp]` = the new proto, `[unit+5Ch]` = the old proto. The
    unit is off the visibility map (`0x9C7570`) and goes back on it at `0x9C7730`;
  - when the dword `[[unit+B4h]+90h]` equals the old proto's `[proto+48h]`, copy the new proto's
    `[proto+48h]` there; skip if either proto or `[unit+B4h]` is null. Compare and copy as integers;
  - re-execute `call 4981F3h` with the argument still at `[esp]`, then jump to `0x9C7644`;
  - preserve ESI, EDI, EBX, EBP and ESP; EAX, ECX, EDX and the flags are what setProto leaves.
- **Keep the write before setProto:** the old proto is only readable there, and the per-player
  LOS cache (`0x9C768D`) and the visibility add (`0x9C7730`) must both see the new value.

### accuracyTechs

Code: [combat](porting-code/combat.md#accuracytechs). It needs `AddTechActionSubtype`, in the
[helpers](porting-code/helpers.md#tech-subtypes).

- **Sites:** those of the tech subtypes: the 5-byte `jmp` at `0x61FF5D`, the `call` at `0x6206B2` and the 9-byte `jmp`s at
  `0x8F978D` and `0x8FB051`.
- **Test:** a tech with the effect in the [modding guide](modding-guide.md#accuracytechs) on a `Crossbowman`: they miss.

### broadsideMuzzleLimit

Code: [combat](porting-code/combat.md#broadsidemuzzlelimit).

- **Globals:** `g_uhcBroadsideLimit` (N), `g_uhcBroadsideAll` (1 = every ship),
  `g_uhcBroadsideType` (the marker's ID; while it is -1 and `All` is 0, the hook keeps 6),
  `g_uhcBroadsideAction` (the last action given N, read only by the log hook).
- **Limit hook** at `0x5033D5`, in FUN_0050339A:
  - entry state: EDI = the action, its owner `[edi+10h]` and that unit's proto were tested
    non-null, and the proto is a `Ship`. ECX = `[edi+4]` (the proto action), ZF = its
    `test ecx,ecx`. The caller's ESI is already pushed;
  - set ESI = 6, or N for a matched owner (`0x44D7FA([[edi+10h]+5Ch], type)`, or always with
    `All`);
  - preserve ECX, re-create ZF with `test ecx,ecx`, keep EBX/EBP/EDI/ESP, and jump to `0x5033DA`.
    EAX and EDX are free. Leave the `SingleUsePlayer` code after it alone.
- **Log hook** (only with `log`) at `0x5034E2`: EAX = MuzzleL count, ESI = final limit, EDI = the
  action, `[edi+80h]` = MuzzleR slots. After logging, re-execute `cmp eax,esi; mov [esp+1Ch],eax`
  with ESP as on entry, and jump to `0x5034E8` (`jg`, which reads that compare).
- **`<NumberProjectiles>` (2026-11-21):** the dword at `0xB962EC` (BroadsideAttack's vtable slot 1, `9A 33 50 00`, the only
  reference to the set-up) points at a `thiscall(action, arg)` wrapper: call `0x50339A`, then, for an action the limit hook
  matched whose side has fewer slots than the tag's P, grow both `{data, count, capacity}` arrays at `+68h` and `+74h` with
  `0x401113(array, count, 0)` (`thiscall`, `ret 8`), write the muzzle indices in turn and zero times, and set `[+80h]` to P.
  The tag through `AddActionTagHandler`, keyed by (proto ID, action name index).

### abilitySlots

Code: [interface](porting-code/interface.md#abilityslots).

- **The patch:** one dword, N − 1 at `0x695BD3` (the imm32 of `mov edi,5`). Keep N − 1 ≥ 1 (the
  loop is a do-while: 0 would run about 4 billion times), N ≥ 6 so stock abilities are not hidden,
  and N ≤ 36 (the grid).
- **Log hook** (optional) at `0x696C70`, on GetNth's true path in FUN_0046188E:
  - entry state: the stock frame; EDI = the unit; `[esp+34h]` = n + 1; GetNth's outputs at
    `[esp+0Ch]` (enabled byte), `[esp+2Ch]` (record), `[esp+78h]` (power); ECX = `[esp+58h]`;
  - log only when n ≥ 6, inside `pushad` / `popad`, **before** the stock call (it returns a float
    in ST0);
  - re-execute `call 45EE37h` with ECX unchanged and jump to `0x696C75`. EAX, EDX and the flags are
    dead at the hook.

### wonderPanelSkipAuras

Code: [interface](porting-code/interface.md#wonderpanelskipauras).

- **Global:** `g_uhcWonderPanelLog`, nonzero with `log`.
- **Call redirect** at `0x69EE5D`: the hook must be a drop-in for `0x6EE5CC`,
  `bool __thiscall(mgr, n, player, unit, cost*, icon*, rollover*, usable*, recIdx*, powerId*)`,
  `ret 24h`. ECX = the ability manager (never 0 there); the caller passes n = 0.
  - For n = 0..7, call `0x6EE5CC` with the same ECX, that n and the caller's eight other
    arguments. On AL = 1, take `0x44E702(mgr, *recIdx)`; when it is non-null and `[rec+1Dh] & 1`
    is clear, return AL = 1.
  - When no n qualifies, return AL = 0.
  - Preserve EBX, ESI, EDI and EBP. The caller continues at `0x69EE62` (`test al,al`) and reads
    nothing else.
- **Log callback** (only with `log`): `UhcWonderPanelLogAbility(unit, n, record, power)`, stdcall,
  for n > 0; it logs once per record.

### nativePreview

Code: [interface](porting-code/interface.md#nativepreview).

- **Globals:** `g_uhcNpActive` (1 while a refresh builds a preview) and `g_uhcNpEntries` (`&[building+E8h]`).
- **Chooser** (FUN_00454270, many calls a second): at `0x645FE7` (ESI = the first selected unit) a previewed socket
  jumps to `0x454354`; at `0x646124` (EBX = the unit) it jumps to `0x646163`. Any other unit re-executes the stolen
  instructions (the second one includes `call 4BC54Ah`). Cache the answer per unit and simulation step.
- **Refresh** (FUN_0046188E): the gate at `0x46193E` returns the local player in EDX for a previewed socket and sets
  the globals; `0x461BBD` loads EBX = `g_uhcNpEntries` in a preview; `0x4C58AD` sends a native entry to `0x4C59F5`
  and any other to `0x461C3F`; `0x4620B9` calls `0x4C7330` and `0x4C5DDA` on the tech entry (`ret 4`, `ret 8`) and
  goes to `0x462172` with `[esp+24h]` = 1, or to `0x46268A` on -1; `0x462317` sets `[esp+24h]` = 1 and empties the
  strings at `[esp+1C0h]` and `[esp+3C0h]`.
- **The native's sets:** the civ `[proto+1D1h]`, its age techs `[civ+50h]` (count `[civ+54h]`, 8-byte entries), each
  tech's effects `[NodeData+24h]` (count `+28h`): `TechStatus` (vtable `0xB969B0`, tech `+0Ch`, status `+10h`) and
  `Data` `Enable` (vtable `0xB9E5A8`, subtype `+0Ch` = 10h, target `+4`, amount `+18h`).
- **Occupied socket:** `0xA01A20(world, &unit+14h, socketProto)`, `ret 8`, returns a building's ID or -1.

### lifespanAfterConstruction

Code: [buildings](porting-code/buildings.md#lifespanafterconstruction).

- **Globals:** `g_uhcLifespanType` (the marker's ID or a proto ID; while it is -1 both hooks run
  the stock code), `g_uhcLifespanLog`, and `g_uhcLifespanHeldCount` (log only: logged held units
  not yet running again).
- **Held unit:** state bit 11 of `[unit+4]` clear (when the bit count `[unit+8]` > 11),
  `0x44DDB4(unit)` false, `[unit+5Ch]` non-null and `0x44D7FA([unit+5Ch], type)` true. Results
  are in AL only.
- **Tick hook** at `0x483EEC` (10 B), reached only from the `ja` at `0x482C1A`:
  - entry state: ESI = unit, `[esp+0Ch]` = dt; EAX/ECX/EDX free; keep EBX, EDI, EBP;
  - held unit: jump to `0x482C20` (`pop esi; pop ecx; ret 4`);
  - any other unit: re-execute `fld dword ptr [esp+0Ch]; fcomp dword ptr [0B84BE4h]` and jump to
    `0x483EF6`. Push nothing before the `fld`.
- **Fade hook** at `0x482A1A` (6 B), entered with the flags of `cmp bl,1`:
  - entry state: ESI = unit, EAX = `[esi+B4h]`, EBX = commit flag, `[esp+10h]` = t; ECX and EDX
    free; keep EAX for the store, EBX and the stack;
  - commit clear (`jne`): jump to `0x482A26`;
  - held unit with bits 5 and 3 set and bits 4 and 61 clear: `[esp+10h] = [eax+88h]`, jump to
    `0x482A26` (no store);
  - any other unit: `mov ecx,[esp+10h]`, jump to `0x482A20` with EAX intact. Preserve the entry
    flags until the `jne` if you add tracing.
- **Both hooks are needed**, and **never drop the alive test:** dead foundations stay below 100 %,
  and their corpse removal goes through the same fade and lifespan.

### gaiaSocketsOnly

Code: [buildings](porting-code/buildings.md#gaiasocketsonly).

- **Globals:** the mode (every socket, or marker) and the marker's ID; in marker mode, while the ID
  is -1 the rule never applies.
- **Hook** at `0x508CC1`, in PLACE (FUN_0050703D, `ret 2Ch`):
  - entry state, reached only by falling through from `0x508CBB`: ESI = socket unit + 14h,
    EDI = the building's proto, ESP = PLACE's body frame: a1 (player) at `[esp+1C0h]`, a5
    (knowledge) at `[esp+1D0h]`, the found flag at `[esp+37h]`;
  - a5 = 0: re-execute `mov byte [esp+37h],1`;
  - else accept (re-execute the store) when the socket is out of the rule's scope (marker mode and
    not `0x44D7FA([unit+5Ch], id)`), when `[unit+44h]` is null, or when `[[unit+44h]] == 0`;
    refuse (skip the store) otherwise;
  - continue at `0x508CC6` on both paths. EAX, ECX, EDX and the flags are free; keep EBX, ESI,
    EDI, EBP and ESP (the frame offsets are ESP-relative). The x87 stack is empty there.

### customHotkeyContexts

Code: [data](porting-code/data.md#customhotkeycontexts).

- **State:** a list of added contexts `{proto name, context name, ID}` and the manager they belong
  to (`[[[0xC66244]+74h]+34h]` when they were registered). The selection hooks act only while the
  current manager is that one.
- **Find wrapper** (the `call 5C16ABh` at `0x5C1778`, redirected to a stub that jumps to a
  `__fastcall(manager, edx, name, record)` function, `ret 8`): call `0x5C16AB` with the same
  arguments; when it returns 3, the context (a BString: `[name]` is its UTF-16 text) ends in
  `Accel` and `[manager+34h]` < 223, call `0x628FC0(manager, narrowName, 5)`, then `0x5C16AB`
  again, record the context and return the second result. The caller continues at `0x5C177D`;
  EBX/ESI/EDI/EBP must survive.
- **Switch-off wrapper** (the `call 4421F3h` at `0x79F1A5`, same mechanism): the same call, then
  `0xAB397F(manager, id, flag)` for every added ID; return to `0x79F1AA` with ESI intact.
- **Context hook** at `0x79F897` (6 B): ESI = the database proto (name at `[esi+10h]`), EBP = the
  unit. EDI = the added ID of a proto with that name, else `mov edi,[esi+178h]`; jump to
  `0x79F89D`. EAX/ECX/EDX are free.
- **Trainer hook** at `0x64A034` (5 B): ESI = the unit (its proto may be null when entered from
  `0x64A027`). If the proto has an added context jump to `0x64A05A`; else
  `mov byte [esp+13h],1` and jump to `0x64A05C`. EAX/ECX/EDX are free; keep EBX, ESI, EDI, EBP and
  ESP.
- **Ordering:** write the switch-off wrapper first and the trainer hook last, so a failed write
  leaves contexts that are never on, or on and switched off.

### pillageGold

Code: [combat](porting-code/combat.md#pillagegold). It needs `AddActionTagHandler`, in the
[helpers](porting-code/helpers.md#action-tags), and `RequestAbstractUnitType`, in the
[helpers](porting-code/helpers.md#extra-abstract-unit-types).

- **Site:** a `call` at `0x49B73C` (`E8 11 06 00 00`), which the hook ends with a `jmp` to its target `0x49BD52`. Nothing in
  your DLL holds it today, as far as the map of that DLL shows; check it first.
- **Test:** a marked unit against an enemy building with gold: each hit moves the amount, and the sum of both stockpiles stays.

### killBountyTechs, resourceBounty and teamKillBounty

Code: [combat](porting-code/combat.md#killbountytechs-resourcebounty-and-teamkillbounty). `killBountyTechs` needs
`AddTechSubtype`, in the [helpers](porting-code/helpers.md#tech-subtypes). WoL's data already has 10 effects with
`subtype='Bounty'`, and your DLL has the string `KillBounty`: check what it does with them before adding this.

- **Sites:** a 6-byte `jmp` at `0x49BDAB` (`8B 4C 24 14 8B 16`), continue at `0x49BDB1`; a 5-byte `jmp` at `0x4D4E0C`
  (`8B 4C 24 28 51`), continue at `0x4D4E11`; and the dword at `0x51D669` (`0x5F5D79`).
- **Test:** a kill of each kind, reading `[[player+230h]+4·res]`.

### cantBeSlowed

Code: [combat](porting-code/combat.md#cantbeslowed).

- **Site:** a 6-byte `jmp` at `0x4DD201` (`6A 01 6A FF 6A FF`), continue at `0x4DD207`, exit `0x48FA49`. Write it after
  anything that verifies the snare's bytes.
- **Test:** a marked and an unmarked unit of the same speed under a `TargetSpeedBoost` attack.
- **Since 2026-11-21** the hook reads only the target: the attacker's type `CannotSnare` was retired (an attack that
  should not snare loses its `<TargetSpeedBoost>` in the tactics). A port that copied the older code drops the second
  test and the `RequestAbstractUnitType("CannotSnare", …)`.

### stealthTargeting

Code: [combat](porting-code/combat.md#stealthtargeting).

- **Sites:** an 8-byte `jmp` at `0x493040` (`D9 44 24 4C 0F B6 56 0D`), continue at `0x493048`; a 7-byte `jmp` at
  `0x489ECC` (`51 53 55 8B 6C 24 10`), continue at `0x489ED3`. Check both against your DLL first.
- **Test:** a ship in stealth with enemy ships in range: it must take no damage, and its visibility mask
  `[[unit+B4h]+ACh]` must keep only its owner's and allies' bits.

### moveStartAnimation

Use the implementation in [Interface](porting-code/interface.md#movestartanimation). Wire it to the
network queue and the shared world tick. The data supplies a named one-shot clip for the configured
proto and tactic. Test a move from rest and another move when the unit is already marching.

### towBend

Code: [interface](porting-code/interface.md#towbend). It needs `AddWorldTick`
([world tick](porting-code/helpers.md#world-tick)) and writes no code. Called functions, verify only: the unit lookup
by ID, `0x4888D2` (the tactic's walk animation) and `0x486E40` (show an animation).
`towstand.cpp`, for a carriage with a turret, also needs the Granny sample hook of `grannyhooks.cpp`. `Listed` matters only if you add
`moveStartAnimation` with `blend` too, and `Placed` only with `hitchBehind`.

- **Test:** a unit in tow whose anim file has `<linksection>` entries, ordered back the way it came: it bends to about
  65 degrees, rolls straight as it goes on, and stands straight about a second after it stops, at 60 and at several hundred
  frames a second.

### towTurn

Code: [interface](porting-code/interface.md#towturn). It needs `AddWorldTick` ([world tick](porting-code/helpers.md#world-tick))
and `InTow` of `towbend.cpp`.

- **Step hook** (`src/memberstep.cpp`) at `0x4FA335` (6 bytes, `mov ebx,[0C66234h]`), continuing at `0x4FA33B`, and at `0x6A9DC5` (6 bytes,
  `mov edx,[ebx] / fld [esp+14h]`), continuing at `0x6A9DCB`: ESI = the group, EBP = the member, its pace `[esp+14h]`, its
  entry in the group `[esp+34h]` (its place at `+18h`), the unit vector it steps along `[esp+38h]`: toward its place at the
  first, along the group's way at the second. The x87 stack is empty at both.
- **Hold hook** at `0x4FAAB5` (7 bytes, `mov ecx,esi / call 4FAADFh`), continuing at `0x4FAABC`: ESI = the group, whose
  target pace is `[esi+80h]`. Lower it only when the first of its members is behind its place too.
- **Called, verify only:** `0x480FC2` (the group's direction), `0x4FA8F8` (the way left), `0x4F9BCB` (a member's pace),
  `0x4888D2` (the tactic's walk animation), and for the clips of a turn `0x4264C3`, `0x49DCD4` and the engine's string functions.
- **Test in game:** one `Fahrpanzer` in tow, ordered to a point at 90 degrees and then back the way it came: a curve, with no
  step to the side, and one animation all the way.

### autoScout

Code: [interface](porting-code/interface.md#autoscout). It needs `AddWorldTick`
([world tick](porting-code/helpers.md#world-tick)).

- **Sites:** an 8-byte `jmp` at `0x7C8E49` (`51 56 8B F1 83 7E 5C 05`, the head of the command execute, which the world
  update runs for every command), continue at the `jbe` `0x7C8E51` with the flags of the re-executed `cmp`. Called
  functions, verify only: `0x50E36A` (the action manager's move order), `0x4F7ECD` (setTactic), `0x948161` (a
  tactic's index by name ID), `0x44F1A7` (idle). Check them against your DLL first. Without the `jmp` the key works
  without the switch-off (the log says `limited mode`).
- **What it writes:** besides the move orders, a scout's leash anchor `[[unit+58h]+7Ch..84h]` (its position, every
  scan), so a unit that stops scouting does not walk back.
- **Test:** a unit whose first tactic is `AutoScout`: it leaves at once, and `testbed.py explored` rises (two ravens on
  Great Lakes: 64.6 % at 3 minutes against 9.4 % without); a Stop order puts it back in its other tactic.

### autoGatherFrom

Code: [gathering](porting-code/gathering.md#autogatherfrom). It needs `AddWorldTick`
([world tick](porting-code/helpers.md#world-tick)) and `AddActionTagHandler` with the tag's XML node (the field
`node` of `ActionTag`, for the `delay` attribute).

- **Sites:** none written. Called functions, verify only: `0x4EFCB2` (the action manager's work order,
  `B8 01 00 00 00 84 05 5C F7 D6 00 56 8B F1`), `0x44F1A7` (idle), `0x4A1C55` (units near a point), `0x44D7FA` (is-a),
  `0x44DDB4` (built), `0x484D2D` (enemy), `0x4E5979` (held amount), `0x598F37` / `0x402733` (XML attribute),
  `0x48A9EF` (seeable). A building is ordered only while `buildingGather` is on (`g_uhcBuildingGather`).
- **What it writes:** besides the orders, the leash anchor `[[unit+58h]+7Ch..84h]` of a tagged unit while it gathers.
- **Test:** a villager with `<AutogatherFrom>AbstractMine</AutogatherFrom>` and `<maxrange>10</maxrange>` in its Gather,
  left idle 6 m from a mine: it mines 3 s later; one without the tag stays idle.

### buildingGather

Code: [gathering](porting-code/gathering.md#buildinggather).

- **Site:** `0x4EC76B`, `3C 0C 0F 84 18 A6 09 00` (`cmp al,0Ch / je 586D8Bh`, the Gather update's exit test), replaced
  by a jump to the hook, which redoes the compare and continues at `0x586D8B` (state 0Ch) or `0x4EC773` (`pop ebx`...
  `ret`). On entry AL is the state byte `[esi+61h]` and ESI the action. Verified only: the Gather vtable slots at
  `0xB978B4` (`+34h` setState `0x4ED249`, `+3Ch` the update `0x4EC4FA`) and the move-done event's tail `0x4EDB4F`.
  Check that your DLL does not hook the update's exit.
- **What it writes:** the Gather action's state, through its own setState: 5 for a gatherer with MaxVelocity 0 whose
  action waits (state 0 or FFh) and whose target passes the gatherer's vtable `+CCh(target, [action+24h])`, 9 when it
  does not.
- **Test:** a Market with a Gather action (`<maxrange>15`, `<rate type="AbstractMine">1`) and `<CarryCapacity>` 1 of
  gold, ordered by a trigger's `Unit Work` to a Mine 12 m from its centre: its player's gold rises 1 a second; without
  the key nothing happens.

### gatherBoth

Code: [gathering](porting-code/gathering.md#gatherboth). It also changes `gatherrate.cpp` (`showGatherRate`, one row
per resource) and `gatherauras.cpp` (`resourceGatherAuras`, the factor per resource).

- **Sites:**
  - `0x4ECE9A`, `8B 69 10 83 FD FF 0F 85 05 BC 1B 00` (`mov ebp,[ecx+10h] / cmp ebp,-1 / jne 6A8AABh`, 12 bytes, in the
    gather tick `0x4ECD87`), a jump to the hook. For a marked target, or one whose inventory holds more than one
    resource, the hook's C function does the whole tick and leaves through the epilogue `0x4ED224`; for any other it
    re-executes the three instructions and goes on at `0x4ECEA6` or `0x6A8AAB`. On entry ESI = the action, EBX = the
    target, EBP = the unit of `[action+64h]`, ECX = its inventory, `[esp+30h]` = the elapsed time.
  - `0x69AE0F`, `83 44 24 2C 01 8D 4C 24 30` (the end of the stat panel's resource row), a jump to the row hook, which
    re-executes them and continues at `0x69AE18`.
  - the `call 4DBEC1h` at `0x4EDF59` in the next-target search: redirected to a wrapper that answers the wanted resource
    for a marked candidate that holds it.
  - the shared `AddUnitPanelRow` (`0x699456`) for the minimized panel.
  - verified only: the rate lookups `0x487C45` / `0x8EF4E9`, the dance `0x4ECD39`, `0x494503`, `0x4E5979`, `0x9C02C0`,
    `0x487A21`, and the herdable walk-away gate `0x6A8C50..0x6A8C9B`.
- **What it writes:** the target's and the gatherer's inventories (through `0x49A5E6`, with `[world+6923h]` cleared
  around the call and put back), the stockpile (`0x49A98A`), and `[action+70h]` when the resource it works on runs out.
  Check that your DLL does not hook the gather tick at `0x4ECE9A` and the stat panel at `0x69AE0F`.
- **Test:** a Mill with `<InitialResource resourcetype="Gold">999` and `AbstractGatherBoth`: three Settlers give 0.25
  food and 0.25 gold a second each (0.5 food without the key); a berry bush with 40 food and 120 gold is used up food
  and gold at once, then gold alone, and dies (without the key the take is refused and the bush never runs out).

### herdWalkAwayFix

Code: [gathering](porting-code/gathering.md#herdwalkawayfix).

- **Sites:** the `call` at `0x6A8C9C` (in `6A 00 68 00 00 C0 40 52 E8 96 AD E3 FF` from `0x6A8C94`, the gather tick's
  walk-away of a full herdable) is redirected to a wrapper; the flee `0x4E3A37` is verified only. Check that your DLL
  does not hook either.
- **What it writes:** the herdable's leash anchor `[mgr+7Ch..84h]`, after the stock flee.
- **Test:** a nomad with `AbstractTypeHerdableMagnet` (`wol-fixes/me-herdables`) and sheep drawn to it: fattened
  sheep walk away and stay there; without the key, the ones the game drew in walk back to where they stood first.

### faithResource

Code: [gathering](porting-code/gathering.md#faithresource). An optional key, with the data pack `wol-fixes/faith/`.

- **Sites (byte patches):** `0x501201` `74 06` → `EB 06` (the skill point total 0x5011C6 no longer adds `[HC+1F4h]`);
  `0x852A4A` `8B 4E 08 6A 00 …` → `EB 0C` (the bank's clear of resource 4 is jumped over, to `0x852A58`). The AI's
  start value of resource 4 (level + 15, `0x6AEEDC` / `0x6AF052`) is kept: it is the AI's budget for home city cards.
- **Hooks:** a 6-byte `jmp` at `0x852A3B` (`01 96 F4 01 00 00`, `add [esi+1F4h],edx`, the bank of resource 4 into the
  home city's skill points): the hook adds nothing (logs EDX with `log`) and continues at `0x852A41`. A 7-byte `jmp`
  at `0x4ED355` (`8B 4F 5C 3B CB 74 0F`, the head of the Gather action's animation choice): when `[esi+70h]` = 4 and the
  gatherer's model has the tactics action's anim (`[[esi+4]+58h]`, `0x471D24` ≥ 0), it stores that anim in
  `[esi+74h]` and continues at `0x4ED3FA`; otherwise it redoes the three instructions and continues at `0x4ED35C` or
  `0x4ED36B`. On entry ESI is the Gather action, EDI the target (not null), EBX 0; EAX, ECX, EDX are free.
- **Check against your DLL:** nothing else may write those bytes; a DLL that hooks the Gather setState `0x4ED254`
  head is not affected (the site is inside it).
- **Test:** villagers with a Pray Gather action at a Church that holds resource 4 (the faith pack): they kneel (the
  Pray clip), faith rises 0.25/s each from 0 (not from the home city's skill points), and after a won game the
  saved home city keeps its skill points.
### editorSearch

Code: [interface](porting-code/interface.md#editorsearch). It needs the [UI gadgets](porting-code/helpers.md#ui-gadgets)
helper and a callback after each D3D9 `Present` on the main thread (`AddD3D9Observer` here; a DLL with its own present
hook calls `BeforePresent` from it).

- **Sites:** three calls redirected, 5 bytes each (`E8 rel32`): `0x7F537D` (to `0xAD0056`, the Objects palette's add),
  `0x9991D0` and `0x999547` (to `0xAC9228`, the Forbidden Units/Techs allowed list's add, units and techs). The hooks
  jump to the stock callee when the entry matches. The trigger editor: three more calls redirected, `0x8289D5`,
  `0x828A27`, `0x828A4E` (to `0x5BECAA`, the tech, unit and unit type parameter lists), and a 24-byte `jmp` at
  `0x8258A0` (`8D 4C 24 20 51 8B CB E8 …`, the type list's names and data), continue at `0x8258B8`. Check them against
  your DLL first: another key that filters those lists must share the call.
- **Called, verify only:** the palette's refresh slot (vtable `0xB92768` +20h = `0xAD01FD`), the fills `0x99912F` and
  `0x999493`, the list's select `0xAC8A43`, the trigger panel's fill `0x825757`, `0xAC19D9`, `0x58EA52` and `0x4010CA`
  (a proto's display name), `0x40423C`, `0x433812`.
- **Layouts:** a `textField` `EditorProtoPaletteSearch` inside `EditorProtoPalette` (`uieditorpalettes.xml`),
  `ForbiddenUnitsTechs_Search` in `uiforbiddenunitstechs.xml` and `trEdit-CondEffPanel-search` in
  `trEdit-CondEffPanel` (`uitriggereditor.xml`) (`wol-fixes/editor`).
- **Test:** in the editor, Place Object, click the field and type (`testbed.py chars musk`): the palette keeps the
  matching entries and the log says `Objects palette "musk": 9 shown, 3202 hidden`.

### directionalAttack

Code: [combat](porting-code/combat.md#directionalattack). It needs `AddActionTagHandler`, `AddWorldTick` and
`OnDatabaseLoad`, in the [helpers](porting-code/helpers.md).

- **Sites:** a 7-byte `jmp` at `0x4998A7` (`8B 4C 24 10 89 4E 14`), continue at `0x4998AE`; and the call at `0x5F8A51`
  (`E8 B3 1C 00 00`, the MaxRange setter `0x5FA709` in the action parser), redirected. Check both against your DLL first.
- **Test:** a Falconet with `<DirectionalAttack>40` against a row of enemies behind its target: the units behind take
  damage, and the shot lands 40 m away.

### veterancyBonus

Code: [combat](porting-code/combat.md#veterancybonus). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags), the helpers `modifiers.h` and `floatingtext.*`, and `AddKillObserver`
([kill observers](porting-code/helpers.md#kill-observers)), which owns the kill path's `jmp`.

- **Sites:** the kill observers' 6-byte `jmp` at `0x4D4F37` (`8B 0D 34 62 C6 00`), continue at `0x4D4F3D`; and the seven calls of `0x9C754C`:
  `0x7FBC79`, `0x7FBEF2`, `0x8C2D08`, `0x8EB78A`, `0x8F05F5`, `0x9BB6D5`, `0x9C7C16`. Check them against your DLL first:
  another key that wraps the transform must share them.
- **Rows with a tech and civ blocks (2026-11-21):** no new site: tech by name `0x600BE1`, tech active `0x94AF27`, civ by
  name `0x52D6FF`, civ by ID `0x405C2E`, a world tick (`AddWorldTick`) and a saved marker of stat 6Ah (`savedmarkers.h`):
  check that your DLL uses no 6Ah modifier.
- **Test:** the rows on a proto: the hits grow with the kills, and the log shows the ranks.

### killSpawn

Code: [combat](porting-code/combat.md#killspawn). It needs `AddCivTagHandler` ([civ tags](porting-code/helpers.md#civ-tags)),
`AddTechSubtype` ([tech subtypes](porting-code/helpers.md#tech-subtypes)), `AddWorldTick`
([world tick](porting-code/helpers.md#world-tick)) and `AddKillObserver`
([kill observers](porting-code/helpers.md#kill-observers)).

- **Sites:** none of its own. The killing blow is the kill observers' `jmp` at `0x4D4F37` (`8B 0D 34 62 C6 00`, continue at
  `0x4D4F3D`; ESI the victim, `[esp+20h]` the attacking player, `[esp+28h]` the attacker unit or null, `[esp+0A4h]` the
  attacker's proto ID). If your DLL already hooks that site (a kill counter), call the observer from there.
- **Calls:** the synced RNG `0x407CE7(0xC66588, 2, max)`; at the world tick the placement test, slot `+14h` of the world's
  vtable (`0x50703D`, thiscall, 11 arguments: proto, player, position, forward, right, 0, flags 6, 0, 0, 0, 0, `ret 2Ch`),
  then the creation `0x498ACC(world, proto, player, position, forward, 0, -1, 0, -1)`, `ret 20h`.
- **Test:** the tags on a civ in `civs.xml`, then a fight: with `log`, each kill gives its rolls and each animal where it
  came.

### partisans

Code: [combat](porting-code/combat.md#partisans). It needs `AddProtoTagHandler` ([proto tags](porting-code/helpers.md#proto-tags)),
`AddCivTagNodeHandler` (civs.xml's `<PartisanNearby>` with its `cooldown` attribute: the handler gets the XML node, read
with the game's `0x598F37` / `0x402733` as a proto tag's) and `AddCivTagHandler` (the old `<PartisanCooldown>`, read only to
log that it moved), `AddTechProtoSubtype` and `AddTechSubtype` ([tech subtypes](porting-code/helpers.md#tech-subtypes)) and
`OnDatabaseLoad`.

- **Site:** `jmp` at `0x4B532F` over 16 bytes (`8B 4E 44 E8 86 FB FF FF 3C 01 0F 84 C5 EB 1E 00`: the kill handler's
  guerrilla test), continue at `0x4B533F` (`8B 4E 5C`). ESI the dying unit; the kill handler's first byte argument at
  `[esp+0A0h]` on entry (set for a trigger's `Kill` and the owner's delete); EAX, ECX and EDX free. Verify the cold block `0x6A3F04` (37h bytes),
  the spawn's head `0x9C07D6` and the civ test's head `0x4B4EBD` too.
- **Stock tests to keep:** the owner's civ test `0x4B4EBD(player)` (thiscall), the count of the dying unit's copy
  `[[unit+5Ch]+164h]` > 0, that argument 0, and the build test `0x44DDB4(unit)`; then the spawn `0x9C07D6(unit)`
  (thiscall, plain `ret`), which reads the type `+160h` and the count `+164h` of that copy.
- **Calls (nearby mode, a civ with `<PartisanNearby>R`):** units near a point `0x4A1C55(world, point, radius, 1, list)`,
  the unit by ID `0x44CC6D`, is-a `0x44D7FA` (`Building`, not `AbstractWall`), the placement test (world vtable `+14h`,
  flags 6) and `0x498ACC(world, proto, player, position, forward, 1, -1, 1, -1)` for each nearby building with a
  guerrilla, its own type and count; then the int array append `0x401F74(array, &id)` (thiscall, `ret 4`) for its units
  and the trained unit's gather point order `0x9C9147(action, array, 0)` (thiscall, `ret 8`) with a stand-in action:
  `[+0Ch]` = -1, `[+10h]` = the building (the only two fields it reads). Verify the heads `0x401F74`, `0x9C9147` and
  `0x7AE4B2` (the gather records at `[building+68h]`: land `+10h`/`+14h`, water `+1Ch`/`+20h`, 28h B, `+4` player,
  `+0Ch` point, `+18h` unit). In this mode the dying building never spawns its own: no building with a guerrilla in
  range (or all on cooldown), nothing.
- **Cooldown (`<PartisanNearby cooldown="S">R</PartisanNearby>`, and the Data subtype `PartisanCooldown` on a building's
  copy: the civ's S, then that copy's effects through `0x7F892A`, clamped to 0..3600, worked out per building at each
  death):** the game time `[world+108h]`
  (ms) a building last gave, kept on it as a saved marker (`savedmarkers.h`: the modifier creator `0x4DD22D`, stat 6Dh,
  word 0 `'PCDN'`, word 1 the time), so it survives a save; skip a building while `now - time` (unsigned) is below
  S x 1000, and write `now` only when it made at least one unit. Any other per-unit store that the save keeps works too;
  a map in the DLL would be lost at a load.
- **Test:** a `<CivPartisan>` line for a civ without `<Partisans>` on a building, destroyed by damage (not a trigger's
  `Kill`): with `log`, the guerrilla and its count. Nearby: `<PartisanNearby>30` on that civ, a House destroyed beside
  a Barracks with a line and a gather point: the Barracks' units walk to its point. With `cooldown="60"`, a
  second House 10 s later: the Barracks gives nothing (`on cooldown, 50.0 s left`). A tech with `PartisanCooldown`
  `Percent` 0.5 on `Barracks` while it waits: it gives again 30 s after it gave.

### snareOnlyHitUnit

Code: [combat](porting-code/combat.md#snareonlyhitunit).

- **Snare test:** walk the unit's actions `[[unit+58h]+14h]` (`{count +0, data +8}`; children at
  `[+40h]`, depth first, parent first) and take the first action with byte `[+60h]` = 2Ch,
  `[+64h]` = 0, `[+78h]` = 2, and flags 15h and 16h set in the bitset `{[+30h] bytes, [+34h]
  count}`. Read-only; stop at 16 levels and answer "not snared".
- **Pace hook** at `0x4FD3FD` (`jmp`, NOP to `0x4FD417`), in FUN_004FD289:
  - entry state: ESI = group, EDI = member, EBX/EBP = member count/index, FPU stack empty;
    EAX/ECX/EDX and the flags are free;
  - snared member: compute its velocity without the snares (below); if it is lower than the float
    `[esi+7Ch]`, store it there; continue at `0x4FD417`;
  - any other member: re-execute `mov edx,[edi]; mov ecx,edi; mov eax,[edx+34h]; call eax;
    fcomp dword [esi+7Ch]; fnstsw ax; test ah,5`, then `jnp` → `0x4FD53A`, else → `0x4FD417`.
- **Velocity without the snares:** `v = [[unit+5Ch]+80h]`; for each type-2Ch action in walk order
  with `[+64h]` = 0 that is not a snare: op 0 `v = value`, 1 `v = value + v`, 2 `v = value · v`
  (float, rounded each step), other ignored; stop after it if flag 16h is set or its tactics
  action `[+4]` has bit 33. Use v if the record `[[unit+B4h]+C8h]` exists, a modifier matched and
  `v > -1e-6f`, else `[[unit+5Ch]+80h]`; multiply by `m` from `0x44734C(0xC66500, **(int**)0xCEFFA0,
  &m)` with `m = 1.0f` first.
- **Straggler hooks** (6 B each, `mov eax,[reg+4]; or byte [eax],80h`): `0x4FA17D` (ESI = group,
  EBP = member; continue at `0x4FA183`), `0x6AA514` (EBX = group, ESI = member; `0x6AA51A`),
  `0x6AA56A` (EAX = group, ESI = the member's **ID**, looked up as at `0x4F9EB7`; `0x6AA570`).
  Snared member: skip both instructions; otherwise re-execute them.

### snareValues

Code: [combat](porting-code/combat.md#snarevalues). It needs `AddActionTagHandler` and `AddTechActionSubtype`, in the
[helpers](porting-code/helpers.md), `OnDatabaseLoad`, and the function `UhcIsSnareModifier` of `snare.cpp`
(snareOnlyHitUnit), which `strongest` calls.

- **Site:** a 5-byte `jmp` at `0x4DD207` (`68 B8 0B 00 00`: `push 0BB8h`, the 3000 ms); verify only `0x4DD20C`
  (`SnareCreateTail`, `0x21` B), the pushes up to the creator. The stack already holds the creator's last three
  arguments, pushed by stock or by `cantBeSlowed`, whose hook continues here: apply snareValues after cantBeSlowed. ESI =
  the target, EBP = the attacker's unit action. `UhcSnareValues(unitAction, &factor, &ms)` (stdcall) gives the action's
  values; the hook pushes `ms, 2, 0, -1f, -1f, factor, 0`, calls the creator `0x4DD22D` with ECX = the target and leaves
  at `0x48FA49`, as stock's `jmp 48FA49h` does. With ms = 0 it drops the three arguments and creates no snare: the
  creator reads a duration of 0 as a modifier with no end.
- **Values:** by (proto ID `[proto+4]`, action name index `[action+4]`), from `<SnareFactor>` (0 to 10) and
  `<SnareDuration>` (seconds above 0), default 0.65 and 3 s, cleared on each data load. The Data subtypes `SnareFactor`
  and `SnareDuration` change one player's copy of the action through the stock value function `0x7F892A`, from the tag's
  value as base.
- **`strongest`:** the `call` at `0x49F26A` (`E8 D9 49 01 00`, of the velocity sum `0x4B3C48`), the only one, in the
  unit's recompute, goes to a `__fastcall` wrapper. It swaps the snare with the lowest factor `[modifier+68h]` into the
  first snare's place in the list the recompute has just built, then calls the sum. Nothing is kept.
- **Test:** a Pikeman's snare on a Crossbowman: the stock 0.65 for about 3 s, the tags' values with them, and no snare with
  a tech that leaves a duration of 0.

### shieldAuras

- **Files:** `features/shieldauras.cpp`, with the helpers `takedamage.*`, `modifytypes.*`, `modifiers.h`,
  `actiontags.*` and `techsubtypes.*`. One hook of its own: the `call` at `0x9D0443` (of the scan `0x9CFF9A`,
  `thiscall(action, list)`, `ret 4`) goes to `UhcShieldScanHook`, which first copies the action's range again, so a
  `MaximumRange` tech reaches the auras already on the map.
- **Add the name** `Shield` to your `<ModifyType>` parser as a stat the game does not use (ours is 49h), and call the handler
  from your hook at TakeDamage's entry, before the stock call; when it returns true, skip that call and return its `dealt`.
- **Deal both parts through the stock function below your hook,** or the carrier's part is shared again. The reflected damage
  too, or two reflecting carriers never end.
- **Allies:** the filter call `0x9D0633` (see [auraStacking](#aurastacking)): one wrapper for both features. When the stock filter
  refuses a unit of an ally, run its other tests yourself.

### auraStacking

Code: [combat](porting-code/combat.md#aurastacking). It needs `AddActionTagHandler` and `OnDatabaseLoad`, in the
[helpers](porting-code/helpers.md).

- **Filter:** the `call` at `0x9D0633` (`E8 00 FC FF FF`, of the filter `0x9D0238`, `bool thiscall(action, target)`,
  `ret 4`), its only call in the aura update FUN_009D033E, goes to `UhcAuraFilterHook`, shared with `shieldAuras`. It calls the stock filter, then
  refuses a target of a `<ForbidUnitType>` (or `<ForbidAbstractType>`) type. Verify only the filter's head (6 B).
- **`<OnePerTarget>1`:** the same hook refuses a target that already holds a modifier (type 2Ch) with the aura's stat
  `[tactics+0B8h]`, value `[tactics+0ACh]` and operation 2, by the walk in `modifiers.h`.
- **Not stacking is stock:** `<ModifyExclusive>1</ModifyExclusive>` sets action flag 21h; the aura passes it to the
  creator `0x4DD22D`, the modifier keeps it as state bit 16h, and the stat sum `0x4B3C7D` stops after it, so five carriers
  of a ×N aura give ×N. A `<NoStack>` tag (the key's first version) is only logged as retired.
- **`AuraClaim`** (`aurastacking.h`): `unitResourceAuras` makes no modifier and its take does not reach the filter, so it
  asks `AuraClaim(world, tactics action, proto, owner, target, now)`. For an aura whose action has flag 21h it holds one
  owner per target and aura while that owner lives and comes back within 7 s; for any other aura it returns true. It
  works with the key off too.
- **Not covered:** the second applier FUN_009D7328, for actions with no range, has no filter.
- **Test:** an aura with `<ForbidUnitType>Musketeer</ForbidUnitType>` around a Musketeer and a Pikeman: the Pikeman holds
  its modifier, the Musketeer none. Two `UnitResource` auras with `<ModifyExclusive>` over one tree: one pays.

### techRenameEffect

Code: [data](porting-code/data.md#techrenameeffect).

- **Globals:** `g_uhcTechRenameType`, SetTechName's effect type ID (-1 until the database init
  ran; while it is -1 the factory hook runs the stock code). The DLL vtable (17 slots) is filled
  before the hooks are written.
- **Registration hook** at `0x524CB5`, in FUN_0052277E, over `cmp dword ptr [esi+3504h],0`:
  ESI = database; `pushad`, `UhcTechRenameRegister(esi)`, `popad`; re-execute the `cmp` **last**
  (its flags feed the `jne` at `0x524CC4`) and jump to `0x524CBC`. The registration adds
  `SetTechName` with ID `[db+3360h]` (must be 11h..FFh) through `0x5375AC(db+335Ch, name, &id)`
  unless `0x61FF1B` already finds it.
- **Factory hook** at `0x62146F`, over `push 51Fh`: EAX = the type, `[esp]` = the ESI the factory
  pushed. Our type: `UhcTechRenameCreate()` (EAX = the effect or 0), then `pop esi; ret`, the
  factory's epilogue; any other type: `push 51Fh` and jump to `0x621474`.
- **The effect** (1Ch bytes from `0x401398`) must keep `+9 = 28h` from the ctor `0x620B8F`. Its
  methods are `__fastcall` with a dummy EDX: slot 0 `ret 4`, 1 `ret 4`, 2 and 3 `ret 8`, 4 `ret 4`,
  15 `ret 10h`; 16 keeps the stock no-op.
- **The apply** reads `[player+0]`, calls `0x8D0005(player, tech)`, keeps one 34h-byte copy per
  (player ID, tech ID) that is never freed or moved, refreshes it from `[node]` whenever `[node]`
  is not the copy, writes the IDs that are not -1, then sets `[node+0]`.
- **If WoL's DLL already creates extra effect types** (WoL's `RandomTech` and `SetTechName` use the
  same factory default case), merge this into your factory hook: `VerifyAll` refuses a second
  patch. WoL's own `SetTechName` can be fixed in place by replacing its apply with the
  copy-and-repoint logic.

### noCorpseDopples

Code: [interface](porting-code/interface.md#nocorpsedopples).

- **Globals:** `g_uhcNoCorpseDoppleType` (the marker's ID or a proto ID; while it is -1 the hook
  runs the stock code) and `g_uhcNoCorpseDoppleLog`.
- **Hook** at `0x49534D`, in FUN_0048679A, 8 bytes (`jmp` + 3 NOP):
  - entry state: ESI = the unit, EBX = the index of the player whose view it left, EBP =
    `1 << EBX`, EDI = that player; `[esp+2Ch]` = the new mask, `[esp+54h]` = forced. EAX, ECX, EDX
    and the flags are free;
  - skip when EBX ≠ 0, `[esi+5Ch]` ≠ 0, `0x44D7FA([esi+5Ch], type)` is true and
    `call [[esi]+0A4h]` (ECX = ESI) returns AL = 0: `jmp 486A30h`, with every register except
    EAX/ECX/EDX and the stack as on entry;
  - otherwise: `mov eax,[esp+2Ch]; mov ecx,[esp+54h]; jmp 495355h`.

### steadyHitpointBars

Code: [interface](porting-code/interface.md#steadyhitpointbars).

- **Hook** at `0x45FB24`, in the floating bar chunk of the unit visual update, 8 bytes (`jmp` + 3 NOP) over `test al,al
  / jz 460633h`:
  - entry state: ESI = the unit, AL = 1 when `0x45F22D` found the HITPOINTBAR tag in the current animation, and then
    `[esp+2Ch]` holds its position in model space (x, y, z floats); EAX, ECX, EDX and the flags are free; the x87 stack
    is empty;
  - call `bool __stdcall UhcSteadyBarLocal(unit, float* v = esp+2Ch, int found = AL)` and keep EBX, ESI, EDI, EBP;
  - AL = 1: `jmp 45FB2Ch` (the stock path takes v to the world with the unit's matrix); AL = 0: `jmp 460633h` (the
    stock fallback, the unit's position plus a height from data).
- **Helper:** per unit pointer (with the unit ID `[unit+10h]` and the proto `[unit+5Ch]`: a change starts over), the
  lowest and highest x, y and z of v in two buckets of 3 s of time with the tag (each call counts at most 100 ms). The
  target is the highest y and the middle of x and z; the output moves toward it by at most 1.5 units a second. With the
  tag, write the output to v and return 1; without it, write the output and return 1 once the tag was seen, else
  return 0. A unit not of a listed type (`0x44D7FA`, cached per proto) returns `found` as it is. Clear the map when the
  world `[[0C66234h]+13Ch]` changes; drop units unseen for 10 s.
- **Display only:** the real clock is fine, as only this machine's drawing reads it; nothing is written to the unit.
- **With `overhealHitpointBars segment`:** its hook at `0x45FB6C` reads `[esp+18h]` after `0x406BDB`, so the segment
  follows the steady bar with no change.

### danceBonusCivs

Code: [civs](porting-code/civs.md#dancebonuscivs).

- **Helper:** `bool __stdcall UhcDanceCivAllowed(int kind, player*, int civ)`, true if `civ` is
  listed. It resolves the cfg names with `0x58E71F(database, name)` on the first call for each
  database (or civ count `[database+28h]`), and returns false for -1 and while the civ count is 0.
  The answer depends only on the cfg and the data.
- **Four hooks**, each over `cmp eax,[0C6FB50h]` (6 B), with EAX = the player's first civ ID or -1
  and the flags dead:
  - train rate `0x8D47AB` (ECX = player): listed → `0x8D47CF`; else re-execute the compare →
    `0x8D47B1`;
  - XP trickle `0x4E0DFF` (ECX = player): listed → `0x4E0E29`; else → `0x4E0E05`;
  - gather rate `0x4ECD53` (ECX = player): listed → `0x4ECD7D`; else → `0x4ECD59`;
  - regeneration `0x49048B` (EDI = player): listed → `0x679E66`; else → `0x490491`;
  - preserve EAX, ECX, EDX, EDI and ESP on both exits.
- **Coexistence with `nativeCivs`:** upstream's patches #5 (`0x4904B5`), #6 (`0x4ECD6B`) and #8
  (`0x8D47C9`) are later compares of the same gates; leave these four ranges alone in a
  `nativeCivs` port. Such a port should also patch the XP gate's compare at `0x4E0E17`, which
  upstream misses.

### startingTC

Code: [civs](porting-code/civs.md#startingtc).

- **Globals:** `g_uhcStartingTcType` (the marker's ID or a proto ID; while it is -1 both hooks run
  the stock code) and `g_uhcStartingTcLog`.
- **Helpers:**
  - `bool __stdcall UhcStartingTcStale(player*, unit*)`: false when `[player+4F0h]` is the unit's
    ID, when `[[0xC66234]+13Ch]` (the main world) is 0, or when the world's player of ID
    `[player]` (`[world+58h]`, count `[world+5Ch]`) is not this player; else true when
    `[player+4F0h]` is not in the world's unit table (`[world+0Ch]`, count `[world+10h]`, index
    `id & 3FFFFh`, `[unit+10h]` = ID), when `call [[u]+0A4h]` returns 0, or when bit 3 of the
    bitset `[u+4]` is set with a bit count `[u+8]` above 3; else false. It only reads game state.
  - `void __stdcall UhcStartingTcFirst(player*, unit*)`: the log line, only with `log`.
- **Gate hook** at `0x49880A`, 13 bytes (`jmp` + 8 NOP):
  - entry state: ESI = player, EDI = the unit just added, EBX and EBP the function's own; EAX,
    ECX, EDX and the flags are free;
  - `cmp dword ptr [esi+4F0h],0; jl` → `jmp 506B2Ah` (the stock cold chunk, registers unchanged);
  - else if the marker ID ≥ 0, `[edi+5Ch]` ≠ 0, `0x44D7FA([edi+5Ch], type)` and
    `UhcStartingTcStale(esi, edi)` → `jmp 67ABD4h`;
  - else `jmp 498817h`. EBX, EBP, ESI, EDI and ESP as on entry on every path.
- **Proto hook** at `0x506B3B`, 6 bytes (`jmp` + 1 NOP), shared with civFirstTC:
  - entry state: EAX = the unit's proto ID, ECX = database, EDX = proto, EDI = unit, ESI = player;
  - `cmp eax,[ecx+5E08h]`; equal → `jmp 67ABD4h`;
  - else if `g_uhcCivFirstTcOn` ≠ 0: `UhcCivFirstTcMatches(esi, eax, edi)` (stdcall; it changes
    EAX, ECX and EDX); true → `jmp 67ABD4h`;
  - else if the marker ID ≥ 0, `[edi+5Ch]` ≠ 0 and `0x44D7FA([edi+5Ch], type)` → (log) →
    `jmp 67ABD4h`;
  - else `jmp 498817h`. EBX, EBP, ESI, EDI and ESP as on entry.
- **Install both or neither:** the proto hook alone gives FirstTC to marked units but never
  replaces a dead one. This DLL writes the proto hook first and puts its bytes back if the gate
  hook cannot be written.
- **One proto hook for two keys:** `InstallFirstTcProtoHook()` writes the `jmp` once, for
  whichever of startingTC and civFirstTC applies first (`FirstTcProtoHookInstalled()` tells the
  other); write it only once, and verify `FirstTcProtoCheck` only while it is still stock.

### civFirstTC

Code: [civs](porting-code/civs.md#civfirsttc).

- **State** (`civfirsttc.cpp`): the tags by civ ID (the civ object each was read for, its text,
  and the resolved proto with the proto array it was resolved in); `g_uhcCivFirstTcOn`, 1 once the
  key is applied, read by the shared proto hook; the `log` flag and the once-per-game log table.
- **A player's proto** (`CivFirstTcProto`): database `[[C66234h]+140h]`; civ ID as `0x4539D3`
  (`[[player+20h]]` when `[player+24h]` > 0). No tag, an empty text, or `0x405C2E(db, civ ID)` not
  the civ object the tag was read for → -1. Resolve the text with `0x5A2346` whenever `[db+54h]` is
  another array than the one it was resolved in; an unknown name gives -1 and one log line.
- **Tag hook** at `0x52BB07`, 8 bytes (`jmp` + 3 NOP), in the civs.xml parser FUN_0052A590:
  - entry state: ESI = the child node, EBX = database, `[esp+10h]` = the civ;
  - `pushad`, then `UhcCivFirstTcTag(node = ESI, civ = [esp+30h])` (stdcall), with AL carried
    through `popad`;
  - true → `jmp 52B43Dh`, the next child, which reads only the stack;
  - false → re-execute `xor edi,edi; cmp dword ptr [ebx+80h],edi` and `jmp 52BB0Fh`, whose `jle`
    reads those flags;
  - `UhcCivFirstTcTag`: element name `[[node+4]+18h][[node+18h]]` (index below `[[node+4]+1Ch]`),
    compared with L"firstTC" without case; text `[node+14h]`, narrowed to ASCII and trimmed;
    stored under the civ ID `[civ+8]` with the civ pointer; true for every `<firstTC>`, whatever
    its text.
- **Placement wrapper:** `WriteCall(0x925F4C, UhcRmPlaceObjectDef)`, an
  `int __fastcall(def, unused, player, x, z, count)` with the thiscall frame of `0x925936`
  (`ret 10h`; x and z are floats, passed on as raw dwords):
  - call `0x925936` unchanged unless a tag exists, the world and database exist, `[def+0Ch]` > 0,
    `[def+55h]` = 0, an item (`[def+8]`, 20 B each, `+0` proto ID) holds `[db+5E08h]`, and the
    owner `[world+58h][player]` (0 ≤ player < `[world+5Ch]`) has a resolved proto other than
    `TownCenter`;
  - in a Nomad start (`[game+92Ch]` non-null and its byte `+1A95h` ≠ 0, as `0x90B683`), call it
    unchanged (and log, with `log`);
  - otherwise compute the new proto's footprint as `0x924B1D` (proto `0x45316E(db, id)`; when
    `0x45EE02(proto, 2)`, `(int)([proto+88h] × [[world+88h]+1Ch] × 2 + 0.5)` and the same with
    `[proto+8Ch]`, else 0); save each `TownCenter` item and set its `+0` to the proto and `+0Ch` /
    `+10h` to the larger footprint; call `0x925936` with the same arguments; put back each saved
    item that is still below `[def+0Ch]` and still holds the proto; return place's result.
- **FirstTC:** the civFirstTC branch of the shared proto hook (startingTC above).
  `UhcCivFirstTcMatches(player, protoId, unit)` is true when the player's proto is `protoId`
  (≥ 0) and the Nomad byte is 0; it logs with `log`.
- **Town hook** at `0x679AC8`, 6 bytes (`jmp` + 1 NOP), in FUN_0049039A:
  - entry state: EDI = player, ECX = database; after `0x679ACE`, EAX, ECX and EDX are written
    before they are read;
  - re-execute `mov ebx,[ecx+5E08h]`; call `UhcCivFirstTcTownProto(EDI)` (stdcall); a result
    ≥ 0 replaces EBX; `jmp 679ACEh`;
  - `UhcCivFirstTcTownProto`: the player's proto, or -1, unless the FirstTC `[player+4F0h]` is in
    the unit table (as `0x44CC6D`), of exactly that proto (`[[unit+5Ch]+4]`), owned by the player
    (`[unit+44h]`), alive (`call [[unit]+0A4h]`), and a colony starts at it: `[player+3E0h]`
    non-null, bit 0 of its first byte clear, and a colony `[[list+8]+4·[[list+14h]+4k]]`
    (k < `[list+18h]`) with `[colony+28h]` = the FirstTC ID, as the loop at `0x7C2407` tests.
    Return -1 when any of these fails (the colony case is logged once per game).
  - Keep the colony test: FUN_007C238E spawns only at such a colony, and `0x679B63` clears the
    request after the call whether or not anything spawned. Without the test, a building with no
    colony would use up the request with nothing spawned.
- **Order:** after startingTC, as in `features.h`; or install the shared proto hook yourself, once.

### scenarioCivs

Code: [civs](porting-code/civs.md#scenariocivs).

- **State** (`scenariocivs.cpp`): the `log` flag; `g_second`, true while the loader walks `scenariocivs.xml`;
  `g_first`, the civ count when that walk began.
- **Hook** at `0x52B485`, 5 bytes (`jmp`), in the civs.xml loader FUN_0052A590, where its walk over the
  root's elements ends:
  - entry state: `[esp+1Ch]` = the civ database (EDI too), `[esp+100h]` = the loader's XML reader;
  - `pushad`, then `UhcScenarioCivsNext(reader = esp+120h, database = [esp+3Ch])` (stdcall, offsets
    after `pushad`), with AL carried through `popad`;
  - true → `mov edi,[esp+1Ch]` and `jmp 52A62Bh`: the stock code reads the reader's new root, checks it
    is `Civs` and walks it, appending each `<civ>` with `0x52A4DB`;
  - false → re-execute `push 0BCEE80h` and `jmp 52B48Ah`.
- **`UhcScenarioCivsNext`:**
  - when `g_second` is set and the count `[db+28h]` is above `g_first`: clear `g_second`, give each civ
    from `g_first` on bit 1 and not bit 0 of the byte at `[civ+128h]` (`[[db+24h]+4·id]`), log, false;
  - otherwise (the end of civs.xml): no `data\scenariocivs.xml` nor `.xmb` → false; else
    `0x599A7D(reader, [0D6F510h], L"scenariocivs.xml", 0, 1)` (thiscall, `ret 10h`); false → log, false;
  - check the document (root `[reader+8]`): its name is `civs` (any case), every child is `civ`, each
    `<name>` is letters, digits and `_` and no civ of `[db+24h]` nor of the file has it (any case);
    a failure → log, false;
  - `g_first` = the count, `g_second` = true, true.
- **Order:** none; the only key that writes `0x52B485`. The civ tag hook (`0x52BB07`) runs inside the
  second walk too.

### ageUpBuildings

Code: [civs](porting-code/civs.md#ageupbuildings).

- **State** (`ageupbuildings.cpp`): the cfg protos (a lazily resolved name list) and the `log` flag.
- **Picker hooks**, each replacing the TownCenter compare of an age-up picker; the stock Asian test before
  it (0x7E6919, 0x7E8050) stays as it is, so `wonderCivUnitType`'s call there still verifies:
  - `0x7E6905`, 16 bytes (`mov eax,[edi+5E08h] / cmp eax,[esi+4] / je 7E6926h / jmp 7E6A2Eh`), in
    `uiPoliticianUI` 0x7E686E. Entry: ESI = the player's proto, EDI = the database. Re-execute the compare;
    equal → `jmp 7E6926h`; else `UhcAgeUpListed(ESI)` (stdcall bool): true → `7E6926h`, false → `7E6A2Eh`;
  - `0x7E803F`, 13 bytes (`mov edx,[ecx+5E08h] / cmp edx,[edi+4] / je 7E8059h / jmp 7E8092h`), in
    `uiPoliticianUIInSelected` 0x7E7EC1. Entry: ECX = the database, EDI = the proto. The same, with
    `UhcAgeUpListed(EDI)`, `7E8059h` and `7E8092h`;
  - EAX, ECX and EDX are free at all four continuations; `UhcAgeUpListed`: the proto ID `[proto+4]` is listed.
- **List wrapper:** `WriteCall(0x81A44D)` and `WriteCall(0x819052)`, the calls of `0x4C6968(techStatus, unit)`
  (thiscall, `ret 4`) in the politician list builders, to an `__fastcall(status, unused, unit)` that returns
  the stock answer, and when it is true and the unit's proto `[unit+5Ch]` is listed, whether the proto's
  command list `[proto+E8h]` (6-byte entries, `word` ID, `byte` kind 1 = tech; count `[proto+ECh]`) holds the
  tech ID `[[status]]`.
- **Check:** list a building that has politicians in its `<Tech>` list; its age-up button opens the dialog
  with those politicians only, and the choice is queued in that building.

### ageUpTitles

Code: [interface](porting-code/interface.md#ageuptitles).

- **Sites:** five calls of `0x58EA52` (thiscall(BString* out, string ID), `ret 4`), each redirected (5 bytes): `0x81A3B6`
  (European window, a revolution too), `0x818171` and `0x8181BE` (Asian, first and second line), `0x81ACE6` and `0x81AD33`
  (native).
- **Entry:** ECX = `out`, `[esp+4]` = the string ID, the dialog in EBX (European) or ESI (the other two). Return `out` in
  EAX and leave with `ret 4`. With no line for the player, call `0x58EA52` with the same arguments.
- **Player, age and culture:** `[dlg+13Ch]`, `[player+50h]` + 1, and `[civ+0Ch]` against `0x602BAA(database, name)`.
  `[dlg+144h]` (a revolution) counts only in the European window.
- **`out` is not made yet** at the call: make it once, by ID (`0x58EA52`) or from wide text (`0x401A12`). When the ID has
  no text, free it (`0x4010CA`) before making the game's.
- **Test:** a civ with a line of its own and a culture line before it in the file, a civ with only its culture's, one with
  neither; the three windows, ages 1 to 4, and a revolution.

### commandPages

Code: [interface](porting-code/interface.md#commandpages).

- **Sites:** the only call of the command panel's refresh, `0x4614D9` (`call 46188Eh`, 5 bytes, thiscall(ui)), redirected; the
  shared 7-byte `jmp` at `0x462317` (`panelbuttons.cpp`); in the modes' function a `jmp` at its head `0x996A04`
  (`81 EC A4 03 00 00`) and one at `0x996D0B` (`8B 84 91 B4 01 00 00`), continuing at `0x996D12`, or at `0x996F67` to leave a
  mode out.
- **First pass:** call `0x46188E` and count at `0x462317`: the group `[esp+40h]`, whether the cell
  `[ui+(row*6+column)*4+1B4h]` exists (row `[ui+308h]`, column `[esp+1Ch]`). When the cell is missing set the row back to an
  existing one, or the loop ends and the rest are not seen. Leave the panel as it is when nothing is missing.
- **Second pass:** `0x46163F(ui)`, `[ui+308h]` = 0, `0x46188E(ui)`, writing row and column at `0x462317`. Leave a button out by
  jumping to `0x46268A`.
- **Seventh column:** row 3 of the layout, when its first cell is not lower than row 2's. The buttons past the grid go to
  `(3, 0)` to `(3, 2)`, and after the second pass show the holder `[ui+170h]` (0x4615D3 hides it before each refresh). Move
  the gadgets with a second place, the panel first, or clicks in the column go to the map.
- **Do not count** a button of the group whose `[0CF05F0h][group]` is 255 (the AI's) or with a picture `[esp+3Ch]` below 0.
- **Notes to write again** for a moved ability: `[ui+310h]` (a bit per cell, `[ui+318h]` bytes), `[ui+31Ch]` (IDs in cell
  order) and `[ui+320h]` (how many); for command 35h, `[ui+2ECh]`.
- **Draw again at once** after a page turn: `[owner+0B0h]` = 1000, `owner` = `0x40439A([[[0C67310h]+920h]+234h])`.
- **Beside `nativePreview` or `transformChecks`:** they share the site `0x462317`; the layout runs after the filters.
- **Test:** a building with four short groups, one with more buttons than cells, one with a big button, a cannon with its two
  modes, the seventh column with a queue under way, an ability used from the second page, a group that loses a unit, and the normal and the minimised interface.

### politicianPlacesFix

Code: [civs](porting-code/civs.md#politicianplacesfix).

- **Site:** a 7-byte `jmp` at `0x81A45A` (`8B CF E8 A2 45 D7 FF`, `mov ecx,edi / call 58EA03h`) in the European
  politician list builder FUN_0081A2B8; continue at `0x81A461`, or leave at its exit `0x81A848`
  (`8B 83 6C 02 00 00`, `mov eax,[ebx+26Ch]`). Check both against your DLL first: `ageUpBuildings` writes the call
  at `0x81A44D`, five bytes before, which does not overlap.
- **Entry:** EBX = the dialog, EDI = the tech status of the politician about to take place `[ebx+26Ch]`; EAX, ECX
  and EDX are free. `UhcPoliticianNoPlace(EBX, EDI)` (stdcall bool) counts the places n from 0 whose
  `[dlg+198h+4n]` (`PoliticianDlg-Politician%d`) resolves with type 0 and `[dlg+1E8h+4n]` (`Poli%dName`) with type
  10h, through `0x40423C` (thiscall(manager `[[0xC66244]+44h]`, handle, type), `ret 8`, null if none). True when
  `[ebx+26Ch]` has reached that count: `jmp 81A848h`; else re-execute the two instructions and `jmp 81A461h`.
- **Test:** WoL's four-place `uipoliticianEuropeandlg.xml` and five politicians of the next age obtainable (two more
  `TechStatus obtainable` lines in a civ's `Age0` tech): without the key the age-up click crashes at `0x81A80C`; with
  it the dialog shows four.

### politicianEnablesTech

Code: [civs](porting-code/civs.md#politicianenablestech), and the shared hooks
[tech tags](porting-code/helpers.md#tech-tags) and the place observer of
[politicianPlacesFix](porting-code/civs.md#politicianplacesfix).

- **Data:** the shared `<Tech>` node hook at `0x61FDB8` (the dataLint row above): for each `<Tech>` node, walk its
  children (`[node+8]`, count `[node+0Ch]`; a child's name `[[child+4]+18h][[child+18h]]`, its text the BString
  `[child+14h]`) and keep the `<PoliticianEnablesTech>` texts and every tech's `<Icon>` text (the tech record keeps
  only a texture handle at `[NodeData+14h]`). The parser itself ignores a child it does not know. Resolve the names
  with `0x600BE1` (`thiscall(db, const char*)`) at the first dialog.
- **Dialog:** in the politicianPlacesFix hook at `0x81A45A`, before the builder fills place n = `[ebx+26Ch]`
  (EBX = the dialog, EDI = the tech status): find the place's gadgets by name (`0xAB7C2F` on the dialog's root gadget
  `0x404296([dlg+148h])`). For a tagged politician hide `Poli%dPortrait` and `Poli%dDescription` (`0x448F13`), set
  this key's portrait texture from the politiciandata record (`[dlg+18Ch]`, 14h-byte entries, `+0` tech ID, `+4` the
  path; `0x638823(gadget, BString*)`) and its texture coordinates (vtable `+D8h`(0, 0, u, v)), put the shorter
  description box's handle in `[dlg+210h+4n]` so that the builder fills it, and fill each tech's name (`0x58EA52` of
  `[NodeData+8]`), help text (`[gadget+68h]`, the rollover builder `0x4C737C(text, status, player, unit, 1, 0, 1, 1)`)
  and icon (`0x638823` with the `<Icon>` path). Otherwise put the stock description handle back and show the stock
  gadgets. The tech status: `0x4C5394([world+7Ch], player ID)`, entry `0x4804B3(list, tech ID)`.
- **Beside another DLL:** WoL's DLL rewrites the description text at `0x81A5CB`; the handle swap keeps working, as
  the builder reads the handle at `0x81A596`, before that.

### transformInventory

Code: [techs](porting-code/techs.md#transforminventory).

- **Hook** at `0x9C7625`, replacing `mov eax,[esi+58h] / test eax,eax / je 9C763Ch` (7 B):
  - entry state: ESI = the unit, EBP = the player's copy of the new proto, `[esi+5Ch]` = the old
    proto, x87 stack empty. The unit has left the other players' knowledge bases (0x9C75FE) and
    its player's lists (0x9C7620); it goes back at 0x9C7658 / 0x9C768D, and setHP's checkState runs
    at 0x9C76F3;
  - call the helper `UhcTransformInventory(unit, newProto)` (stdcall) with every register
    preserved (`pushad` / `popad`);
  - re-execute the stolen code: `mov eax,[esi+58h]; test eax,eax`; jump to `0x9C762C` when EAX is
    not 0 (it pushes EAX), else to `0x9C763C`. The flags are dead after the `je`.
- **Helper rules:**
  - treat `[proto+E0h]` as the resource object (InitialResource list at `+0`) and
    `[[unit+B4h]+94h]` as the inventory (list at `+4`);
  - compare resource types by decoding entries (`[list][r] ^ [0xC6DF14+4r]`, r < `[0xC6DF38]`) and
    testing `> 1e-6`; never write decoded values back, copy raw with 0x480A73;
  - reuse an existing inventory (set `+0Ch` and `+10h` to −1), create a missing one with 0x9BFE5A,
    never free one that you then re-create in the same call;
  - free (only for a new proto without a resource object, if you offer `all`) with cdecl 0x4BA757
    followed by `[[unit+B4h]+94h] = 0`, as 0x4BA74C / 0x4BA7A7 do;
  - with `scale`, compute the factor before the copy and apply it with 0x480B94.
- **Coexistence:** it runs with transformUpdatesLOS (0x9C763F); do not verify `TransformSetProto`
  in this feature, since that feature may have written its `jmp` there.

### costEscalationTechs

Code: [buildings](porting-code/buildings.md#costescalationtechs). It needs `AddTechSubtype`, in the
[helpers](porting-code/helpers.md#tech-subtypes).

- **Sites:** a 5-byte `jmp` at `0x61FF5D` (`57 8B 7C 24 08`), the `call` at `0x6206B2` (`E8 80 88 F7 FF`), and 9-byte `jmp`s
  at `0x8F978D` (`83 F8 63 0F 87 5E 17 00 00`) and `0x8FB051` (`83 F8 5E 0F 87 40 11 00 00`). Check them against your DLL first: another key that adds a Data subtype
  must share them.
- **Test:** a tech with the effect in the [modding guide](modding-guide.md#costescalationtechs): the button's cost changes
  and the food drops by it.

### randomCost

Code: [buildings](porting-code/buildings.md#randomcost). It needs `AddProtoTagHandler`
([helpers](porting-code/helpers.md#proto-tags)), `AddWorldTick` ([helpers](porting-code/helpers.md#world-tick)),
`OnDatabaseLoad` ([helpers](porting-code/helpers.md#extra-abstract-unit-types)) and the saved markers, stat 68h
([helpers](porting-code/helpers.md#state-kept-for-a-saved-game)).

- **Sites:** 5-byte `call`s, each over a stock `call` whose arguments are already pushed: in the cost getter `0x480B1E`,
  the copy of the proto's cost at `0x480B5B` (`E8 13 FF FF FF`, EBX the player, EDI the player's proto); in the Train
  enqueue `0x9EAC35`, the payments at `0x9EAF9A` (`E8 CB E4 EE FF`, EBP the count) and `0x9EB053` (`E8 12 E4 EE FF`),
  and the getter call that fills an entry's cost record at `0x9EB291` (`E8 88 58 A9 FF`); the refunds of an entry's
  record at `0x9EB43E` (`E8 C1 BB EE FF`), `0x9EB60D` (`E8 F2 B9 EE FF`) and `0x9EBA5D` (`E8 A2 B5 EE FF`). Check them
  against your DLL first: none is shared with another key here.
- **What it keeps:** the game seed and, per player and tagged proto, the count of purchases not refunded; both are
  saved markers on one living unit, written by the world tick.
- **Test:** a proto with the tag: the tooltip's price changes after each purchase, the gold drops by it, a cancel
  refunds it, and a saved game loaded in a new process gives the same next prices.

### unitTypeTechs

Code: [buildings](porting-code/buildings.md#unittypetechs). It needs `AddTechTypeSubtype`, in the
[helpers](porting-code/helpers.md#tech-subtypes), and `OnDatabaseLoad`.

- **No site of its own:** the Data subtypes `AddUnitType` and `RemoveUnitType` come through the tech subtype hooks (the
  head `0x61FF5D`, the call `0x6206B2`, `0x8F978D` and `0x8FB051`), shared with every key that adds a Data subtype.
  `AddTechTypeSubtype` reads the effect's `unittype` into `[effect+10h]` (an abstract type: a proto or an unknown name
  drops the effect) and sets flag 20h in `[effect+9]`, so the pass after a load `0x94DDEA` runs the effect again: a
  proto's type bits are not in a saved game.
- **What it writes:** one bit of the player's copy of the proto, in the buffer `[proto+30h]` (`[proto+34h]` bits),
  indexed from the first abstract ID `[database+19B0h]`. The per-player clone `0x67E011` gives each copy its own buffer,
  so the change reaches that player alone, and the is-a test `0x44D7FA` reads it at once. The bit is on when the base
  proto has it or some `AddUnitType` runs, and no `RemoveUnitType` runs; the counts are per copy and type, and a new
  world or data load clears them.
- **Not changed:** stock's table of protos by type behind `0x453326` (the KB's counts and queries), built from the data
  and shared by every player.
- **Test:** a tech with `AddUnitType` of a marker type for one player: that player's units get the marker's feature, and
  the other player's do not.

### sharedBuildLimit

Code: [buildings](porting-code/buildings.md#sharedbuildlimit). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags).

- **Sites:** a 5-byte `jmp` at `0x4C7B5F` (`83 EC 10 8B D1`), continue at `0x4C7B64`; and the `call`s at `0x4C8B81` and
  `0x70F5EF`. Check them against your DLL first.
- **Test:** two protos sharing a limit: the second stops when the first fills it, and the tooltip shows the total.

### ifTechObtainableOverLimit

Code: [buildings](porting-code/buildings.md#iftechobtainableoverlimit). It needs only the tech lookup 0x600BE1.

- **Sites:** a 7-byte `jmp` at `0x8D8E02` (`8B 54 24 30 52 8B CE`), continue at `0x8D8E09`; and a 10-byte `jmp` at
  `0x8D8F51` (`5F 5E 5D 5B 83 C4 0C C2 1C 00`), continue at `0x8D8F5B` or return. Check them against your DLL first.
- **Test:** a flagged card whose `FreeHomeCityUnitIfTechObtainable` units go over the limit: without the key none
  arrive, with it all of them.

### trainBatchSize

Code: [buildings](porting-code/buildings.md#trainbatchsize). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags).

- **Sites:** a 5-byte `jmp` at `0x9CE645` (`call 0x8D051B`), continue at `0x9CE64A`; and a 5-byte `jmp` at `0x51DB0F`
  (`5F B0 01 5E 59`), continue at the `ret` `0x51DB14`. Check them against your DLL first: another key that adds a proto
  tag must share the second.
- **Test:** the tag on a proto: five clicks queue in that size, and the log shows the proto.

### inventoryByHitpoints

Code: [buildings](porting-code/buildings.md#inventorybyhitpoints). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags).

- **Sites:** the `call` at `0x7D66D6`, of `0x9C738B`, in the transform command's per-unit execute.
- **Test:** a damaged building transformed by a button into a tagged crate: the crate holds that share of its resources.

### doNotQueue

Code: [buildings](porting-code/buildings.md#donotqueue). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags).

- **Sites:** a 5-byte `jmp` at `0x9CA1F0`, the head of the test whether a queued action may advance: the key replaces the
  whole function. For the shipments, the `call` at `0x85AD38`, of `0x857204`.
- **Test:** the tag on a unit: with others queued, it trains at once beside them and holds nothing up.

### researchOnTheMove

Code: [buildings](porting-code/buildings.md#researchonthemove). It needs `RequestAbstractUnitType`
([extra abstract unit types](#extra-abstract-unit-types)).

- **Site:** the `call` at `0x487E1B` (`E8 6B FF FF FF`, then `cmp al,1 / setne al`), of `0x487D8B` "the queue holds the
  unit", inside `0x487DED` "can take a move", which the unit's vtable `+8Ch` (`0x487E74`) asks for the order code and
  the leash, for every unit every tick. Verify only: the head of `0x487D8B` (`8B 41 24 85 C0 74 13 8A 40 60 3C 0D`).
  Leave the four other callers of `0x487D8B` alone (`0x672427`, `0x898A7B`, `0x9AD19C`, `0x9CE3BC`).
- **Test:** a unit of the type with a research queued walks when ordered, and the research goes on; without the type
  it stands still.

### nextResearchFree

Code: [buildings](porting-code/buildings.md#nextresearchfree). It needs `AddTechSubtype`, in the
[helpers](porting-code/helpers.md#tech-subtypes), `OnDatabaseLoad`, and `AddResearchPayer`, the
[research payment](porting-code/helpers.md#research-payment) it shares with `researchGrants`.

- **Sites (the research payment's):** the `call`s at `0x9E67E1` and `0x9D54CF`, of `0x8D946A`, and at `0x9E68A0` and
  `0x9D5548`, of `0x480A73`. Its claim takes a research with a share of 0: the payment is skipped and the refund copy
  emptied.
- **Test:** a tech with the effect in the [modding guide](modding-guide.md#nextresearchfree): the next research takes
  nothing, and its cancel gives nothing back.

### researchGrants

Code: [buildings](porting-code/buildings.md#researchgrants). It needs `AddProtoTagHandler`, `AddTechSubtype`,
`AddWorldTick`, `AddUnitPanelRow`, `savedmarkers.h` (stat 66h) and `AddResearchPayer`, in the
[helpers](porting-code/helpers.md#research-payment), and `OnDatabaseLoad`. It comes after `nextResearchFree`, so a research
that key makes free is not asked of this one.

- **Research payment:** the four `call`s of `nextResearchFree` above, written once by whichever key comes first. A claim
  with a share between 0 and 1 pays a scaled copy of the cost (0x480B94 on a local list) and scales the refund copy the
  same way.
- **Step sites:** a 6-byte `jmp` + NOP at `0x9E6622` (`D8 46 6C D9 5E 6C`, `fadd` / `fstp dword [esi+6Ch]` in the
  Research update), continue at `0x9E6628`; and at `0x9D58FF` (`D8 46 70 D9 5E 70`, the CommandResearch update),
  continue at `0x9D5905`. ST0 is the step, ESI the action, EBX / EDI the tech's status entry. Check them against your DLL
  first.
- **Read only:** `0x8D6BAE` and `0x8D6C1B` (can the player pay), `0x44EFFF` (a cost entry), `0x44DDB4` (is built), the
  alive slot of the unit vtable.
- **Test:** the tags on a building, as in the [modding guide](modding-guide.md#researchgrants): its row counts points, a
  research takes one and costs its share, and a building with a Time factor researches that much slower.

### shipTechLimit

Code: [buildings](porting-code/buildings.md#shiptechlimit). It needs `AddCivTagHandler`, `AddWorldTick`,
`savedmarkers.h` (stat 69h), and four shared hooks in the [helpers](porting-code/helpers.md#research-payment):
`AddResearchPayer` (a payer that never claims, to count each paid research) and `AddResearchRefundObserver`, the
[can-research test](porting-code/helpers.md#can-research-test) and the [tech rollover](porting-code/helpers.md#tech-rollover).
It comes after `researchGrants`.

- **Refund sites:** the `call`s of `0x8D7004` (the refund of a cost) at `0x9E6167` (the Research action's cancel, state
  13h, cost `[action+74h]`) and `0x9D56B5` (CommandResearch, `[action+7Ch]`). `[action+64h]` is the player ID and
  `[action+68h]` the tech ID in both.
- **Can-research head:** a 5-byte `jmp` at `0x4C6968` (`55 8B 6C 24 08`: `push ebp / mov ebp,[esp+8]`), continue at
  `0x4C696D`; `bool thiscall(status, unit)`, `ret 4`. A refused tech returns 0 there.
- **Tech rollover:** a 5-byte `jmp` at `0x4C78F3` (`5D 5B 83 C4 40`: `pop ebp / pop ebx / add esp,40h`), the only exit
  of the builder `0x4C737C`; replay the three instructions and leave through its `ret` at `0x4C78F8` (shared with
  `researchGrants`' price). The return address tells the panel and its button overlay buffer: `0x4622CA` (command
  panel, ESP + 2E4h), `0x9AD7F6` (native panel, + 284h), `0x9B763C` (trade route panel, + 26Ch).
- **Read only:** `0x44EFFF` (a cost entry: Ships is 6), `0x94ADAA` (a player's status of a tech), the alive slot of the
  unit vtable, and the status's bit 29 (`YPInfiniteTech`: the bitset `[status+4]`, its bit count `[status+8]`): a
  repeatable tech is outside the rule everywhere (count, refusal, rollover).
- **Test:** `<ShipTechLimit>3</ShipTechLimit>` on a civ, as in the [modding guide](modding-guide.md#shiptechlimit): the
  fourth shipment tech is refused, a cancel gives the slot back, and a save keeps the count; a repeatable crate tech
  that costs a Ship neither counts nor is refused at the limit.

### homeCityTechsInUnits

Code: [buildings](porting-code/buildings.md#homecitytechsinunits). It needs the
[can-research test](porting-code/helpers.md#can-research-test).

- **Start site:** a 13-byte `jmp` at `0x9E67CE` (`6A 12 8B CE E8 8C 70 A6 FF 3C 01 74 EA`: the research start's refusal
  of a HomeCity tech), continue at `0x9E67DB` (accepted) or `0x9E67C5` (refused). ESI = the tech's status, EBP = the
  action.
- **Gather site:** a 9-byte `jmp` at `0x9E6553` (`6A 1E 8B CB E8 07 73 A6 FF`: the Research update's test of
  `CheckLandHCGatherPoint`), continue at `0x9E655C` with AL = the flag. EBX = the status.
- **Test:** a card's tech in a council member's `<Tech>` rows, obtainable: it is researched, becomes active, and its
  button goes away.

### customWalls

Code: [buildings](porting-code/buildings.md#customwalls). It needs `AddProtoTagHandler`, in the
[helpers](porting-code/helpers.md#proto-tags).

- **Layout hook:** a 6-byte `jmp` at `0x9F677A` (`8B F8 3B FD 74 55`: `mov edi,eax / cmp edi,ebp / je 9F67D5h`) in the
  wall layout FUN_009F66D9, after it found the player's civ (EAX; ESI = the player, EBP = 0). The function's return
  address is at `[esp+100h]`. For the UI callers (returns `0x665A01` and `0x847E11`) and a cursor proto
  `[[[0xC66234]+91Ch]+4A4h]` with `<WallPiece>` tags, it leaves at `0x9F6815` with EBP = the post, EDI and `[esp+44h]` =
  the 5-long piece, `[esp+48h]` = the 2-long one, `[esp+4Ch]` and EAX = the gate (the player's copies, 0x45311B);
  otherwise it runs the three instructions and goes on at `0x9F6780` or `0x9F67D5`.
- **Post overlap hook:** a 6-byte `jmp` at `0x508DD4` (`8B 0D 34 62 C6 00`) in the placement test: EDI = the proto being
  placed; a custom wall's post goes to `0x508DF3`, any other re-executes the `mov` and goes on at `0x508DDA`.
- **Test:** a post proto with `wallBuild` and the tags, pieces with `wallBuild` and `wall.xml`: a wall between two clicks
  must be of those pieces, and the stock `WallConnector` must still lay the civ's wall.

### annexFacing

Code: [buildings](porting-code/buildings.md#annexfacing). It needs `AddProtoTagHandler`, `AddWorldTick`,
`OnDatabaseLoad`, and `AddDeathObserver` and `AddDestroyObserver`, in the
[helpers](porting-code/helpers.md#death-observers).

- **Forward hook:** a 6-byte `jmp` at `0x7D7CF1` (`8D 87 A8 00 00 00`: `lea eax,[edi+0A8h]`) in the build command's
  executor FUN_007D79D6, before the right vector `0x423792`, the placement test and the creation. EDI = the command,
  EBX = the player's copy of the proto, EBP = the player. For a proto with `<AnnexOf>`, the helper may write the forward
  at `[edi+0A8h]`; the hook keeps every register and the flags, re-executes the `lea` and continues at `0x7D7CF7`.
- **Link:** the `call` at `0x7D80CF` (`E8 F8 09 CC FF`, of the unit creation `0x498ACC`, thiscall on the world with 8
  arguments, `ret 20h`) goes to a `__fastcall` wrapper that calls it and keeps annex ID → parent ID. Verify only the
  creation's head (9 B).
- **Ghost hook (shared with displayedRange since 2026-11-22, `ghostobservers.*`):** a 5-byte `jmp` at `0x96E4E7` (`A1 34 62 C6 00`: `mov eax,[0C66234h]`) in the placement ghost's update
  FUN_0096E062, before its placement test, ESI = the ghost's visual: the helper may turn the visual's axes (the local UI
  only); every register and the flags are kept, then the `mov`, and it continues at `0x96E4EC`.
- **AI hooks:** a 5-byte `jmp` at `0x73D7D2` (`8D 5C 24 38 53`: `lea ebx,[esp+38h] / push ebx`) in an AI build plan's
  placement test FUN_0073D62B, before PLACE at `0x73D7E3` (EBP = the plan's data, position `+50h`, proto `+ACh`; EAX =
  the player), continue at `0x73D7D7`; and a 6-byte `jmp` at `0x87DB9F` (`D9 E0 D9 5C 24 60`: `fchs / fstp [esp+60h]`)
  in the AI's scan of candidate spots, with PLACE's arguments already pushed, continue at its `call [esi+14h]` at
  `0x87DBA5`. Both write only the caller's forward and right, never a vector inside the exe image, and keep every
  register and the flags.
- **Deaths:** one observer in both lists of `deathobservers.*`: the kill queue drain's call `0x493D8F` (`E8 DC 11 02 00`,
  of the kill handler `0x4B4F70`) and trUnitDestroy's call `0x9828E7` (`E8 C6 FD AE FF`, of the unit removal `0x4726B2`;
  verify only its head, 6 B). A dying parent's annexes are asked to die through `0x4B4DC2(0, 0, 0)` (verify only, 8 B),
  as a trigger's kill; they die in the same drain.
- **Several parents:** `<AnnexOf>` is repeatable: a unit of any listed type or proto can be the parent.
- **WoL's DLL:** none of these sites is in its 287 patched ranges (`wol-memdiff.txt`). It was not run beside that DLL.
- **Test:** Torps on four sides of a Barracks face it, and a trigger's kill of the Barracks drops them at once and not
  another Barracks' Torps.

### noTrainNearEnemyTC

Code: [buildings](porting-code/buildings.md#notrainnearenemytc).

- **Globals:** `g_uhcNoTrainType` (the marker's ID; while it is -1 the hook runs the stock code),
  and the pointer `g_uhcBwrTrainGetter` it calls (owned by buildingWorkRateAuras; `0x9BFE33` by
  default).
- **Helper:** `bool __stdcall UhcNoTrainBlocked(unit* trainer)`: false unless
  `0x44D7FA([trainer+5Ch], type)`; then the nearest enemy FirstTC as in
  [how-it-works.md](how-it-works.md#notrainnearenemytc): players 1 .. `[world+5Ch]`-1 in order,
  `0x44CB21`, `[p+4F0h]` ≥ 0, `0x44CC6D`, owner `[tc+44h]` ≠ the trainer's, `0x484D2D(owner,
  [[trainer+44h]])`, `call [[tc]+0A4h]` (alive), `call [[tc]+0B8h](tc, trainer+14h)`; with
  `near` types, for each one `0x4A1C55(world, trainer+14h, meters, 1, &list)` (one list kept for
  the session: `{int* data; int count; int capacity}`, zero-initialised; the engine grows it) and,
  per ID, `0x44CC6D`, owner not null, not the trainer's, not player 0, `0x44D7FA(proto, type)`,
  `0x484D2D`, alive, `0x44DDB4` (built), then the same distance call. True when the smallest
  distance is below the cfg value. The distance is to the blocker's footprint edge
  ([how-it-works.md](how-it-works.md#notrainnearenemytc)). The decision reads only simulation
  state.
- **Warning (interface only, the shared `floatingtext.cpp`):** after a blocked decision, when
  `[[trainer+44h]]` equals `[[0C66234h]+3C0h]`, `[world+8A8h]` is not null and
  `0x4818F4(trainer, local player)` is true, at most once per 8000 ms of `[world+108h]` per
  trainer ID: two cfg ints through `0x46A144` on
  `0xC66500` with the IDs `[[0CEFFF8h]]` and `[[0CF0000h]]` (defaults 1000 and 2000), a BString
  (`0x401A12` from a wide text or `0x58EA52` from a string ID), then
  `0x8023AE([world+8A8h], &text, t1, t2, [trainer+10h], float[3]{0,0,0}, 0xFFFF4040, 1.0f, 0, -1)`
  and `0x4010CA` on the text. A non-zero second float makes the text rise (the stock 0.1 left the
  screen in about 0.3 s in the test bed).
- **Hook** at `0x9EA410`, in FUN_009EA28B, 8 bytes (`jmp` + 3 NOP):
  - entry state: ESI = the Train action, EDI = the trainer's player, x87 stack empty; EAX, ECX,
    EDX and the flags are free; EBX is reloaded at `0x9EA418`;
  - blocked: `fldz`, `jmp 9EA418h`;
  - otherwise: `mov ecx,[esi+10h]; call [g_uhcBwrTrainGetter]; jmp 9EA418h`;
  - keep ESI, EDI, EBP and ESP; leave exactly one value on the x87 stack.
- **Order:** apply it after `liveBuildingWorkRate`, which checks the stock bytes of
  `WorkRateTrainCall`, and before `buildingWorkRateAuras`, which then sees the Train call hooked
  and only sets the pointer.

### overhealHitpointBars

Code: [healing](porting-code/healing.md#overhealhitpointbars).

- **Globals:** `g_uhcOverhealTypes[8]` (marker or proto IDs, -1 until the data loads; a -1 entry is
  skipped), `g_uhcOverhealTypeCount` (entries in use) and `g_uhcOverhealLog`.
- **"Uses initial":** proto P is of one of the types (`0x44D7FA(P, id)`) and
  1e-6 < `[P+9Ch]` < `[P+98h]` (strict, float compares).
- **Reference** (`float thiscall(unit)` in ST0, called with an empty FPU stack): m =
  `0x480408(unit)`; if `[unit+5Ch]` is not null and uses initial: `[P+9Ch]` when m == `[P+98h]`,
  else m × `[P+9Ch]` / `[P+98h]`; otherwise m. Keep the exact `[P+9Ch]` when there is no override:
  the texts truncate.
- **Ratio** (`float thiscall(unit)`): r = reference; 0.0 when r < 1e-6; 1.0 when `[unit+64h]` ≥ r;
  else `[unit+64h]` / r. The comparisons must treat NaN as 0x45F295 does (`test ah,5 / jnp`,
  `test ah,41h / jnp`).
- **Base** (`float thiscall(database proto)`): `[P+9Ch]` when P uses initial, else `[P+98h]`.
- **Hooks** (each: the result in ST0, then `jmp` to the next stock instruction):
  - `0x45FAAF` (5 B) ECX = ESI = unit: ratio, → `0x45FAB4`;
  - `0x4C5014` (5 B) ECX = EBP = unit: ratio, → `0x4C5019`; keep EBX, EDI, ESI, EBP (popped
    after);
  - `0x698B35` (5 B) ECX = EBX = unit: reference, → `0x698B3A`;
  - `0x4D7575` (6 B) ECX = EDI = unit: reference, → `0x4D75AD` (skips the inlined getter);
  - `0x4D7615` (6 B) EAX = database proto (not null): base, → `0x4D761B`;
  - `0x9AFA2A` (6 B) ECX = database proto (not null): base, → `0x9AFA30`;
  - `0x9AFA4E` (5 B) ECX = ESI = unit: reference, → `0x9AFA53`.

  At every site the FPU stack is empty and EAX, ECX, EDX and the flags are dead after the
  continuation. Preserve EBX, ESI, EDI and EBP.
- **Log callback** (only with `log`): `UhcOverhealLogReference(unit, reference, max)`, stdcall,
  floats by value, called with an empty FPU stack whenever a reference differs from the stock
  max; it logs once per proto name.
- **Display only:** never patch 0x480408 or 0x45F295 themselves; their other callers are
  simulation code.
- **`segment`** (five more hooks, installed only with the option, after their own VerifyAll):
  - `0x45FB6C` (5 B, `jmp 4516B3h`), ESI = unit, `[esp+18h]` = the bar's position, `[esp+15h]` =
    under construction: unless under construction, compute the reference (empty FPU stack), then
    `UhcOverhealQueueSegment(unit, pos, reference)` queues `0x45FB71(world, pos, 1.0, share,
    804F5648h, FFh)` when HP > reference, share = min((HP − reference) / reference, 1). Keep every
    register; → `0x4516B3`.
  - `0x45C4B9` (6 B, `mov ebx,[ebp+8D4h]`), EBP = world: when count × 216 > `[[[0C66044h]+660h]+4]`,
    remove the records of player 804F5648h from `[world+8D0h]` and lower the count; redo the
    load; → `0x45C4BF`.
  - `0x45CB72` (6 B, `add eax,1 / add ecx,1Ch`), ECX = the record's offset, EDI = its sixth vertex
    (the first at EDI − 0B4h), ESI = camera, x87 stack empty: for player 804F5648h only, add
    scale × (1 − share) × `[camera+28h..30h]` to the positions of vertices 0, 2 and 3, set u
    (`+1Ch`) to 1.0 on those and 0.5 on 1, 4 and 5, and the colour (`+18h`, ARGB) on all six; redo
    the adds; → `0x45CB78`.
  - `0x4D7651` and `0x69A9C0` (5 B, `push` of the UTF-16 format), `[esp]` = HP, `[esp+4]` = the
    100 % value: push `<color=r, g, b>` + the stock format + `</color>` when HP > the value, else
    the stock one; change only the flags; → `0x4D7656`, `0x69A9C5`.
  - These depend on the renderer's vertex layout (verified as the whole loop, site
    `HpBarRenderLoop`) and on the marker player ID never being a real player.
  - `0x4C83DF` (9 B, `lea ecx,[esp+70h]; call 4010CAh`), the portrait bar's tail: `[esp+50h]` =
    panel, `[esp+78h]` = group (FPU empty). Work on WoL's own green bar, `handle = [panel+310h]`; add no
    gadget. When `[group+1Ch]` ≥ 0.999 and the group's average min((HP − reference) / reference, 1) is
    above 0 (IDs `[group+10h]`, count `[group+14h]`): `bar = 0x44B8B8(handle)`, `0x40431B(handle)`,
    then `background = [bar+140h]`, and the first time call its vtable +7Ch, `thiscall(background,
    &BString texture, -1)`, with the overheal texture; `0x590772(bar, 1 − share)`. When the overheal
    ends, the same call with `ui\ingame\ui_health_bar`. Reset that state when the panel or its handle
    changes. Don't call the setter `0x5CAF02`: it creates a drawable with no size. Redo the stolen pair;
    → `0x4C83E8`.
- **`stat` in WoL's interface:** the hook below never runs there. The row goes through the
  [unit panel row](#unit-panel-row-the-minimized-interface).
- **`stat`**: `0x4D76DB` (9 B, `mov edi,2; mov [esp+2Ch],edi`): redo both, then for a marked unit
  `[esp+38h]` write row EDI of panel `[esp+50h]` as the Group Health branch (0x69A9D3) does
  (gadgets `[panel+174h+EDI*4]` / `[panel+198h+EDI*4]` through 0x4C519C; vtable +84h with
  0D6F5D0h / 0C6657Ch, +80h with the text, +54h; `[gadget+68h]` = `L""`), and on success
  `add edi,1; mov [esp+2Ch],edi`; → `0x4D76E4`. EAX, ECX, EDX and the flags are dead there.
- **Public helpers** for the other overheal keys (cdecl, in `overheal_hooks.asm`):
  `float UhcOverhealReferenceOf(unit)`, `float UhcOverhealRatioOf(unit)`,
  `int UhcOverhealMarked(proto)`.

### overhealSources

Code: [healing](porting-code/healing.md#overhealsources).

- **Needs** overhealHitpointBars' types and helpers (above); apply it after that key.
- **Globals:** `g_uhcOverhealSourceTypes[8]`, `g_uhcOverhealSourceTypeCount` (the cfg's opt-in types), `g_uhcOverhealAllow`,
  `g_uhcOverhealAllowCap`.
- **Which action overheals:** `<CanOverheal>` and `<OverhealCap>` through `AddActionTagHandler`, kept by (`[proto+4]`,
  `[action+4]`); the Data subtypes `CanOverheal` and `OverhealCap` through `AddTechActionSubtype`, kept by the address
  of the player's copy of the action (guarded by the same key) and computed with `0x7F892A`. Clear both at each
  database load (`OnDatabaseLoad`).
- **Add-HP hook** at `0x4823A3` (8 B: `push ecx; push esi; mov esi,ecx; cmp dword ptr [esi+8],8`),
  ECX = unit, `[esp+4]` = amount (float), `[esp+8]` = flag: pushad, `UhcOverhealAddHp(unit,
  &amount)` (may lower the amount in place), popad, redo the 8 bytes, → `0x4823AB` (`jbe` on the
  `cmp`). Lowering rule: amount > 0, the unit's proto marked, `g_uhcOverhealAllow` = 0 and
  HP + amount > reference → amount = max(reference − HP, 0).
- **Tick max hook** at `0x9E0BBB` (5 B, `call 480408h`), ECX = EDI = target, ESI = the unit's action
  (healer `[esi+10h]`, the player's copy of its tactics action `[esi+4]`), FPU stack empty: ST0 = the reference for
  a marked target and an action that does not overheal, min(reference × cap, max) for one that does; else the stock
  max; → `0x9E0BC0`.
- **Tick add hook** at `0x9E0CE9` (5 B, `call 4823A3h`): `g_uhcOverhealAllow` = the action overheals (and
  `g_uhcOverhealAllowCap` its cap); the stolen call; `g_uhcOverhealAllow` = 0; → `0x9E0CEE`.
- **Search hook** at `0x9CD984` (5 B, `call 45F295h`), ECX = ESI = candidate, healer `[ebp+4]`:
  ST0 = HP / reference (stock rules) for a marked candidate when none of the healer's actions (`[proto+44h]`,
  `[set+1Ch]`, `[set+20h]`) overheals, HP / the highest limit of those that do, else the stock
  ratio; → `0x9CD989`. Coexists with smartHealTargets and healNonIdle (other sites of the loop).
- **The add-HP hook is shared** with overhealDecay: `InstallOverhealAddHook()` writes it once.

### overhealDecay

Code: [healing](porting-code/healing.md#overhealdecay).

- **Needs** overhealHitpointBars' helpers; apply after overhealSources (they share the add-HP hook,
  and the second one must not verify bytes the first already replaced).
- **Gain:** the add-HP hook calls `g_overhealGain(unit, restartDelay)` (set by this key) for a
  positive amount on a marked unit that still takes it above its reference; it stores
  `[world+108h]` in a map keyed by unit ID, or, for a regeneration (restartDelay false), adds the
  unit only if missing, with `[world+108h]` − delay.
- **Regeneration hooks:** `0x490881` and `0x67A03B` (5 B each, `call 4823A3h`): set
  `g_uhcOverhealRegen` = 1, the stolen call, set it to 0; → `0x490886`, `0x67A040`. Without them an
  idle unit that regenerates restarts the delay on every step and never decays.
- **Tick** (registered with `AddWorldTick`, after damageOverTime's): elapsed = `[world+108h]` − the
  last tick's (another world, the time going back or `[world+F8h]` jumping by more than 1 clears
  the map, as does a data reload); for each unit in ID order: look it up (`[world+0Ch]`, ID check),
  alive (`vtbl+A4h`), marked; at or below the reference → forget; inside the delay → skip; else
  `FUN_004820A1(unit, max(HP − rate × elapsed / 1000, reference), 0)` (rate in HP/s, or the
  reference × % / 100).
- **Rate and delay per proto:** `<OverhealDecay delay="S">R</OverhealDecay>` through `AddProtoTagHandler` (the
  attribute with `0x598F37` / `0x402733`), kept by `[proto+8]`; the Data subtypes `OverhealDecay` and
  `OverhealDecayDelay` through `AddTechSubtype`, kept by the address of the player's copy of the proto. A unit takes its
  proto copy's tech value, else its tag, else the cfg's, else 2 % and 0 s; a rate of 0 is not noted.
- **Never** below the reference, never the real clock, never pointer order.

### popCapBuildMessage

Code: [buildings](porting-code/buildings.md#popcapbuildmessage).

- **Hook 1** at `0x7D7E89` in the build executor FUN_007D79D6, 6 bytes over `jg 7D7D50h`: no room stores the key's string
  ID and goes to `0x7D7D50`; else `0x7D7E8F`. No register changes.
- **Hook 2** at `0x7D7D72`, 5 bytes over `push 4642h`: pushes the stored ID, puts 17986 back, and goes to `0x7D7D77`. ECX
  is live.
- **Hook 3** at `0x7D7DB4`, 6 bytes over `mov ecx,[0C66234h]`: EAX = the text, ESI = the player, EBX = the game's vtable.
  After hook 1, for the local player, `cdecl [ebx+68h](game, 2000, 0xC6657C, L"%s", text)`, then `sub esp,10h` and
  `0x7D7DC2`; else the stock `mov` and `0x7D7DBA`.
- **Message only:** the refusal itself is stock.

### healHitpointBars

Code: [healing](porting-code/healing.md#healhitpointbars).

- **Hook** at `0x9E0CEE` in the heal tick, 7 bytes (`jmp` + 2 NOP) over `fld [esp+10h] / fadd [esi+68h]`, right after
  the add-HP call `0x9E0CE9` (overhealSources' tick add hook continues here):
  - entry state: EDI = target, ESI = the heal action (healer `[esi+10h]`), `[esp+10h]` = this tick's HP; EAX, ECX, EDX
    and the flags are free; the x87 stack is empty;
  - with an amount above 0: `FUN_0049AEBF(target, 2.0f)` (thiscall, `ret 4`); then the two stolen instructions →
    `0x9E0CF5`.
- **Order:** after overhealSources in the same DLL, whose `HealTickAdd` check covers these bytes.
- **Display only:** it sets the flash `[[unit+0B4h]+80h]`, which only the floating HP bar reads.

### Unit panel row (the minimized interface)

Code: [helpers](porting-code/helpers.md#unit-panel-row-the-minimized-interface); the two rows are `UhcGatherUnitPanel` in
[`gathering`](porting-code/gathering.md) and `UhcOverhealUnitPanel` in [`healing`](porting-code/healing.md).

**Why WoL needs it.** WoL plays with the minimized interface (`optionminimizedui`). With that option
the exe returns from the stat panel fill FUN_004D70ED at `0x4D7261`, before any row, so everything
that adds a stat panel row (`showGatherRate`, `overhealHitpointBars stat`) shows nothing. The unit
panel keeps one row of its own, the AutoGather rate, in the gadgets `unitResourceRateLabel` and
`unitResourceRateValue` of `uiunitselectionmin.xml`. This code writes that row. It needs no change to
the mod's data.

- **Hook** at `0x699456` (6 B, `jmp` + 1 NOP): stock bytes `8B 7C 24 54 8B CF` (`mov edi,[esp+54h];
  mov ecx,edi`), the join point after the stock AutoGather block. Entry: `[esp+50h]` = the panel,
  `[esp+54h]` = the unit. Re-execute the two instructions and jump to `0x69945C`.
- **Gadgets:** `[panel+33Ch]` label, `[panel+340h]` value, as handles for `0x4C519C`. A null gadget
  means an interface without that row (the normal one): write nothing.
- **Selection:** `0x453B28` returns the current selection from the UI globals alone. Require count
  `[+14h]` = 1 and byte `[+21h]` = 0, as the stat panel's rows do: with a group the panel shows the
  first unit, and its rate would read as the group's.
- **Hiding:** nothing to do. The panel hides these gadgets each time it fills, so the row goes away
  by itself when a writer stops writing.
- **Order:** one row, several keys: the last key added is asked first, so a gathering unit shows its
  rate. In `kFeatures`, `overhealHitpointBars` comes before `showGatherRate`.
- **Add a row with `AddUnitPanelRow`, never a second `jmp` at `0x699456`.**

Check it in the game: with `showGatherRate`, select one gathering villager: `Food (icon): 0.67/s` next
to Resists; it goes when the villager stops, and with two villagers selected. With
`overhealHitpointBars stat`, select a marked unit above its 100 %: `Overheal: 15/30`. The log shows
`hook reached: unit panel row (0x699456)`.

### workRateByAbstractType

Code: [gathering](porting-code/gathering.md#workratebyabstracttype).

- **Sites:** two 5-byte `jmp`s, at `0x8F987C` (`8B 7F 44 3B FD`: `mov edi,[edi+44h]; cmp edi,ebp`, continue at
  `0x8F9881`) and `0x8FB11A` (`8B 76 44 3B F5`: `mov esi,[esi+44h]; cmp esi,ebp`, continue at `0x8FB11F`). No
  range of WoL's DLL overlaps them.
- **In the hook:** the target proto, its base proto, and from the frame the action, key, amount and
  relativity. See the comments in the assembly for the offsets, which differ by 4 in the second site.
- **Data:** WoL must decide about the techs that name both types: see the [modding
  guide](bug-fixes.md#workratebyabstracttype).

Check it in the game: with `showGatherRate`, select a villager on an `OlivePlantation` and activate
`Amalgamation`: the rate goes from 0.28 to 0.34.

### autoGatherScaleByContained

Code: [gathering](porting-code/gathering.md#autogatherscalebycontained).

- **Site:** a 6-byte `jmp` at `0x49EBE4` (`51 53 8B 5C 24 0C`: `push ecx; push ebx; mov ebx,[esp+0Ch]`), continue at
  `0x49EBEA`. No range of WoL's DLL overlaps it.
- **In the hook:** only the assembly; there is no C++ logic but the key.

Check it in the game: add the tag to an AutoGather action of a building that can garrison, select it and put two
units inside: the rate row doubles.

### unitResourceAuras

Code: [gathering](porting-code/gathering.md#unitresourceauras). It needs `AddActionTagHandler` and `AddModifyType`
from the [helpers](porting-code/helpers.md).

- **Sites:** a 5-byte `jmp` at `0x9D033E` (`A1 34 62 C6 00`: `mov eax,[0C66234h]`), continue at `0x9D0343`. It does not
  overlap WoL's DLL. The name hook at `0x5FE6D7` is the one `buildingWorkRateAuras` uses; with both keys there is one
  `jmp` and one list of names.
- **Data:** none: `AreaGatherTree` is already in `sawmill.tactics`. For a ring, its `<modelattachment>` needs a model that
  exists: `torpgatherpower.xml` is not in WoL. The [aura rings](modding-guide.md#aura-rings) have one.
- **Rings:** no new `jmp`; the code calls the game's model functions and needs `AddWorldTick`.

Check it in the game: a `WOLSawmill` among trees, with `log`: a line about every 3 s per tree, for at most 5 trees.

### resourceGatherAuras

Code: [gathering](porting-code/gathering.md#resourcegatherauras). It needs `AddModifyType` from the
[helpers](porting-code/helpers.md).

- **Site:** the `call 4ECD39h` at `0x4ED02A` goes to the wrapper, and the wrapper calls it. WoL's DLL patches `0x4ECD6B`, inside
  that function, for its `danceCiv`: the wrapper calls through it, so the two combine. No range overlaps the call.
- **Ring:** the `call`s at `0x9D0584` (`E8 55 23 FF FF`, has a model) and `0x9D06DC` (hang a model) go to two more wrappers. A
  hook at `0x9D033E`, as `unitResourceAuras` has, does not overlap them: they are inside that function, and each wrapper calls
  the stock function. A DLL with no rings to mark can leave both out: the gather bonus works without them.

Check it in the game: an aura with `MineGatherRate` 2 on an Explorer, and `showGatherRate` on a miner. With a `<modelattachment>`,
the miners wear the ring, and a villager cutting wood does not.

### cratePriority

Code: [gathering](porting-code/gathering.md#cratepriority).

- **Sites:** the `call`s at `0x49A03C` (`E8 FF 1E 04 00`) and `0x50170B` (`E8 76 00 00 00`).
- **Test:** a skirmish with `cratePriority all Gold Wood Food`: gold rises first.

### resourceDebt

Code: [gathering](porting-code/gathering.md#resourcedebt).

- **Sites:** an 8-byte `jmp` at `0x679A0E` (`C7 44 24 10 00 00 00 00`), continue at `0x49A9D0`; at `0x6798F4` (`C7 44 24 74 00 00
  00 00`), continue at `0x49A8E3`; and at `0x6799D4` (`C7 44 24 18 00 00 00 00`), continue at `0x6799DC`. None overlaps WoL's DLL.
- **The gates of negative rates:** a 6-byte `jmp` at `0x48D186` (`0F 8A 93 3D 03 00`), `0x49EE07` (`0F 8A 27 1C 02 00`) and
  `0x4ED03E` (`0F 8B A6 BA 1B 00`). Check them against your DLL's gather hooks: WoL's gather code may already sit near the tick.
- **The return addresses that have no floor** are constants in the helper: `0x4E0CFE`, `0x4C379D`, `0x4ED1F3`. A hook of yours on
  those three calls changes nothing as long as the stock return address stays on the stack.

### truckAttackResourceFix

Code: [gathering](porting-code/gathering.md#truckattackresourcefix).

- **Site:** a 6-byte `jmp` at `0x9EC635` (`8B 97 B4 00 00 00`, `mov edx,[edi+0B4h]`) in the TruckAttack hit; the hook goes on
  at `0x9EC63B` (stock) or `0x9EC64D` (the damage, skipping the inventory reset). WoL's DLL does not patch that range.
- **Test:** an enemy `MonsterTruckA` placed beside a Mill: with the key the Mill keeps its 999 food and villagers gather
  there; without it, the Mill is empty and villagers stand idle beside it.

### deadReplacementAtZeroInventory

Code: [gathering](porting-code/gathering.md#deadreplacementatzeroinventory).

- **Sites:** a 7-byte `jmp` at `0x4B4F2F` (`51 56 8B F1 8B 46 68`, the head of the death replacement; continuation
  `0x4B4F36`) and a 5-byte `jmp` at `0x495D6B` (`A1 34 62 C6 00`, `mov eax,[0C66234h]`, the head of the removal notice;
  continuation `0x495D70`). Verify the calls `0x4F1680` (`E8 AA 38 FC FF`), `0x495DEE` and `0x6A3FF0` too: the first hook
  recognises its caller by the return address `0x4F1685`. Neither DLL of WoL patches these bytes in the map of
  [wol-uhc-map.md](wol-uhc-map.md). <!-- private -->
- **Logic:** the head returns at once when called from `0x4F1685` for a unit whose proto has a `<DeadReplacement>`
  (`[proto+F8h]` ≥ 0), proto flag `0Eh` (`DieAtZeroResources`) and not `0Dh` (cleared by `DoNotDieAtZeroHitpoints`). The
  notice, for such a unit with state bit 12 (a body) and without state bit 29h (already replaced), calls `0x4B4F2F`.
- **Test:** a `Cow` with `<DeadReplacement>Turkey</DeadReplacement>`, killed by a trigger: no turkey while the body lies
  there; settlers gather it, and the turkey appears where the body was when it is used up.

### displayedRange

Code: [gathering](porting-code/gathering.md#displayedrange). It needs `AddProtoTagHandler`, `AddWorldTick`,
`OnDatabaseLoad` and the models on a unit, `unitmodels.*`, in the [helpers](porting-code/helpers.md).

- **Tags:** `<DisplayRange>`, `<AlwaysDisplayRange>` and `<DisplayedRange>` (repeatable) come through the shared proto tag
  hook (`0x51DB0F`).
- **`<Flag>AlwaysDisplayRange</Flag>`:** the `call 4028B4h` at `0x5F726F` (`E8 40 B6 E0 FF`), the last string compare of
  the proto flag parser `0x5F640A` (`stdcall(proto, name)`, `ret 8`), goes to `UhcProtoFlagCompareHook`: it calls the
  compare with the same two arguments and, when it returns non-zero, passes the proto (`[esp+14h]` at entry) and the name
  (`[esp+8]`) to the key, then returns the compare's result. Verify `0x5F7269..0x5F7283` (`ProtoFlagLastCompare`): the
  pushes, the call, `add esp,8 / test eax,eax / je`, and `pop esi / ret 8`.
- **Verify only:** the selection `0x453B28` (`CurrentSelectionGroup`), the unit by ID `0x44CC6D`, the Alt query of the HP
  bar chunk `0x452EA0` (`AltQuery`, 24 bytes), the range getter `0x4946D6` (`ActionRangeByKey`, `float
  thiscall(action, key)`, `ret 4`) and the model functions (`VerifyUnitModels`).
- **The tick,** ten times a second of game time, for the game's world only. Alt is `[[[0C66244h]+74h]+2Ch]`'s vtable `+34h`
  called with 2. A selected unit whose proto has `<AlwaysDisplayRange>`, or `<DisplayRange>` while Alt is held, gets one
  model `effects\uhc_rings\range_<N>.xml` per radius, N the ring size nearest to it (4 to 100 m, `kRadii`), on the bone
  `bonethatdoesntexist` (at its feet). The radii are the `<DisplayedRange>` values, or the range `0x4946D6(action, -1)` of
  each active action (bit 0 of `[action+64h]`) with bit 0Ah (`<RangedLogic>`) in the unit's current tactic
  (`[[unit+58h]+0A8h]` into `[[proto+44h]+10h]`; entries of 12 bytes at `[tactic+44h]`, `+4` the index into
  `[[tactic]+1Ch]`), or in all its tactics when the current one has none. At most 4 rings a unit and 60 in all, the
  units with the longest ranges first. A unit that leaves the selection, or whose Alt is released, loses its rings.
- **Changes:** only what the local player sees: the selection and the keyboard are only read, and a model is a visual.
- **Test:** with the ring files in `art\effects\uhc_rings`, select a fort with `<DisplayRange>1`: no ring; hold Alt: a 40 m
  and a 26 m ring; release Alt: none. A unit with `<AlwaysDisplayRange>1` shows its rings without Alt.

### showGatherRate

Code: [gathering](porting-code/gathering.md#showgatherrate).

- **WoL's interface:** the panel hook below writes the stat panel, which the minimized interface
  never fills. Add the [unit panel row](#unit-panel-row-the-minimized-interface) too.
- **Globals:** `g_uhcGatherRecords` (4000h records of 20h bytes: `+0` gatherer ID, written last;
  `+4` action; `+8` resource; `+0Ch` target ID; `+10h` float rate; `+14h` float elapsed; `+18h`
  game time), `g_uhcGatherRowPending`, `g_uhcGatherRowRes`, `g_uhcGatherRowRate` (float).
- **Record hook** at `0x4ED044` (8 B), on the simulation path, every gather loop of every unit:
  - entry: ST0 = R (rate per second), the only x87 value; ESI = the Gather action; `[esi+10h]` the
    gatherer and `[[esi+10h]+44h]` its player, both non-null; elapsed at `[esp+30h]`; flags dead;
  - write only DLL memory; keep ST0 exactly (multiply a copy: `fld st(0); fmul [player+37Ch];
    fstp`), leave the x87 depth and control word as found, preserve EAX / ECX / EDX (dead, but
    cheap) and EBX / ESI / EDI / EBP;
  - re-execute `fmul dword ptr [esp+30h]; fst dword ptr [esp+14h]` and jump to `0x4ED04C`.
- **Panel hook** at `0x4D7834` (7 B):
  - entry: the fill's frame (`[esp+2Ch]` row, `[esp+38h]` unit, `[ebp+8]` selection), x87 empty,
    flags dead; EAX, EBX, EDX, EDI may be anything (the stock AutoGather path arrives so);
  - pending flag set: clear it and take the stock path;
  - otherwise call `bool __stdcall UhcGatherPanelRow(unit, selection, row)` with EAX / ECX / EDX
    saved; on true set the pending flag, EBX = `[esp+2Ch]`, jump to `0x69AF7C`;
  - stock path: `mov esi,[esp+38h]; mov ecx,[esi+5Ch]`, jump to `0x4D783B`.
- **Row value hook** at `0x69AFE0` (6 B): pending → EBX = `g_uhcGatherRowRes`, `[esp+1Ch]` =
  `g_uhcGatherRowRate`, jump to `0x69B02A` (keep ESI / EDI, the gadgets; EAX is free); else
  `mov ecx,[0C66234h]`, jump to `0x69AFE6`. Write this hook before the panel hook.
- **Never use a stack slot as the re-entry guard:** the formatter's `%d/s` branch writes
  `[esp+0Ch]` (0x69B0EF, 0x69B0FB); a whole-number rate would then repeat the row in rows 2..8.
- **Provider** at the imm32 `0x5D2D3C`: `bool __stdcall(Value*)` (`ret 4`, ECX unused). Return
  false unless `Value.type` = 3; otherwise assign the text to `Value+4` with
  `0x443BB8(&value->text, &src, -1, -1)` (src = a BString whose first dword points to your
  `wchar_t` buffer) and return true, or return true without assigning (empty string). Do **not**
  write the imm32 at `0x5D06E8` (ids 19h / 1Ah): WoL's `uimainnew.xml` reads
  `{currentUnitGatherRate(gold)}`, which must keep failing.
- **Record validity**, shared by both readers: same ID; `[[unit+58h]+24h]` = the action; byte
  `[action+61h]` = 5; `[action+10h]` = the unit; resource < `[db+80h]`; rate > 0; age in
  `[world+108h]` ms within max(2500, 2000 × elapsed), at most 60000; `[player+338h]` = 0; the
  target, if found, not `0x44CAC4(proto, 58h)`.

### linkedResource

Code: [gathering](porting-code/gathering.md#linkedresource). It needs `AddProtoTagHandler`, `AddActionTagHandler`,
`AddWorldTick` and `OnDatabaseLoad`.

- **Inventory add:** a 5-byte `jmp` at `0x49A5E6` (`A1 34 62 C6 00`: `mov eax,[0C66234h]`), the head of the add every
  take goes through, `bool thiscall(inventory, resource, float)`, `ret 8`. While the data has a tagged proto
  (`g_uhcLinkedOn`), `UhcLinkedInventory` may handle the add (a negative add on a linked inventory goes to the mine's,
  then the state check `0x482152` runs on the mine) and the hook returns its result; otherwise the trampoline
  `UhcLinkedInventoryStock` re-executes the `mov` and continues at `0x49A5EB`. The C++ side calls that trampoline, never
  the hooked head.
- **Inventory recreate:** a 9-byte `jmp` at `0x9BFE5A` (`56 8B F1 8B 86 B4 00 00 00`), the head of `thiscall(unit)`,
  which returns the inventory: the hook runs the stock body (the three instructions, then `0x9BFE63`), then
  `UhcLinkedRegister(unit)` adds a tagged unit to the links, and it returns the inventory in EAX.
- **AutoGather pay:** a 7-byte `jmp` at `0x4C378A` (`8B 7C 24 10 8B 56 10`: `mov edi,[esp+10h] / mov edx,[esi+10h]`),
  with ESI = the action, EBX = the resource, `[esp+10h]` = the amount: `UhcLinkedAutoGather` takes the amount from the
  mine or the building's own stock and writes back what that pays; the two instructions are re-executed, continue at
  `0x4C3791`. The add at `0x4C3798` stays stock, because `resourceDebt` reads its return address.
- **Order:** the first two heads are inside ranges that `unitResourceAuras` (`InventoryAdd`) and `transformInventory`
  (`InventoryRecreate`) verify, so linkedResource is applied after them (after `resourceDebt` in `kFeatures`).
- **The tick:** once a second for a building with no mine, the units of the type around it (FUN_004A1C55, the is-a test,
  the distance slot `+B8h`); every 250 ms of game time, the mine's main resource entry is copied into the building's
  inventory with `0x58EF83`. The links are by unit ID in an ordered map; a new game forgets them.
- **Test:** a tagged building by a Mine, with villagers on it: the Mine's stock falls, not the building's own.

### buildingWorkRateAuras

Code: [buildings](porting-code/buildings.md#buildingworkrateauras).

- **Globals:** `g_uhcBwrTrainGetter` (exported data, `void*`, default `0x9BFE33`): set it to the
  wrapper when the feature applies. A hook that replaces the Train call at `0x9EA410` (this DLL's
  noTrainNearEnemyTC) must call through it.
- **Name hook** at `0x5FE6D7` (`jmp`, 1 NOP), in FUN_005F5645:
  - entry state: EAX = the result of `0x443C10(name, L"AutoGatherRate", 0, -1)` (0 = equal), ESI =
    the name (`BString*`), `[esp]` = the ESI the function saved;
  - EAX = 0: keep it; else call `0x443C10` again with `push -1; push 0; push L"BuildingWorkRate";
    mov ecx,esi` (thiscall, `ret 0Ch`) and set EAX = `40h - 0Eh` on 0, `-0Fh` otherwise;
  - continue at `0x5FE6DD` (`pop esi; add eax,0Eh; ret`). EBX, ESI, EDI, EBP kept; ECX, EDX and the
    flags free.
- **Rate wrapper**, the target of the calls at `0x9E65F7`, `0x9D58D4`, `0x6AB23F` and (when
  `0x9EA410..0x9EA417` are stock) `0x9EA413`, and the value of `g_uhcBwrTrainGetter`:
  - entry state: ECX = the unit, `[esp]` = the return address, x87 stack empty;
  - `[ecx+0B4h]` null or `[[ecx+0B4h]+0C8h]` null: `jmp 9BFE33h`;
  - otherwise: push ECX, EDX; call `0x9BFE33` (ECX = the unit; ST0 = base); factor = 1.0f;
    collect the unit's actions with type byte `[+60h]` = 2Ch (**and, in WoL, 46h**: its
    ModifyActionFix retypes the tactics-driven class) from `[[unit+58h]+14h]` (`{count +0, data
    +8}`, children at `[+40h]`, depth first, parent first; stop at 16 levels and use 1.0) whose
    `[+64h]` = 40h; call `0x4B3C7D(ecx = 0, &factor, &{data, count}, 40h)` (`ret 0Ch`); use 1.0
    when it returns false or `factor < 1e-6f`; ST0 = base × factor (base itself when the factor is
    1.0); pop EDX, ECX; `ret`;
  - on return: ST0 = the rate, ECX, EDX, EBX, ESI, EDI, EBP as on entry; EAX and EFLAGS clobbered
    (each caller writes EAX before reading it and calls a function before reading the flags).
- **Getter head:** the wrapper calls `0x9BFE33`, so a getter hook (liveBuildingWorkRate) applies
  first; this DLL checks that the getter's first 5 bytes are stock or that hook's `jmp`.
- **Order:** apply it after every feature that verifies the four call sites as stock bytes
  (liveBuildingWorkRate, noTrainNearEnemyTC). Check the Train call (`BwrTrainCall`) on its own and
  leave it alone when it is not stock.
- **Stat 40h** is this DLL's number for BuildingWorkRate. Keep it, or agree on another one, if your
  DLL adds its own ModifyTypes.

### decimalPopulation

Code: [population](porting-code/population.md#decimalpopulation).

- **Globals:** `g_uhcPopScale` (K; 1 without the key) and `g_uhcPopStockClamps` (1 when this key
  installs the cap hook itself), both read by the cap hook of basePop/extraPop
  (`src/hooks/limit_hooks.asm`).
- **Cap hook** at `0x4581F3` (basePop's): every limit is in whole population and is multiplied by
  K: base + extra, the bonus `[player+4F4h]`, and with the stock clamps on, `[world+31Ch]` + extra
  and 250. **In WoL** this site is WoL's own basePop/extraPop hook
  (`ExtendLimitsByXmlFeature?`): scale its limits the same way instead of installing this one.
- **Parse calls** (`0x5FB92E`, `0x5FD719`): `bool __cdecl f(const char* text, int* out)`. The
  text is ANSI. `out` is the handler's argument slot; `out + 1` holds the proto. Write
  `round(value × K)` and return true, or return false (the stock error path).
- **Effect calls** (`0x8FA835`, `0x8FA8CF`): `void __cdecl f(rel, int* out, int base, float
  amount, negate)` with the stock five arguments; call `0x7F899B` with `round(amount × K)` for
  relativity 1 (or any value but 0, 2, 3), `amount × K` for 3, and for 2 with relativity 1 and
  `lround(base × amount − base)`. Write K into the imm32 at `0x8FA84A`.
- **PopulationCap hooks** (`0x8D87AB`, `0x8D20AB`): `fld [esp+X]; fimul K; frndint; fnstcw
  [esp+X]`, continue 8 bytes later. X = 34h / 20h.
- **Team cap** (`0x679694`): EAX = an ally's raw cap; `min(EAX, 200 × K, [world+31Ch] × K)`;
  ECX, EDX free; continue at `0x6796B8`. **Start bonus** (`0xA0D2D1`): EAX += (EBX +
  `[ESI+320h]`) × K, keep EBX, EDX free; continue at `0xA0D2D9`.
- **XS wrappers:** cdecl, two arguments read in place (declare none: a caller may push fewer, and
  a declared parameter's slot can be reused as scratch); call the stock impl from the site's
  bytes with both. Getters divide (half away from zero; `kbGetPopSlots` rounds a positive value
  up; `kbUnitPickGet*` keep negatives); setters multiply a value ≥ 0 (argument 1, or 2 for
  `kbUnitPickSet*`). Return the stock EAX.
- **Data refs:** write the wrapper into the provider imm32 (`+4`) and `6A 03 58 90` at `+20h`;
  the wrapper is `bool __stdcall f(Value*)`: type must be 3; call the stock provider with
  `{2, 0}`; assign the text to the Value's BString (`0x443BB8`, `-1, -1`).
- **colorizePop:** `int __cdecl f(BString* arg)`: the number after the first `(` × K, −1 if none.
- **Format wrappers:** cdecl, arguments read in place: `(dest, format, a0..a3)`; replace the
  i-th conversion (i = 0, or 1 at `0x6F580C`, 2 at `0x6F2DB5`) with `%s`, pass the text in its
  slot, call `0x444EFB`. **In WoL** `0x710651` (and `0x71063C`) are redirected by
  `DoubleShipmentsInspectFixFeature`: call this wrapper from WoL's replacement, or the reverse.
- **Order:** after basePop/extraPop.

## 5. Integration rules

- **Keep the cfg keys and their syntax:**
  - `healNonIdle [UnitType]`, default `AbstractHealNonIdle`;
  - `hcShipmentPointFallback <Proto|FirstTC> …`, 1 to 64 entries;
  - `damageOverTime [log] [noticktext]`, with `<AttachProtoUnit>` (and optionally
    `<AttachMaxStacks>`, `<AttachSnare>`, `<AttachTickText>`) in `protoy.xml` and an `Attaching`
    action on
    the attachment proto;
  - `dodgeAnyUnit [UnitType] [log]`, default `AbstractDodge`, and any number of
    `dodgeSoundSet <UnitType> <SoundSet>` / `criticalSoundSet <UnitType> <SoundSet>` lines;
  - `liveBuildingWorkRate [log]`, `transformUpdatesLOS [log]`, `snareOnlyHitUnit [log]`,
    `wonderPanelSkipAuras [log]`, `customHotkeyContexts [log]`;
  - `techPrereqRecheck [N] [full] [log]`, N from 1 to 1000000;
  - `maintainWaitForPop [UnitType] [log]` (default `AbstractMaintainWaitForPop`),
    `lifespanAfterConstruction [UnitType] [log]` (default `AbstractLifespanAfterConstruction`),
    `noCorpseDopples [UnitType] [log]` (default `AbstractNoCorpseDopple`),
    `gaiaSocketsOnly [UnitType] [log]` (no default: every socket),
    `steadyHitpointBars [UnitType ...] [log]` (up to 8; no type: every unit);
  - `fastVertexFill [log] [verify]`;
  - `rendererOption [vulkan|dx9] [folder=<dir>] [log] [conf=<DXVK options>]` (`conf=` takes the rest of the line);
  - `broadsideMuzzleLimit <N> [UnitType] [log]`, N from 1 to 255, one line;
  - `abilitySlots <N> [log]`, N from 6 to 36;
  - `techRenameEffect [log]`, also read as `enableTechRenameEffect`;
  - `danceBonusCivs <Civ> [<Civ> ...] [log]`, several lines add up;
  - `startingTC [UnitType] [log]` (default `AbstractStartingTC`);
  - `civFirstTC [log]`, with `<firstTC>Proto</firstTC>` inside a `<civ>` of `civs.xml`;
  - `transformInventory [all] [scale] [UnitType] [log]` (no default: every in-place transform);
  - `noTrainNearEnemyTC <meters> [UnitType] [near <UnitType>|FirstTC]... [nowarn | warn=<text> |
    warn=<stringID>] [log]`, meters above 0 and at most 1000, up to 4 `near`, one line (default
    `AbstractDaimyo`, `near FirstTC`, the warning on);
  - `overhealHitpointBars [UnitType ...] [segment[=RRGGBB]] [bar=<texture>] [stat[=Label]] [log]` (default `AbstractOverheal`, up to 8 types, one
    line);
  - `showGatherRate [UnitType] [log]` (no default: every unit);
  - `buildingWorkRateAuras [log]`;
  - `decimalPopulation [K] [log]`, K from 2 to 1000 (default 10).

  The [modding guide](modding-guide.md#5-feature-reference) then applies as written.
- **Verify, then write.** Check all of a feature's ranges first, and write nothing if any range
  differs.
- **Order.** Apply the features in the order of `kFeatures` in
  [`src/features.h`](../src/features.h). Three constraints matter: `noTrainNearEnemyTC` after
  `liveBuildingWorkRate` (both check `WorkRateTrainCall` as stock bytes; only the first writes
  inside it), `buildingWorkRateAuras` after both (it redirects the four getter calls and finds
  the Train call already hooked when `noTrainNearEnemyTC` is on), and `civFirstTC` after
  `startingTC` (they share the proto hook at `0x506B3B`, written once by whichever applies first).
  `noTrainNearEnemyTC` and `buildingWorkRateAuras` share `g_uhcBwrTrainGetter`: port both, or
  define that pointer as `0x9BFE33` in a port of `noTrainNearEnemyTC` alone.
- **Apply from `UHCMain`.** Every hook is in code that runs later, during data load or in game.
- **Multiplayer determinism** ([how-it-works.md](how-it-works.md#5-rules-that-keep-multiplayer-deterministic)):
  - names are resolved inside the game, from its own database;
  - choices follow cfg order, then the stock unit query order;
  - poisons tick on the game time `[world+108h]`, in integer milliseconds and key order;
  - `techPrereqRecheck` schedules on the world's step count, never on a clock;
  - predicates that mirror stock code (`maintainWaitForPop`, `snareOnlyHitUnit`, `startingTC`,
    `civFirstTC`, `noTrainNearEnemyTC`, `buildingWorkRateAuras`) call the same engine functions
    with the same arithmetic;
  - `civFirstTC` reads its tags while `civs.xml` is parsed on every machine, decides from each
    player's civ and the random map's Nomad byte, and restores the object def after each
    placement;
  - `transformInventory` copies the encoded amounts raw; only `scale` divides two game values
    (single precision);
  - `overhealHitpointBars` and `showGatherRate` change only the interface; `showGatherRate`'s
    record hook runs in the gather code but writes only the DLL's memory;
  - no hook sends a network command.

  Keep it that way if you change the code. In particular, never set the shipment point through
  `aiSetHCGatherPoint`'s setter (`0x82D9CB`): it sends a network command, which every machine
  would then send.
- **Saved games and replays:** `healNonIdle` and `dodgeAnyUnit` add a unit type, which changes the
  unit type count, and so do `maintainWaitForPop`, `lifespanAfterConstruction`,
  `noCorpseDopples`, `broadsideMuzzleLimit`, `gaiaSocketsOnly`, `startingTC`,
  `transformInventory`, `noTrainNearEnemyTC`, `overhealHitpointBars` and `showGatherRate` when
  their type is a new name. Load saves and replays with the same DLL and cfg they were made with.
  `damageOverTime` keeps its poisons outside the game state, so a loaded game has none.
  `buildingWorkRateAuras` modifiers are saved with stat 40h; a DLL without the feature ignores
  them. `civFirstTC` adds no unit type, but a recorded game generates its map again on playback,
  so it needs the same `civs.xml`, `placementrules\colonies.xml` and `protoy` as well.

## 6. Data and testing

- **Data.** WoL's data is plain XML: each section of the [modding guide](modding-guide.md#5-feature-reference)
  says what its key needs, and an existing type or proto name in the cfg needs no edit.
- **Log.** If you kept `Log` and `TRACE_ONCE`, the lines to expect are listed per key in the
  [modding guide](modding-guide.md#5-feature-reference):
  - at startup, `applied`;
  - while the data loads, `hook reached: abstract unit types (0x51BA31)` and
    `unit types: AbstractHealNonIdle -> <ID> (…), added`;
  - in game, the `hook reached` line of each feature hook.
- **In game:**
  - **healNonIdle:** with `healNonIdle xpMedicineMan`, a medicine man heals a Tomahawk while it fights.
  - **hcShipmentPointFallback:** delete every Town Center (and every other stock fallback
    building) and send a shipment. It must arrive at the first listed building that still
    stands. With `civFirstTC` (or `startingTC`) and `hcShipmentPointFallback FirstTC`, a player
    whose first town center is a Market and who has no Town Center receives a shipment at the
    Market (the log names it as FirstTC).
  - **civFirstTC:** give a civ `<firstTC>Market</firstTC>` in `data\civs.xml`, the Market
    `<Flag>StartingColonyBuilding</Flag>` and a `<type maxcount="1">Market</type>` in the
    `<starttypes>` of `placementrules\colonies.xml`, then start a skirmish as that civ: the map's
    Town Center is a Market, and the starting Settlers stand at it. A skirmish against an AI of
    an untagged civ checks that it still gets its Town Center and plays. Real clicks are needed
    for the skirmish and for sending a card
    ([developer guide](developer-guide.md#driving-the-game-unattended)).
  - **damageOverTime:** with the data of the
    [modding guide](modding-guide.md#damageovertime) and `damageOverTime log`, hit a unit once and pull
    back. The log must show one `tick` line per ROF with the hitpoints falling. Then start a skirmish
    against an AI and check that the AI plays. A tactics file with a line break after a tactic name
    stops the AI scripts from compiling ([modding guide, "Tactics files"](modding-guide.md#tactics-files)).
  - **dodgeAnyUnit:** mark a non-monk unit, make `YPDodge` active for its player, and let enemies
    shoot it. With `dodgeAnyUnit … log`, about one hit in seven logs
    `dodgeAnyUnit: unit N (Proto) dodged a hit`; a Japanese monk still dodges.
    `tools/testbed.py` builds such a fight with no clicks
    ([developer guide](developer-guide.md#driving-the-game-unattended)).
  - **dodgeChance:** with `dodgeChance <marker> 50 ranged log` and `dodgeChance <marker> 0 melee`,
    about half of the musket shots and none of the pike thrusts on a marked unit log `roll … ->
    dodged`; a rule with `notech` dodges without `YPDodge`, one with an unknown tech logs `rule
    disabled`.
  - **The other features:** the test that confirmed each one, with its data, is in its "Status" in the
    [modding guide](modding-guide.md#5-feature-reference). For each, run the same test with and without
    the key: the run without it must show the bug. Two pitfalls from these tests:
    scenario triggers cannot give build or work orders (use real clicks for placing foundations,
    `lifespanAfterConstruction` and `gaiaSocketsOnly`), and synthetic key presses do not reach the
    game's hotkeys (`customHotkeyContexts`).
- **Check the type table** with the game running: `python -I tools/re/inspect_unittypes.py
  AbstractHealNonIdle` lists the protos that carry the type.

## 7. What is not verified

- **In WoL (updated 2026-11-04):** the features below ran on WoL's exe and data, with this project's DLL
  replacing WoL's in a test copy, single player, each with a run without its key. Next to WoL's own DLL
  they ran only from `dinput8.dll` ([section 8](#8-beside-wols-dll-without-porting)), on 2026-11-05 and 2026-11-06:
  the keys whose sites WoL holds failed `VerifyAll` as intended, the others applied and most reached their hooks, and a
  few were checked by effect ([wol-uhc-map.md](wol-uhc-map.md#running-beside-wols-dll-dinput8dll-2026-11-05)). No port
  into WoL's DLL was built, so a clash inside it can only be read from
  [section 1](#1-check-that-you-can-use-the-sites).
  - **Filmed, with the key off as control:** `healNonIdle`, `smartHealTargets`, `dodgeAnyUnit`,
    `dodgeChance`, `damageOverTime`, `spreadAnyAccuracy`, `liveBuildingWorkRate`,
    `buildingWorkRateAuras`, `techPrereqRecheck`, `maintainWaitForPop`, `transformUpdatesLOS`,
    `transformInventory`, `broadsideMuzzleLimit`, `abilitySlots`, `wonderPanelSkipAuras`,
    `lifespanAfterConstruction`, `customHotkeyContexts`, `snareOnlyHitUnit`, `techRenameEffect`,
    `noCorpseDopples`, `danceBonusCivs`, `noTrainNearEnemyTC`, `startingTC`, `showGatherRate`,
    `decimalPopulation`, `steadyHitpointBars` and the three overheal keys.
  - **Partly:** `snareOnlyHitUnit`'s gain was measured in one run each way: the group arrived
    at 50 s with the key and about 54 s without.
  - **Checked, not filmed:** `rendererOption` (2026-11-10): the entry, the switch and the three fallbacks in WoL's
    options menu, with this project's DLL and from `dinput8.dll` beside WoL's own DLL (WoL's folder byte for byte as
    before once removed); FPS in [performance.md](performance.md) §11. Not in multiplayer.
  - **Checked, not filmed:** `fastVertexFill` (2026-11-10) draws the same picture by design. In WoL its `verify`
    argument compared 105,340 fills (15.6 million vertices) of a skirmish with the stock code: no mismatch. Its
    gain was measured on the stock game only (+7 % at 1920×1080 and 2560×1600), and it did not run from `dinput8.dll`.
  - **Test data, not WoL's own:** poison, the test techs and auras, the Outpost's lifespan, the
    aura before a wonder's power, and overheal's `MaxHitpoints` were added to the test copy for the
    video and removed after. WoL's data has no `SetTechName` effect, no wonder with two abilities and
    no overheal yet.
  - **Filmed on a test map only:** `civFirstTC`, the substitution and the first town center.
  - **Not filmed in WoL:**
    `gaiaSocketsOnly`, `multipleInstances`.
- **Multiplayer, saved games and replays:** untested for every feature.
- **hcShipmentPointFallback:**
  - `FirstTC` was confirmed in game with `civFirstTC` only; with `startingTC`, and the owner check
    on a converted first town center, it was not tested;
  - water shipment points (`[hc+190h]`) were not tested (the key does not change them).
- **healNonIdle:**
  - a direct order (right-click) on a fighting unit was not verified.
- **dodgeAnyUnit / dodgeSoundSet / criticalSoundSet:** confirmed in single player only; the
  sound sets were checked in the log, not by ear. The unit's rollover text about dodging (if any)
  still names only the Japanese monks (0x6AB049, not traced).
- **damageOverTime:** confirmed in single player only, with hand attacks, instant shots, arrows, grenades,
  cannon balls and area damage, `DamageBonus` and a tech on X, X's DamageFlags after a conversion, an
  attacker removed, kill XP, and the three optional tags. A tick on an AI army unit after the attacking unit is gone (the p11 = 0 path) comes from the
  code; the attacker-gone path ran in game, but not on an army unit.
- **multipleInstances:** confirmed with two copies on one machine, in single player only.
- **The WoL Tier 2 features** (2026-10-29, single player only; "(every player needs the same line)" for every
  one that changes the simulation):
  - **confirmed in game:** `liveBuildingWorkRate` (`Maintain`; train, research and the
    TrainPoints refresh on 2026-10-30), `techPrereqRecheck`, `maintainWaitForPop` (Ottoman settlers; batches and `SingleUse`
    not tested), `transformUpdatesLOS` (tech transforms; revolutions not tested),
    `broadsideMuzzleLimit` (normal attack; `PowerBroadside` not tested), `abilitySlots`,
    `wonderPanelSkipAuras`, `lifespanAfterConstruction` (the countdown hold; the
    `AlphaFadeLifespan` fade-out hold not checked), `techRenameEffect` (saved games not tested),
    `noCorpseDopples`, `danceBonusCivs` (Regeneration; Training in WoL, 2026-11-04; XPTrickle and Gathering not tested);
  - **confirmed in game, 2026-11-04 in WoL:** `snareOnlyHitUnit` (positions sampled with and without
    the key), `customHotkeyContexts` (real key presses queued the units; without the key, nothing);
  - **not tested in game:** `gaiaSocketsOnly`. The stock interface already refused a player's
    socket in the test, and the order path that bypasses it (WoL's case) was not driven.
- **The WoL Tier 1 and Tier 3 features** (2026-10-29, single player only, all 21 WoL keys on
  together):
  - **confirmed in game:** `transformInventory` (six `TransformUnit` cases, and WoL's `HCCardDogTaxWar` with a key-off run;
    `all`, `scale`, a marker, revolutions and a conversion afterwards not tested),
    `noTrainNearEnemyTC` (pause near an enemy Town Center or a `near` Stable, resume when it died,
    the warning with its default, UTF-8 and string-table texts; a trainer with a queue does not
    move in stock, so walking away does not happen), `buildingWorkRateAuras` (`Maintain`; train, research and powers not tested);
  - **confirmed in the interface:** `overhealHitpointBars` (the unit panel's text and bar; the
    floating and group bars not compared on their own), `showGatherRate` (the stat panel row for
    berries; in WoL, 2026-11-04, the data ref and the unit panel row);
  - **confirmed in game:** `startingTC` (a marked building became the first town center of a player
    without one, and in WoL the `MaoriPa` replaced a dead `TownCenter`); a pending lifespan and the
    placement effect were not driven. The other `TownCenter` checks are not covered (question Q2 in [wol-requests.md](wol-requests.md)).
- **civFirstTC** (2026-10-29, single player): confirmed in game on a test map (editor route) and
  in skirmishes on Mongolia: the substitution, the first town center, the town starting units
  (with `StartingColonyBuilding` and `<starttypes>`), an untagged AI keeping its Town Center, and
  a shipment to the building through `hcShipmentPointFallback FirstTC`. Not tested: a Nomad start, WoL's
  civs and buildings, multiplayer, recorded games, the `no colony` log path. Not
  covered: AI scripts that expect a Town Center (a tagged AI stayed idle), the engine AI's
  automatic base, the age-up picker, the start camera, the `Maintain` spawn gate, the water
  shipment point.

## 8. Beside WoL's DLL, without porting

`dinput8.dll` is this project's code as a DLL of its own: WoL's exe imports `DINPUT8.dll`, so Windows loads the one next to
the exe, with no change to any WoL file. It moves the last `jmp` of the boot stub, so it runs after WoL's `UHCMain`, and
every key checks its sites as usual. To install it, see the
[modding guide](modding-guide.md#adding-these-features-to-wol); which keys work is in
[wol-uhc-map.md](wol-uhc-map.md#running-beside-wols-dll-dinput8dll-2026-11-05).

- **It is not a port:** WoL's DLL does not know the keys, and its hooks stay first. A port is still the way to change
  behavior at the sites WoL holds.
- **Limit:** a key whose site WoL holds cannot run from `dinput8.dll` unless the hook can move to code WoL's replacement
  still calls, as `hcTargetTechs` and the tech subtypes did. The hook must not be written over WoL's.
