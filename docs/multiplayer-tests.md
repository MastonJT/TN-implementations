# What was played between two players

Every key and pack of this repo, in matches between copies of Wars of Liberty 1.2.0e on one PC, on 2026-12-30. The program is
`tools/mptest.py` and the matches are in `tools/mptest_cases/`; `python -I tools/mptest.py results --md docs/multiplayer-tests.md`
writes the table again from the runs.

## How a match is judged

- **In step:** the game never says that the players are out of sync, and with both copies paused at the same moment their units,
  hitpoints, places, resources and population are the same. The comparison is ours because the game does not watch every value.
  Late in long, crowded matches the pause catches the copies one step apart: from 15 minutes on (7 with four
  copies), differences under 0.8 m, 30 hitpoints and 5 of a resource are taken as that. They do not grow, and they came with
  `modelCacheLimit` as the only key too.
- **Works:** the effect was seen in both copies, in the log of the key or in the units, hitpoints and resources. `applied` in the
  log counts only for keys that act before a match or on the screen alone; the table then quotes that line.
- **Both players / Roles changed:** the same match with the guest in the host's place.
- **One player only:** one copy with the key, the other without it, for what is only drawn on a player's own screen.
- **Without it:** the control. The effect must be missing.

## What these matches do not show

- A real network: delay, lost packets, routers. The copies talk inside one PC.
- Other PCs, video cards or versions of Windows.
- More than four players, the ESO lobby and the launcher's rooms.
- `kbUnitSyscalls`: it adds functions for the AI's scripts, and no match here calls them.
- `twoScoutCivs` has no row of its own: the Koreans' line is in WoL's cfg, so it was on in every match with our own `UHC.dll`.
- The packs `fonts` (only letters on the screen; it needs aoe3-blender-tools) and `immigrant-shipments` (its techs are in WoL's
  development data, not in the public 1.2.0e).
- The two campaigns' packs: they are for one player.

## What every player needs

- **The same data.** The game compares it when a player joins and refuses one whose `protoy.xml`, `techtreey.xml` or another
  data file differs: "Error joining: Version mismatch". A pack that changes data therefore goes to every player, even when it only
  changes what one player sees, as `politician-ui` and `maps`.
- **The same lines in the cfg** for every key that changes the match. A key that is only drawn can differ, and the column "One
  player only" shows which ones were played so.
- **The option "Allow WarChiefs civilizations"** in the host's lobby, when somebody plays a civilization the game counts as native
  (WallMapu and the Iroquois in WoL, and any that `nativeCivs` marks). Without it the lobby changes that player's civilization
  and says nothing.

## Faults found and mended that day

- **Out of sync: features that follow the match from step to step.** A multiplayer match makes its world twice, and the second
  one can land at the first one's address in memory on one PC and elsewhere on another. The features took "another address" for
  "another match", so one PC started its counts again and the other did not. `autoGatherFrom` broke 4 of about 30 matches. Now
  `src/worldref.h` tells two matches apart by the number of data loads, in all 62 features that keep something of the match.
- **Out of sync: `randomCost`,** in the second match of the same program: its seed was not taken from the shared random numbers
  alone.
- **`cultureUI` lost the culture's look in multiplayer,** and with it the Great War's: its interface is built for the first of
  the two worlds, and the key waited for that one.
- **Out of sync: `towBend` in one copy alone,** which the guide allowed. The game takes a shared random number each time a unit
  changes its walk, and the key leaves most of those changes out. Nothing was wrong with it in both copies; the guide now says that
  every player needs the same line.
- **`increasingTrainBlocks`** refused every order of a unit that takes no population. Such a unit now trains one by one.
- **`orPrereqsQty`** did nothing beside WoL's own DLL, which is how players have it. The commands of `selectFattened` and
  `nurseryFactor` had the same fault.
- **The packs `faith` and `homecity-models`** could not be applied together from Engine Ext Manager.
- **`homecity-models` left its moved home cities black in every match between players.** This one was missed on 2026-12-30: the match ran in step, the
  table said "look at the pictures", and nobody did. Found and mended on 2026-12-31. The game takes every `homecity\` out of the paths
  it writes down for a match, and the pack's new paths had a second one ([the pack's README](../wol-fixes/homecity-models/README.md)). The
  matches now fail by themselves when a home city is black, and `tools/check.py` refuses such a path.
- **Found by reading, with no match broken by them:** `turretArc` asked the player's own screen which way a unit was facing;
  `handReachCharge` and `handChargeRetarget` kept their notes by an address that can be used again; `nextBuildFree` numbered its
  effects across matches, which a saved match would have carried to a player with other numbers.

## Played again on 2026-12-31

- `packs-plasencia-cannon` and `combat-b-movestart`, with the pack as it is since that day: without `towTurn` and `groupKeepsPace`, and
  with its smoke on the barrel. Both players, roles changed and without it; the other runs in the row of `moveStartAnimation` are from
  the day before.

<!-- results: written by mptest.py results --md -->

| Key or pack | DLL | Case | Both players | Roles changed | One player only | Without it | Other runs | What was seen |
|---|---|---|---|---|---|---|---|---|
| `abilitySlots` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | abilitySlots: unit 7 (Explorer) shows ability 7 of its list (record 104, power 46, enabled), past the stock 6 |
| `accuracyTechs` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 4 Crossbowmen with the 0.05 tech took 0, the other player's 4 took 684; hook tech subtype apply (0x8F978D) |
| `age-up-ui` | beside WoL's | packs-ui-revamp | in step, works |  | in step, works |  |  | in both copies; on screen only, look at the pictures: the age-up window in its new look |
| `ageFiveShipments` | beside WoL's | techs-cards-ages | in step, works | in step, works |  | in step, no effect | again: in step, works | 8 Redcoats of a card with <age>4</age>, sent in Age V |
| `ageUpBarTechs` | beside WoL's | techs-panels | in step, works |  | in step, works |  |  | ageUpBarTechs: the bar shows tech 10543 of player 1 at 0.02 (logged once) |
| `ageUpBuildings` | beside WoL's | techs-ageup | in step, works | in step, works |  | in step, no effect |  | ageUpBuildings: the age-up dialog opens on proto 444; age 1 after the politician was researched in the Market (0 before) |
| `ageUpTitles` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | ageUpTitles: player 1, civ 13, culture 1, age 1, title: "Appoint a Prime Minister" (line 2) |
| `annexFacing` | beside WoL's | buildings-place | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | 1 Torp built beside the Barracks, 0 after it fell (0 Barracks left) |
| `armoured-cannon` | beside WoL's | packs-armoured-cannon | in step, works | in step, works |  | in step, no effect |  | Fahrpanzer walks at 3.99 m/s and the enemy lost 900 hit points |
| `art-dmg-bones-20261123` | beside WoL's | packs-guerrilla | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: nothing to see; without it the Market's fall can crash |
| `asianCivs` | ours alone | techs-asian | in step, works | in step, works |  | in step, no effect |  | export: 11.6 for the Koreans with five miners, 0.0 for the French; asianCivs isAsianCiv (0x454F1D) |
| `attackOrderApproach` | beside WoL's | combat-b-approach | in step, works | in step, works |  | in step, no effect | again: in step, works | the wagons out of range lost 750 hit points; 7 decisions, the same in both logs; attackOrderApproach (order plan update 0x943ACD) |
| `attackTargetLock` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | the target was held 9 times, the same in both logs, up to 26.3 m away (range 12); hook attackTargetLock (0x48A5CD) |
| `attackTypeIcons` | ours alone | interface-wolkeys | in step, works |  |  |  |  | hook reached: attackTypeIcons minimized panel (0x699D31) |
| `auraStacking` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | under an aura of 1.5 times the speed the forbidden wagon walked 49.1 m, the other 73.6 m; hook aura filter (0x9D0633) |
| `auto-scout` | beside WoL's | packs-auto-scout | in step, works | in step, works |  | in step, no effect |  | the envoy went 100 m by itself, the two ravens 77 and 44 m; autoScout command (0x7C8E49) |
| `autoGatherFrom` | beside WoL's | economy-idle | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; drop: in step, works; replay: in step, works | 4 villagers never ordered took 226 food from the bushes beside them |
| `autoGatherScaleByContained` | beside WoL's | economy-buildings | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | food: 44.2 with 4 inside, 3.0 from the same building empty |
| `autoScout` | beside WoL's | economy-scout-overheal | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | the Envoy scouted to 69 m, and moved 0.0 m after the Stop order |
| `basePop` | beside WoL's | techs-pop | in step, works | in step, works |  | in step, no effect |  | 1 Settler trained at a population over 200 (2 Halberdiers of 100 each) |
| `betterfreedynamicunit` | ours alone | economy-market | in step, works | in step, works |  | in step, no effect |  | 3 free sheep at 45 s of an effect of 10 every 2 minutes (whole steps give 10) |
| `bigButtonCivs` | ours alone | techs-big-button | in step, works |  | in step, works |  |  | hook reached: bigButtonCivs command panel (0x461BD8) |
| `boomerang` | beside WoL's | packs-boomerang | in step, works | in step, works |  | in step, no effect |  | returningProjectile launch creation (0x49969B); the enemy lost 394 hit points; 4 boomerangs in the air in the best picture |
| `broadsideAim` | beside WoL's | combat-b-cart-looks | in step, works |  | in step, works |  |  | broadsideAim: 1550 ms, unit 0 fires at 1: bone_aim_r01 at -12.0 degrees; the shot leaves 1.443 1.675 -2.590 (0.00 from his muzzle at rest), its effect 1.418 1.675 -2.409 (20 lin... |
| `broadsideArc` | beside WoL's | combat-b-ships | in step, works | in step, works |  | in step, no effect |  | 0 times a cannon held its fire and 40 times it fired, the same in both logs; the target lost 1020 |
| `broadsideBothSides` | beside WoL's | combat-b-ships | in step, works | in step, works |  | in step, no effect |  | the Fluyts on its two sides lost 700 and 750 hit points; broadsideBothSides (0x4C139A) |
| `broadsideBothSides` | beside WoL's | combat-b-throw-and-cart | in step, works | in step, works |  | in step, no effect | again: in step, works | the soldiers on its two sides lost 30 and 45, both alive; broadsideBothSides (0x4C139A) |
| `broadsideMuzzleEffect` | beside WoL's | combat-b-cart-looks | in step, works |  | in step, works |  |  | broadsideMuzzleEffect: unit 0 (WoLWarWagon/StaggerRangedAttack) fires: carreta_blindada_shot (3 lines; 3 in the other copy) |
| `broadsideMuzzleLimit` | beside WoL's | combat-b-ships | in step, works | in step, works |  | in step, no effect |  | the Tekkousen's target lost 1350 hit points (compare with the control); hook reached: broadsideMuzzleLimit (0x5033D5); broadsideMuzzleLimit: unit 6 (ypTekkousen) has 10 right an... |
| `broadsideSoundSet` | beside WoL's | combat-b-cart-looks | in step, works |  | in step, works |  |  | broadsideSoundSet: unit 0 (WoLWarWagon/StaggerRangedAttack) fires: sound set RifleShot (3 lines; 3 in the other copy) |
| `bufferedFileReads` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | bufferedFileReads: read-only files get a 64 KB read-ahead buffer (multiplayer-safe: same bytes); readahead: a worker thread reads the next block of each file |
| `bufferedFileReads` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | bufferedFileReads readahead: 9589 blocks asked of the worker, 8731 read, 4807 used by the game (353 waited for, 39.6 ms in all); 18034 buffer refills |
| `building-bones` | beside WoL's | packs-guerrilla | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: the damaged Royal Court and Mahalla |
| `buildingGather` | beside WoL's | economy-buildings | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | the Market took 200 gold from the Mine beside it |
| `buildingWorkRateAuras` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | 2 Ranger(s) at 26 s, of 30 s of training, with the Explorer's x3 aura |
| `cantBeSlowed` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | 7 and 7 snares of two Uhlans ignored in the two copies by the marked wagon, which lost 261 HP and walked 58.2 m; the plain one 40.4 m; hook cantBeSlowed (0x4DD201) |
| `cardAge` | beside WoL's | techs-cards-ages | in step, works | in step, works |  | in step, no effect | again: in step, works | 1 large crate of coin of an Age II card at 13 s, in the Discovery Age |
| `cardCountBadges` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | hook reached: cardCountBadges panel (0x9A5328) |
| `carreta-blindada` | beside WoL's | packs-carreta-blindada | in step, works | in step, works |  | in step, no effect |  | both envoys hurt at 10 s (54 and 14 hit points); broadsideBothSides (0x4C139A) |
| `changelog-box` | beside WoL's | packs-ui-revamp | in step, works |  | in step, works |  |  | in both copies; sliderArt: applied |
| `civDeckSize` | beside WoL's | techs-decks | in step, works | in step, works |  | in step, no effect |  | civDeckSize: British home city (call 0x852E45): deck limit 40 -> 10 in both; the deck saved with 25 cards keeps 25, which trimDecks cuts |
| `civFirstTC` | beside WoL's | techs-civs | in step, works | in step, works |  | in step, no effect |  | a Market is the first Town Center (unit 0); the other player has 1 Town Center |
| `civlessPlayerGuard` | beside WoL's | techs-civs | in step, works | in step, works |  | in step, no effect |  | both copies start the players as [('1', 'British'), ('2', 'French')] |
| `civNotDeleteable` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | both deleted by their owner: 1 House (marked), 0 Market left |
| `civSpecificTechText` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | civSpecificTechText: string 71131 for civ 13: "Fattening food source" |
| `command-column` | beside WoL's | packs-ui-oil | in step, works |  | in step, works |  |  | in both copies; hook reached: commandPages panel refresh (0x4614D9) |
| `commandPages` | beside WoL's | buildings-hud | in step, works |  | in step, works |  |  | 1 Redcoat trained from the Stable; its second page: commandPages: 36 buttons and 0 modes, page 2 of 2 (3 x 6 and the seventh column) |
| `compatMode` | ours alone | interface-wolkeys | in step, works |  |  |  |  | hook reached: compatMode (0x54D6D1): 640x480 also offered at 16 bits |
| `containedUnitsROF` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | the Blockhouse with 4 inside took 480 in 12 s (about 120 at its own rate); hook containedUnitsROF tag (0x5FEE0C) |
| `control-groups` | beside WoL's | packs-ui-oil | in step, works |  | in step, works |  |  | in both copies; overlappingGroups: unit 6 added to group 3, still in 2 |
| `costEscalationTechs` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | 220 gold for a Halberdier of 100 with 2 alive (100 x 1.5 x 1.5 = 225) |
| `cratePriority` | beside WoL's | economy-heal-faith | in step, works | in step, works |  | in step, no effect |  | after 200 wood: 420 food and 100 gold |
| `criticalSoundSet` | beside WoL's | combat-a-sounds | in step, works |  | in step, works |  |  | criticalSoundSet: unit 5 (ypMonkChinese) plays sound set PowerEvade |
| `cuban-tents` | beside WoL's | packs-cuban-tents | in step, works | in step, works |  | in step, no effect |  | hit points Stable 1250 -> 250, Barracks 1250 -> 722, House 600 -> 600; 2 units trained in them |
| `cuetero-fire-lance` | beside WoL's | packs-cuetero-fire-lance | in step, works | in step, works |  | in step, no effect |  | WOLCuetero walks at 3.00 m/s and the enemy lost 785 hit points; WOLFireLance walks at 3.00 m/s and the enemy lost 785 hit points |
| `culture-ui` | beside WoL's | packs-ui-revamp | in step, works |  | in step, works |  |  | in both copies; hook reached: cultureUI HUD build (0x76166A) |
| `cultureUI` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | cultureUI: style mp, stage mp_gw (1 texture(s)) |
| `customAbstractTypes` | ours alone | buildings-own-dll | in step, works | in step, works |  | in step, no effect |  | a Pikeman of 130 HP has 630 after +500 for AbstractWoLInfantry |
| `customCheats` | ours alone | techs-cheats | in step, works | in step, works |  | in step, no effect |  | 50 Cannons of the player who typed the cheat, 0 of the other |
| `customHotkeyContexts` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | customHotkeyContexts: unit 6 (WOLBarracksGreek) selected: hotkey context WOLBarracksGreekAccel (153) instead of stock context -1 |
| `customImpactTypes` | beside WoL's | combat-a-impacts | in step, works |  | in step, works |  |  | customImpactTypes: first impact of type ShipMetal (15) |
| `customProtoUnitCommands` | ours alone | techs-rename | in step, works | in step, works |  | in step, no effect |  | customProtoUnitCommands (0x5269FB) |
| `customRevolutionBanners` | ours alone | techs-windows | in step, works | in step, works |  | in step, no effect |  | a revolution's banner chosen in the window of the other player |
| `customSyscalls` | ours alone | techs-syscalls | in step, works | in step, works |  |  |  | the map script, which calls kbGetTechID, made 783 units of nature; customSyscalls: 2 of 2 plugin(s) loaded, 18 syscalls queued, 33 cheats for customCheats |
| `customWalls` | beside WoL's | buildings-place | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | a line between two clicks: 3 pieces of barbed wire, 0 of the civ's wall |
| `damageOverTime` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | with every archer gone, the wagon lost 60.0 in 5 s (564 in all); hook action tag (0x5FA11E) |
| `damagePropagation` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | the three houses, one of them attacked, lost [1338, 669, 669]; hook TakeDamage (0x49B3D9) |
| `danceBonusCivs` | beside WoL's | techs-dance | in step, works | in step, works |  | in step, no effect |  | 148 XP in 25 s with eight dancers, 48 for the same dance of the other civilization |
| `dataLint` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | dataLint: the data load ended with 108 names the game drops, 3 unknown <UnitType>, 4 unknown proto tag, 17 unknown action tag, 1 unknown Data subtype, 32 <Effect> the game delet... |
| `deadReplacementAtZeroInventory` | beside WoL's | economy-idle | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; drop: in step, works; replay: in step, works | turkeys: 0 six seconds after the kill, 1 once the cow is eaten |
| `decimalPopulation` | beside WoL's | techs-pop-decimal | in step, works | in step, works |  | in step, no effect |  | 2 of 3 Settlers trained: 6 of 1.5 each in a limit of 12.5 |
| `deckCardCount` | beside WoL's | techs-decks | in step, works | in step, works |  | in step, same as with the key |  | the French deck of 32 cards has 32 in the match |
| `desperateFight` | beside WoL's | combat-b-hurt | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | Halberdiers at 25 %: the House of the hurt ones lost 1084, that of the whole ones 723 |
| `detonationDeath` | beside WoL's | combat-b-hurt | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | 4 of the 4 enemies around the Settler died with it (7 Settlers, then 6) |
| `directionalAttack` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | the three wagons 12 m behind the target (168) lost [168, 168, 168]; hook directionalAttack launch (0x4998A7) |
| `dismount` | beside WoL's | packs-dismount | in step, works | in step, works |  | in step, no effect |  | ChasseuraCheval walks at 4.02 m/s and the enemy lost 300 hit points |
| `displayedRange` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | displayedRange: ring of 23 m on unit 0 (Longbowman) |
| `dmgPartBoneFix` | beside WoL's | combat-b-cart-looks | in step, works |  | in step, works |  |  | dmgPartBoneFix: bone "bone_debris_1p" of a damage part is not in model "buildings\market\generic_market_damaged": reload skipped, the part has no bone in that model (1 so far) (... |
| `dmgPartBoneFix` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | dmgPartBoneFix: bone "bone_debris_2u" of a damage part is not in model "buildings\market\west\age_2\west_market_age2_damaged": reload skipped, the par |
| `dodgeAnyUnit` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 6 Jaeger took 360 from the wagon that dodges half, 780 from a plain one; the 66 rolls are the same in both logs; hook dodge test (0x49ACE5) |
| `dodgeChance` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 6 Jaeger took 420 from the wagon that dodges half, 780 from a plain one; the 65 rolls are the same in both logs; hook dodge test (0x49ACE5) |
| `dodgeSoundSet` | beside WoL's | combat-a-sounds | in step, works |  | in step, works |  |  | dodgeSoundSet: unit 3 (Settler) plays sound set PowerCriticalStrike |
| `doNotQueue` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | at 19 s the Ranger, queued second, is out; 0 of the Skirmisher queued first |
| `editor` | ours alone | packs-ui-own-dll | in step, works |  | in step, works |  |  | in both copies; editorSearch: the Objects palette, the Forbidden Units/Techs dialog, the trigger editor and its trigger list filter by their search fields (EditorProtoPaletteSea... |
| `editorAutosave` | beside WoL's | interface-outside | in step, works |  |  |  |  | editorAutosave: applied |
| `editorSearch` | beside WoL's | interface-outside | in step, works |  |  |  |  | editorSearch: applied |
| `enableAllTeams` | ours alone | interface-wolkeys | in step, works |  |  |  |  | enableAllTeams: applied |
| `enableFarmAnim` | ours alone | economy-farms | in step, works | in step, works |  | in step, no effect |  | 10 villagers stand 9.2 m from their middle on average (bunched at one side: about 3) |
| `enableRectFarmAnim` | ours alone | economy-farms | in step, works | in step, works |  | in step, no effect |  | 4 villagers work 5.6 m from the farm's centre on average (lined up along its wall: about 3.3) |
| `everything` | beside WoL's | long-2v2 | in step, works |  |  |  |  | 4 copies in step at 20 looks up to 10.2 min; units by player {1: 2, 2: 29, 3: 17, 4: 19}, new techs {1: 0, 2: 0, 3: 0, 4: 0}; 0 FAILED lines |
| `everything` | beside WoL's | long-ai | in step, works |  |  |  |  | 2 copies in step at 15 looks up to 15.2 min; units by player {1: 15, 2: 33, 3: 12}, new techs {1: 0, 2: 13, 3: 0}; 0 FAILED lines |
| `everything` | beside WoL's | long-observers | in step, works |  |  |  |  | 4 copies in step at 20 looks up to 10.2 min; units by player {1: 14, 2: 11, 3: 1, 4: 1}, new techs {1: 0, 2: 0, 3: 0, 4: 0}; 0 FAILED lines |
| `explorerUnits` | ours alone | economy-display-uhc | in step, works |  | in step, works |  |  | the name, and hook reached: explorerUnits knockout message (0x50B01F) |
| `extraPop` | beside WoL's | techs-pop | in step, works | in step, works |  | in step, no effect |  | 1 settler trained at a population over 360, with 300 of buildings and 100 of a tech |
| `fadeAttached` | beside WoL's | combat-b-cannon-looks | in step, works |  | in step, works |  |  | hook reached: fadeAttached (0x40E52D) (1 lines; 1 in the other copy) |
| `faith` | beside WoL's | packs-faith | in step, works | in step, works |  | in step, no effect |  | faith in 20 s: 19.5 with 4 villagers and 9.8 with 2 |
| `faith-panel` | beside WoL's | packs-ui-faith-panel | in step, works |  | in step, works |  |  | in both copies; on screen only, look at the pictures: the faith row in the minimized panel |
| `faithResource` | beside WoL's | economy-heal-faith | in step, works | in step, works |  | in step, no effect |  | 4 villagers at the Church: 42.1 faith |
| `fallenHeroTacticsFix` | ours alone | combat-a-rules | in step, works | in step, works |  | in step, no effect |  | tactic 1 before the fall, 1 on the ground, 1 once ransomed (100 hit points) |
| `farmingRadius` | ours alone | economy-farms | in step, works | in step, works |  | in step, no effect |  | the farthest works 17.6 m from the estate's centre (the exe's 4.5 gives 6.4 at most) |
| `fastLastInLine` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | 16 recomputes, no bit differs from the game's own |
| `fastLastInLine` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | hook reached: fastLastInLine (0x4918A8) |
| `fastVertexFill` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | hook reached: fastVertexFill cloth flag fill (0x40D523) |
| `fastVertexFill` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | hook reached: fastVertexFill cloth flag fill (0x40D523) |
| `filled-decals` | beside WoL's | packs-ui-faith-panel | in step, works |  | in step, works |  |  | in both copies; hook reached: filledDecals: the circle of a unit in view (0x45D272, 0x4BD225) |
| `filledDecals` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | hook reached: filledDecals: the circle of a unit in view (0x45D272, 0x4BD225) |
| `firstTC` | beside WoL's | techs-firsttc | in step, works | in step, works |  | in step, no effect |  | a Market is the first Town Center (unit 0); the other player has 1 Town Center; 6 of its Settlers came to it |
| `freeUnitsPerBuilding` | beside WoL's | techs-research | in step, works | in step, works |  | in step, no effect |  | 4 Hussars for 5 houses (2 for every 2) |
| `gaiaSocketsOnly` | beside WoL's | buildings-sockets | in step, works | in step, works |  | in step, no effect |  | applied in both copies and in step; the effect NOT SEEN: no order reaches the check (the interface refuses the place first), and 0 Trading Posts were built on Gaia's socket |
| `garrisonConvert` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | 2 of the 2 Settlers sent into the Outpost are Halberdiers |
| `gatherBoth` | beside WoL's | economy-both-debt | in step, works | in step, works |  | in step, no effect | again: in step, works | 4 villagers at one Mill: 39.8 food and 38.8 gold |
| `gatherFix` | ours alone | economy-farms | in step, works | in step, works |  | in step, no effect |  | 4 villagers at a Mill bring 1.12 times the Sawmill's 1.75 a second (the data says 1.14) |
| `gatling-camel` | beside WoL's | packs-gatling-camel | in step, works | in step, works |  | in step, no effect |  | 2 GatlingCamelDeployed, 2.50 m/s, the enemy lost 900 hit points; turretArc facing (0x48AA9F) |
| `groupKeepsPace` | beside WoL's | combat-b-group | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 4.99 m/s on average in the 4 s after each corner (compare with the control); hook reached: groupKeepsPace (0x4FB50F); hook reached: groupKeepsPace (0x4FBBED) |
| `guerrilla` | beside WoL's | packs-guerrilla | in step, works | in step, works |  | in step, no effect |  | 4 Rodeleros came out of the Barracks and the Stable; partisans (0x4B532F) |
| `hammer-fanning` | beside WoL's | packs-hammer-fanning | in step, works | in step, works |  | in step, no effect |  | 6 of 6 guardians dead after one use; powerShots (0x4B7766) |
| `handChargeRetarget` | beside WoL's | combat-b-group | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 18 new targets, the same in both logs; 17 of 20 Grenzers dead |
| `handReachCharge` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | the 5 riders with a reach of 4 m stand at 3.5, 4.0, 4.3, 17.4, 18.6 m from the middle of the wagon (about 6 m at full reach); hook handReachCharge approach (0x4B2B89) |
| `hcShipmentPointFallback` | beside WoL's | buildings-shipments | in step, works | in step, works |  | in step, no effect |  | 5 of 5 Hussars arrived, 5 beside the Market, with 0 Town Centers |
| `hcTargetTechs` | beside WoL's | techs-effects | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | Pikeman: the enemy's 265, the owner's 130 |
| `healHitpointBars` | beside WoL's | economy-display | in step, works |  | in step, works |  |  | hook reached: healHitpointBars (0x9E0CEE); the Pikeman went from 40 to 156 HP |
| `healNonIdle` | beside WoL's | economy-heal-faith | in step, works | in step, works |  | in step, no effect |  | the Tomahawk ends with 150 HP, its enemy with 0 |
| `herdWalkAwayFix` | beside WoL's | economy-idle | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; drop: in step, works; replay: in step, works | the sheep stand 7, 6, 7, 7, 7 m from the Nomad; [5, 5] walk-aways logged |
| `hideInactiveMode` | beside WoL's | combat-b-cannon-looks | in step, works |  | in step, works |  |  | hook reached: hideInactiveMode (0x996A2D) (2 lines; 0 in the other copy) |
| `hitchBehind` | beside WoL's | combat-b-cannon | in step, works | in step, works |  | in step, no effect | restore: in step, works; reload: in step, works; replay: in step, works | deployed and hitched up on the spot, its position went back 1.74 m (1.74 asked); hitchBehind: unit 9 hitched up at 12196 ms, turned round and set back 1.74 m |
| `hitchToMove` | beside WoL's | combat-b-cannon | in step, works | in step, works |  | in step, no effect | restore: in step, works; reload: in step, works; replay: in step, works | deployed, where its speed is 0, and sent 25 m away, the camel went 23.4 m; hitchToMove (0x6AA3AA) |
| `homecity-models` | beside WoL's | packs-council | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: the Mapuche home city, whole and without holes |
| `homecity-rename` | beside WoL's | packs-ui-revamp | in step, works |  | in step, works |  |  | in both copies; homeCityRename: applied |
| `homeCityRename` | beside WoL's | interface-outside | in step, works |  |  |  |  | homeCityRename: applied |
| `homeCityTechsInUnits` | beside WoL's | buildings-research | in step, works | in step, works |  | in step, no effect | again: in step, works | HCNativeLore ordered at a Wise Woman: done; 2 Ships left |
| `ifTechObtainableOverLimit` | beside WoL's | buildings-shipments | in step, works | in step, works |  | in step, no effect |  | 12 Holcans with a limit of 4: 3 on the map and a card of 9 |
| `ignoreRegistryPath` | ours alone | interface-wolkeys | in step, works |  |  |  |  | ignoreRegistryPath: applied |
| `impactBoneFix` | beside WoL's | combat-a-impacts | in step, works |  | in step, works |  |  | impactBoneFix: a dummy bone of type 35 had an axis of length 100.000; scaled to 1 |
| `incomeRates` | beside WoL's | economy-display | in step, works |  | in step, works |  |  | incomeRates: last 60 s of game time: 481 adds through the hook, 481 counted, 64 us inside the count |
| `increasingTrainBlocks` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | three clicks on the Pikeman: 6 trained, 600 wood; two on the Ranger, which takes no population: 2 |
| `inventoryBars` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | inventoryBars: unit 39 (CrateofCoin) holds 100.0 of 100.0 (resource 0 most): bar 100 % at (47.0, 3.0, 39.0); logged once per proto |
| `inventoryByHitpoints` | beside WoL's | combat-b-leftovers | in step, works | in step, works |  | in step, no effect |  | Houses at 1200, 600 and 300 of 1200 left crates of [125.0, 250.0, 500.0] and [125.0, 250.0, 500.0] (500 when whole); inventoryByHitpoints transform command (0x7D66D6) |
| `keepModeChange` | beside WoL's | combat-b-cannon | in step, works | in step, works |  | in step, no effect | restore: in step, works; reload: in step, works; replay: in step, works | orders from 13.4 to 17.9 s; at 23.4 s it had gone 20.3 m, and 5.3 m is the most when each one begins the change again; keepModeChange time (0x4F6D1D) |
| `killBountyTechs` | beside WoL's | combat-a-bounties | in step, works | in step, works |  | in step, no effect |  | four villagers whose player has the tech gave 201 XP (30 each and 5 for a wagon; 45 in all without the tech); hook tech subtype apply (0x8F978D) |
| `killSpawn` | beside WoL's | combat-b-kills | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | {'LivestockCamel': 7, 'ypGoat': 1} for the killer's player, 12 Crossbowmen dead |
| `kothBaseProtection` | beside WoL's | techs-koth | in step, works | in step, works |  | in step, no effect |  | house at 18 m of the Town Center 1200 of 1200, at 43 m 0 |
| `kothTimer` | beside WoL's | techs-koth | in step, works | in step, works |  | in step, no effect |  | 852 s left of the hill (900 in the key, 600 in the data) |
| `lanAutoStart` | beside WoL's | interface-outside | in step, works |  |  |  |  | lanAutoStart: hosting a LAN game |
| `landBroadside` | beside WoL's | combat-b-throw-and-cart | in step, works | in step, works |  | in step, no effect | again: in step, works | its broadsides took [30.0, 45.0] hit points in the first seconds; landBroadside (0x5033C0) |
| `leather-cannon` | beside WoL's | packs-leather-cannon | in step, works | in step, works |  | in step, no effect |  | 3 LeatherCannon, 0.62 m/s, the enemy lost 900 hit points |
| `legacyMinUI` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | legacyMinUI: applied |
| `levyMessages` | beside WoL's | buildings-hud | in step, works |  | in step, works |  |  | 1 Landowner; levyMessages: player 1 called a levy (command 147, tech 8703): 1 text(s) printed |
| `lifespanAfterConstruction` | beside WoL's | buildings-place | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | an Outpost of 15 s of building and 10 s of life: 1 at 29 s (2000 HP), 0 at the end |
| `linkedResource` | beside WoL's | economy-buildings | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | 193 gold from a mine of 200, 0 mine left |
| `liveBuildingWorkRate` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | 1 Hussar at 26 s, of 40 s of training, with the Stable at x4 since 8 s |
| `loadingScreenCount` | ours alone | interface-wolkeys | in step, works |  |  |  |  | loadingScreenCount: loading1024y0 to loading1024y27 (stock 3 pictures) |
| `lobby-decks` | beside WoL's | packs-ui-oil | in step, works |  | in step, works |  |  | in both copies; hook reached: lobbyDecks home city layout (0x867525) |
| `lobbyDecks` | beside WoL's | interface-lobby | in step, works |  | in step, works |  |  | lobbyDecks: the deck builder closed |
| `lowHitpointHeal` | beside WoL's | combat-b-hurt | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | a Grenzer that a trigger left with 15 of 240 has 240 |
| `madrid-homecity` | beside WoL's | packs-council | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: Madrid, whole and with its new places |
| `maintainWaitForPop` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | the Ottoman Settlers: 6 at the start, 7 at 34 s (room since 28 s), 7 at the end; log: [2, 2] lines |
| `map-descriptions` | beside WoL's | packs-red-beach | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: the map's text in lobby.png |
| `maps` | beside WoL's | packs-levant | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: both players have a Town Center and settlers |
| `maps-koth` | beside WoL's | packs-koth | in step, works | in step, works |  | in step, no effect |  | the hill stands at 181.0, 151.0 in both games |
| `mapuche` | beside WoL's | packs-council | in step, works | in step, works |  | in step, no effect |  | Ships 5.00 -> 4.00; homeCityTechsInUnits research start (0x9E67CE); shipTechLimit: player 1 paid shipment tech 931: 1 of 10 (game time 7413 ms) |
| `marketUnits` | ours alone | economy-market | in step, works | in step, works |  | in step, no effect |  | three orders bought 302 food for 379 gold; the player with no market got 3 |
| `matchPortraitFix` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | hook reached: matchPortraitFix: a player with no avatar shows the civ's portrait |
| `me-herdables` | beside WoL's | packs-me-herdables | in step, works | in step, works |  | in step, no effect |  | 4 sheep followed the nomad for 50 m, 7 to 7 m from him |
| `menuOptions` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | menuOptions: legacyMinUI follows OptionLegacyMinUI: on (no choice stored yet: its cfg line); live: a change takes effect at once, also during a match |
| `min-ui` | beside WoL's | packs-ui-faith-panel | in step, works |  | in step, works |  |  | in both copies; hook reached: minUIStats minimized block choice (0x4C8276) |
| `min-ui-revamp` | beside WoL's | packs-ui-revamp | in step, works |  | in step, works |  |  | in both copies; hook reached: minUILayout notice's place (0x8C1BF0) |
| `minUILayout` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | hook reached: minUILayout map view inset (0x44FC12) |
| `minUIStats` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | minUIStats: panel 0F375880: 1 of 1 row gadgets, 0 big panel row gadgets, 4 attack columns, 7 stat cells |
| `modeCheer` | beside WoL's | combat-b-approach | in step, works | in step, works |  | in step, no effect | again: in step, works | modeCheer (0x6AAD29), Bombard_cheer; 20 of 20 Scythemen dead, 16 of 16 Falconets left |
| `modelCacheLimit` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | modelCacheLimit: applied |
| `modelCacheLimit` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | [52, 101] MB of models kept, over the game's 30, and no crash |
| `moveStartAnimation` | beside WoL's | combat-b-movestart | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | it leaves 1263 ms after the click, a Falconet 120 ms; it went 19.4 m; 2 clips and 1 orders held, in the log of the player who clicked |
| `movingAttack` | beside WoL's | combat-b-kills | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | the Settlers they rode past lost 55 hit points; the Dragoons went 80 m; 5 shots, the same in both logs |
| `multiarmor` | ours alone | combat-a-rules | in step, works | in step, works |  | in step, no effect |  | a Pikeman's hit on a unit with two armors of 0.2 takes 40.0 (40 with its Hand armor, 50 without) |
| `multiLaunchpoint` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | the four banks around the fort lost [1500, 1650, 1650, 1500]; hook multiLaunchpoint start override (0x4995C7) |
| `multipleInstances` | beside WoL's | interface-outside | in step, works |  |  |  |  | multipleInstances: this copy may run beside copies in other folders (semaphore suffix -3792971A); background: windows stay at the bottom and are never activated |
| `multiplierDecimals` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | multiplierDecimals: the multiplier format at 0x00BA2060 already has 2 decimals; not written |
| `nativeCivs` | ours alone | techs-native | in step, works | in step, works |  | in step, no effect |  | 160 XP in 25 s with eight dancers, 52 for the same dance of the other civilization |
| `nativePreview` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | nativePreview: socket 42 (SocketCaribs, Caribs): 1 unit(s) and 6 tech(s) of TradingPost, read-only |
| `nextBuildFree` | beside WoL's | buildings-place | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | 2 Houses of 100 food placed, 100 food paid |
| `nextResearchFree` | beside WoL's | buildings-research | in step, works | in step, works |  | in step, no effect | again: in step, works | two researches of 300 wood in the Market: 300 wood paid |
| `noAILimit` | ours alone | interface-selection | in step, works | in step, works |  |  |  | noAILimit: 52 personalities from AI4\*.personality |
| `noAILimitV2` | ours alone | interface-wolkeys | in step, works |  |  |  |  | noAILimitV2: 52 personalities from AI4\*.personality |
| `noBigButtonBlds` | ours alone | techs-big-button | in step, works |  | in step, works |  |  | hook reached: bigButtonCivs command panel (0x461BD8) |
| `noCorpseDopples` | beside WoL's | combat-b-leftovers | in step, works | in step, works |  | in step, no effect |  | 4 dead Deer left no copy in the fog, for the players [1, 2]; 2 dead Deer; noCorpseDopples (0x49534D) |
| `noDamageOnUnbuiltFoundations` | ours alone | combat-a-rules | in step, works | in step, works |  | in step, no effect |  | the foundation under fire is still there; the wagon beside it lost 416; noDamageOnUnbuiltFoundations: House (an unbuilt foundation) took no damage from player 1 |
| `noTrainNearEnemyTC` | beside WoL's | buildings-daimyo | in step, works | in step, works |  | in step, no effect |  | at 24 s 0 Kihei from the Daimyo by the enemy Stable and 1 from the one far away; 1 once the Stable fell |
| `nowalkfarm` | ours alone | economy-farms | in step, works | in step, works |  | in step, no effect |  | 4 villagers at the Mill moved 0.0 m at most between three looks |
| `numberOfShots` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 4 Grenzer with bursts of 3 took 2040 in 21 s (about 840 with single shots); hook numberOfShots reload (0x4976CB) |
| `nurseryFactor` | beside WoL's | economy-both-debt | in step, works | in step, works |  | in step, no effect | again: in step, works | a Bank of 0.5 a second made 168 gold in 45 s; goats left of the 1 sent in: 0 |
| `nurseryFactor` | ours alone | economy-market | in step, works | in step, works |  | in step, no effect |  | 4 crates from three orders of 2 (8 of 10 in stock, 4 each: the third is refused) |
| `nurseryFactor` | beside WoL's | economy-nursery-ext | in step, works | in step, works |  | in step, no effect |  | 4 crates from three orders of 2 (8 of 10 in stock, 4 each: the third is refused) |
| `observer` | beside WoL's | packs-observer | in step, works |  |  |  |  | the repaired map and its sum in both copies; two players and nobody observing |
| `oil-panel` | beside WoL's | packs-ui-oil | in step, works |  | in step, works |  |  | in both copies; techGadgets: player 1, GreatWarizeALL active: SettlerCountDialog-defaultPanelEurMax-postGW shown, hidden: SettlerCountDialog-defaultPanelEurMax-preGW |
| `options-menu` | ours alone | packs-ui-own-dll | in step, works |  | in step, works |  |  | in both copies; displayedRange: rings while Alt is held (<DisplayRange>) or always (<AlwaysDisplayRange>), one per ranged attack or <DisplayedRange>; on the placement ghost of a... |
| `orPrereqsQty` | beside WoL's | techs-effects | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | with 2 of 2 met: Skirmisher 240; with 1 of 2: Grenadier 150 |
| `overhealDecay` | beside WoL's | economy-scout-overheal | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | the Longbowman: 138.0 HP beside the nurse, 120.0 after she is gone |
| `overhealHitpointBars` | beside WoL's | economy-display | in step, works |  | in step, works |  |  | overhealHitpointBars: unit 3 (Pikeman) HP 124.3 is shown against 130.0 instead of its max 156.0 (InitialHitpoints 130.0, MaxHitpoints 156.0); logged once per proto |
| `overhealHitpointBars` | beside WoL's | economy-scout-overheal | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | +50 % on a unit with a 20 % overheal: 200 -> 300.0 HP |
| `overhealSources` | beside WoL's | economy-scout-overheal | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | the Surgeon heals the Pikeman to 130 of 130; the nurse with <CanOverheal> takes the Longbowman to 138 of 120 |
| `overlappingGroups` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | overlappingGroups: unit 0 added to group 3, still in 2 |
| `paraguayan-works` | beside WoL's | packs-cuban-tents | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: the works damaged, with their smoke |
| `partisans` | beside WoL's | combat-b-hurt | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | 3 Rodeleros out of the French Stable (3 asked), 2 out of the British Barracks near the House that fell (2 asked); partisans (0x4B532F) |
| `passiveAbilities` | beside WoL's | combat-b-hurt | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works | Azaps at 31 %: the House of the hurt ones lost 1184, that of the whole ones 803 |
| `perCivEffects` | beside WoL's | techs-effects | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | Halberdier: British 400, French 204 |
| `pillageGold` | beside WoL's | combat-a-bounties | in step, works | in step, works |  | in step, no effect |  | the attacker's gold +216.0, the owner's -215.0; hook pillageGold hit (0x49B73C) |
| `plasencia-cannon` | beside WoL's | packs-plasencia-cannon | in step, works | in step, works |  | in step, no effect |  | IMPlasenciaCannon walks at 4.00 m/s and the enemy lost 900 hit points |
| `playerIcon` | beside WoL's | interface-lobby | in step, works |  | in step, works |  |  | playerIcon: player 1's AvatarID set to "mptest" (was "") |
| `politician-ui` | beside WoL's | packs-koth | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: each politician of the age-up window with its techs |
| `politicianEnablesTech` | beside WoL's | techs-politicians | in step, works | in step, works |  |  |  | politicianEnablesTech: the age-up dialog has this key's gadgets; politicianEnablesTech: 74 politician(s) with 296 <PoliticianEnablesTech> tag(s) |
| `politicianPlacesFix` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | hook reached: politicianPlacesFix (0x81A45A) |
| `popCapBuildMessage` | beside WoL's | buildings-hud | in step, works |  | in step, works |  |  | no House and nothing paid; the refusal at the population cap: hook reached: popCapBuildMessage no room (0x7D7E89) |
| `powerShots` | beside WoL's | combat-a-packs | in step, works | in step, works |  | in step, no effect | again: in step, works | one use of the ability took 4563 from a beast of 5000 (750 with its first shot alone); hook powerShots (0x4B7766) |
| `preloadDll` | beside WoL's | interface-outside | in step, works |  |  |  |  | preloadDll: wol.dll: loaded at 722B0000, before the game's entry point |
| `quickArrivalCards` | beside WoL's | techs-panels | in step, works |  | in step, works |  |  | quickArrivalCards: tech 718 has the QuickArrival flag |
| `randomCivLobby` | beside WoL's | interface-random-civ | in step, works |  | in step, works |  |  | randomCivLobby: player 1 drew Colombians (3 of 14 civs, seed 32407, draw 1), home city "MPColombians"; randomCivLobby: player 1's slot now has civ 31 and home city file "sp_MPCo... |
| `randomCost` | beside WoL's | buildings-random-cost | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 8 Pikemen for 560 gold, one by one ['75', '90', '49', '61', '90', '47', '59', '89'] in both copies; the seeds of the two copies: [['7CBC5749'], ['7CBC5749']] |
| `randomMapPick` | beside WoL's | interface-random-map | in step, works |  | in step, works |  |  | the host worked out NEWParamo; drawn: NEWParamo, NEWParamo |
| `redbeach-terrain` | beside WoL's | packs-red-beach | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: the ground is wine, not bright red |
| `removeConversionRestriction` | ours alone | combat-a-abilities | in step, works | in step, works |  | in step, no effect |  | a guardian that no treasure guards: 1 of player 1, 0 of nature |
| `removeFameRestriction` | ours alone | techs-windows | in step, works | in step, works |  | in step, no effect |  | hook reached: removeFameRestriction costs #2 (0x81943D) |
| `rendererOption` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | rendererOption: DirectX 9 |
| `rendererOption` | beside WoL's | interface-vulkan | in step, works |  | in step, works |  |  | rendererOption: Direct3DCreate9(0x20) answered by DXVK |
| `rendererOption` | beside WoL's | long-levant | in step, works |  | in step, works |  |  | rendererOption: Direct3DCreate9(0x20) answered by DXVK |
| `repairWallGlobal` | ours alone | buildings-own-dll | in step, works | in step, works |  | in step, no effect |  | two walls of 1500 HP hit for 900: 1200 HP together at 6 s, 3000 at the end |
| `research-on-the-move` | beside WoL's | packs-research-on-the-move | in step, works | in step, works |  | in step, no effect |  | with 1 Ship paid and the research in his queue he walked 41.8 m |
| `researchGrants` | beside WoL's | buildings-research | in step, works | in step, works |  | in step, no effect | again: in step, works | two researches of 300 gold in the Church, one point: 300 gold paid |
| `researchInAllSelected` | beside WoL's | buildings-shipments | in step, works | in step, works |  | in step, no effect |  | 9 Firemen, 180 food paid, from one order with three houses selected |
| `researchLimit` | beside WoL's | techs-research | in step, works | in step, works |  | in step, no effect |  | tech with a use given: Pikeman 260; with none: Rodelero 135 |
| `researchOnTheMove` | beside WoL's | buildings-research | in step, works | in step, works |  | in step, no effect | again: in step, works | both ordered 17 m away while they research: the marked Shaman walked 19.5 m, the Wise Woman 0.0 m; both researches went on |
| `resendableCards` | beside WoL's | techs-cards | in step, works | in step, works |  | in step, no effect |  | 2 of its large crates of coin: sent in Age II and once more in Age III |
| `resourceBounty` | beside WoL's | combat-a-bounties | in step, works | in step, works |  | in step, no effect |  | two wagons with a bounty of 30 wood gave 61.0; hook resourceBounty (0x4D4E0C) |
| `resourceDebt` | beside WoL's | economy-both-debt | in step, works | in step, works |  | in step, no effect | again: in step, works | a trickle of -10 a second leaves -439 food |
| `resourceGatherAuras` | beside WoL's | economy-idle | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; drop: in step, works; replay: in step, works | gold of 4 miners: 402 beside the Explorer, 201 without |
| `retargetInAction` | beside WoL's | combat-a-guns | in step, works | in step, works |  | in step, no effect | again: in step, works | from the first fallen of twelve to the eleventh: 8.9 s; hook retargetInAction (0x487838) |
| `returningProjectile` | beside WoL's | combat-b-throw-and-cart | in step, works | in step, works |  | in step, no effect | again: in step, works | 2 boomerangs in the air in 7 s, 1 of them on the way back; [7, 7] catches in the logs; returningProjectile launch creation (0x49969B) |
| `rofFix` | ours alone | combat-a-abilities | in step, works | in step, works |  | in step, no effect |  | an ability used in the middle of an 8 s wait: the beast had lost 768 3 s later and 822 at the end (750 is the ability's shot); the same bytes as WoL's own DLL writes at 0x9CECB4 |
| `roundRobinTrain` | beside WoL's | buildings-blocks | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | six clicks on the Settler: 5 Settlers and 1 Line Infantry |
| `scenarioCivs` | beside WoL's | techs-civs | in step, works | in step, works |  | in step, no effect |  | 170 civilizations in both copies, the file's added in 2 of 2 |
| `select-fattened` | ours alone | packs-ui-own-dll | in step, works |  | in step, works |  |  | in both copies; hook reached: selectFattened uhcSelectFattened (player 1: 2 fattened) |
| `selectFattened` | ours alone | economy-display-uhc | in step, works |  | in step, works |  |  | 5 of 5 fattened goats selected, the 2 sheep not; the move order after it took 5 away |
| `selectFattened` | beside WoL's | economy-fattened-ext | in step, works |  | in step, works |  |  | 5 of 5 fattened goats selected, the 2 sheep not; the move order after it took 5 away |
| `selectionLimit` | ours alone | interface-selection | in step, works | in step, works |  |  |  | 70 of 70 Hussars went with one order (the game's own limit is 50) |
| `sharedBuildLimit` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | 2 of 4 trained with a limit of 4 and a Hajduk that counts 2 |
| `shieldAuras` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | 1 hits of the Outpost shared: 22.5 to the wagon (it lost 52.5, also out of the 14 m), 7.5 to its protector, a quarter of each; hook shieldAuras scan (0x9D0443) |
| `shipmentCounts` | beside WoL's | techs-cards | in step, works | in step, works |  | in step, no effect |  | 3 Hussars for 3 cards of Age II; the player with no card, 0 |
| `shipTechLimit` | beside WoL's | buildings-research | in step, works | in step, works |  | in step, no effect | again: in step, works | limit of 1 shipment tech: first done, second refused; 2 Ships left |
| `shoulder-rockets` | beside WoL's | packs-shoulder-rockets | in step, works | in step, works |  | in step, no effect |  | one mode: the Bombard order changes nothing, Cohete 3.00 m/s, Mussak 3.00 m/s; the enemy lost 99 hit points |
| `showButtonHotkeys` | beside WoL's | interface-panels | in step, works |  | in step, works |  |  | showButtonHotkeys: trainInSelectedByID(294, 1): V |
| `showGatherRate` | beside WoL's | economy-display | in step, works |  | in step, works |  |  | the panel shows 0.50 food a second, each of the 2 villagers brought 0.48 |
| `sliderArt` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | hook reached: sliderArt (0x5CDFCD) |
| `slinger-anims` | beside WoL's | packs-cuban-tents | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: nothing: it only adds clips that no unit of WoL uses yet |
| `smartHealTargets` | beside WoL's | economy-heal-faith | in step, works | in step, works |  | in step, no effect |  | 4 s after the hits: the one left at 50 has 81 HP, the nearer one left at 68 has 68 |
| `snareOnlyHitUnit` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | the first of a group with one man chased walked 50.3 m, a wagon of the same speed 49.0 m; hook snareOnlyHitUnit (0x4FD3FD) |
| `snareValues` | beside WoL's | combat-a-moves | in step, works | in step, works |  | in step, no effect | again: in step, works; replay: in step, works | hit with a factor of 0.3 for 6 s a wagon walked 14.2 m, with the game's 0.65 for 3 s 40.4 m; hook snareValues (0x4DD207) |
| `special-transforms` | beside WoL's | packs-special-transforms | in step, works | in step, works |  | in step, no effect |  | the button made 1 maturing Askari for 53 food; Askaris at the end: 1 |
| `spreadAnyAccuracy` | beside WoL's | combat-a-shots | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; replay: in step, works | 10 and 10 shots of the Skirmishers spread, 10 of them equal; the wagons beside the target lost [0, 0, 0]; hook spreadAnyAccuracy instant shot (0x4A9455) |
| `startingTC` | beside WoL's | buildings-daimyo | in step, works | in step, works |  | in step, no effect |  | 0 and 0 Kihei, at 24 s and at the end, by the enemy Market that took the place of the dead first Town Center; 1 far away |
| `steadyHitpointBars` | beside WoL's | interface-world | in step, works |  | in step, works |  |  | steadyHitpointBars: unit 4 (Longbowman): the bar holds at height 2.97 in model space; over 3 s the tag went from 2.97 to 2.97 (sideways -0.00..0.00, forward -0.00..0.00), and 0 ... |
| `stealthTargeting` | beside WoL's | combat-b-ships | in step, works | in step, works |  | in step, no effect |  | the submarine has 1000 of 1000 hit points, an enemy Frigate 29 m away; stealthTargeting footprint (0x493040) |
| `stunMovingTargetFix` | ours alone | combat-a-abilities | in step, works | in step, works |  | in step, no effect |  | hit for 30 while it walked away, the wagon stood still for 7.0 s of its walk |
| `teamKillBounty` | beside WoL's | combat-a-bounties | in step, works | in step, works |  | in step, no effect |  | teamKillBounty: proto 450: 5 XP to the killer's whole team; hook teamKillBounty (0x49BDAB) |
| `techAgeRequirement` | beside WoL's | techs-research | in step, works | in step, works |  | in step, no effect |  | tech of Age II researched in the Discovery Age: Skirmisher 240 (120 without) |
| `techGadgets` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | techGadgets: player 1, GreatWarizeALL active: SettlerCountDialog-defaultPanelEurMin-postGW shown, hidden: SettlerCountDialog-defaultPanelEurMin-preGW |
| `techIcon` | beside WoL's | techs-panels | in step, works |  | in step, works |  |  | techIcon: player 1: HuntingDogs (tech 297) applied icon 5029 (WoL\ui\techs\euros\steel_traps): 4931 -> 5029 (base 4931, 1 effect(s)) |
| `techPrereqRecheck` | beside WoL's | techs-effects | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | Hussar 640 after the Church, 320 before |
| `techRenameEffect` | ours alone | techs-rename | in step, works | in step, works |  | in step, no effect |  | the tech's name is string 11070 for the player who has the effect, 6010687 for the other |
| `timedTechs` | beside WoL's | techs-research | in step, works | in step, works |  | in step, no effect |  | Halberdier 200, 400 at 13 s, 200 at 36 s |
| `towBend` | beside WoL's | combat-b-towbend | in step, works | in step, works |  | in step, no effect |  | towBend: follows unit 0 (1 lines; 1 in the other copy) |
| `towTurn` | beside WoL's | combat-b-cannon | in step, works | in step, works |  | in step, no effect | restore: in step, works; reload: in step, works; replay: in step, works | sent back the way it came, it goes 7.3 m to the side of the straight line; member step (0x4FA335) |
| `trainBatchSize` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | five clicks: 2 Landwehr out at 19 s, 5 at the end |
| `trainSingleAbstractType` | ours alone | buildings-own-dll | in step, works | in step, works |  | in step, no effect |  | three clicks: 1 Totenkopf at 21 s, 3 at the end |
| `trainTimeIncrease` | beside WoL's | buildings-train | in step, works | in step, works |  | in step, no effect | again: in step, works | 8 s of training with 2 alive: 2 at 19 s, 3 at the end |
| `transformChecks` | beside WoL's | techs-transforms | in step, works | in step, works |  | in step, no effect | again: in step, works | 3 Skirmishers and 3 Grenadiers after the order on six, with a limit of 3 |
| `transformInventory` | beside WoL's | techs-transforms | in step, works | in step, works |  | in step, no effect | again: in step, works | gold inside the crates made of wolves: [1.0, 1.0] |
| `transformSpan` | beside WoL's | techs-transforms | in step, works | in step, works |  | in step, no effect | again: in step, works | 3 Pikemen, 3 Rodeleros at 14 s, 3 Pikemen again at 34 s, same IDs |
| `transformUpdatesLOS` | beside WoL's | techs-transforms | in step, works | in step, works |  | in step, no effect | again: in step, works | line of sight of the Vanatori: [22.0, 22.0, 22.0] (the Calarashi's is 15) |
| `trigger-names` | beside WoL's | packs-red-beach | in step, works | in step, works |  | in step, no effect |  | in both copies; on screen only, look at the pictures: nothing: only a name with an accent shows it; no XS error in the logs |
| `trimDecks` | beside WoL's | techs-trimdecks | in step, works | in step, works |  | in step, no effect |  | the British deck of 25 cards has 10 in the match |
| `truckAttackResourceFix` | beside WoL's | combat-a-bounties | in step, works | in step, works |  | in step, no effect |  | after the gas, four villagers sent to the Mill brought 33.0 food; hook truckAttackResourceFix (0x9EC635) |
| `turretArc` | beside WoL's | combat-a-packs | in step, works | in step, works |  | in step, no effect | again: in step, works | firing (364 taken), the camel's body points 58 degrees away from its target; hook turretArc facing (0x48AA9F) |
| `turretArc` | beside WoL's | combat-a-turret-away | in step, works | in step, works |  |  | restore: in step, works | 45 lines of its turns, the same in the copy that looks and in the one that does not |
| `unitResourceAuras` | beside WoL's | economy-buildings | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | 1277 wood, 4 of 4 trees used up |
| `unitTypeTechs` | beside WoL's | techs-effects | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | Rodelero: with the type 270, without 138 |
| `veterancyBonus` | beside WoL's | combat-b-kills | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works | the Hussar with most hit points has 960; all began with 320; killing blows (0x4D4F37) |
| `wheelScrollsText` | beside WoL's | interface-files | in step, works |  | in step, works |  |  | wheelScrollsText: applied |
| `wonderCivUnitType` | ours alone | techs-wonder-unit | in step, works | in step, works |  | in step, no effect |  | wonderCivUnitType: Rangatira accepted for the wonder age-up |
| `wonderPanelSkipAuras` | beside WoL's | interface-layout | in step, works |  | in step, works |  |  | wonderPanelSkipAuras: unit 12 (ypWJToshoguShrine2) shows its ability n=1 in the wonder power panel (record 20, power 23) |
| `workRateByAbstractType` | beside WoL's | economy-scout-overheal | in step, works | in step, works |  | in step, no effect | again: in step, works; restore: in step, works; reload: in step, works; replay: in step, works | gold of 4 villagers at a Plantation: 95 with 3 mining techs, 59 without |
| `xsErrorLog` | beside WoL's | interface-outside | in step, works |  |  |  |  | xsErrorLog: applied |
| `zamburak` | beside WoL's | packs-zamburak | in step, works | in step, works |  | in step, no effect |  | MEZamburak walks at 6.39 m/s and the enemy lost 126 hit points |

## What each case plays

- `buildings-hud`: a House takes 20 of population here, over the Town Center's 10. The Stable gets 21 more buttons, for two pages.
- `buildings-place`: 160 m, for the rule that keeps every building 65 m from an enemy's first Town Center. The French start with other villagers, so the Settlers are the case's. Only the second click of a wall gives the order.
- `buildings-random-cost`: alone: a seed that differs between the two games changes what each one charges, and that is out of sync.
- `buildings-research`: the card's tech is ordered by the other player, so that it does not count in me's limit of 1. The Church has its only point at 12 s and the next one at 24 s.
- `buildings-shipments`: 160 m, for the 65 m between a building and an enemy's first Town Center. No card is sent: a trigger turns on a tech with the card's effect, which the game delivers at the same shipment point. The home cities of the copies have no deck.
- `buildings-sockets`: only that it applies and stays in step: no order is known that puts a building on a player's socket, since the interface refuses it first.
- `buildings-train`: maintainWaitForPop is on the Ottomans' Town Center: 6 Settlers and 8 Pikemen for 10 of population, so the Settler that is finished at about 22 s has no room; the Pikemen die at 28 s and it comes out. Without the key the next one is at 44 s.
- `combat-a-abilities`: None of the three was ever seen to work in single player: a failure here may be the scene, not the key.
- `combat-a-bounties`: teamKillBounty only shows that its hook runs the same in both games: with one player in each team the bounty goes to the killer alone, as without the key. The whole test needs an ally.
- `combat-a-guns`: Only the fort's owner has it on the screen: multiLaunchpoint reads the launch points of the unit's visual, which must not depend on what a player looks at. FortFrontier has its six points with the Ethiopians' model.
- `combat-a-impacts`: Drawing and sound only, so one player may have the keys alone; both have the same data and art.
- `combat-a-moves`: Walks from 5 s to 17 s. handReachCharge keeps its half second windows by the address of the attack (src/features/handcharge.cpp, g_tracks): a difference between the two games would come from there first.
- `combat-a-packs`: The packs as they are shipped, in the control too: without the keys the ability fires one shot and the camel turns its whole body.
- `combat-a-rules`: The game resets the tactic when the hero gets up or is ransomed (0x6AAE6D, 0x7D8F07), not when it falls.
- `combat-a-shots`: All the keys here draw from the match's random numbers or fire at their own times: the poison is an attachment that outlives its archers (destroyed at 14 s), the dodge rolls are compared one by one between the two logs.
- `combat-a-sounds`: Sound only, so one player may have the keys alone. The dodge itself (dodgeAnyUnit) is a rule and is on in both.
- `combat-a-turret-away`: One player looks at the camel and the other elsewhere: what it does must not come from what a screen draws.
- `combat-b-cannon`: The Culverin's clicks must follow each other in less than 4 s, the length of its change.
- `combat-b-cannon-looks`: Only drawn, so one player may have them alone.
- `combat-b-cart-looks`: The keys only draw, so with them in one copy alone the match must stay equal; the two keys of the match are in both.
- `combat-b-movestart`: Alone: the key holds a player's order back on his PC and sends it later. The last two orders come while it walks.
- `combat-b-throw-and-cart`: Many snapshots, to have a boomerang on its way back in one of them.
- `combat-b-towbend`: Not a key of one screen: a change of pace takes a shared random number, and with towBend in one copy alone 7 of 11 matches went out of sync.
- `economy-display`: 66 s: incomeRates writes its count once a minute
- `economy-idle`: 88 s: the sheep fatten (about 45 s), walk away and would walk 45 m back
- `economy-scout-overheal`: overhealHitpointBars here is its rule of the match: the Hitpoints techs of marked units
- `interface-files`: Code: the same bytes read in larger blocks, the flags' vertices, a cache budget, a log of the data load, pictures. Only fastLastInLine writes game state, a status bit of every player's techs, with the game's own tests: `verify` compares each bit with the game's result. DXVK itself is not tried (it needs its folder). Four sends on two cards is test data, in both.
- `interface-layout`: Code: gadgets, textures and texts of the local interface. minUILayout and cultureUI look at the world from its update and write nothing to it. The Great War comes by trigger at 20 s, to see the panels change in the match.
- `interface-lobby`: The icon goes out in a lobby setting of the game; look at lobby.png and icon-*.png for the same icon on both screens. The deck builder saves the home city's file before the game sends it to the other player.
- `interface-outside`: Keys of the editor, the main menu and the start: a match only proves that they do no harm. xsErrorLog, multipleInstances and lanAutoStart are in every match of this tool. preloadDll loads WoL's own wol.dll, the use it was made for; what a preloaded DLL changes is its own matter, so every player needs the same.
- `interface-panels`: Code: each only changes the text, the buttons or the keymap of the local panels, and a click or a hotkey sends the game's own command. No random numbers, no clock. Beside WoL's DLL multiplierDecimals finds the digit written already.
- `interface-random-civ`: Alone, because its dialog may refuse the posted double click. The civ is drawn from the lobby's seed on the player's own machine and goes out as a normal choice of home city, so the others need nothing.
- `interface-random-map`: A real map from the set Normal Maps. Every machine draws it by itself from the host's seed, and the draw stays the game's own; only the host's key may change the seed, before it goes out.
- `interface-selection`: selectionLimit must be the SAME for every player, whatever section 7 of the guide says. Its number is also the cap of the groups an order makes: the work command's execute (0x7D435C, slot +60h of vtable 0xB95588), which runs on every machine, calls 0x4FEF3E, 0x4FDAE6 and 0x4FE794, where the patched 0x4FEB94 cuts the order's units into groups. With 50 on one machine and 75 on the other, one order to 70 units would make other groups. So no `mixed`. noAILimit: only the list of personalities at the start; no computer player here.
- `interface-vulkan`: One player draws with Vulkan and the other with DirectX 9, then both with Vulkan.
- `interface-wolkeys`: Our UHC.dll with the keys WoL's wol.cfg already gives everybody. Code: icons, display modes, a loading picture, the data's folder and lists of the menus; nothing of the match. enableAllTeams is only the single player setup's list.
- `interface-world`: Code: they read the simulation and change only drawing, panels or this machine's own group lists. displayedRange is the one to watch: from the world update it hangs models on the visual of the units selected on this machine alone (displayrange.cpp, Tick). steadyHitpointBars and techGadgets use the real clock, only for the drawing. A unit type named in steadyHitpointBars, inventoryBars, attackTypeIcons or a minUIStats row that the data lacks is ADDED to the database (unittypes.cpp, RequestAbstractUnitType): name only types that exist when players differ.
- `long-2v2`: Four people. Needs two pairs: --pair 2,3.
- `long-ai`: The computer grows, ages up and attacks two players who gather, train and answer.
- `long-levant`: Every performance key at once where the 30 MB of models crashed the game: five players, the whole map shown, both cameras all over it.
- `long-observers`: Two people play and two observe. Needs two pairs: --pair 2,3.
- `packs-armoured-cannon`: 4 m/s in tow, WoL's 3. hitchToMove, towTurn and groupKeepsPace choose where units go: every player needs pack and keys.
- `packs-auto-scout`: The one to watch: the scout chooses ground from what its owner has explored, so both machines must hold the same map of that for both players. The ravens of both scout from birth, and a minute gives a difference time to show.
- `packs-boomerang`: The way back is a second projectile that does no damage: the match shows it only while it flies, hence four pictures.
- `packs-carreta-blindada`: Its broadside is a volley per side from muzzle points of the model: an art file with other points fires differently, so every player needs the same art too. From 16 s it goes to six infantry, to turn, walk and take damage.
- `packs-council`: mapuche: both players. The two home city packs also change homecity*.xml, which holds the cards as well as the buildings: until a `mixed` match proves otherwise, both players need them. Both look at their home city from 25 s.
- `packs-cuban-tents`: No civilization has the three buildings yet (the pack's option --civ-tech, which this tool cannot give), so a trigger makes them for the Colombians, who may train their units.
- `packs-cuetero-fire-lance`: 3 m/s as light artillery, WoL's 4.
- `packs-dismount`: No key: data and art. 4 m/s on foot, 6 mounted; it mounts again at 40 s.
- `packs-faith`: Faith is the resource that WoL uses for the home city's skill points, which each player's own home city sets at the start: without the key the two machines must agree on them too.
- `packs-gatling-camel`: turretArc turns the gun instead of the unit and decides when it fires: a rule of the match. The aim files are art, and every player needs the same ones.
- `packs-guerrilla`: No Town Centers: WoL places no building within 65 m of an enemy's. The buildings fall to the enemy's pikemen, not to a trigger. The two art packs only touch models and anim files of buildings, which do not move or fire: the match cannot tell them from WoL's.
- `packs-hammer-fanning`: The ability goes out as the player's click. If the control kills more than one, look at the pictures: his ordinary shots (6 of damage) cannot.
- `packs-koth`: 113 summed maps, King of the Hill. politician-ui is for one screen, but it writes tags in techtreey.xml: here both have it, and packs-politician-alone asks whether one player may.
- `packs-leather-cannon`: A unit WoL does not have, made by trigger: without the pack nothing appears.
- `packs-levant`: A summed map. What it repairs needs 6 or 8 players: two only prove the sum and the script. Not on the pair WoLObsA/B, which has this pack on already.
- `packs-me-herdables`: The sheep, ordered to the nomad, gather from him and follow him. Without the pack the game refuses the order.
- `packs-observer`: No apply_fix.py: the map is patched here as observer_maps.py does. A summed map. Nobody observes: that takes a third player and the lobby's box, which this tool does not set. The interface files of observer_ui.py only show to an observer.
- `packs-plasencia-cannon`: 4 m/s in tow, WoL's 3. Every player needs pack and keys.
- `packs-red-beach`: map-descriptions changes 208 map files and writes their sums: this match goes out of sync in seconds if they are wrong. trigger-names changes triggers\*.xs, which the game does not sum, but the triggers run in both machines.
- `packs-research-on-the-move`: The research takes 40 s, so he walks with it in his queue.
- `packs-shoulder-rockets`: The pack leaves one mode, so the old Bombard order of a hotkey must do nothing; WoL's own change to Limber to walk and back to fire.
- `packs-special-transforms`: With its optional key transformChecks, whose build limit is a rule. The map is 200 m: the kraal's rule wants the enemy's first Town Center 65 m away.
- `packs-ui-faith-panel`: Each player alone may have them. faith-panel only shows the resource: gathering it is the pack faith, which both need.
- `packs-ui-oil`: Each player alone may have them. The Decks button is in lobby.png; interface-lobby presses it.
- `packs-ui-own-dll`: With our UHC.dll. Each player alone may have them. The editor's pack does nothing in a match.
- `packs-ui-revamp`: Each player alone may have them: layouts, pictures and texts. The Great War comes at 12 s, when the panels change. changelog-box and homecity-rename show in the menus only: the match just proves that they do no harm in it.
- `packs-zamburak`: In Bombard it walks at 2 m/s; WoL's own has no such mode and goes on at 5.
- `techs-ageup`: The dialog opens by its button's command; the politician is then ordered as the dialog does, by researchByID.
- `techs-asian`: twoScoutCivs Koreans is in WoL's own lines, so it runs here in every mode.
- `techs-big-button`: Only on screen; the two keys share one hook, which cannot tell which of them decided.
- `techs-cards`: Cards of the default British deck; each takes 4 s to arrive instead of 40.
- `techs-cards-ages`: With the key off the Age V card is not in the match's deck, so there is nothing to send.
- `techs-cheats`: A plugin's cheat typed in the chat by one player: it must run in both copies.
- `techs-civs`: A player with a Market and nobody loses at once: hence the Settlers. scenarioCivs only has to keep the match equal: its civilization is for scenarios. civlessPlayerGuard: the ordinary start only.
- `techs-dance`: Both players dance; only the listed civilization gets the XP.
- `techs-decks`: Read from the home cities in the memory of both copies. The decks come from the data's default ones.
- `techs-effects`: No tech changes after second 7, so that in the control nothing makes the game look at the Church tech.
- `techs-firsttc`: Its own match: it takes the place of civFirstTC.
- `techs-koth`: Falconets fire at two houses, one inside the radius of the first Town Center; 50 s for the far one to lose hit points.
- `techs-native`: No order may open the age-up window in the control: without the key it closes the game (docs/modding-guide.md, nativeCivs).
- `techs-panels`: Only on screen. quickArrivalCards adds a line to a card's rollover, which no order can open: here only its flag is read.
- `techs-politicians`: Only on screen, but the pack changes techtreey.xml: with it in one copy alone the other cannot join (Version mismatch).
- `techs-pop`: The French player is over 350, the limit with basePop alone, so his settler needs extraPop.
- `techs-pop-decimal`: Alone: it changes how every population number is kept. In the control 1.5 is read as 1 and 12.5 as 12: three.
- `techs-rename`: customProtoUnitCommands gives the youth its buttons; what a button runs is uiTransformSelectedUnit, ordered in techs-transforms.
- `techs-research`: All four techs are researched in one Market with researchByID, as its buttons do, by one player.
- `techs-syscalls`: A real map whose script calls the plugin's kbGetTechID. No control: without the key that script does not compile.
- `techs-transforms`: transformChecks: the order is the button's own command, given by one player to six selected units.
- `techs-trimdecks`: The British home city has a saved deck of 25 cards; the limit of 10 is there in the control too.
- `techs-windows`: removeFameRestriction renames a unit type in the data, so it is not tried in one copy alone.
- `techs-wonder-unit`: One player opens the age-up list on the Rangatira; the voyage itself is not started.
