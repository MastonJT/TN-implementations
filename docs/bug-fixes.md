# Bug fixes and performance

The keys here add nothing to WoL's data: each one fixes something the game does wrong, or makes it
run faster. Most need only their line in the cfg: `engine-ext\engine-ext.cfg` with our `dinput8.dll` beside WoL's
`uhc.dll`, or `wol.cfg` where our `UHC.dll` replaces WoL's. The keys that add new mechanics are in the
[modding guide](modding-guide.md#5-feature-reference), which also explains the `wol.cfg` file
([section 3](modding-guide.md#3-the-wolcfg-file)), the log ([section 4](modding-guide.md#4-reading-uhclog)),
the columns of the tables ([section 5](modding-guide.md#5-feature-reference)) and multiplayer
([section 7](modding-guide.md#7-multiplayer-saved-games-and-replays)).
[Latest changes](modding-guide.md#latest-changes) lists the keys of both documents by date.

- [Bug fixes](#bug-fixes): the game, or WoL's data, does something wrong, and the key corrects it.
- [Performance](#performance): the game runs or loads faster, with nothing else changed.

## Bug fixes

Grouped as in the modding guide.

### Game files and startup

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`compatMode`](#compatmode) | Offers every 32-bit display mode as a 16-bit mode too. | **in `wol.cfg`** | Nothing. | confirmed |
| [`modelCacheLimit`](#modelcachelimit) | Stops the game from unloading 3D models that units still use, the cause of the Granny crashes in big games (WoL #78). | **new** (or a 4-byte patch of WoL's exe) | The two data fixes in `wol-fixes/art-dmg-bones-20261123/`. | confirmed (single player) |
| [`dmgPartBoneFix`](#dmgpartbonefix) | Stops the game from reloading a 3D model in use when a damage template names a bone the model lacks, the other cause of the Granny crashes (WoL #78). | **new** (or a 1-byte patch of WoL's exe) | Nothing; `wol-fixes/art-dmg-bones-20261123/` fixes the data itself. | confirmed (single player) |
| [`civlessPlayerGuard`](#civlessplayerguard) | At the start of a game, a player whose civ the game cannot set (a Random Personality AI whose civs the other players hold) gets a civ drawn with the game's synced random numbers, instead of the game closing. Every player needs it. | **new** | Nothing. | confirmed (single player, LAN hosted alone) |
| [`randomMapPick`](#randommappick) | A random map set does not give again the last maps it gave, also after a restart of the game. In a lobby, the host's. | **new** | Nothing. | confirmed (single player; a LAN game hosted alone) |

#### compatMode

*Brings back the 16-bit display modes that current graphics drivers no longer list.*

**Added:** Tuesday 2026-11-03 10:43

```
compatMode
```

- **Effect:** every 32-bit display mode the graphics card reports is also offered as a 16-bit mode.
  Current drivers report only 32-bit modes, so the game's list has no 16-bit entry. `wol.cfg` has
  this line.
- **Log:** `compatMode: 32-bit display modes are also offered at 16 bits`; at startup, `hook
  reached: compatMode (0x54D6D1): <W>x<H> also offered at 16 bits`.
- **Simulation:** display only.
- **Status:** confirmed (2026-11-03): the hook runs at startup for the adapter's modes and the game
  starts and plays normally.
- **Played between two players** on 2026-12-30 (`interface-wolkeys`): the same match in step on both ([all results](multiplayer-tests.md)).

#### modelCacheLimit

*Keeps the game from unloading 3D models that units still use, which crashed big games (WoL #78).*

**Added:** Monday 2026-11-23 08:05

```
modelCacheLimit [MB] [log]
```

- **The bug (WoL #78, "NEW" Levant):** the game keeps its loaded models in a cache with a budget of 30 MB, written
  in the exe. Every frame, while the cache holds more, it unloads the model used least recently, even when units
  still draw or animate with it. The next draw loads the file again into new memory while the unit's model still
  points into the old one, and the game reads freed memory: a crash at `age3y.exe+0xC07C` or `+0xCC7B`, or in
  `granny2.dll` (`+0x3A02A`, `+0x2C8CD`). WoL's art keeps the cache over 30 MB from the first minutes: 584 unloads
  in 9.4 minutes of a 6-player Levant game. More players, more civs and a camera that moves over the whole map make
  it worse.
- **What the key does:** with no number, or `0`, no model is ever unloaded for the budget (recommended for WoL).
  With a number of megabytes (30 to 4000), models are unloaded only above it; any limit the cache reaches can
  crash again, so use one only if memory runs short. With `log`, the log says each time the cache passes a new
  50 MB step.
- **Memory:** every model a game draws stays loaded. In the Levant click sweeps (the whole map revealed and
  clicked) the cache grew to 90-120 MB in 13.5 minutes instead of 30, and the game's peak private bytes were
  1,363-1,539 MB instead of 1,267-1,328 MB (about +90 to +150 MB at 10 minutes). WoL's exe is
  large-address-aware (4 GB).
- **WoL also needs (data):** a damage template whose parts name a bone the model does not have makes the game
  reload that model while it is in use, the first time it meets the bone name; the key does not cover it
  ([dmgPartBoneFix](#dmgpartbonefix) does). In WoL,
  `art\War of the Triple Alliance\DLC\Other\new trees\cypress.xml` gives the cypress trees `tree_oak_a.dmg`, whose
  part bone `oak a death` the cypress models lack: a game crashed 12 s after a cypress fell
  (`granny2.dll+0x2C8CD`). The fix is to drop the three `damagetemplate="terrain\trees\Damage\tree_oak_a.dmg"`
  attributes of its `death` component. aoe3-blender-tools' `tools/dmg_bones.py` lists every such pair: 27 in
  WoL's art (`wol-fixes/art-dmg-bones-20261123/`).
- **Without the DLL (WoL's own exe):** the same fix is four bytes twice, `80 C3 C9 01` → `FF FF FF FF`, at file
  offsets `0x6C043` and `0x2E017A` of `age3y.exe` (WoL's exe `0a277f14…` and the stock one have the same bytes
  there). Check both offsets hold `80 C3 C9 01` first.
- **Log:** `modelCacheLimit: models are never unloaded for the cache budget (stock: above 30 MB)` or `... unloaded
  above N MB of loaded models (stock 30 MB)`; with `log`, `modelCacheLimit: the model cache holds 51 MB (game time
  4:47)`. A bad argument: `modelCacheLimit: X is not a number of megabytes from 30 to 4000, 0 (no limit) or log;
  feature not applied`.
- **Simulation:** none; what the cache holds already differs between players in the stock game (it follows each
  one's camera).
- **Beside WoL's DLL:** applied (`dinput8.dll`); WoL's DLL does not touch these bytes.
- **Tested (2026-11-23, single player, WoL 1.0.15c with WoL's `uhc.dll`, our `dinput8.dll`):** "NEW" Levant,
  `tools/clicksweep.py` (the map revealed, every kind of unit selected, double-clicked and right-clicked with
  player 1's villagers, 13.5 minutes of game time), player 1 Dutch, European AIs, `tools/re/trace_frees.py` on
  every key-on game. With `modelCacheLimit 0 log` and the cypress fixed: **6 games, 0 crashes** (6 players free
  for all Hard ×2 and Expert, 8 players free for all Hard, 4v4 Hard and Expert), and 0 models unloaded for the
  budget during play. With the key and WoL's data as shipped: one 6-player game ok, one 8-player 4v4 Expert game
  crashed after 6.0 minutes, 12 s after the cypress reload. Key off: 2 games ok here (1,751 budget unloads in the
  traced 8-player one); 4 crashes in 7 on 2026-11-22; with only WoL's `uhc.dll` (no DLL of ours): 1 crash in 2
  (`granny2.dll+0x2C9A4`, 10.5 minutes). The fixed `market.xml` removed the West market's 5 reloads (2 games).
  At the main menu: `modelCacheLimit 10` and `modelCacheLimit abc log` logged the refusal and FAILED;
  `modelCacheLimit 500 log` and `modelCacheLimit` alone applied. Not tested: games longer than 13.5 minutes, a limit other than 0 in
  game. Details: `wol-fixes/maps/levant-fix-20261123.txt`.
- **Played between two players** on 2026-12-30 (`interface-files`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### dmgPartBoneFix

*Keeps the game from reloading a 3D model that units still draw when a damage template names a bone the model does not have (WoL #78).*

**Added:** Monday 2026-11-23 09:18

```
dmgPartBoneFix [log]
```

- **The bug:** a damage template (`.dmg`) hangs its parts (debris, a falling trunk) on bones by name. The game finds
  a part's bone through a table of bone names, which the anim files fill with `<definebone>`, and through each
  model's own map of that table, built when the model was loaded. When a part names a bone the model's map lacks,
  the game writes "Invalid bone name ... in part declaration for model ..." and, if that name was new to the table,
  loads the model again so its map includes it: the old file is freed while units still draw it, and the game can
  crash in its next draw (`granny2.dll+0x2C8CD`). It happens once per bone name in a session, the first time a
  model with such a template is used. WoL's art has 182 model and template pairs whose bones the model lacks and 253
  whose bones the anim file does not define (the original game: 19 and 40). In a Levant game the cypress trees
  (with the oak's template) crashed the game 12 s after the first one fell, with `modelCacheLimit 0` on.
- **What the key does:** the game never reloads a model for a part. It takes the path it already takes when the
  bone name was known: the part is kept, and in that model it has no bone, so that piece of debris is not drawn
  for that model (the rest of the damage and destruction is unchanged). With `log`, the log names the bone and the
  model each time a reload is skipped.
- **WoL also needs:** nothing. The data fix `wol-fixes/art-dmg-bones-20261123/` (the `<definebone>` lines the 253
  pairs lack, and the cypress without the oak's template) makes those parts work instead of being skipped; the 182
  pairs whose models lack the bones need a template made for the model, or none.
- **Without the DLL (WoL's own exe):** one byte, `74` → `EB` at file offset `0x258C1A` of `age3y.exe` (WoL's exe
  `0a277f14…` and the stock one hold `84 DB 74 1E` at `0x258C18`; check it first).
- **Log:** `dmgPartBoneFix: a damage part whose bone a model lacks no longer reloads the model` (with `log`: `...
  (each skipped reload logged)`); with `log`, `dmgPartBoneFix: bone "bone_debris_1p" of a damage part is not in
  model "buildings\market\generic_market_damaged": reload skipped, the part has no bone in that model (1 so far)`.
  A bad argument: `dmgPartBoneFix: unknown argument 'abc' (expected log); not applied`.
- **Simulation:** none expected: a model's bone map is drawing state, which already differs between players.
- **Beside WoL's DLL:** not run yet; its site (0x658C18) is not in the list of bytes WoL's DLL changes.
- **Tested (2026-11-23, single player, our `UHC.dll` in a WoL 1.0.15c copy):** a scenario with two markets damaged
  and destroyed and seven cypress trees, `tools/re/trace_frees.py --parts`: key off, 2 invalid parts
  (`generic_market_damaged`, `bone_debris_1p` and `1q`) and 2 reloads of that model; key on (with and without
  `log`), the same 2 invalid parts and no reload; every other model unload the same. "NEW" Levant, 6 players free
  for all, Hard, European AIs, `tools/clicksweep.py` for 14 minutes, WoL's data as shipped, `modelCacheLimit 0 log`
  and `dmgPartBoneFix log`: **ok, no crash**; 7 invalid parts met (the West market's damaged model, `bone_debris_2q`
  to `2u`, at 9:09; a cypress, `oak a death`, at 13:34: the reload that crashed a game in the `modelCacheLimit`
  tests), 6 reloads skipped and logged, 0 models unloaded or reloaded during play. With the
  `wol-fixes/art-dmg-bones-20261123/` data applied, a 6.5-minute Levant game met no invalid part at all.
  `dmgPartBoneFix abc`: refused and FAILED. Not tested: beside WoL's DLL, games longer than 14 minutes.
- **Played between two players** on 2026-12-30 (`combat-b-cart-looks`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### randomMapPick

*When you play on a random map set, the maps you just played don't come up again, even after restarting the game.*

**Added:** Friday 2026-12-18 13:01 · **Filmed in WoL:** Friday 2026-12-18 14:28

![randomMapPick in WoL](media/randomMapPick-wol.gif)

*In WoL, with `randomMapPick` and a set cut down to two maps, Texas and Amazonia, for the test:* four starts of the
game, one skirmish each. The map is never the last one: Texas, Amazonia, Texas, Amazonia.
[Full video (MP4)](media/randomMapPick-wol.mp4).

![randomMapPick in WoL, key off](media/randomMapPick-wol-control.gif)

*In WoL, key off (the same set, four starts too):* Amazonia comes up twice in a row: Amazonia, Amazonia, Texas, Amazonia.
[Full video (MP4)](media/randomMapPick-wol-control.mp4).

![randomMapPick on a LAN in WoL](media/randomMapPick-lan-wol.gif)

*In WoL, with `randomMapPick`, LAN games hosted alone (a set cut down to Texas and Mongolia):* four starts; the map is
never the last one: Mongolia, Texas, Mongolia, Texas. [Full video (MP4)](media/randomMapPick-lan-wol.mp4).

![randomMapPick on a LAN in WoL, key off](media/randomMapPick-lan-wol-control.gif)

*In WoL, key off (the same LAN games):* each map comes up twice in a row:
Texas, Texas, Mongolia, Mongolia. [Full video (MP4)](media/randomMapPick-lan-wol-control.mp4).

```
randomMapPick [<recent>]      default 5, from 0 to 50
```

- **In WoL today:** the draw itself is fair, but the game does not remember what it gave before. When it starts, its
  random numbers begin at the computer's clock in milliseconds; a skirmish uses one for each AI with a random personality
  and the next one for the map. Calculated over 200,000 clock values, each map of a set comes up equally often (within
  1 % for sets of up to 89 maps). Chance alone repeats maps: with a set of 72, some map comes up twice within 10 games
  48 % of the time; with 39 maps, 72 %; with 12, almost always.
- **A cause in WoL's data:** some sets list a map twice, so that map comes up twice as often: `hollows` and
  `WOLcerrado` in `normalrandom.set` and `landmapsrandom.set`, `ceylon` and `WOLsahara` in `fastrandom.set`,
  `WOLcerrado` in `americasouthrandom.set`. The key counts each once; without the key, delete the second line.
- **Effect:** the last `<recent>` maps of the set that were played are left out of the draw, whichever set gave them, and
  the rest have the same chance. Never more than half of the maps that fit the number of players are left out, so a set
  of 2 maps alternates. With `0`, nothing is left out, and only the maps listed twice change. The maps are kept in `uhc-recent-maps.txt`, next to the log; delete it
  to start again.
- **Multiplayer (LAN):** only the host needs the key, and its own recent maps count. Every player's game makes the
  stock draw by itself from the seed the host shares, so the draw itself cannot change. Instead, when everyone is
  Ready, the host's game works out which map the seed gives; if it is a recent one, it shares another seed. All the
  players then draw the same map. A player who has the key also remembers the maps of the lobby games they play.
- **WoL needs:** nothing.
- **Log:** `randomMapPick: the last 5 maps taken are left out, 3 known` at startup; at each draw, `randomMapPick: texas,
  from 87 maps that fit, 3 recent ones left out`. On a lobby's host, `randomMapPick: host: seed 15852 gives texas, from 2
  maps that fit, 1 recent ones left out` (or `seed 24985 (the lobby's own)` when it did not have to change), and at every
  player's draw `randomMapPick: texas, from 2 maps that fit, the stock draw of a multiplayer game`: the two must name the
  same map.
- **Simulation:** it chooses the map, or the lobby's seed, before the match exists.
- **Status:** confirmed in WoL on 2026-12-18, in single player:
  - three starts on Normal Maps: Dakota Badlands V, bayou, GANVolta, with 0, 1 and 2 maps left out of 87 (the set lists
    89, two of them twice), so the list is kept between starts; a set of two maps, four starts: they alternate;
  - a game recorded with the key plays back on its map, with no new draw; a normal map (Amazonia): no draw;
  - `randomMapPick 0`: nothing left out; `99` and `abc`: refused, `the number of recent maps to leave out must be 0 to 50`;
  - LAN games hosted alone with one AI, a set of two maps, four starts: texas, mongolia, texas, mongolia; on the third
    the host changed the seed. The map the host worked out was the map drawn every time. Without the key, each map came
    twice in a row (the film);
  - the same on the whole of Normal Maps with `randomMapPick 50` (39 of 79 maps left out), five starts: no recent map,
    one seed changed; and as `dinput8.dll` beside WoL's own DLL, two starts;
  - **not tested: a lobby with two or more people;** that the new seed reaches the others follows from the code (it goes
    out before the message with all the settings, which the game sends just before the launch);
  - as `dinput8.dll` beside WoL's own DLL: the same key works, with its list in
    `engine-ext`.
- **Played between two players** on 2026-12-30 (`interface-random-map`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

### Combat

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`stealthTargeting`](#stealthtargeting) | A unit in stealth stays hidden from enemies, large units such as ships too, and no enemy attacks it while its player cannot see it. | **new** | Nothing. | confirmed (single player) |
| [`attackOrderApproach`](#attackorderapproach) | Artillery ordered to attack a unit moves up to its own range once it can see it, instead of shuffling in formation; when the target dies it takes the nearest enemy in sight, or attack-moves on. Other units are unchanged. | **new** | Nothing. | confirmed (single player) |
| [`snareOnlyHitUnit`](#snareonlyhitunit) | A snared unit no longer slows the group it moves with; only the hit unit slows. | **new** | Nothing. | confirmed (single player) |
| [`handChargeRetarget`](#handchargeretarget) | Experimental: a hand attacker stuck behind the riders already on its target switches to the nearest enemy that still has room around it; no clear measured gain in seven test scenes. | **new** | Nothing. | experimental (single player); no clear measured gain |
| [`rofFix`](#roffix-stunmovingtargetfix-nodamageonunbuiltfoundations-and-fallenherotacticsfix), [`stunMovingTargetFix`](#roffix-stunmovingtargetfix-nodamageonunbuiltfoundations-and-fallenherotacticsfix), [`noDamageOnUnbuiltFoundations`](#roffix-stunmovingtargetfix-nodamageonunbuiltfoundations-and-fallenherotacticsfix), [`fallenHeroTacticsFix`](#roffix-stunmovingtargetfix-nodamageonunbuiltfoundations-and-fallenherotacticsfix) | Four small combat fixes: orders keep the attack timer, stuns survive a moving target, unbuilt foundations take no damage, units keep their tactic when knocked out. | always on | Nothing. | applied, effects not seen yet |
| [`modeCheer`](#modecheer) | A unit that celebrates in a mode uses that mode's own animation when it has one, so a deployed cannon no longer celebrates as if it were hitched up. | **new** | The pack of each unit that needs a new animation. | confirmed (single player) |
| [`impactBoneFix`](#impactbonefix) | An impact effect that is a visual (the `<wood>` of `cannon.impacteffect`) shows on the building it hits, not over the whole screen, when the model's impact bones are scaled. | **new** | Nothing. | confirmed (single player) |

#### civlessPlayerGuard

*Keeps a game from closing at its start when a player's civ cannot be set: that player gets a civ drawn by the game's own synced random numbers.*

**Added:** Tuesday 2026-12-01 14:44

```
civlessPlayerGuard
```

- **The bug:** at the start of a game, each player gets the civ its lobby slot names. The game refuses a civ that does
  not exist or is not a main civ, and leaves that player with none; a moment later the game closes (the fault at
  0x7C252C). Two cases reach it:
  - a **Random Personality** AI whose possible civs (the civs of the AI personalities) other players already hold: WoL
    has one personality per civ, so a Random Personality beside a human of the same civ, with that personality the
    only one left, is enough (seen in our tests with `wolOscar` and a Swedish human);
  - a human whose slot still holds the random civ, if [`randomCivLobby`](modding-guide.md#randomcivlobby) is off on
    that machine (with the key, a Random slot cannot become Ready without a real civ).
- **Effect:** in those two calls only, a civ the game would refuse is replaced by one drawn among the civs a player may
  pick (visible, main) with the game's synced random numbers, the same numbers the game uses to draw a random AI's
  civ. Every other player keeps its civ, and the line `civlessPlayerGuard: player N starts as <civ>` is logged for
  each player.
- **Every player of a game needs it.** It changes the game start: with the key on one machine only, that machine would
  give the player a civ while the others close (as today) or go out of sync. It is off unless the line is in the cfg.
- **The home city:** an AI gets its civ's default home city, as the game gives any AI. A human keeps the home city its
  slot names, which may be another civ's (the case cannot happen with `randomCivLobby`).
- **Log:** `civlessPlayerGuard: player 2 had civ -1, which no player can have; it gets <civ> (k of n, synced RNG)`.
- **Tested in WoL:** in `C:\AoE3-UHC-WoLReal6` (2026-12-01), a LAN game hosted alone: a Swedish human (Stockholm)
  and a Random Personality AI with one personality left, `wolOscar` (Swedish). Key on: `civlessPlayerGuard: player 2
  had civ -1, which no player can have; it gets Uzbeks (39 of 51, synced RNG)`, and the game ran (69 s, the Uzbek
  AI on the map). Key off, the same lobby: the game closed during the start (the fault address was not captured). In
  the 20 normal starts of [`randomCivLobby`](modding-guide.md#randomcivlobby) the key only logged each player's civ and
  changed nothing. Not tested: a game between two machines.
- **Played between two players** on 2026-12-30 (`techs-civs`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### handChargeRetarget

*Experimental: a cavalryman stuck behind his own riders looks for an enemy he can still reach, instead of waiting in line; in our tests it made no clear difference.*

**Added:** Saturday 2026-11-28 10:12 · **Filmed in WoL:** Saturday 2026-11-28 10:23

![handChargeRetarget in WoL](media/handChargeRetarget-wol.gif)

*In WoL, with `handChargeRetarget log` (20 `Hussar`s, selected, attack-move into 20 `Grenzer` in five groups; filmed on
2026-11-28; the GIF shows 5 s of the charge):* the riders that cannot get to their target switch to another Grenzer
(the log lines at the bottom: `blocked 3.65 m from target 38 (full): new target 35 ... with 4 allies on it`).
[Full video (MP4)](media/handChargeRetarget-wol.mp4).

![handChargeRetarget in WoL, key off](media/handChargeRetarget-wol-control.gif)

*The same scene, key off:* the riders behind the first rank keep their target and wait or walk around the fight.
[Full video (MP4)](media/handChargeRetarget-wol-control.mp4).

```
handChargeRetarget [log]
```

- **In WoL today (WoL #117, point 3):** in a mass charge of hand cavalry, the riders behind the first rank act as if
  they waited in line. Measured (20 Hussars into 20 Grenzer, three runs): the first hits spread over 11 to 21 s after the
  first contact, one rider in two of the three runs never struck, and 19 to 28 unit-seconds of riders standing still
  in the first 20 s; some walked 34 to 46 m around the fight. The cause (`how-it-works.md`): a hand attacker walks to
  its own target until it is within its reach; nothing in the target choice counts the allies already around that
  target, and the game's own re-order of a blocked rider is limited to once every 2.5 s, within 10 m, and was off for
  every rider in the fight. Lag did not change this in single player: the simulation step stayed at 2 to 24 ms with
  360 more units fighting beside the charge.
- **The key:** a hand attacker (`<handlogic>1`) that is out of range and got less than 0.5 m closer to its target in
  the last second of game time looks at the units within 20 m and takes the nearest enemy within 12 m that it could
  attack, that its player sees, and that has fewer of the player's attackers around it than fit in half a ring at the
  attacker's reach (an attacker counts when its attack is on that unit and it stands within its own reach of it). It
  keeps its target when that one is nearer and still has room.
- **Measured** (WoL, scenario route, attack-move by trigger unless said; "never" = riders that never struck; "standing
  still" = riders in their attack, not striking, below 0.3 m/s, in the first 20 s after the first contact; "retargets" =
  switches the key made; values per run, key off | key on):

  | Scene | Runs | First hits spread over (s) | Never struck | Standing still (unit-s) | Strikes, first 20 s | All enemies dead after (s) | Retargets |
  |---|---|---|---|---|---|---|---|
  | 20 Hussars into 20 Grenzer in five groups | 3 \| 2 | 11.3, 20.7, 16.6 \| 9.6, 17.0 | 1, 0, 1 \| 0, 1 | 19, 28, 25 \| 22, 22 | 73, 63, 62 \| 68, 59 | 22.0, 23.7, 25.2 \| 22.8, 23.8 | 0 \| 15 to 30 |
  | 1. Crowding: 40 Hussars into 10 Grenzer in one block | 2 \| 2 | 10.8, 9.9 \| 10.7, 10.0 | 18, 19 \| 17, 20 | 94, 105 \| 86, 85 | 42, 47 \| 47, 45 | 12.1, 12.1 \| 12.4, 12.2 | 0 \| 29, 32 |
  | 2. One target: 30 Hussars, one `Unit Work` order each on one `ypMahout` (917 HP) with 8 Grenzer beside it | 4 \| 5 (1) | 15.9, 13.5, 15.3, 16.5 \| 8.8, 15.4, 12.5, 17.4, 13.7 | 6, 6, 0, 2 \| 3, 0, 2, 1, 1 | 44, 44, 31, 27 \| 32, 35, 27, 32, 30 | 58, 46, 61, 56 \| 58, 56, 58, 55, 63 | 18.4, 17.0, 17.1, 16.9 \| 15.8, 17.2, 15.7, 18.2, 16.6 | 0 \| 32 to 71 |
  | 3. Narrow front: 30 Hussars through a 2 to 5 m gap in a row of ten Barracks, 20 Grenzer past it | 2 \| 3 (1) | 26.0, 20.1 \| 23.7, 27.4, 20.4 | 2, 5 \| 4, 5, 1 | 91, 103 \| 107, 90, 76 | 49, 65 \| 53, 45, 64 | 29.5, 28.1 \| 28.6, 32.3, 26.6 | 0 \| 50 to 67 |
  | 4a. Scene 1 with `fixedUpdate 200` (200 ms simulation steps, a laggy game) | 2 \| 2 | 11.6, 18.6 \| 14.2, 19.8 | 17, 18 \| 19, 21 | 152, 282 \| 190, 315 | 53, 56 \| 50, 52 | 14.6, 19.4 \| 15.8, 20.0 | 0 \| 45, 38 |
  | 4b. Scene 2 with `fixedUpdate 200` | 2 \| 2 | 16.0, 14.2 \| 17.2, 16.8 | 3, 3 \| 2, 2 | 57, 50 \| 51, 62 | 62, 65 \| 64, 59 | 20.8, 23.4 \| 22.8, 21.6 | 0 \| 30, 25 |
  | 5. 15 Nowkar + 15 Hussars into 20 Grenzer, **both** cavalry keys off \| on | 2 \| 2 | 12.8, 21.9 \| 20.9, 14.4 | 0, 1 \| 0, 1 | 60, 60 \| 62, 67 | 133, 136 \| 114, 106 | 21.5, 22.4 \| 21.9, 23.3 | 0 \| 43, 62 |

  (1) Including runs with a shorter blocked test (0.5 s instead of 1 s), which made more switches (47 to 71) and no
  other difference; it was set back to 1 s.

  **What this shows.** Only the one-target scene (2) leans toward the key: fewer riders that never struck (1.4 a run
  against 3.5) and less standing still (31 against 37 unit-s), but inside the spread of the key-off runs, and kill times
  and strikes are the same. In the crowded block (1), the narrow front (3), with 200 ms steps (4) and with both keys (5)
  it made no difference, or slightly fewer strikes (scene 5: 114 and 106 against 133 and 136, the same kill time). What
  makes riders wait in these scenes is not a choice of target: in the block there are no free targets (half the riders
  never strike either way), and at the narrow front the riders spend their time pathing around the buildings (median
  detours 37 to 56 m both ways). **It stays off and experimental.** The search runs at most twice a second per blocked
  rider and costs nothing measurable (see `perfprobe` under [`handReachCharge`](modding-guide.md#handreachcharge)).
- **Log:** `log` writes each switch, with the old target, whether it was full, and the allies on the new one.
- **Not covered:** the pathfinder itself (how a rider walks around the allies in its way) is not changed. Every player needs the same line.
- **Played between two players** on 2026-12-30 (`combat-b-group`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### snareOnlyHitUnit

*A slowed unit no longer slows the group moving with it.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Wednesday 2026-11-04 12:48

![snareOnlyHitUnit in WoL](media/snareOnlyHitUnit-wol.gif)

*In WoL, with `snareOnlyHitUnit log` (British, the camera follows the group):* six Redcoats march
east in one group while an Uhlan chases and lances them (`handCavalry.tactics`, a
`TargetSpeedBoost` attack). Each snared Redcoat counts at its full speed toward the group's pace
(`counts 4.000 instead of 2.600 toward its group's pace`): it falls back alone while the others go
on, and the group reaches the end of the map (151 m) at 50 s of game time.
[Full video (MP4)](media/snareOnlyHitUnit-wol.mp4).

![snareOnlyHitUnit in WoL, key off](media/snareOnlyHitUnit-wol-control.gif)

*In WoL, key off (the same scene):* every snare slows the whole group to the snared unit's pace, so
it stays together and arrives at about 54 s; at 41-42 s its mean position is 117 m against 123 m
with the key (sampled once a second).
[Full video (MP4)](media/snareOnlyHitUnit-wol-control.mp4).

```
snareOnlyHitUnit [log]
```

- **In WoL today:** an attack whose tactics action has `<TargetSpeedBoost>1</TargetSpeedBoost>` snares its
  target: the target's speed is multiplied by 0.65 for 3 seconds. WoL gives it to most melee attacks and
  many more. A unit that moves in a group (several units ordered together) does not use its own speed: the group
  moves at the speed of its slowest member. One snared unit therefore slows its whole group to
  0.65× for 3 s.
- **Effect:** the group's pace ignores the snare: a snared member counts with the speed it would
  have without it (other speed modifiers, such as auras, still count). While the snare lasts, the
  snared member also no longer makes the group wait when it falls behind its place in the
  formation. Only the hit unit slows down.
- **After the snare:** the exe's rule for stragglers applies again. If the unit is then more than
  2 m behind its place, the group moves at 0.83× its speed until the unit is back, as for a unit
  that got stuck. A unit snared again and again keeps falling behind while the group goes on.
- **WoL needs:** nothing. Every `<TargetSpeedBoost>` attack is covered, and only those: the attacker's own
  `<SpeedBoost>`, speed auras and techs still act on the group.
- **`log`:** one line per snare and unit when the snare is left out of the group's pace, and one
  when the snared unit falls behind without making the group wait.
- **Log:** at startup `snareOnlyHitUnit: a snared unit (TargetSpeedBoost) no longer slows its
  group; the group neither paces at nor waits for it while the snare lasts (every
  player needs the same line)` (with `log`: `…lasts, every snared member logged (every player needs the same line)`); in a
  game, `hook reached: snareOnlyHitUnit (0x4FD3FD)` (the first time any group recomputes its
  speed), and `(0x4FA17D)`, `(0x6AA514)` or `(0x6AA56A)` the first time a member falls more than
  2 m behind its place. With `log`: `snareOnlyHitUnit: unit N (Redcoat) is snared; it counts
  4.000 instead of 2.600 toward its group's pace` and `snareOnlyHitUnit: unit N (Redcoat) is
  snared and lags behind its formation slot; its group does not wait for it (0x4FA17D)`.
- **Limits:** a unit that is not in a group already slowed alone. A snare is exclusive: while a unit is
  snared, its later speed modifiers are ignored and several snares do not stack; the key keeps that.
  The value and duration (0.65, 3 s) do not change.
- **Simulation:** yes.
- **Status:** confirmed in single player. In WoL (2026-11-04), six Redcoats harassed by an Uhlan reached the
  end of the map at 50 s with the key and about 54 s without, positions sampled once a second.
- **Played between two players** on 2026-12-30 (`combat-a-moves`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### rofFix, stunMovingTargetFix, noDamageOnUnbuiltFoundations and fallenHeroTacticsFix

*Four combat fixes: attack timing, stuns, damage to foundations and knocked-out units' tactics.*

**Added:** Tuesday 2026-11-03 11:26

```
rofFix
stunMovingTargetFix
noDamageOnUnbuiltFoundations
fallenHeroTacticsFix
```

WoL's DLL does these four always, so `wol.cfg` has no lines for them. This DLL needs the lines, and with
them WoL plays as it does with its own DLL.

- **rofFix:** ordering a unit to use an ability or command no longer clears its attack timer, so
  orders cannot be used to fire sooner.
- **stunMovingTargetFix:** a stun action is no longer cancelled when its target check fails (a
  target that moves away).
- **noDamageOnUnbuiltFoundations:** a building whose construction has not started yet (a
  foundation just placed) takes no damage, unless the attacker's player is in the state the game
  sets when an effect changes that player's diplomacy with every other player.
- **fallenHeroTacticsFix:** a unit keeps the tactic its player chose when it is knocked out,
  stunned or building; the exe resets it to the first tactic.
- **Log:** one line per key at startup; `noDamageOnUnbuiltFoundations: <Proto> (an unbuilt
  foundation) took no damage from player N` the first time it applies.
- **Simulation:** change combat: every player needs the same lines.
- **Status:** applied and running in WoL (2026-11-03): the four load, and the damage test runs on every
  hit with no change to normal damage (a finished House took 20 per shot with the key). Their effects
  were not seen in a test yet: the trigger that should place a foundation placed none.
- **Played between two players** on 2026-12-30 (`combat-a-abilities`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### stealthTargeting

*A unit in stealth stays hidden from enemies, ships and other large units too, so enemies and the AI no longer attack it.*

**Added:** Thursday 2026-11-12 15:51 · **Filmed in WoL:** Thursday 2026-11-12 15:52

![stealthTargeting in WoL](media/stealthTargeting-wol.gif)

*In WoL, with `stealthTargeting` (a stealthed `gwSubmarine`, selected; a `Frigate` and a `Monitor` of player 2 appear 22 m away, in
range):* they stay idle and the submarine keeps its 1000 HP. [Full video (MP4)](media/stealthTargeting-wol.mp4).

![stealthTargeting in WoL, key off](media/stealthTargeting-wol-control.gif)

*In WoL, key off (the same scene):* both ships fire at the stealthed submarine at once; it falls to 280 HP in 15 s.
[Full video (MP4)](media/stealthTargeting-wol-control.mp4).

![stealthTargeting against the AI in WoL](media/stealthTargeting-ai-wol.gif)

*In WoL, with `stealthTargeting`, a skirmish against the German AI (British player, a stealthed submarine; the AI has a `Frigate`
32 m away and a `Galleon` 50 m away):* the AI's ships stay out of the fight and the submarine keeps its 1000 HP.
[Full video (MP4)](media/stealthTargeting-ai-wol.mp4).

![stealthTargeting against the AI in WoL, key off](media/stealthTargeting-ai-wol-control.gif)

*In WoL, key off (the same skirmish):* the AI's Frigate keeps firing at the stealthed submarine, and the AI sends a Galleon to it
from 50 m. [Full video (MP4)](media/stealthTargeting-ai-wol-control.mp4).

```
stealthTargeting [log]
```

- **The bug (WoL #60 and #61):** the game hides a unit in stealth from every player but its owner and allies, but only for units
  whose `ObstructionRadiusX` and `ObstructionRadiusZ` are at most 1.0. For a larger one, such as a ship or WoL's `gwSubmarine`
  (Z 2.5), the visibility code takes another branch that forgets the stealth: every enemy whose line of sight covers it sees
  it, its units attack it on their own, and the AI finds it and sends ships. Small units (a `xpSpy`, infantry, cavalry) were
  already hidden. In WoL, the stealth units with a radius over 1.0 are `gwSubmarine`, `Steamboat` and `WoLHotAirBalloonFrench`.
- **What the key does:** a large unit in stealth is hidden as a small one is. And no unit picks a stealthed unit its player does
  not see as a target, so an order on a unit seen before it went into stealth (as the AI's ship tried) starts no attack.
- **Unchanged:** a unit of `AbstractCanSeeStealth` that has it in its line of sight still forces it out of stealth, and the
  owner and allies still see it. Area damage still hits it.
- **With other keys:** none shares its sites.
- **Tested in WoL (2026-11-12, single player):** key off, the stealthed submarine was seen by player 2 (visibility mask 0x6) as soon
  as enemy ships appeared, and sunk; key on, the mask stayed 0x2 (its owner) and it took no damage over 50 s; the skirmish
  against `wolOtto` (Germans) as above, with no XS error (the log shows one refused try of the AI's Frigate at the submarine); a stealthed `xpSpy` among 3 `Crossbowman`s and 2 `Hussar`s stayed
  hidden with the key off too. Beside WoL's own DLL (`dinput8.dll`), `applied` and the submarine stayed hidden. 792 fps
  against 776 with 80 units fighting (update 0.151 ms against 0.155). Not tested: a saved game.
- **Played between two players** on 2026-12-30 (`combat-b-ships`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### attackOrderApproach

*Artillery ordered to attack a unit moves up to its own range once it can see it, instead of shuffling in formation; when the target dies it takes the nearest enemy in sight, or attack-moves on.*

**Added:** Saturday 2026-11-28 11:51 · **Filmed in WoL:** Sunday 2026-12-27 13:52

![attackOrderApproach in WoL](media/attackOrderApproach-wol.gif)

*In WoL, with `attackOrderApproach log` (10 Falconets in Bombard, selected, ordered on the middle wagon, 3 to 6 m beyond
their range):* each cannon rolls up to its range and fires; when the wagon dies, each takes the nearest wagon in sight.
[Full video (MP4)](media/attackOrderApproach-wol.mp4).

![attackOrderApproach in WoL, key off](media/attackOrderApproach-wol-control.gif)

*In WoL, key off (the same scene):* the cannons that are out of range slide sideways into a clump, turn back, and drive
to where the wagon stood, well past their range, before they fire. [Full video (MP4)](media/attackOrderApproach-wol-control.mp4).

![attackOrderApproach with camels that lie down](media/attackOrderApproach-camels-wol.gif)

*In WoL (filmed on 2026-12-27, the zamburak pack), three `MEZamburak` ordered on a House; a trigger destroys it 18 s of the
game's clock after the order, and the one above it 9 s later:* they walk to their own range, turn on their feet and lie down facing it.
When it is gone, one fires at the second House and the others at the third, each at what it can hit without a turn; then all three fire at the third.
[Full video (MP4)](media/attackOrderApproach-camels-wol.mp4).

![attackOrderApproach with camels, key off](media/attackOrderApproach-camels-wol-control.gif)

*In WoL, without this key and without `groupKeepsPace` (the same scene, filmed on 2026-12-27 with the older reload of 3.0 s, one of three runs): one of them stops
short and stays on its feet while the other two fire. When the House dies it walks on to where it stood and lies down there, alone. In the other
two the three lay down and went from one House to the next by themselves.* [Full video (MP4)](media/attackOrderApproach-camels-wol-control.mp4).

```
attackOrderApproach [Type ...] [log]
```

- **Which units:** only artillery, the units of `AbstractArtillery` (in WoL, 99 land cannons, mortars, rocket and
  organ guns, `ypFlamingArrow` among them; not the ships, nor `ThunderCannon` and `CherryGun`, which do not carry it).
  Give abstract type names to choose others instead (`attackOrderApproach AbstractArtillery MyMarkerType`); a name the
  data does not define is registered as a new, empty abstract type (as `customAbstractTypes` registers its own), which
  protoy.xml can then give to units. Only the default was tested in game.
- **Everything else is stock:** every other unit keeps the stock order, with no switch, watch or new target. In an order
  of artillery and other units, the artillery approaches on its own while the target lives; once the target dies,
  that whole order goes on as stock (taking a cannon out of the order's group was tried: the group took it back within
  0.1 s).

- **The bug (WoL #117, "cannons in bombard mode dance a bit on the spot"):**
  - An attack order on a unit (a right-click on an enemy, or the AI's attack on a unit) runs as an order plan.
  - A unit already within its range + 2 m attacks at once. Every other unit moves in the order's group formation, and
    it switches to the attack only once it is under range + 2 m. The formation steers toward the target's position.
  - So a line of cannons ordered on a target a few metres too far closes up sideways, turns back, and drives at the
    slowest cannon's pace toward the target.
  - When the target dies, the order goes on: the units drive to where it stood, well inside their range, before they look
    for targets.
  - A cannon that picks a target by itself does none of this: it rolls straight to its range.
  - Lag is not needed for it; it shows more with more cannons.
- **What the key does (artillery only):**
  - A unit with an attack order whose target is within its line of sight leaves the formation and attacks on its own,
    approaching to exactly its range, as a unit that picks its own target does.
  - Units farther away keep the formation until they get that close.
  - When the ordered target dies, the order ends where the units stand. Each unit not already fighting something else
    attacks the nearest enemy its player sees within the unit's line of sight, spread over the targets. A unit with none in
    sight goes on toward the spot where the target died (where the stock order sent it) as an attack-move: it stops and
    attacks the first enemy that comes into its line of sight.
  - A unit whose approach gives up (a cannon hemmed in by its neighbours) steps straight toward its target and attacks again;
    if that fails too, it goes on toward that spot and attacks the first enemy in range.
  - **The gatling camel that lies down and the zamburak** (2026-12-25; units whose [`turretArc`](modding-guide.md#turretarc) aim file has
    a turn on their feet): they walk to their own range before they lie down, not only to where they see the target. When the
    target dies, one that lies takes first an enemy it can hit without turning, then any it can hit, then the nearest it
    sees; with none in sight it stays where it lies. It does so at once, without waiting for the end of its reload, and goes
    on from one enemy to the next. In Stand Ground it takes only what is in its range; in Passive it takes nothing. One that
    a neighbour stops half way walks on; without the key 3 of 75 stood there until the target died.
- **Unchanged:**
  - move orders and attack-move;
  - orders on Gaia units (treasure guardians, hunts), allies, or one's own units;
  - auto-attack (a unit that picks its own target).
- **With other keys:** none shares its site (the order plan's update slot).
- **Tested in WoL (2026-11-28, single player, our `UHC.dll`, scenarios built by `testbed.py`; the table: two runs each,
  30 s from the order, with the artillery-only version; key off: the earlier runs, the mixed order new; the rows marked
  "first version" were measured before the key was limited to artillery):**
  - with `log`, every switch and every ended order was logged;
  - the figure below shows each cannon's path in the filmed scene;
  - the AI: in a skirmish against the German AI (`wolOtto`), 16 game minutes at 4× speed, the AI built its economy and 12
    `WOLFreischarler` but gave no attack order, and there was no XS error. On a test map played as a skirmish against
    `wolOtto` (the artillery-only version), the AI gave its own 10 Falconets attack orders on three wagons 29 m away at
    18 s. The key switched them (14 switches logged as player 2's), the orders ended as the wagons died, and the cannons
    took the next wagons. No XS error;
  - beside WoL's own DLL (our `dinput8.dll`, the key in `engine-ext\engine-ext.cfg`, the artillery-only version):
    `applied`, `hook reached`, and the 10-cannon scene gave a median first shot of 4.4 s, a longest drive of 19.7 m,
    every wagon destroyed at 23.1 s, and no cannon that never fired;
  - performance (`perfprobe.py`, 24 Falconets with one order, 80 Musketeers and 24 wagons, 40 s): without `log`, game
    update 0.212 ms a frame in both runs with the key, against 0.207 and 0.214 ms without, and no frame over 30 ms. With
    `log`, the frame where the 24 orders ended took 126 ms (the log lines; the same frame of 148 ms was seen in the
    first version's run with `log`);
  - Not tested: a saved game.

![attackOrderApproach: cannon paths](media/attackOrderApproach-tracks.png)

*The filmed scene's paths over 30 s (probe every 50 ms):* without the key, the cannons that are out of range wander in
formation and three drive to the wagon line; with it, each rolls a few metres and fires (x), and after the wagon dies
each takes another wagon (the middle cannon, hemmed in, steps on and fires late).

| Scene (30 s from the order) | Key | Drove over 12 m | Longest path | Reversals (units with 3 or more) | First shot, median | Never fired | Last wagon dead |
|---|---|---|---|---|---|---|---|
| 10 Falconets in a line, one order, wagons 3-6 m beyond range | off | 5, 7 | 30.6, 31.7 m | 8 (0), 32 (7) | 8.9, 16.5 s | 0, 0 | 27.7 s, 33.3 s |
| the same | on | 2, 1 | 22.7, 21.1 m | 16 (2), 14 (2) | 4.2, 4.2 s | 0, 0 | 21.9 s, 21.8 s |
| 20 Falconets in two rows, one order | off | 15, 16 | 101.0, 99.0 m | 68 (13), 67 (14) | 11.4, 16.3 s | 10, 11 | 29.3 s, 31.9 s |
| the same | on | 10, 10 | 46.1, 43.7 m | 60 (10), 58 (10) | 4.2, 4.1 s | 8, 7 | 19.7 s, 19.7 s |
| 20 Falconets, one order per cannon (leash case) | off | 9, 10 | 90.5, 33.9 m | 35 (3), 55 (10) | 6.6, 13.8 s | 6, 3 | 24.7 s, 29.8 s |
| the same | on | 8, 8 | 42.1, 42.7 m | 46 (6), 36 (5) | 5.1, 4.1 s | 6, 7 | 17.7 s, 17.4 s |
| 13 Musketeers, one order, wagons 4 m beyond range | off | 3, 3 | 19.2, 17.5 m | 6 (0), 6 (0) | 2.4, 2.0 s | 1, 0 | 16.1 s, 13.4 s |
| the same | on | 2, 4 | 16.6, 16.4 m | 3 (0), 8 (0) | 2.3, 3.0 s | 0, 0 | 12.6 s, 14.0 s |
| 9 Hussars, one order, wagons out of sight (22 m) | off | 9, 9 | 85.2, 110.5 m | 38 (8), 37 (7) | 10.2, 10.7 s | 0, 0 | 24.6 s, 26.3 s |
| the same | on | 9, 9 | 87.4, 76.7 m | 35 (7), 23 (6) | 10.9, 11.0 s | 0, 0 | 25.0 s, 22.7 s |
| Mixed order: its 10 Falconets | off | 10, 10 | 67.0, 59.5 m | 20 (4), 24 (6) | 12.4, 13.0 s | 0, 0 | 29.1 s, 30.4 s |
| the same | on | 2, 4 | 59.0, 50.1 m | 8 (1), 7 (0) | 9.5, 9.4 s | 0, 1 | 24.9 s, 20.9 s |
| Mixed order: its 10 Musketeers | off | 10, 10 | 71.9, 75.9 m | 34 (8), 30 (8) | 14.4, 13.7 s | 0, 0 | 29.1 s, 30.4 s |
| the same | on | 10, 10 | 62.0, 60.3 m | 26 (3), 14 (2) | 14.5, 13.2 s | 0, 0 | 24.9 s, 20.9 s |
| 10 Falconets, no order (they pick their targets; first version) | off | 0, 0 | 1.7, 1.7 m | 0 (0), 0 (0) | 6.6, 6.8 s | 0, 0 | 15.3 s, 15.5 s |
| the same | on | 0, 0 | 1.7, 1.7 m | 0 (0), 0 (0) | 6.3, 6.5 s | 0, 0 | 14.9 s, 15.3 s |
| 10 Falconets, a move order of 30 m (first version) | off | mean path 29.9, 29.8 m; net 28.7, 28.6 m | | 2, 3 | | | |
| the same | on | mean path 29.8, 29.8 m; net 28.6, 28.6 m | | 1, 1 | | | |

- **What the numbers show:**
  - The cannons no longer slide into a formation. The longest drive falls from 30.6-101 m to 21.1-46.1 m, and the median
    first shot from 6.6-16.5 s to 4.1-5.1 s.
  - Every wagon is destroyed sooner: 17.4-21.9 s after the order, against 24.7-33.3 s.
  - The Musketeers and Hussars alone match key off within the difference between two runs (the key does nothing to
    them: no switch logged).
  - In the mixed order, the Falconets fire sooner (median 9.4-9.5 s against 12.4-13.0 s) and only 2 and 4 of them drive
    over 12 m, against all 10; the Musketeers keep the stock order and fire as before (13.2-14.5 s against 13.7-14.4 s);
    their shorter paths probably come from the wagons dying sooner.
  - With the key, the longer drives (over 12 m) are cannons moving on toward the dead wagon's spot after the wagon died,
    or stepping round their neighbours. They are not formation moves.
- **The bar** (never fired with the key at most the stock number) **is missed in two scenes:**
  - With one order per cannon, 20 cannons: 6 and 7 never fired, against 6 and 3 without the key. The front cannons
    destroy every wagon 7-12 s sooner (17.4-17.7 s against 24.7-29.8 s), and the back row, moving on, arrives when nothing
    is left. Without the key, the back row drives limbered to the wagon line (the stock order move switches a cannon to
    Limber) and fires there while wagons remain. Moving the back row on in Limber was tried: limbered, the cannons found
    no target on the way, and 13 never fired.
  - In the mixed order: one Falconet never fired in one of the two runs with the key, against none without it.
- **Played between two players** on 2026-12-30 (`combat-b-approach`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### modeCheer

*A unit that celebrates while it is deployed uses the celebration made for that mode, instead of the one made for the march.*

**Added:** Saturday 2026-12-26 16:21 · **Filmed in WoL:** Sunday 2026-12-27 12:17

![modeCheer in WoL](media/modeCheer-wol.gif)

*In WoL (2026-12-27), two `GatlingCamelDeployed` lie in Bombard, selected, and have just won a fight against `Halberdier` beside a group of
Skirmishers. They celebrate where they are: the gunner stands beside his gun and the camel stays down. The text shows the mode and
the animation of each copy (B and C).*
[Full video (MP4)](media/modeCheer-wol.mp4).

![modeCheer in WoL, key off](media/modeCheer-wol-control.gif)

*Control: the same map and orders with the key off. The game plays `Cheer`: for the length of the clip the camels are on their feet
with the gunner in the saddle, and then they lie down again in one frame.*
[Full video (MP4)](media/modeCheer-wol-control.mp4).

```
modeCheer
```

- **The bug:** a unit takes its idle, bored, walk, attack and death from the mode it is in, but its celebration is always the
  animation `Cheer`. So a cannon that celebrates in Bombard shows its crew on the march, and a gunner who stood beside his gun
  is back in the saddle for the length of the clip. 63 anim files of WoL have a `Bombard_cheer`, the `Falconet`'s among them, that
  the game never plays.
- **What the key does:** in a mode named X the unit plays `X_cheer` when its model has it (`Bombard_cheer` in Bombard). Any other
  unit celebrates as before: foot in `Volley` or `Melee` have no such animation and keep `Cheer`.
- **For a unit of your own:** add `<anim>Bombard_cheer` to its anim file, and to the file of every model hung on it. When it
  should not celebrate in that mode, give `Bombard_cheer` the clip of its rest, as `Fahrpanzer` does. Which animations a unit
  needs, and when each one plays: [unit-animations.md](unit-animations.md).
- **When units celebrate:** see [the celebration](unit-animations.md#the-celebration).
- **Log:** `modeCheer: applied`; the first time, `hook reached: modeCheer (0x6AAD29), Bombard_cheer`.
- **Simulation:** a celebration ends with its clip, so every player needs the same line and the same anim files.
- **Tested in WoL** (2026-12-26, single player): `Falconet`, `IMPlasenciaCannon`, `Fahrpanzer` and both camels in Bombard against 36
  Halberdiers. Without the key the Falconet asks for `Cheer` (animation 61); with it, for `Bombard_cheer` (158). Skirmishers in
  Volley ask for `Cheer` both ways.
- **Played between two players** on 2026-12-30 (`combat-b-approach`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### impactBoneFix

*Cannon splinters land on the building they hit, instead of flying over the whole screen, on models whose impact bones are scaled.*

**Added:** Thursday 2026-11-12 15:45 · **Filmed in WoL:** Friday 2026-11-13 13:06

![impactBoneFix in WoL](media/impactBoneFix-wol.gif)

*In WoL, with `impactBoneFix log` (a Persian `Mahalla` whose `mahalla1A/B/C.dmg` had `impacttype="wood"` on every impact
point, hit by a Falconet; the Mahalla stays selected):* each cannonball plays the wood impact on the wall it hits: a burst
of splinters, smoke and fire, at the size of the building. The log shows `a dummy bone of type 35 had an axis of length
100.000; scaled to 1`. [Full video (MP4)](media/impactBoneFix-wol.mp4).

![impactBoneFix in WoL, key off](media/impactBoneFix-wol-control.gif)

*In WoL, key off (the same data and scene):* every hit throws long grey streaks across the whole view, from the top of the
screen down past the building: the same splinters, a hundred times too big.
[Full video (MP4)](media/impactBoneFix-wol-control.mp4).

```
impactBoneFix [all] [log]
```

- **In WoL today:** JTMaston's #49. The Middle East buildings (Afghans, Persians, Saudis, Uzbeks: `art\WoL\buildings\ME`)
  use `stone` and `rooftile`, and any of them with `wood` shows the bug. Nothing in shipping WoL shows the streaks today
  (checked 2026-11-13; this corrects an earlier reading of the scan below):
  - `oasis1/2/4.dmg` put `wood` on 15 impact points and name `ME\temple\Temple2_dmg_Model`, but the game takes the model
    from the `<simskeleton>` of the anim file, and `oasis.xml` gives `Oasis1/2/4_dmg_Model`, whose impact bones have
    length 1;
  - the ME Temple (`church.xml`, `Temple2_dmg_Model`, whose impact bones are at 100) uses `temple.dmg`, all `stone`;
  - `TOW`'s `tower.dmg` puts `wood` on 7 points of `TowerDamagedTest_Model`, but its bones are at 1/26, not 100: three
    Falconets on the `Torre` (WoL's models, key off) threw no streaks; the splinters are drawn too small to be seen.
- **Why:** an impact effect whose `<particleset>` names an `.xml` (stock `cannon.impacteffect`'s `<wood>` names
  `effects\impacts\cannonball_impact_wood.xml`) is a visual, and the game hangs it on the bone of the impact point it hit,
  with the bone's whole frame. The bones of these models are scaled by 100 (the export's centimetres); the stock House's
  have length 1. A `<particleset>` with a plain particle set name (`stone`, `rooftile`) is placed at the hit point and never
  reads the bone, so it looks right. WoL's own DLL shows the same streaks: it is the data and the exe, not a DLL.
- **Effect:** the three axes of the bone are brought to length 1 before the visual is placed; its position stays the
  bone's. Bones of length 1 (every stock model) are not touched.
- **`all`:** the same for any visual hung on a bone (flags, smoke, fire points), not only the impact points. Not needed for
  #49; not tested.
- **Without the key, in the data:** fix the models with `tools/fix_bone_scale.py` of
  [aoe3-blender-tools](https://github.com/Gorgorito12/aoe3-blender-tools) (branch `fix-bone-scale`). It takes every bone
  no mesh is bound to whose world scale is at least 10 times off (impact points, flags, launch points, dummies), gives it a
  local scale that brings its axes to length 1, keeps its place and direction, scales its inverse with it, writes over the
  old values with the file's CRC recomputed, and reads the result back before writing. Mesh-bound bones are never touched,
  so nothing deforms; a scaled root over debris meshes, or an unevenly scaled bone, is left and listed. WoL's models are
  Oodle-compressed: the tool reads them through the Granny bridge (`aoe3granny.exe`, built in `Cosas_magicas_wol`, which
  loads the game's own `granny2.dll`) and writes them uncompressed (the 28 fixed Mahalla models: 1.40 MB to 3.32 MB). On a
  copy of WoL, from the tool's repository:

  ```
  python -I tools/fix_bone_scale.py "<WoL copy>\art\WoL\buildings" --dry-run --granny <aoe3granny.exe> --granny-install "<WoL copy>"
  python -I tools/fix_bone_scale.py "<WoL copy>\art\WoL\buildings" -o <out folder> --granny <aoe3granny.exe> --granny-install "<WoL copy>"
  ```

  `-o` writes only the changed files, at their paths below `<out folder>`, to copy over `art\WoL\buildings` (without `-o`
  it rewrites each file in place after a `.bak` copy). `art\TOW\buildings` the same. The other way: a plain particle set in
  that element of the `.impacteffect`.

  ![The Mahalla's models fixed, key off](media/impactBoneFix-wol-modelfix.gif)

  *In WoL, key off, with the Mahalla's 28 models fixed by the tool (the same `wood` data; two Falconets on it, the Mahalla
  selected):* every hit plays its splinters, smoke and fire on the wall it hits, as with the key on; the building burns,
  collapses and leaves its rubble as before. [Full video (MP4)](media/impactBoneFix-wol-modelfix.mp4).

  ![The Mahalla's own models, key off](media/impactBoneFix-wol-modelfix-control.gif)

  *Control, the same run with WoL's own models:* the long grey streaks across the view on every hit.
  [Full video (MP4)](media/impactBoneFix-wol-modelfix-control.mp4).
- **Scan of WoL (2026-11-13,** `C:\AoE3-UHC-WoLReal3`, read-only, every `.gr2` loose and inside `Art*.bar`: 18,501 files):
  341 have bones the tool fixes, 2,558 in all (2,307 at scale 100, 140 at 60, the rest from 0.026 to 41):
  - `WoL\buildings\ME` 90 and `WoL\buildings\immigrants` 20 (impact points, `GARRISONFLAG`, launch and attach points),
    `WoL\buildings` 1 more, `TOW\buildings` 4, `buildings\tower\lvl3` and `buildings\modern` 3;
  - units: `War of the Triple Alliance\units\delta` 72 and `delta\hats` 69 (a `head` bone at 60), the `battlecruiser_*`
    units 77 (gun and cannon dummies, damage points);
  - in the stock archives only 4 (a mortar's wheel links at 0.1, the low-poly war dogs at 0.012), no impact or flag bone.

  Only `wood` has an `.xml` visual in this copy's impact effects (`cannon`, `explosivecannon`, `flesh`, `corpse`). 20
  fixable models have `.dmg` impact points on scaled bones (Mahalla 6, Forge, Foundry, Gunsmith, Madrasah 2 each,
  Caravanserai, Citadel, Royal Court, Temple 1 each, TOW tower 2); none of them is drawn with `wood` today (above). 74 files keep a
  bone the tool must leave: 64 a root or impact bone with debris meshes below it (the death models, and the `fountain*_dmg`
  and `huka_damaged` impact points, all `stone`), 31 bones scaled unevenly. Run the tool on the buildings: the units'
  bones are untested in game, and a model hung on another by one of its own bones (`<attach frombone=…>`, the hats) may be
  placed through that bone's frame.
- **Ready set for JTMaston (2026-11-13):** the tool over every building folder of `C:\AoE3-UHC-WoLReal` (`WoL\buildings`,
  `TOW\buildings`, `buildings`, `War of the Triple Alliance\buildings`; all the affected building models are loose files):
  1,308 models, 119 with bones to fix, none refused. The set ships the 107 whose bones are at the export's 100 (75 on the
  Royal Court's flag, 90 on `british_hq_corps_base`): 671 bones, `WoL\buildings\ME` 90 (the `props\native\grounds` 6
  among them), `WoL\buildings\immigrants` 16, `buildings\modern` 1; 7.0 MB of Oodle models become 16.5 MB uncompressed.
  Left out, as they are: the TOW tower and tower lvl3 (1/26 and 1/15, also the lvl3 copy under `art\buildings`), the
  Croatian and French `colony` models (1/39) and `kumara_field_damaged` (11): not the centimetre export, their authors may
  have sized flags and smoke to those bones, and they show no streaks. The zip unzips over WoL's folder and replaces WoL's
  own loose files, so an `originals` zip of the same 107 files goes with it, and its README (English and Spanish) says to
  back up first. Both zips and the README are in this repo, in
  [`wol-fixes/building-bones/`](../wol-fixes/building-bones/LEEME-README.txt).
- **Compressed set (2026-11-17, JTMaston asked):** `WoL-building-bones-fix-compressed.zip`, beside the uncompressed
  one, holds the same 107 models compressed again with Oodle1 by aoe3-blender-tools' `tools/recompress_models.py`
  (`GrannyRecompressFile` of the game's `granny2.dll`, hosted by a small x86 helper; root type reference put back, CRC
  recomputed): 6,963,269 bytes against 6,959,543 for WoL's originals, in the originals' section formats (106 one Oodle1
  section; `british_hq_corps_base` keeps its sixth section uncompressed, as the original does), 9.6 MB less than the
  uncompressed set. Each model expanded again by the bridge (`rebake --noop`) is the uncompressed fixed model byte for
  byte (107 of 107) and the runtime finds every CRC valid. In game (`C:\AoE3-UHC-WoLReal5`, a Persian skirmish, the
  42 Mahalla, Temple, Royal Court, Madrasah and Forge models installed, `perfFileLog 0`): 23 of them were opened, each
  read at its recompressed size, and the five buildings stood and, damaged by trigger to 60 % of their hit points, showed their damage
  models, with the Royal Court's flag and the Forge's smoke and flag in place; the bed was restored by hash. Not done:
  a cannon on the compressed Mahalla (the Falconets of that run did not fire on buildings). The README (now with an
  English section on the choice) says to use one zip or the other: uncompressed loads faster (in WoL with every
  model uncompressed, the save load 2.1 s shorter and the 72–80 ms model-load frames gone, see
  [performance.md](performance.md)), compressed is 9.6 MB smaller.

  ![The ME Temple with the set, key off](media/impactBoneFix-wol-set-temple.gif)

  *In WoL, key off, the set in place (a Persian skirmish; the Temple, `church.xml` on `Temple2_dmg_Model`, its
  `temple.dmg` switched to `wood` for the test; two Falconets on it, the Temple selected):* every hit throws its splinters,
  smoke and fire on the walls and the dome; the Temple burns and collapses as before.
  [Full video (MP4)](media/impactBoneFix-wol-set-temple.mp4).

  ![The ME Temple with WoL's models, key off](media/impactBoneFix-wol-set-temple-control.gif)

  *Control, the same data with WoL's own models:* long grey streaks across the view from the hits.
  [Full video (MP4)](media/impactBoneFix-wol-set-temple-control.mp4).

  ![Royal Court, Madrasah and Forge with the set](media/impactBoneFix-wol-set-collapse.gif)

  *In WoL, key off, the set in place (a Persian skirmish; a Royal Court, a Madrasah and a Forge, damaged and then destroyed
  by trigger, all three selected):* the Royal Court's flag waves on its pole by the porch and the Forge's smoke and fire
  rise where they did with WoL's models (the control run, same scene, matched frame by frame); each building collapses into
  its rubble as before. [Full video (MP4)](media/impactBoneFix-wol-set-collapse.mp4).
- **Simulation:** no, it is drawing only.
- **Log:** `impactBoneFix: effects attached to impact bones get unit-length axes`, `hook reached: impactBoneFix dummy frame,
  path 1 (0x4BE21E)` and `path 2 (0x4BE88D)`; with `log`, the first bone it scales and its length.
- **Tested in WoL (2026-11-12):** the Mahalla with `wood`: streaks on screen with the key off, splinters on the walls with
  it on; the stock House (`wood`, bones of length 1) looks the same either way; the Mahalla with its own `stone`: no streaks
  either way. Beside WoL's own DLL, key off, the streaks show too. Not tested: `all`, ships.
  **2026-11-13:** key off, the Mahalla's models fixed by `fix_bone_scale.py`: splinters on the walls, the building stands,
  burns and collapses as with WoL's models (the construction and collapse models had nothing to fix). The fixed models were
  removed from the bed after the test. The ready set of 107 models, key off, the same day: the Mahalla (`wood` test data)
  throws its splinters on the walls, WoL's models the streaks; the ME Temple (`wood` test data) the same; the Royal Court,
  Madrasah and Forge stand with their flags and smoke where WoL's models put them and collapse the same way; the TOW
  tower with WoL's models (left out of the set) shows no streaks. Not tested: a building raised by settlers (the trigger
  build command started no foundation, so the buildings were placed complete; the construction models are not in the set),
  a fixed building garrisoned (`GARRISONFLAG`) or firing from its launch points, the units.
- **Played between two players** on 2026-12-30 (`combat-a-impacts`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

### Gathering and farms

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`gatherFix`](#gatherfix) | Gatherers collect on a fixed interval, so the gather rate is the data's and not the animation's. WoL's balance assumes it. | always on | Nothing. | confirmed |
| [`workRateByAbstractType`](#workratebyabstracttype) | A `WorkRate` effect on an abstract type, `AbstractMine` by default, also reaches the rates a unit has for the protos of that type. | **new** | Take `AbstractMine` off the buildings the techs already name, or those techs count twice on them. | confirmed |
| [`betterfreedynamicunit`](#betterfreedynamicunit) | Dynamic free units grow smoothly with game time, not in 2-minute steps. | **in `wol.cfg`** | Nothing. | confirmed |
| [`truckAttackResourceFix`](#truckattackresourcefix) | A `TruckAttack` (the mustard gas, the tornado, the fire power, the monster truck) no longer empties the Mills, plantations and other gather buildings it hits, so villagers can still gather there afterwards. | **new** | Nothing. | confirmed (single player) |
| [`herdWalkAwayFix`](#herdwalkawayfix) | A fattened herdable that walks away from its pen or nomad stays there, instead of walking back to where it stood before the pen or nomad drew it in. | **new** | Nothing; for nomads, `wol-fixes/me-herdables`. | confirmed (single player) |
| [`deadReplacementAtZeroInventory`](#deadreplacementatzeroinventory) | A hunt, a herdable or any unit that leaves a body to gather drops its `<DeadReplacement>` when the body is used up, not when it falls. | **new** | `<DeadReplacement>` on the protos that want one (none has it today). | confirmed (single player) |

#### gatherFix

*Units gather at the rate set in the data, whatever their animation does.*

**Added:** Tuesday 2026-11-03 11:15 · **Filmed in WoL:** Wednesday 2026-11-04 13:58

![gatherFix in WoL](media/gatherFix-wol.gif)

*In WoL, with `gatherFix`:* four settlers on a Mill and three on trees gather at the rate the data gives:
167 food and 128 wood at 92 s of game time. [Full video (MP4)](media/gatherFix-wol.mp4).

![gatherFix in WoL, key off](media/gatherFix-wol-control.gif)

*In WoL, key off (the same scene):* the rate follows the animation: 222 food and 153 wood at the same
time. [Full video (MP4)](media/gatherFix-wol-control.mp4).

```
gatherFix
```

- **In WoL today:** WoL's DLL does this always, so `wol.cfg` has no line for it. This DLL needs the line,
  and without it WoL's economy is wrong: the exe collects once per loop of the gather animation, an
  amount for the animation's length, which makes the real rate depend on the animation.
- **Effect:** gatherers collect on a fixed time interval, so the gather rate is the one in the data.
- **Log:** `gatherFix: gatherers collect on a fixed interval, ...`; the first collection, `interval
  I s (protoAction+78h V), collectStuff | collectStuff_2`.
- **Simulation:** changes gathering: every player needs the same line.
- **Performance:** a collection every 0.5 s per gatherer. With 40 gatherers: update 0.143 / 0.142
  ms with / without, no frame over 50 ms, about 10% fewer frames per second (711–733 vs 815).
- **Status:** confirmed (single player, on WoL): in 120 s, 3 settlers on trees (rate 0.5) gathered 179.5
  wood with the key (0.50 per second each) and 281.3 without it (0.78), and 4 on a Mill 235.5 food against
  367.3.
- **Played between two players** on 2026-12-30 (`economy-farms`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### workRateByAbstractType

*Techs that boost gathering from a category, like mines, also reach units' specific rates.*

**Added:** Wednesday 2026-11-04 16:29 · **Filmed in WoL:** Wednesday 2026-11-04 16:29

![workRateByAbstractType in WoL](media/workRateByAbstractType-wol.gif)

*In WoL, with `showGatherRate` and `workRateByAbstractType log=MuslimSettler` (Ethiopians, an
`OlivePlantation`, WoL's own mining techs):* `Amalgamation`, `HCSilversmith` and `HCIronmonger` each add
20 %, and the villager's rate in the panel goes from 0.28 to 0.34, 0.39 and 0.45 coin per second.
[Full video (MP4)](media/workRateByAbstractType-wol.mp4).

![workRateByAbstractType in WoL, key off](media/workRateByAbstractType-wol-control.gif)

*In WoL, key off (the same scene):* the three techs change nothing here, and the rate stays at 0.28.
[Full video (MP4)](media/workRateByAbstractType-wol-control.mp4).

```
workRateByAbstractType [UnitType ...] [log | log=<Proto>]
```

- **Why (JTMaston's #11):** a unit's rate for a target is its rate for that exact proto if it has one,
  and only if not, its rate for an abstract type of the target. A `WorkRate` effect changes the one rate it
  names. A villager has its own `Plantation` rate, so a mining tech never reached a Plantation, although the
  Plantation carries `AbstractMine`.
- **Effect:** when a `WorkRate` effect names a listed type (default `AbstractMine`, up to 8), the same
  change goes to every rate the unit has for a proto of that type, with the same relativity and amount.
  Removing the effect takes it back. A unit with no rate of its own for that proto is left alone: it already
  reads the abstract rate.
- **Each player's rates:** the change is made on the player whose tech it is.
- **WoL also needs a data decision.** Of WoL's 177 techs with a `WorkRate` effect on `AbstractMine`, 75 name
  no other proto of that type: those are the ones the key fixes. The other 102 already name `Plantation`,
  `OlivePlantation` or another such proto, and with the key they count **twice** on it while it carries
  `AbstractMine` (`ImpExcessiveTaxation`, ×1.5 twice: a Settler's `Plantation` rate goes 0.35 → 0.525 →
  0.70). JTMaston's plan is to take the tag off the plantations; then those buildings keep exactly the techs
  that name them, and the key serves the buildings that keep the tag.

  <details>
  <summary>The 102 techs that name both</summary>

  `Age0Dutch`, `CapitolDualMonarchy`, `ChurchCodeNapoleon`, `ChurchEconmediaManor`, `EarthCeremony`, `EarthGiftCeremony`, `EUpoliticianDutchUK`, `EUpoliticianFrenchUK`, `HCAycinenaWykeTreaty`, `HCBerthierRifle`, `HCCardGeologicalSurvey`, `HCCasadeMoneda`, `HCEconomicTheoryChile`, `HCEGYFRANCE1`, `HCEGYFRANCE10`, `HCEGYFRANCE11`, `HCEGYFRANCE12`, `HCEGYFRANCE13`, `HCEGYFRANCE14`, `HCEGYFRANCE15`, `HCEGYFRANCE16`, `HCEGYFRANCE17`, `HCEGYFRANCE18`, `HCEGYFRANCE19`, `HCEGYFRANCE2`, `HCEGYFRANCE20`, `HCEGYFRANCE21`, `HCEGYFRANCE22`, `HCEGYFRANCE23`, `HCEGYFRANCE24`, `HCEGYFRANCE25`, `HCEGYFRANCE26`, `HCEGYFRANCE27`, `HCEGYFRANCE28`, `HCEGYFRANCE29`, `HCEGYFRANCE3`, `HCEGYFRANCE30`, `HCEGYFRANCE4`, `HCEGYFRANCE5`, `HCEGYFRANCE6`, `HCEGYFRANCE7`, `HCEGYFRANCE8`, `HCEGYFRANCE9`, `HCEUEconomicTheoryAH`, `HCEURoyalMintAH`, `HCExtractivism`, `HCGuilds`, `HCLlanquihueArtisans`, `HCMinieBall`, `HCRoyalMint`, `HCRoyalMintChile`, `HCShipAfricanAskaris1Egypt`, `HCShipAfricanAskaris2Egypt`, `HCShipAfricanAskaris3Egypt`, `HCShipAfricanAskaris4Egypt`, `HCShipAfricanEscortEgypt1`, `HCShipAfricanEscortEgypt2`, `HCShipAfricanEscortEgypt3`, `HCShipAfricanEscortEgypt4`, `HCShipConsulateFrench1`, `HCShipConsulateFrench2`, `HCShipConsulateFrench3`, `HCShipConsulateFrench4`, `HCVillaCosmopolis`, `HCXPEconomicTheory`, `ImmigrantMetaStuff`, `ImpExcessiveTaxation`, `ImpExcessiveTributeNative`, `MapucheIronmonger`, `MapucheRoyalMint`, `MapucheSilversmith`, `MEPerCourtFR1`, `MEPerCourtFR2`, `MEPerCourtFR3`, `NAtechUSAuniquetechunion07`, `NAtechUSAuniquetechunion08`, `NAtexaco04`, `NatXPKlamathWorkEthos`, `NatXPNavajoCraftsmanship`, `TicketOfLeave`, `WhipSlaves`, `WhipSlaves2`, `WhipSlaves3`, `WhipSlaves4`, `WhipSlaves5`, `WOLHCAntwerpDiamondDistrict`, `WOLHCEconomicTheoryDanish`, `WOLHCGumbootDance`, `WOLHCHermitKingdom`, `WOLHCQueteletIndex`, `WOLHCRoyalMintDanish`, `WOLNatJadidONE`, `ypBigConsulateFrench`, `ypBigConsulateSPCFrench`, `ypBigSequesterInitialClone1`, `ypBigSequesterInitialFrench`, `ypBigSequesterRemoveClone1`, `YPHCChonindoTeam`, `YPHCEconomicTheoryAsia`, `YPHCRoyalMintIndians`, `ypImpExcessiveTributeAsian`, `YPNatSufiFasting`

  </details>

- **Log:** `workRateByAbstractType: applied`, `hook reached: workRateByAbstractType apply (0x8F987C)`, and at
  the first such effect `AbstractMine has 33 protos`. With `log=<Proto>`, each change to that unit's rates,
  `MuslimSettler, rate for OlivePlantation (through AbstractMine): 0.280 -> 0.336`. Plain `log` writes every
  unit's, up to 2000 lines: for debugging only, it stalled the game about 3 s per tech in WoL.
- **Arguments:** a proto name is ignored with a log line the first time an effect names it; an unknown name
  is registered as a type with no protos. More than 8 types, or `log=` with no proto: not applied.
- **Simulation:** changes gathering: every player needs the same line.
- **Saved games:** the rates are rebuilt on load through the same effects, so they load right, and no effect
  counts twice (a Settler's `Plantation` rate was 0.42 before and after, in a new process, and the next tech
  took it to 0.49). The game needs the same line.
- **Performance:** it runs only when a tech applies, never per unit or per tick. In the filmed scene, without
  `log`: longest frame 10 ms against 13 ms for the control, no frame over 50 ms in either.
- **The Torp's tags, tested in WoL (2026-11-06, Ethiopians, `tools/torp_testdata.py`):** one Sawmill, five auras: a Mine paid
  with an own Plantation in range that never did, one BerryBush of two, a Deer and a Sheep only once a trigger killed them,
  two crates at 4/s; `ModifyRate` 0.5 took the Mine from 0.80 to 0.39 per update and the log said `0.27 -> 0.135`;
  `ActionEnable` 0 took a tree aura from 7 takes to none. With 9 Sawmills on 3 Mines and 4 bushes: 895 fps against 898 with
  the key off, update 0.14 ms in both, no frame over 50 ms (60 s, `perfprobe.py`). Not tested: a loaded game with these
  tags, an AI that builds them, a real Torp's 14 m trees.
- **Status:** confirmed (single player, on WoL): the rates above; a real removal, `Age0Egyptian` at game
  start with `workRateByAbstractType All`, took 0.536 back to 0.670; with `AbstractMine` taken off `Plantation`
  in `protoy.xml`, 32 protos and no change to its rate; a skirmish against the AI, which played on (16 to 24
  units in 120 s of game time).
- **Played between two players** on 2026-12-30 (`economy-scout-overheal`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### betterfreedynamicunit

*Free units that scale with game time grow smoothly, not in 2-minute steps.*

**Added:** Tuesday 2026-11-03 10:43 · **Filmed in WoL:** Wednesday 2026-11-04 13:58

![betterfreedynamicunit in WoL](media/betterfreedynamicunit-wol.gif)

*In WoL (an Argentinean skirmish, on a test map whose trigger turns on `Corderos`, −2 Sheep, at 205 s):* 3
Sheep, from 1.71 two-minute steps × 2 (`-> 3.417`). [Full video (MP4)](media/betterfreedynamicunit-wol.mp4).

![betterfreedynamicunit in WoL, key off](media/betterfreedynamicunit-wol-control.gif)

*In WoL, key off (the same scene):* the exe rounds up to 2 steps: 4 Sheep.
[Full video (MP4)](media/betterfreedynamicunit-wol-control.mp4).

```
betterfreedynamicunit
```

- **Effect:** "dynamic" free units (a `FreeHomeCityUnit` effect with a negative `amount`, about 55 techs
  in WoL) grow smoothly with game time: `-amount × min(time / 2 min, 15)`. The exe uses a whole number
  of 2-minute steps, rounded up (at 3.5 steps it already counts 4). `wol.cfg` has this line.
- **WoL needs:** nothing beyond the negative amounts. The player needs a home city (the free units come
  from it; scenario players without one get none, with or without the key).
- **Log:** `betterfreedynamicunit: dynamic free units grow ...`; the first time, `amount A at S
  steps of 2 min -> N`.
- **Simulation:** changes how many units arrive: every player needs the same line.
- **Status:** confirmed (single player, on WoL): `Corderos` (−2 Sheep), set by a map trigger, at 205 s gave
  3 Sheep with the key and 4 without; at 420 s, 7 and 8.
- **Played between two players** on 2026-12-30 (`economy-market`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### truckAttackResourceFix

*A poison cloud, a tornado or a monster truck no longer leaves the Mills and plantations it touched empty for good.*

**Added:** Friday 2026-11-20 11:39 · **Filmed in WoL:** Friday 2026-11-20 11:39

![truckAttackResourceFix in WoL](media/truckAttackResourceFix-wol.gif)

*In WoL, with `truckAttackResourceFix log` (Ethiopians, a scenario):* an enemy's mustard gas (`gwMustardGas`) has covered
the plantation for 45 s and killed the four settlers working there. Once it is gone, four new settlers (selected) are
sent to it: they gather, the tooltip reads "Current Gatherers: 4" and the gold rises. [Full video (MP4)](media/truckAttackResourceFix-wol.mp4).

![truckAttackResourceFix in WoL, key off](media/truckAttackResourceFix-wol-control.gif)

*In WoL, key off (the same scene):* the gas emptied the plantation. The settlers walk to it and stand idle beside it,
"Current Gatherers: 0", and the gold stays at 14. [Full video (MP4)](media/truckAttackResourceFix-wol-control.mp4).

```
truckAttackResourceFix [log]
```

- **The bug (WoL request #75):** "GW mustard gas thrown by the zeppelin disables mills and other resource buildings
  from being gathered from". The gas clouds attack with a tactics action of type `TruckAttack`, the stock monster
  truck's. Every 0.2 s that action hits each unit of another player within its `maxrange`, and before the damage it
  sets the whole resource inventory of the unit it hits to 0. On a hunt that is what a trample is for; on a Mill
  (999 food), a plantation (999 gold) or a rice paddy it leaves the building empty, and `UnlimitedSupply` never
  refills it: villagers sent there walk to it and stand idle, for the rest of the game. The damage itself is
  not the cause (the gas does 0 to buildings), nor the gas's `Resource` / `AnimalPrey` types, its owner or its
  movement: a gas with any of those removed still emptied the Mill, and only a gas whose `TruckAttack` did nothing at
  all (no `persistent`, `maxrange` 0, another action type) spared it. `POWERtornado`, `POWERIncendio` and the stock
  `MonsterTruckA` emptied Mills the same way in game; WoL's plague, `gwExplosion`, `gwBulldozer` and `T34` use
  the same action with a range (not tried). The data cannot avoid it and keep the damage.
- **Effect:** a `TruckAttack` hit no longer resets the inventory of a building. The damage is the same, and units
  (a hunt, a villager) are still emptied, as before. A building that was emptied before the key was on stays empty.
- **Log:** `truckAttackResourceFix: a TruckAttack no longer empties the buildings it hits`; with `log`, the first hit
  on each building: `unit 0 (Mill, player 1) hit by unit 19 (gwMustardGas, player 2): its resources kept`.
- **Simulation:** yes: every player needs the same line.
- **Performance:** one proto test per hit of a `TruckAttack`; nothing runs without such units. Not measured with
  `perfprobe.py`; the videos ran at 389 fps (key on) and 478 fps (key off), no frame over 50 ms in either.
- **Status:** confirmed (2026-11-20, single player, WoL, Ethiopians against an empty player 2, scenarios): with the
  key, a Mill, a plantation and a rice paddy under the gas, and a Mill beside a monster truck, kept their 999 and each
  took two new settlers; key off, all four were left with 0 and took none, and an emptied Mill was still refused 6
  minutes later. The damage did not change: a `Target` under five gas clouds lost 352 HP per second with the key and
  357 without (29 s each). An own gas did not empty its own Mill in either case (the action skips its own player).
- **Played between two players** on 2026-12-30 (`combat-a-bounties`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### herdWalkAwayFix

*A fattened herdable that walks away from its pen or nomad stays there, instead of walking back to where it stood before the pen or nomad drew it in.*

**Added:** Saturday 2026-11-21 11:55 · **Filmed in WoL:** Saturday 2026-11-21 11:55

![herdWalkAwayFix in WoL](media/herdWalkAwayFix-wol.gif)

*In WoL, with `herdWalkAwayFix log` and the nomads of `wol-fixes/me-herdables`, the herd's range left at the stock
0.5 m (a scenario: a Nomad, three camels ordered to it, three sheep it drew in, two more camels; the Nomad walked 32 m
north at 50 s and the herd followed):* the sheep reach 300 food, walk a few metres away from the Nomad (a log line each)
and stay there. [Full video (MP4)](media/herdWalkAwayFix-wol.mp4).

![herdWalkAwayFix in WoL, key off](media/herdWalkAwayFix-wol-control.gif)

*The same scenario, key off:* two of the three fattened sheep walk out of the picture, 33 m back south to where they
stood at the start, and stand there idle. [Full video (MP4)](media/herdWalkAwayFix-wol-control.mp4).

```
herdWalkAwayFix [log]
```

- **The bug (found for WoL request #79):** a full herdable whose target is a Livestock Pen, a rice paddy or a unit of the
  type `AbstractTypeHerdableMagnet` walks a few metres away from it, but the game leaves its "leash" point (where the
  game walks an idle unit back to) as it was. A herdable that the game drew in on its own (idle herdables within 10 m
  of a pen or magnet go to it) keeps the leash point it had before: where it was born or last ordered. When its
  walk-away ends, it walks back there. With a pen that is a few metres; with a nomad that has walked on, it is where
  the herd started. Herdables the player ordered to the target keep a leash point near it.
- **Effect:** the walk-away also moves the herdable's leash point 6 m beyond where it stands, away from the target,
  about where the walk-away takes it. Nothing else changes: the same herdables walk away, at the same time.
- **When it shows:** in the tests, with the herd's stock 0.5 m range two fattened sheep of three walked back 33 m (in
  two runs); with the typed range of `wol-fixes/me-herdables` (3 m on 2026-11-21, two runs; 6 m since 2026-11-22, one
  run of four minutes with the nomad walking 20 m), the fattened sheep stayed 9 to 13 m from the nomad even without the
  key. The key is cheap; keep it on with nomads.
- **Log:** `herdWalkAwayFix: a herdable walked away from its pen or magnet keeps its leash anchor there`; with `log`, each
  walk-away: `unit 2 walks away from unit 0 at (64.7, 75.8): anchor (60.1, 72.0)`.
- **Simulation:** yes: every player needs the same line. The point depends only on the two units' positions.
- **Performance:** a few float operations per walk-away of a full herdable; nothing runs otherwise.
- **Status:** confirmed (2026-11-21, single player, WoL, scenarios): with the key, the three fattened sheep stayed 8 to 10 m
  from the nomad; without it, two walked back to their start points (anchors read from memory at their spawn points).
  Beside the other keys of the test copy: 43 applied, 0 failed.
- **Played between two players** on 2026-12-30 (`economy-idle`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### deadReplacementAtZeroInventory

*A hunted or slaughtered animal leaves what its `<DeadReplacement>` names when its body is eaten up, not when it falls.*

**Added:** Saturday 2026-11-21 11:07 · **Filmed in WoL:** Sunday 2026-11-22 12:23

![deadReplacementAtZeroInventory in WoL](media/deadReplacementAtZeroInventory-wol.gif)

*In WoL, with `deadReplacementAtZeroInventory log` (a scenario; a `Cow` and a `Deer` with `<DeadReplacement>Turkey</DeadReplacement>`
as test data):* a trigger kills the cow at 20 s and the deer at 21 s. Both bodies stay with no turkey beside them
(`fell and keeps its body; its replacement waits until the body is used up`). Three settlers (selected) gather the cow,
and when its 50 food are gone the turkey appears where it lay (`is removed (its body used up): the replacement is
placed now`). The deer's body, not gathered, still has none. [Full video (MP4)](media/deadReplacementAtZeroInventory-wol.mp4).

![deadReplacementAtZeroInventory in WoL, key off](media/deadReplacementAtZeroInventory-wol-control.gif)

*In WoL, key off (the same data and scene):* the turkey appears at once, beside the cow's body, while the settlers walk to it, and a second one beside the deer's body. [Full video (MP4)](media/deadReplacementAtZeroInventory-wol-control.mp4).

![deadReplacementAtZeroInventory in WoL, a coin crate](media/deadReplacementAtZeroInventory-crate-wol.gif)

*In WoL, a coin crate as the replacement (2026-11-22, WoL request #77; a scenario, player 1 Ethiopian; test data: `Cow`
with `<DeadReplacement>CrateofCoin</DeadReplacement>`; the three settlers selected):* a trigger kills the cow at 22 s and
sends the settlers to it. They eat it up (no crate yet); the crate (WoL's `CrateofCoin`, "Chests of coin") appears where
the cow lay, and the settlers take its 100 gold on their own in about 4 s (gold at the top left).
[Full video (MP4)](media/deadReplacementAtZeroInventory-crate-wol.mp4).

![deadReplacementAtZeroInventory in WoL, a coin crate, key off](media/deadReplacementAtZeroInventory-crate-wol-control.gif)

*The same scene, key off:* the crate appears at the kill, on the cow's body; the settlers eat the cow first, then take
the crate. [Full video (MP4)](media/deadReplacementAtZeroInventory-crate-wol-control.mp4).

```
deadReplacementAtZeroInventory [log]
```

- **The bug (WoL request #77):** a unit with `DoNotDieAtZeroHitpoints` and `DieAtZeroResources` (every hunt and
  herdable) is not killed at 0 HP: it becomes a body that villagers gather. The game places its `<DeadReplacement>`
  at that moment, beside the body, instead of when the body is used up and disappears. So a carcass, bones or a tree
  stump meant to stay where an animal was eaten shows up while the animal still lies there. No WoL proto has both today,
  because of this.
- **Effect:** for a proto with both flags and a `<DeadReplacement>`, nothing is placed when it falls; the replacement
  is placed when the body is used up and the game removes it, at the same place and through the same code as stock. A
  body killed by the trigger `Kill` gets it then too. Every other unit is stock: a building leaves its rubble when it
  falls, and a unit that dies at 0 HP (no `DoNotDieAtZeroHitpoints`) leaves its replacement at once. A body removed by
  the trigger `Destroy` leaves nothing, as `Destroy` does for any unit.
- **`<DeadReplacementLifespan>`, `DeadReplaceOnlyOnTimeout`, `DeadReplacementWhenDestroyed`:** unchanged; they act on
  the replacement when it is placed.
- **The replacement is a new unit of its proto:** a `CrateofCoin` placed for a cow held 100 gold, its own
  `<InitialResource>` (the cow's food does not carry over), read from memory with the key on and off. It belongs to
  Gaia in both cases, since the body is Gaia's when the game places it; the player's settlers gathered it to the end
  all the same (+100 gold), as they gather a Gaia mine. With the key it is placed when the body is gone, at the body's
  exact spot (47.0, 45.0); stock places it there at the kill, on top of the body.
- **Log:** `deadReplacementAtZeroInventory: a unit with DoNotDieAtZeroHitpoints and DieAtZeroResources leaves its
  DeadReplacement when its body is used up, not when it falls`; with `log`, each case: `unit 3 (Cow, at 47.0, 45.0)
  fell and keeps its body; its replacement waits until the body is used up: DeadReplacement Turkey (448)` and `unit 3
  (Cow, at 47.0, 45.0) is removed (its body used up): the replacement is placed now: DeadReplacement Turkey (448)`.
- **Simulation:** yes (the replacement is a unit): every player needs the same line.
- **Performance:** two proto tests when a body appears and when a unit is removed; nothing per tick. While filming, key on: 621 fps on average, one frame over 50 ms; key off: 408 fps, 13 frames over 50 ms (other games ran beside it; neither number is the key's).
- **Status:** confirmed (2026-11-21, single player, WoL, scenarios): the two videos (`units` after them: key on, one `Turkey` at 47.0, 45.0 where the cow was and none at the deer's body; key off, two, at the cow's and at the deer's body); two cows gathered one after the other, each replaced when used up; a saved game with a body waiting (saved and loaded at 21 s), gathered after the load: the turkey came when the body was used up; a `House` destroyed beside them left its `BuildingRubble2x2` from the kill handler as before (hardware breakpoints on the placement 0x506F61: the cow from the removal notice, the house from 0x4B527E). 2026-11-22: a `CrateofCoin` as the replacement of `Cow` (the two crate videos; the crate's
inventory and owner above); an AI skirmish with the key on and that data, as Persians against a German AI (`wolOtto`):
the AI went from 16 to 18 units in 2.5 minutes with 12 settlers and a Manor, no XS error (on 2026-11-21 no AI game had
been played, as the shared profile's copy was in use). Not tested: an AI that kills a cow with the data.
- **Played between two players** on 2026-12-30 (`economy-idle`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

### Buildings and training

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`liveBuildingWorkRate`](#livebuildingworkrate) | Makes `BuildingWorkRate` techs (train, research and `Maintain` speed) apply to buildings that already stand, not only to those completed after the tech, and `TrainPoints` techs to units already queued or in training. | **new** | Nothing. | confirmed (single player) |
| [`maintainWaitForPop`](#maintainwaitforpop) | When a marked building's automatic production finishes a unit while its player is at the population cap, keeps the unit and spawns it as soon as there is room. | **new** | The name of an existing type or proto (`TownCenter`, `Factory`), or that unit type on the producing buildings in `protoy.xml`. | confirmed (single player) |

#### liveBuildingWorkRate

*Techs that speed up training also reach existing buildings and queued units.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Wednesday 2026-11-04 12:48

![liveBuildingWorkRate in WoL](media/liveBuildingWorkRate-wol.gif)

*In WoL, with `liveBuildingWorkRate log` (an African civ's Town Center, selected so its queue
shows):* the TC trains 15 `AFRICANvillager`; at 30 s a test tech (`UHCBwrTest`, BuildingWorkRate x3
on `TownCenter`, appended to the bed's techtree for the test and removed after) turns on. The
standing TC works at 3.0 at once (`works at BuildingWorkRate 3.000, not its snapshot 1.000`), and
it has 12 villagers by 92 s (5 at the start).
[Full video (MP4)](media/liveBuildingWorkRate-wol.mp4).

![liveBuildingWorkRate in WoL, key off](media/liveBuildingWorkRate-wol-control.gif)

*In WoL, key off (the same scene):* the exe keeps the TC's snapshot of 1.0, so the tech changes nothing
for it: 8 villagers by 92 s, the queue still long.
[Full video (MP4)](media/liveBuildingWorkRate-wol-control.mp4).

![liveBuildingWorkRate with TrainPoints in WoL](media/liveBuildingWorkRate-trainpoints-wol.gif)

*In WoL, `TrainPoints`:* six `AFRICANvillager` are queued with their `TrainPoints` of 25, and a test tech
sets them to 6.25 at 30 s (`trains AFRICANvillager at TrainPoints 6.250, not the 25.000 it was queued
with`). The one in training finishes at once, and the others take 6.25 s each.
[Full video (MP4)](media/liveBuildingWorkRate-trainpoints-wol.mp4).

![liveBuildingWorkRate with TrainPoints in WoL, key off](media/liveBuildingWorkRate-trainpoints-wol-control.gif)

*In WoL, key off (the same scene):* the queue keeps the 25 points it took, so the tech reaches no villager
already queued: 8 units against 11 at the end. [Full video (MP4)](media/liveBuildingWorkRate-trainpoints-wol-control.mp4).

```
liveBuildingWorkRate [log]
```

- **In WoL today:** two kinds of tech change how fast units are trained, and the exe applies both late
  (WoL request #5, "workrate techs only affect units / buildings created after the tech"):
  - **`BuildingWorkRate`** (`type='Data' subtype='BuildingWorkRate'`, 15 techs in WoL). A building's
    `<BuildingWorkRate>` scales how fast it trains units, researches techs and spawns the units of its
    `Maintain` actions. The exe copies the proto's value into the building once, when the building is
    completed (for a unit with the flag `ForceBuildingData`, when it is created), and the train,
    research and `Maintain` code read that copy. The tech changes only the proto. So the buildings
    completed after the tech get the new speed, and the ones already standing keep the old one,
    although their panel shows the new value. Loading a saved game copies the value again for completed
    buildings, so the bug seems to vanish after a save and load.
  - **`TrainPoints`** (`type='Data' subtype='TrainPoints'` on the trained unit, 328 techs in WoL). Each
    queued unit (or batch) takes the unit's TrainPoints when it is queued and keeps them. A tech
    therefore misses the unit in training and every unit already in the queue, on old and new buildings
    alike; only the units queued after the tech train faster. A `Maintain` action takes them when its
    cycle starts, so the current cycle keeps the old time.
  - **Already live:** `ResearchPoints` (`type='Data' subtype='ResearchPoints'` on a tech, 85 techs in
    WoL). A research reads them on every tick, so the tech reaches every building, even a research in
    progress. WoL has no `WorkRate` / `WorkRateSpecific` effect with `action='Train'` or `'Research'`.
- **Effect:**
  - every building and `ForceBuildingData` unit trains, researches and spawns at its proto's
    current `BuildingWorkRate`;
  - a unit in training or in a queue, and the current `Maintain` cycle, take the trained unit's
    current `TrainPoints` on every tick. The progress already made is kept in points, as it is for
    research: when the points drop below it, the unit is done at once.

  So both techs apply at once to everything that exists, in both directions (a tech that is removed
  again, a trigger, any later change of the value). Units without building data already worked this way
  for `BuildingWorkRate`.
- **WoL needs:** nothing. It works with the techs WoL has:

  ```xml
  <Effect type ='Data' amount ='2.00' subtype ='BuildingWorkRate' relativity ='BasePercent'>
      <Target type ='ProtoUnit'>Stable</Target></Effect>
  <Effect type ='Data' amount ='0.75' subtype ='TrainPoints' relativity ='BasePercent'>
      <Target type ='ProtoUnit'>WOLLineInfantry</Target></Effect>
  ```

- **`YPForceTrainAtBaseTrainPoints`:** a trainer whose proto has this flag (the Confucian Academy and
  Summer Palace wonders) trains at the base proto's TrainPoints, which no tech changes; the key keeps
  that rule.
- **Not covered:** the action rates. `type='Data' subtype='WorkRate'` effects (gathering, building,
  healing, …) and `type='Data2' subtype='WorkRateSpecific'` effects are read live already (static
  reading), so they already reach existing units; this key does not change them.
- **Transformed buildings:** a building that changes proto in place (a `TransformUnit` tech) now works at
  the new proto's rate; the exe kept the old proto's copy.
- **`log`:** one line for each building whose speed this key changes, and for each trainer and
  unit type whose points it changes, the first time and again only if the values change later.
  Use it to check your data, not in a release.
- **Log:** at startup `liveBuildingWorkRate: train, research and Maintain speed follow the
  proto's current BuildingWorkRate, and queued, training and Maintain units their current
  TrainPoints (every player needs the same line)` (with `log`: `…TrainPoints, every building and unit it
  changes logged (every player needs the same line)`). In a game, `hook reached: liveBuildingWorkRate
  (0x9BFE33)` the first time any building trains, researches or spawns, `hook reached:
  liveBuildingWorkRate TrainPoints (0x9EA1FA)` the first time a unit trains, and `hook reached:
  liveBuildingWorkRate Maintain TrainPoints (0x9E27E4)` the first time a `Maintain` cycle runs.
  With `log`:
  - `liveBuildingWorkRate: unit N (Proto, player P) works at BuildingWorkRate 4.000, not its
    snapshot 1.000`;
  - `liveBuildingWorkRate: unit N (TownCenter, player 1) trains Settler at TrainPoints 6.250, not
    the 25.000 it was queued with`;
  - `liveBuildingWorkRate: unit N (BloodFactory, player 1) spawns Musketeer at 7.500 points per
    cycle, not the 30.000 its cycle started with`.
- **Limits:**
  - with `log`, a unit is logged once per unit ID (and trained type) and pair of values in a game;
    a new game starts the list again;
  - whether a building under construction can train or research was not checked. If it can, it
    now uses the proto's rate there, where the exe used 1.0. `Maintain` never runs on an unfinished
    building;
  - a queued unit that has not started yet keeps the points it was queued with until it starts
    (nothing reads them before), so the queue panel may show its old time until then.
- **Simulation:** yes. Saved games load with or without the key: the building's copy and the queued
  points are kept and saved as always (with the key, the values it last wrote).
- **Status:** confirmed in single player.
  - **In WoL (2026-11-04):** `BuildingWorkRate` x3 on `TownCenter`: the standing TC had 12 villagers by
    92 s, and 8 without the key. `TrainPoints` ×0.25 on `AFRICANvillager`: 11 units against 8.
  - **On the stock game (2026-10-29 and 30):** `Maintain`, 12 units against 3 with `BuildingWorkRate` 4
    on one player's factory, 3 and 3 without the key; `BuildingWorkRate` on train and research, a
    research in progress finishing 3.2 s after the tech; `TrainPoints` ×0.25, the unit in training
    done at the tech, the queued ones in 6.25 s, a `Maintain` cycle taking the new points at once, also
    after loading a game saved before the tech. An AI skirmish played with no XS error. A bad argument
    logged the error, and the key was not applied.
- **Played between two players** on 2026-12-30 (`buildings-blocks`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### maintainWaitForPop

*Automatically produced units wait for population room instead of being lost.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Friday 2026-11-06 11:33

![maintainWaitForPop in WoL](media/maintainWaitForPop-wol.gif)

*In WoL, with `maintainWaitForPop TownCenter log` (WoL's `Age0Ottoman` turns on the TC's
`MaintainSettlersOttoman`; the TC is selected):* the population is over its cap (11 of 10), so at
62 s the TC holds its finished settler (`holds a finished Settler (pop 1, 11 of 10 used)`). Two
settlers die at 70 s and the held one comes out at once (`releases its Settler (pop 1, 9 of 10
used)`). [Full video (MP4)](media/maintainWaitForPop-wol.mp4).

![maintainWaitForPop in WoL, key off](media/maintainWaitForPop-wol-control.gif)

*In WoL, key off (the same scene):* the cycle that ended at full population is lost; after the
two deaths at 70 s the next settler needs a whole new cycle and appears about 23 s later.
[Full video (MP4)](media/maintainWaitForPop-wol-control.mp4).

![maintainWaitForPop on a Factory in WoL](media/maintainWaitForPop-factory-wol.gif)

*In WoL, with `maintainWaitForPop Factory log` (a Factory on its Cannon tactic, 7 of 10 population):* the finished Cannon waits, and
comes out as soon as population is freed. [Full video (MP4)](media/maintainWaitForPop-factory-wol.mp4).

```
maintainWaitForPop [<UnitType>] [log]     default AbstractMaintainWaitForPop
```

- **In WoL today:** some buildings produce units on their own, through a `Maintain` action in their
  tactics file: the factory's `SpawnCannon`, the Ottoman Town Center's settlers, the dock's `SpawnBoat`,
  the native trading posts' warriors, and many more. The building fills a timer: `<rate type="X">n</rate>`
  gives the unit X and n units per cycle, and the cycle costs n × X's `TrainPoints` at the building's
  work rate. When the timer is full, the game tries to spawn the units. A unit that does not fit in the
  player's population is not created, and the game does not check whether anything was spawned:
  - a normal action starts the next cycle from zero, so after a house is built the next unit comes a
    whole cycle later;
  - a `SingleUse` action (dock boats, native warriors) ends, so its units are lost.
- **Effect:** for a building whose proto is of `<UnitType>`, a cycle that ends while the first
  unit does not fit is **held**: the timer stays full and no new cycle starts. The unit spawns on
  the first game update with room (a unit dies, a house is finished, a tech raises the cap). A
  held `SingleUse` action waits instead of ending. Any other building behaves as before.
- **"Does not fit"** is exactly the exe's test that would have refused the unit: its
  `PopulationCount` against the player's current population and cap, with `AllowOverPopCap` and
  `AlwaysAllowOverPopCap`, and with the cap set by `basePop` / `extraPop`. A unit with no
  population cost is never held. After a revolution, settlers and coureurs are tested as
  `xpColonialMilitia`, as the game spawns them.
- **Which buildings:** the marker goes on the **producing building**, not on the produced unit. An
  existing type or proto name works with no data change: `maintainWaitForPop TownCenter` (the video),
  `maintainWaitForPop Factory`, or `maintainWaitForPop Building` for every building. To choose them one
  by one, list the default `AbstractMaintainWaitForPop` on the buildings in `data\protoy.xml`.
- **Balance:** this is a gameplay change. With `TownCenter`, a housed Ottoman player gets the next free
  settler as soon as a house is up, instead of a whole cycle later. Mark only the buildings you mean.
- **Limits** (the exe's rules, kept):
  - batches (`<rate>` above 1): a cycle is held only while its **first** unit does not fit. When there
    is room for some but not all, the spawn creates what fits and drops the rest;
  - `AbstractMonk` spawns: the exe may reuse an existing unit without testing the population, so they
    are never held;
  - a cycle that spawns nothing for another reason (the build limit, no room to place the unit) still
    restarts.
- **`log`:** one line when a building starts holding a unit and one when it releases it.
- **Log:** at startup `maintainWaitForPop: buildings of unittype X keep a finished Maintain unit
  until there is population room (every player needs the same line)` (with `log`: `…room, holds and releases
  logged (every player needs the same line)`); when the data loads, `unit types: X -> <ID> …`; in a game,
  `hook reached: maintainWaitForPop (0x6AB27D)` the first time any `Maintain` cycle ends. With
  `log`: `maintainWaitForPop: unit N (TownCenter) holds a finished Settler (pop 1, 10 of 10 used)`
  and `maintainWaitForPop: unit N (TownCenter) releases its Settler (pop 1, 9 of 10 used)`.
- **Saved games:** a held cycle is saved as a full timer, with no extra data. Loaded without the key, it
  behaves as a normal cycle.
- **Simulation:** yes. It may also add a unit type, which changes the unit type count.
- **Status:** confirmed in single player, in WoL (2026-11-04) with an Ottoman Town Center (`Age0Ottoman`
  gives it `MaintainSettlersOttoman`): it held its finished settler and released it right after two
  settlers died; without the key, the next settler came about 23 s later. A real Factory (2026-11-06): a Cannon held at 7 of 10 came at 154.8 s, right
after room at 150 s; key off, at 245.9 s, a whole cycle later. Batches and
  `SingleUse` spawns were not tested.
- **Played between two players** on 2026-12-30 (`buildings-train`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

### Techs and transforms

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`techPrereqRecheck`](#techprereqrecheck) | Re-checks techs whose prerequisites count units (`<TypeCount>`) when units are created or die, not only at the player's next house, age-up or tech change. | **new** | Nothing: WoL has 12 `<TypeCount>` prerequisites in 9 techs. | confirmed (single player) |
| [`transformUpdatesLOS`](#transformupdateslos) | A unit transformed in place (a `TransformUnit` tech effect, a revolution) takes the line of sight of its new proto. | **new** | Nothing. | confirmed (single player) |
| [`transformInventory`](#transforminventory) | A unit transformed in place (a `TransformUnit` tech effect, a revolution) takes its new proto's `InitialResource` when the two protos hold different resource types. | **new** | Nothing; with a new marker, that type on the target protos. | confirmed (single player) |

#### techPrereqRecheck

*Techs that depend on unit counts unlock or lock as soon as the count changes.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Wednesday 2026-11-04 12:48

![techPrereqRecheck in WoL](media/techPrereqRecheck-wol.gif)

*In WoL, with `techPrereqRecheck log` (Ethiopians: the Explorer is Menelik II, selected so his HP
shows in the panel):* a trigger creates a Dock at 24 s. A test tech (`UHCTypeCountDock`: no research
time, prerequisite one living Dock, Explorer hit points x0.5; appended to the bed's techtree and
removed after) is the same pattern as WoL's `WOLEnableInfanteDeMarina`. It activates in the same
update (`prerequisites now met ... game time 24002 ms`): 400/400 becomes 200/200.
[Full video (MP4)](media/techPrereqRecheck-wol.mp4).

![techPrereqRecheck in WoL, key off](media/techPrereqRecheck-wol-control.gif)

*In WoL, key off (the same scene):* the Dock stands but nothing re-checks the tech, so the Explorer
keeps 400 HP (the exe waits for a tech change or a house).
[Full video (MP4)](media/techPrereqRecheck-wol-control.mp4).

```
techPrereqRecheck [N] [full] [log]       N: check each player every N world updates (default 1)
```

- **In WoL today:** the game evaluates a tech's `<Prereqs>` only when the player's tech tree is marked for a re-check: when one of the player's techs changes status (researched, activated,
  made obtainable, a shipment), at an age-up, at a home city level-up, and when the player's
  population cap changes (a house is built or destroyed). Creating or killing any other unit never
  does. A `<TypeCount>` prerequisite counts the player's units, so it is noticed late: a tech with
  `<TypeCount unit='Dock' count='1' state='noneState aliveState' operator='gte'/>`, the pattern of
  WoL's `WOLEnableInfanteDeMarina`, waits for the player's next house after the first dock is built. WoL
  has 12 `<TypeCount>` prerequisites in 9 techs.
- **Effect:** on every world update (or every N), for each tech with a `<TypeCount>` prerequisite, the
  DLL evaluates the tech's prerequisites for each player exactly as the exe's re-check does, and
  compares the result with the one the game cached. On a difference it starts the exe's re-check at
  once, the same as after a house:
  - a tech with no research time (`<ResearchPoints>0</ResearchPoints>`) whose prerequisites are now
    met activates;
  - a `Volatile` tech activates or deactivates;
  - the AI's tech list and the UI are updated.

  Techs without `<TypeCount>` are not checked by the DLL, but the re-check it starts re-evaluates them
  too.
- **`N`:** each player is checked every N world updates, offset by its player number so the
  players' checks are spread out. A larger N costs less and reacts later.
- **`full`:** for measurements only. It starts the exe's re-check of every tech for each player every N
  updates, whether anything changed or not. That re-check walks every tech, and WoL has 10,552, so use a
  large N (e.g. 60).
- **Writing `<TypeCount>`** (from the exe's XML handler, static reading):
  - all four attributes are required: `unit`, `count`, `operator`, `state`. Without one, the game
    drops the prerequisite with an error;
  - `state` is a list of words. It starts as "any state"; `noneState` clears it, then
    `aliveState`, `deadState` and `buildingState` add those states. A lone `state='aliveState'`
    still means any state: write `state='noneState aliveState'`;
  - `operator` is read as substrings `lt`, `e` and `gt`, so `gte` means "greater or equal";
  - `count` is read as an integer.

  ```xml
  <Tech name ='WOLEnableInfanteDeMarina' type ='Normal'>
      <DBID>…</DBID>
      <ResearchPoints>0.0000</ResearchPoints>
      <Status>OBTAINABLE</Status>
      <Flag>Shadow</Flag>
      <Prereqs>
          <TypeCount unit ='Dock' count ='1' state ='noneState aliveState' operator ='gte'></TypeCount></Prereqs>
      <Effects>…</Effects>
  </Tech>
  ```
- **`log`:** one line per re-check started, and a summary per game minute (checks, evaluations,
  re-checks started, time spent in the checks). Use it to check your data or measure the cost,
  not in a release.
- **Log:**
  - at startup, `techPrereqRecheck: techs with TypeCount prerequisites are re-checked every N
    world update(s); a change starts the stock re-check (every player needs the same line)` (with `log`,
    `…; every re-check and a summary every game minute are logged (every player needs the same line)`; with
    `full`, `techPrereqRecheck: full: the stock re-check of every tech runs every N world
    update(s) for each player (every player needs the same line)`);
  - in a game, `hook reached: techPrereqRecheck (0x491A18)`;
  - once per data load, `techPrereqRecheck: K tech(s) of T have TypeCount prerequisites (P in
    all)` and one `techPrereqRecheck:   tech <ID> (<Name>), n TypeCount prerequisite(s)` line per
    tech, up to 100. With none: `…; nothing to re-check`;
  - the first re-check is always logged: `techPrereqRecheck: player P, tech <ID> (<Name>):
    prerequisites now met; stock re-check at step S, game time T ms (add log to see every
    re-check)` (or `no longer met`). With `log`, every re-check is, and every game minute
    `techPrereqRecheck: game minute M: … check(s), … evaluation(s), … re-check(s) started, … full
    pass(es) requested, … us in checks`;
  - a bad argument: `techPrereqRecheck: unexpected argument X (expected: [N] [full] [log], N a whole
    number of world updates from 1 to 1000000); feature not applied`.
- **Limits:**
  - the counts are the ones the player's knowledge base keeps, the counts XS `kbUnitCount` reads;
  - only `<TypeCount>` prerequisites are watched; `<Culture>` and `<Civilization>` prerequisites
    after a civilization change are not;
  - a tech that is not relevant to the player yet (unobtainable and not named by its civ's techs)
    has no status entry. Nothing evaluates it until a status change creates one.
- **Simulation:** yes: techs activate earlier. Every player needs the same setting, N included. The check reads only game state and the world's step count.
- **Status:** confirmed in single player. In WoL (2026-11-04), a test tech with one living Dock as its
  prerequisite activated in the same update as the Dock (24 s); without the key it never did in that
  scene. On the stock game (2026-10-29), with two test techs, a unit's creation and a unit's death each
  activated theirs at once, for about 4 ms per game minute. The cost with WoL's 9 techs was not
  measured.
- **Played between two players** on 2026-12-30 (`techs-effects`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### transformUpdatesLOS

*A transformed unit gets the line of sight of its new form.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Wednesday 2026-11-04 12:48

![transformUpdatesLOS in WoL](media/transformUpdatesLOS-wol.gif)

*In WoL, with `transformUpdatesLOS log` (Romanians, the units selected):* WoL's
`ShiftingCalarasToVanator` turns four Calarashi (LOS 15) into Vanatori (LOS 22) at 26 s; they take
LOS 22 at once (`LOS 15 -> 22`, the panel and the lit area grow).
[Full video (MP4)](media/transformUpdatesLOS-wol.mp4).

![transformUpdatesLOS in WoL, key off](media/transformUpdatesLOS-wol-control.gif)

*In WoL, key off (the same scene):* the Vanatori keep the Calarashi's LOS 15 (the panel shows 15)
and the lit area does not change. Some WoL cards work around the bug in their data:
`WOLHCItaliaIrredenta` (Pikeman 12 to WOLAlpino 28) also assigns LOS 28 to the Alpino, so it is
right with or without the key; 45 of WoL's transforms have no such line.
[Full video (MP4)](media/transformUpdatesLOS-wol-control.mp4).

```
transformUpdatesLOS [log]
```

- **In WoL today:** each unit has its own line of sight. The game copies it from the proto's `<LOS>` when
  the unit is created, when a building is finished, and when a tech changes that proto's LOS. A tech
  effect `<Effect type ='TransformUnit' fromprotoid ='A' toprotoid ='B'>` and a revolution change living
  units into another proto in place: the unit keeps its ID, HP ratio and orders, but also keeps A's LOS.
  So `ShiftingCalarasToVanator` leaves the Vanatori at the Calarashi's LOS 15 instead of 22, and a
  revolution leaves its Settlers at 14 instead of the `xpColonialMilitia`'s 18. The old LOS stays until
  something resets it, for example a later tech that changes B's LOS, so the bug looks random. Some
  cards work around it in their data (see the video); 45 of WoL's transforms do not.
- **Effect:** the transformed unit takes the LOS of its player's copy of B, so LOS techs that
  player already has for B count. The fog of war around it and everything else that reads its LOS
  use the new value from the moment it changes.
- **Units that keep their own LOS:** a unit whose LOS is not its old proto's at the moment of the
  transform keeps it. The exe gives some units a LOS of their own on purpose: a foundation under
  construction and a knocked-out hero (6). One case is kept by mistake: a unit converted from another
  player keeps the LOS of its former owner's copy of the proto (the exe does not update it on
  conversion), so if the two players' LOS techs for that proto differ, a later transform leaves
  that unit's LOS alone too. With `log` these units show up as `keeps its own LOS`.
- **Not affected (already right):** transforms that replace the unit with a new unit,
  such as walls into gates, and the trigger effect "Change Unit Type" (`trUnitChangeProtoUnit`),
  which takes another path: in game the unit kept its ID and already had the new proto's LOS.
- **WoL needs:** nothing. The key covers every in-place transform; there is no per-unit marker.
- **`log`:** one line per unit transformed in place. A tech that transforms many units writes one
  line for each.
- **Log:** at startup `transformUpdatesLOS: units transformed in place (TransformUnit, revolution)
  take their new proto's LOS (every player needs the same line)` (with `log`: `…LOS, every transform logged
  (every player needs the same line)`); in a game, `hook reached: transformUpdatesLOS (0x9C763F)` the first
  time a unit is transformed in place. With `log`: `transformUpdatesLOS: unit N (Calarashi ->
  Vanator) LOS 15 -> 22`, or `transformUpdatesLOS: unit N (A -> B) keeps its own LOS 6 (its
  proto's is 18)`.
- **Simulation:** yes: line of sight decides what a player sees and what units can target.
- **Status:** confirmed in single player, in WoL (2026-11-04): four Calarashi turned into Vanatori by
  `ShiftingCalarasToVanator` got LOS 22; without the key they kept 15. "Change Unit Type" never reached
  the hook and was already right. Revolutions were not tested.
- **Played between two players** on 2026-12-30 (`techs-transforms`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### transformInventory

*A transformed unit gets the resources of its new form.*

**Added:** Thursday 2026-10-29 10:35 · **Filmed in WoL:** Friday 2026-11-06 13:55

![transformInventory in WoL](media/transformInventory-wol.gif)

*In WoL, with `transformInventory log` (Ethiopians, the units selected so the panel shows the
crate):* WoL's card `HCCardDogTaxWar` turns two `PetWolf` into `CrateofCoin` at 24 s. Each crate
gets the coin crate's inventory (`inventory created: none -> {0: 100}`), and the panel shows
`Coin: 100.0`. [Full video (MP4)](media/transformInventory-wol.mp4).

![transformInventory in WoL, key off](media/transformInventory-wol-control.gif)

*In WoL, key off (the same scene):* the crates have no inventory: the panel shows no coin line, and
they can never be gathered. [Full video (MP4)](media/transformInventory-wol-control.mp4).

```
transformInventory [all] [scale] [<UnitType>] [log]
```

- **In WoL today:** a unit that holds resources (a crate, a herdable, a mine, a tree) has its own resource
  inventory. The game fills it from the proto's `<InitialResource>` when the unit is created, and
  gatherers take from that inventory, not from the proto. A tech effect `<Effect type ='TransformUnit'
  fromprotoid ='A' toprotoid ='B'>` and a revolution change living units into another proto in place, but
  never touch the inventory: the unit keeps A's resource types and amounts, or has none at all. WoL has
  64 such effects (static scan of its techtree):
  - `CrateofCoin` → `CrateofXP` (`WOLNatAssyrianTWO`): the "XP crate" still holds 100 gold;
  - `MerinoRam` → `Cow` (`WOLHCBlueBreed`): the cow holds the ram's gold;
  - a pet or a priest → a crate (`HCCardDogTaxWar`, `WOLHCOrganizedSecularism`): the crate has no
    inventory, so it can never be gathered and never empties;
  - a later conversion or capture of such a unit makes it worse: the owner change rescales each resource
    by the proto's `InitialResource` and zeroes every type the proto does not list. A gold-holding XP
    crate that changes owner ends up with nothing.
- **Effect:** when the old and new protos list different resource types in `<InitialResource>`,
  the unit gets the new proto's `InitialResource` (its player's copy, so that player's
  `InventoryAmount` techs count), as if it had just been created. A unit that had no inventory
  gets one. A unit whose two protos list the same types keeps its inventory: a fattened goat turned into a
  cow keeps its food.
- **`all`:** also rebuilds units whose protos list the same types (a `ypGoatFat` with 300 food
  turned into a `Cow` gets the cow's 50), and removes the inventory of a unit whose new proto has
  no resources at all (as the trigger "Change Unit Type" does). Without `all`, such a unit keeps its old
  inventory.
- **`scale`:** the new amounts are scaled by the fraction of the old `InitialResource` the unit
  still held: a coin crate half gathered becomes half an XP crate. A unit that held more than its
  old `InitialResource` (fattened) gets the full new amounts.
- **`<UnitType>`:** only transforms into protos of that type are changed. A new name is registered as a
  marker unit type (like `healNonIdle`'s); an existing type or a proto name works too
  (`transformInventory AbstractResourceCrate`). Without a type, every in-place transform is covered.
- **WoL needs:** nothing, unless you use a marker. The key covers every `TransformUnit` effect and
  revolution. The trigger effect "Change Unit Type" and `uiTransformSelectedUnit` (the `*Maturing` units)
  already give the new proto's resources and are not changed.
- **Gatherers:** a unit already gathering a target whose resource type changes keeps gathering the old
  type; that amount is now 0, so it stops at its next gather tick and must be re-tasked. Without the key
  it would keep collecting the old resource.
- **`log`:** one line per unit transformed in place that holds or receives resources. A tech that
  transforms many units writes one line for each.
- **Log:** at startup `transformInventory: units transformed in place (TransformUnit, revolution)
  take their new proto's InitialResource when the resource types differ (every
  player needs the same line)`. With a type the line reads `…(TransformUnit, revolution) into protos of unittype
  X take…`; with `all`, `…InitialResource always, and lose their inventory when it has none…`;
  `scale` adds `, scaled by the fraction left`, and `log` `, every transform logged`. With a type,
  when the data loads, `unit types: X -> <ID> …`. In a game, `hook reached: transformInventory
  (0x9C7625)` the first time any unit is transformed in place. With `log`:
  - `transformInventory: unit N (Sheep -> CrateofCoin) inventory rebuilt: {2: 53.6} -> {0: 100}`;
  - `transformInventory: unit N (PetWolf -> CrateofCoin) inventory created: none -> {0: 100}`;
  - `transformInventory: unit N (ypGoatFat -> Cow) keeps its inventory {2: 300} (same resource
    types)`;
  - `transformInventory: unit N (ypCrateofCoin1 -> Settler) keeps its inventory {0: 100} (the new
    proto has no resources; "all" frees it)`;
  - with `all`: `transformInventory: unit N (A -> B) inventory freed: {0: 100} -> none`;
  - with `scale`: `… inventory rebuilt: {1: 80} -> {2: 80} (scaled by 0.8)`;
  - `transformInventory: unit N (A -> B) got no inventory (pool exhausted)`, if the engine's
    inventory pool is empty (not seen).

  The numbers before the colons are resource IDs in the order the exe registers the resource names
  (0x5381E0): Gold 0, Wood 1, Food 2, Fame 3, SkillPoints 4, XP 5, Ships 6, Trade 7. That these are
  also the inventory's indices was checked in game for Food: a crate logged `{2: 100}` showed
  100 food in the game's panel. For the other resources it is an inference.
- **Simulation:** yes. Inventories decide what and how much gatherers collect, what the AI sees,
  and when a `DieAtZeroResources` unit dies. Every player needs the same DLL and the same line;
  `scale` divides two game values in the DLL, so every player also needs the same build.
- **Limits:** units that a saved game already holds with a mismatched inventory are not fixed when
  it loads; only their next transform fixes them. Callers of the in-place transform other than
  `TransformUnit` and the revolution (construction objects and a few internal ones) are covered
  too; WoL's data was not surveyed for them.
- **Status:** confirmed in single player. In WoL (2026-11-04), `HCCardDogTaxWar` turned two `PetWolf` into
  `CrateofCoin` with 100 coin each; without the key the crates had no inventory. On the stock game
  (2026-10-29), a test tech covered a change of resource type, a unit with no inventory, a unit with the
  same types (kept) and a new proto with no resources (kept without `all`). `all`, `scale`, a marker,
  revolutions and a conversion after a transform were not tested.
- **By effect:** `inventory='keep'`, `'rebuild'` or `'scale'` on a `TransformUnit` effect decides over the cfg: keep is stock, rebuild is
  `all`, scale is `all scale`. A transform with no effect, a turn back or a revolution, follows the cfg.
  ![transformInventory by effect in WoL](media/transformInventory-effect-wol.gif) ![transformInventory by effect in WoL, control with keep](media/transformInventory-effect-wol-control.gif)
  [Video](media/transformInventory-effect-wol.mp4), [control with keep](media/transformInventory-effect-wol-control.mp4).
- **Played between two players** on 2026-12-30 (`techs-transforms`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

### Interface

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`noCorpseDopples`](#nocorpsedopples) | A dead unit of a marked type (a hunt's carcass) disappears into the fog of war: no frozen copy, and the carcass itself is not drawn under the fog. Live units are still remembered. | **new** | Nothing: `noCorpseDopples Huntable` covers every hunt, `Doppled` or `VisibleUnderFog*`. | confirmed (single player) |
| [`steadyHitpointBars`](#steadyhitpointbars) | The floating HP bars stay at one height over each unit instead of jumping when it attacks, gallops or idles. | **new** | Nothing. | confirmed (single player, UI) |
| [`multiplierDecimals`](#multiplierdecimals) | The attack rows' bonus multipliers show two decimals, as the data has them: `1.25x` instead of a rounded `1.3x`, in both panels and their tooltips. | **new** (WoL's DLL writes the same digit) | Nothing. | confirmed (single player, UI) |
| [`politicianPlacesFix`](#politicianplacesfix) | The age-up dialog shows only as many politicians as its layout has places, instead of crashing on a fifth politician with WoL's four-place dialog. | **new** | Nothing; a fifth place in `uipoliticianEuropeandlg.xml` shows five. | confirmed (single player, UI) |
| [`matchPortraitFix`](#matchportraitfix) | In the chat of a match, a player's line shows the portrait of their civ instead of the Chinese monk. | **new** | Nothing: the portrait is the civ's `<smallportraittexture>`. | confirmed (single player, UI) |

#### noCorpseDopples

*Dead units, such as hunted animals, don't stay as ghosts in the fog of war.*

**Added:** Thursday 2026-10-29 06:39 · **Filmed in WoL:** Friday 2026-11-06 14:28

![noCorpseDopples in WoL](media/noCorpseDopples-wol.gif)

*In WoL, with `noCorpseDopples Deer log` (WoL's own data: its Deer and Bison are `Doppled`):* three
Rangers watch two herds; at 18 s three deer and three bison are killed, and at 26 s the Rangers walk
away, so the spot falls into the fog. The dead deer leave no copy (`left player 1's view dead; no
dopple`); the dead bison, not named by the rule, stay in the fog as frozen carcasses.
[Full video (MP4)](media/noCorpseDopples-wol.mp4). Filmed on 2026-11-06, before the key also hid the
carcass itself under the fog; on that data (`Doppled` hunts) the result is the same today.

![noCorpseDopples in WoL, key off](media/noCorpseDopples-wol-control.gif)

*In WoL, key off (the same scene):* every carcass stays in the fog in its death pose, deer and
bison alike. [Full video (MP4)](media/noCorpseDopples-wol-control.mp4).

```
noCorpseDopples [<UnitType>] [expire=<seconds>] [keepFog] [log]      default AbstractNoCorpseDopple
```

- **In WoL today:** a *dopple* is the copy of a unit that a player keeps seeing in the fog of war after the
  unit left his view. Only protos with `<Flag>Doppled</Flag>` get one: 1,076 in WoL, buildings, mines,
  trees and, in 2026-11, most of its hunts, so that a herd stays where it was last seen (WoL's hunts
  are back on `VisibleUnderFogOnlyAfterSeen` since 2026-12-08, its boars also `Doppled`). The game makes it when the
  unit leaves the player's view, for him and for the players who share his vision, and removes it only
  when the player sees the unit or the spot again. It never asks whether the unit is alive. So a carcass
  that still holds food when it leaves a player's view stays in his fog in its death pose, long after
  it was eaten or abandoned, until he looks at the spot again.
- **Effect:** a unit whose proto is of `<UnitType>` and that is not alive (0 hitpoints, killed)
  gets no dopple when it leaves a player's view, for any player: it simply disappears into the
  fog. A live unit of that type is still doppled. A carcass that is fully gathered was never
  doppled: the game takes it out of the world before it decays.
- **The carcass under the fog** (since 2026-12-08, on unless `keepFog`): a proto with
  `VisibleUnderFogOnlyAfterSeen` (most hunts), `VisibleUnderFog` or `VisibleUnderFogIfGaia` stays drawn
  under the fog itself, not as a copy: once a player has seen it, the game keeps it in his fog, alive or
  dead. For a dead unit of `<UnitType>` the key ignores those three flags (and `DoppleOnlyWhenDead`): the
  carcass is drawn only while a player actually sees it, and disappears into the fog when he looks away.
  A live one keeps the flags, so a herd seen once stays visible under the fog. `keepFog` turns this part
  off (the dopple skip only, the behaviour before 2026-12-08).
- **WoL needs:** nothing: `noCorpseDopples Huntable` covers every hunt (`Huntable` is a built-in type). A
  proto name works too (`noCorpseDopples Deer`). With the default marker, or any new name, add it to the
  protos in `data\protoy.xml`.
- **Do not mark livestock** or other `DoppleOnlyWhenDead` protos: that flag exists to leave a
  corpse dopple, and the key removes it.
- **Do not mark buildings** or other units that should stay drawn as ruins: a dead unit of the type is
  no longer kept under the fog by its `VisibleUnderFog*` flags.
- **`log`:** one line per dopple it skips, up to 1000 lines per session.
- **Log:** at startup `noCorpseDopples: dead units of unittype X leave no dopple in the fog of war
  (every player needs the same line)` (with `log`: `…of war, every skipped dopple logged (every
  player needs the same line)`); when the data loads, `unit types: X -> <ID> …` (`already defined` for `Huntable`
  or a proto name); in a game, `hook reached: noCorpseDopples (0x49534D)` the first time any
  doppled unit (a building, a tree, …) leaves a player's view, and `hook reached: noCorpseDopples fog
  flags (0x486B51)` at the first visibility update. Without `keepFog` the startup line reads `…leave no
  dopple and are not drawn in the fog of war…`. With `log`: `noCorpseDopples: unit N
  (Deer, hp 0.0) left player 1's view dead; no dopple`, and once per proto `noCorpseDopples: a dead Deer is
  not kept under the fog (first one; the next ones are not logged)`.
- **Limits:**
  - the dopple of a **live** animal that is then killed and eaten out of the player's sight still
    shows the live animal until he looks at the spot again. Removing dopples when a unit leaves
    the world would fix that; it is not implemented;
  - a saved game made without the key keeps the corpse dopples it already had;
  - `MutateDopples` protos (none in WoL's data) refresh their dopples through another path
    that the key does not cover.
- **Simulation:** probably not, but unverified. Dopples and the units' visibility masks belong to the
  game state, which every machine keeps the same way; the key only reads that state (unit types,
  hitpoints). The masks also answer what a player can see (AI queries, targets), so a carcass out of
  sight is now unseen there too. Give every player the same setting. With a new marker it also adds a
  unit type.
- **Status:** confirmed in single player, in WoL (2026-11-04), with `noCorpseDopples Deer log` on WoL's own
  data: the dead deer left no copy, and the dead bison, not named, stayed in the fog. Without the key,
  all of them stayed.
- **Tested in WoL (2026-12-08, the carcass under the fog):** WoL's data with `noCorpseDopples Huntable log`
  (Deer: `VisibleUnderFogOnlyAfterSeen`; Boar: `VisibleUnderFogIfGaia`, `VisibleUnderFogOnlyAfterSeen` and
  `Doppled`). A Musketeer watches two Deer and two Boar; one of each is killed, then he walks away and,
  after 45 s, comes back. Out of sight, the dead Deer and Boar lost player 1's "in view" bit
  (`[[unit+B4h]+ACh]` 3 → 1) while the live ones kept it, and the dead Boar got no dopple; back in view,
  both carcasses were drawn again. With `keepFog`, both carcasses stayed in the fog. Pictures from the
  game's own `screenshot()` (no video: this machine has no ffmpeg and the window does not capture).
  Not tested: a saved game, beside WoL's old DLL.

![noCorpseDopples: the carcasses under the fog, key on](media/noCorpseDopples-fog-wol.jpg)

*In WoL, with `noCorpseDopples Huntable log`, the Musketeer away:* only the live Boar (top) and the live
Deer stay drawn under the fog; the dead Deer and Boar, lower left, are gone.

![noCorpseDopples: the carcasses under the fog, keepFog](media/noCorpseDopples-fog-wol-control.jpg)

*The same scene with `keepFog` (the key before 2026-12-08):* the dead Deer and Boar, lower left, stay in
the fog in their death pose.

![noCorpseDopples: back in view](media/noCorpseDopples-fog-wol-back.jpg)

*Key on, the Musketeer back:* the carcasses are drawn again while he sees them.

![noCorpseDopples expire in WoL](media/noCorpseDopples-expire-wol.gif)

*In WoL, with `noCorpseDopples Huntable expire=20 log`:* the dopples made at 8.1 s end at 28.1 s, and the fog is empty.
[Full video (MP4)](media/noCorpseDopples-expire-wol.mp4).

![noCorpseDopples without expire in WoL](media/noCorpseDopples-expire-wol-control.gif)

*In WoL, without `expire=`:* the Deer were killed at 34 s out of sight, and their dopples stay.
[Full video (MP4)](media/noCorpseDopples-expire-wol-control.mp4).

- **`expire=<seconds>`:** every dopple of a marked proto ends that long after it was made, live or dead, so its going says nothing about
  the unit. Changes the simulation: every player needs the same line.
- **Tested in WoL (2026-11-06, expire):** with `expire=20`, dopples made at 8.2 s ended at 28.2 s; saved at 38 s with `expire=45`, they kept
  their time and ended at 53.2 s. Not tested: beside WoL's DLL.
- **Played between two players** on 2026-12-30 (`combat-b-leftovers`): the same match in step on both, with the roles changed too ([all results](multiplayer-tests.md)).

#### steadyHitpointBars

*The health bars over units stay still instead of jumping up and down while the units fight or move.*

**Added:** Monday 2026-11-09 08:13 · **Filmed in WoL:** Friday 2026-11-20 15:39

![steadyHitpointBars in WoL](media/steadyHitpointBars-wol.gif)

*Filmed on 2026-11-20, before the rank marks got their darker border and WoL's `veterancyBonus notext`; the bars are the same today.* *In WoL, with `steadyHitpointBars log` (Ethiopians, 3 `Hussar` and 3 `Pikeman` against 16 `Settler` and 3 `Crossbowman`,
the ranks of `veterancyBonus` on, the selected units' bars shown):* the Hussars charge, fight and stand; each bar keeps
one height over its rider, and the rank marks stay just above it. [Full video (MP4)](media/steadyHitpointBars-wol.mp4).

![steadyHitpointBars in WoL, key off](media/steadyHitpointBars-wol-control.gif)

*In WoL, key off (the same scene):* a Hussar's bar drops by about 9 px when it swings or gallops and comes back when it
stands, also under a steady rank mark. [Full video (MP4)](media/steadyHitpointBars-wol-control.mp4).

```
steadyHitpointBars [UnitType ...] [log]
```

- **In WoL today:** a unit's floating HP bar sits on the `HITPOINTBAR` tag of its current animation. The tags of an
  animation are in its tag file, `<animation>.gr2.precomp` (see "Fix in the data" below). A Hussar's walk, gallop and
  attacks have the tag, 4.08 to 4.15 m up, and so do two of its eight idles; the other six (`horse_idle_a` to `_g`, 90
  of the 140 weight of its `Idle`), its `Bored`, `Cheer` and `Raze_idle` have none, and then the game puts the bar at a
  height from the data instead, lower. So the bar jumps between the two each time the unit changes animation, every
  couple of seconds even when it stands. The `veterancyBonus` rank marks, which hang at a fixed height, make it plain to
  see. These horse idles are the base game's own, so TAD's cavalry has the same jump (from the data; not filmed in TAD).
- **Effect:** each unit's bar keeps the height of its tag: the highest the tag reached over the last 3 to 6 seconds of
  animations that have it, and the middle of its sideways and forward sway. While the animation has no tag, the bar
  stays there. It moves towards a new height by at most 1.5 m a second, so a change of stance never jumps.
- **Which units:** every unit with a floating bar, or with types listed (unit types or proto names, up to 8), only the
  units of those types.
- **Buildings and ships:** a model whose tag does not move keeps its bar exactly where it was (a Caravel's tag is still
  at 9.86 m); a building without the tag, such as WoL's Barracks, keeps the stock place. A unit whose tag was never seen
  keeps the stock bar.
- **With `overhealHitpointBars segment`:** the orange segment is drawn at the bar's place, so it follows it.
- **With `veterancyBonus`:** the rank marks do not follow the tag at all (they hang on the unit, at a height per kind of
  unit); with the key, the bar stays at its idle height, where the marks were set to sit above it.
- **Multiplayer:** display only. Every player can have it or not, with other types.
- **Log:** `steadyHitpointBars: floating HP bars hold their position (every unit) (display only)`, and with `log`, once
  per proto: `steadyHitpointBars: unit 0 (Hussar): the bar holds at height 4.15 in model space; over 3 s the tag went
  from 4.07 to 4.15 (...), and 1244 of 4269 frames had no tag`.
- **Performance:** measured with `perfprobe.py`, 60 s each, the fight above: 1349 fps, 0.64 ms of render a frame and
  83 % of the main thread with the key; 1275 fps, 0.68 ms and 86 % without; no frame over 50 ms in either.
- **Tested in WoL (2026-11-09):** measured on the masters frame by frame: without the key, 7 of the 26 bars seen standing
  for 4 s or more moved by 6 to 28 px (a Hussar's: 9 px, back and forth); with it, none moved by more than 1 px once
  tracking errors were checked (2 px across 22 s of torch attacks on a Barracks, 1 px across 24 s of melee). Also a
  Hussar charge, Settlers, a Caravel and a Fluyt, a Barracks, a saved game loaded, and a 100 s skirmish against a
  European AI with no XS error. Not tested: an orange segment on screen (no Hussar was above its 100 % in this data),
  types listed in the key, beside WoL's DLL.

**Fix in the data (2026-11-13).** The key stays the runtime fix, for every player and for what the data fix cannot
reach. The bug itself is in the art: the animations without the tag can get it, and then the bars hold with the key off.

![steadyHitpointBars fixed in the data, key off](media/steadyHitpointBars-datafix-wol.gif)

*In WoL, key off, with the tag files of the three units fixed (scenario player 1, the Ethiopians in this bed: 3 `Hussar`,
4 `InfantryVoivod` and an `Explorer` against 8 `WOLLandwehr`, the selected units' bars shown):* the Hussars stand, then
charge and fight; each Hussar's bar keeps one height over its rider through the idles, the charge and the melee.
[Full video (MP4)](media/steadyHitpointBars-datafix-wol.mp4).

![steadyHitpointBars, the data as WoL ships it, key off](media/steadyHitpointBars-datafix-wol-control.gif)

*In WoL, key off, the data as it ships (the same scene):* while the Hussars stand, their bars drop by 12 to 14 px and come
back each time the horse picks another idle, about every 2 s. [Full video (MP4)](media/steadyHitpointBars-datafix-wol-control.mp4).

- **Where the tag is:** not in the anim XML (its `<tag type="Attack">` lines are timed events). Each Granny animation
  `x.gr2` has a tag file `x.gr2.precomp` beside it, the positions of a few named bones (`MASTER`, `HEAD`, `NECK`,
  `PELVIS`, `ATTACHPOINT`, `HITPOINTBAR`) sampled over the animation. REA: FUN_0059DDCE reads the file's "MS" block into
  the animation's tag table, the one 0x45F072 searches (names at `+8`, 12-byte position tracks at `+34h`, duration at
  `+58h`; how-it-works, steadyHitpointBars); `rea/evidence/hitpointbar-precomp-20261113.json`, `ev_b5108f5e…`. The format
  and the reader are in aoe3-blender-tools: `aoe3game/precomp.py` and `docs/game-formats.md`, "Animation tags".
- **The tool:** `tools/fix_hitpointbar_tags.py` of aoe3-blender-tools. For each unit's anim file it finds the
  animations of the unit's own model (not attachments, not `Death*`) whose tag file lacks `HITPOINTBAR`, and adds a
  constant one at the median height of the unit's `Idle` animations that have it; nothing else of the file changes, and
  the anim file is not touched. A tag file inside a `.bar` comes out as a loose file at the same art path, which the game
  reads instead of the archive's (seen in this test).

  ```
  python -I tools/fix_hitpointbar_tags.py --proto <WoL>\data\protoy.xml --art <WoL>\art --dry-run
  python -I tools/fix_hitpointbar_tags.py --proto <WoL>\data\protoy.xml --art <WoL>\art --units Hussar,Explorer --out <folder>
  ```

  Without `--out` it writes into the art folder and keeps a loose file it replaces as `.orig`. The fixed files for these
  three units are 14 tag files, 2 to 49 KB each.
- **Scan of WoL (dry run, 2026-11-13, every proto of `protoy.xml`):** 2,443 anim files; 668 have the tag in every
  animation, 1,242 in none (their bar never moves), and **533 lack it in some**: 243 tag files to fix, 214 that the tool
  fixes and 29 it refuses (16 animations shared by units that want two heights, as many on each side, such as the
  `sowarCamel_*` files; 12 tag files with no tracks; 1 sampled on several models). Another 390 uses of animations have
  no tag file at all (367 of a loose `.gr2` of WoL, 23 of a missing one): their tags must come from the `.gr2` itself,
  which the tool does not edit (not traced). Examples: `Hussar`, `Dragoon`, `Cuirassier`, `Cossack`, `Uhlan`, `Ruyter`,
  `Lancer` and the other horse riders (6 horse idles and `Bored`, `Cheer`, `Raze_idle`, height 4.15); `Settler` (107
  animation files, gathering and others); `Pikeman`, `Halberdier` (the stance animations); `Explorer` (`Idle`, `Walk`,
  `RangedAttack`, `Reload`, 2.97); `Priest`, `Surgeon`, `Imam` (`Idle`, `Walk`, `Heal`); `CoveredWagon` (`Idle`, `Walk`,
  5.48). An animation that units of different heights share gets the height of most of them (33 such), so a unit in
  the minority still sees a step there, as it does today.
- **Tested in WoL (2026-11-13, `C:\AoE3-UHC-WoLReal4`, key off):** the 14 fixed tag files of `Hussar`, `Explorer` and
  `InfantryVoivod` as loose files, against the same scene without them, measured on the masters frame by frame
  (bars found as blue strips, a jump = a bar that moves 4 px or more in one frame while its x holds): with the shipped
  data, 10 jumps of 12 to 14 px in the first 10 s, while the Hussars stand (their idles changing); with the fixed files,
  none while they stand, and in the fight only bars of units on the move. The files were removed after the test.
  Not tested: the whole scan's 214 files at once, TAD's own cavalry, a unit whose animations have no tag file.
- **Played between two players** on 2026-12-30 (`interface-world`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### multiplierDecimals

*The attack multipliers show the data's value, such as "1.25x" against line units, instead of the rounded "1.3x".*

**Added:** Thursday 2026-11-19 13:57 · **Filmed in WoL:** Thursday 2026-11-19 15:22

![multiplierDecimals and attackTypeIcons in WoL](media/multiplierDecimals-wol.gif)

*In WoL, with our `UHC.dll`, `multiplierDecimals` and WoL's own `attackTypeIcons` line (Ethiopians, an Escopetero
selected, the camera still, the minimized panel without `minUIStats`, the pointer resting on the ranged row):* the
rows read `1.50x`, `1.25x`, `0.75x`, and the tooltip lists the three multipliers with two decimals, `1.50X` against
Maneuver units first. [Full video (MP4)](media/multiplierDecimals-wol.mp4).

![multiplierDecimals and attackTypeIcons in WoL, keys off](media/multiplierDecimals-wol-control.gif)

*In WoL, both keys off (the same scene):* `1.3x` and `0.8x` in the rows, `1.3X` and `0.8X` in the tooltip, and no
multiplier against Maneuver units. [Full video (MP4)](media/multiplierDecimals-wol-control.mp4).

![multiplierDecimals: the Escopetero's rows](media/multiplierDecimals-escopetero.jpg)

*In WoL, with our `UHC.dll` (Ethiopians, an Escopetero selected, the minimized panel without `minUIStats`):* top,
key off: `1.3x` against Line units and `0.8x` against Scout units (the tooltip says the same); middle,
`multiplierDecimals`: `1.50x`, `1.25x` and `0.75x`; bottom, its tooltip `1.25X Bonus Damage against (Line Unit)`.

```
multiplierDecimals [N]      N decimals, 0 to 3; default 2
```

- **The bug (JTMaston, 2026-11-19):** both panels write a multiplier that is not whole with the format `, %.1fx %s`
  (0xBA2060), one decimal, so the Escopetero's `<DamageBonus type="AbstractHeavyInfantry">1.25` shows as `1.3x` and
  `0.75` as `0.8x`; whole ones use `, %dx %s` (`2x`). The tooltip line of each multiplier is string 42229
  (`%1.1fX Bonus Damage against %2s (%3s)`), one decimal too.
- **WoL today:** WoL's own `uhc.dll` writes `2` over that format's digit (0xBA2068), so with it the rows read `1.25x`
  (and `1.50x`); with our `UHC.dll` in its place the digit was not written, hence `1.3x`. Its tooltips keep one decimal
  (`1.3X`). (`docs/wol-uhc-map.md` called that patch a playback-speed display: it is this format.)
- **What the key does:** writes N over the digit, after checking the whole string; and the two calls that load
  string 42229 for the tooltip lines (0x4D7FBB, 0x699E9A) load it through the DLL, which changes its `%1.1f` to
  `%1.Nf` in the copy (the string table is not changed; a table without `%1.1f` is left alone). Every place that
  uses the format: the stat panel's attack rows (push at 0x4D7F7D) and the minimized panel's (0x699E1F); nothing
  else pushes it. The other `%.1fx` of the exe (0xBF1AD0: `Bonus Damage: 2.0x` in the special attacks' and abilities'
  rollovers, 0x69BC28, 0x6EEC97) is not changed.
- **Beside WoL's DLL** (our `dinput8.dll`): the format already holds `2`, so the key logs `the multiplier format at
  0x00BA2060 already has 2 decimals; not written` and counts as applied; it still makes the tooltips agree.
- **With `minUIStats`:** its rows drop the zeros that end the decimals (`1.50x` is `1.5x`, `2.00x` would be `2x`;
  `multiplierZeros="keep"` on `<bigPanelRows>` keeps them), so the long rows do not grow.
- **Multiplayer:** display only.
- **Tested in WoL (2026-11-19):** our `UHC.dll` alone, key on and off (pictures above), with `minUIStats`, with every
  key of the template (119 applied, 0 failed), in Spanish (`1.25X de daño adicional contra`, the ES-LA table has the
  same `%1.1f`), and beside WoL's DLL (`already has 2 decimals`).
- **Played between two players** on 2026-12-30 (`interface-panels`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### politicianPlacesFix

*The age-up dialog shows only as many politicians as it has places, instead of crashing the game.*

**Added:** Friday 2026-11-13 09:01 · **Filmed in WoL:** Friday 2026-11-13 09:01

![politicianPlacesFix in WoL](media/politicianPlacesFix-wol.gif)

*In WoL, with `politicianPlacesFix log` (a Dutch skirmish against the British AI, test data: six politicians of the
next age obtainable, WoL's four-place `uipoliticianEuropeandlg.xml`):* the Town Center's age-up opens the dialog with
four politicians (Aristocrat, Artisan, Burgher, Clergyman), and the log says which one was left out. Key off, the same
click closed the game (access violation at 0x81A80C). [Full video (MP4)](media/politicianPlacesFix-wol.mp4).

```
politicianPlacesFix [log]
```

- **The bug (WoL #62):** the exe lists up to five politicians of the next age and fills one place of the dialog for
  each. WoL's `data\uipoliticianEuropeandlg.xml`, like the stock one, has four places
  (`PoliticianDlg-Politician0` to `3`). A fifth obtainable politician then has no place, and the game reads its
  missing name gadget and closes. WoL's civs have four politicians per age today, so nobody meets it yet; a fifth
  in the data, a tech that makes one obtainable, or a building of [`ageUpBuildings`](modding-guide.md#ageupbuildings)
  that lists more is enough.
- **What the key does:** before a politician takes a place, the dialog checks that the place exists in the layout
  (its `PoliticianDlg-Politician<n>` panel and its `PoliticianDlg-Poli<n>Name` text). When it does not, the list ends
  there: the dialog shows the politicians it has places for, and the others are left out of this dialog (they stay
  obtainable). With a fifth place in the file, five show, as without the key; more than five never show (the exe
  keeps five).
- **With a five-place layout:** see
  [Five politicians in the European age-up](modding-guide.md#five-politicians-in-the-european-age-up) for the
  edit of `uipoliticianEuropeandlg.xml`. The key is still worth keeping: a layout from another mod, or a file edited
  by hand, can have fewer places.
- **Not covered:** the Asian and native dialogs. Their stock and WoL files have five places, so they do not meet the
  bug. Of their code, only the shared list FUN_00818EE5 was read in full: it checks every gadget it uses. The wonder
  and native lists put a politician in the place their own data names; they were not traced further.
- **With other keys:** [`ageUpBuildings`](modding-guide.md#ageupbuildings) hooks the same list, one instruction
  before; both work together (tested).
- **Log:** `politicianPlacesFix: the European age-up dialog lists only the politicians its layout has places for`;
  the first time a politician is left out, `politicianPlacesFix: the European age-up dialog has 4 place(s);
  politician tech 8974 and any after it are left out (age-up)` (`revolutions` for the revolution list); with `log`,
  each time. In a game, `hook reached: politicianPlacesFix (0x81A45A)` the first time the dialog fills a place.
- **Simulation:** none. The dialog is the local player's interface; the politician chosen is sent as the game's own
  command. Players may differ.
- **Tested in WoL (2026-11-13, single player, Dutch, test data: `WuOLClergyman` and `WuOLartisan` added to
  `Age0Dutch`, six politicians):** key off with WoL's four-place file, the age-up click closed the game (Windows: access
  violation, offset 0x41A80C, the instruction 0x81A80C); key on, four showed and the game went on, also with
  `ageUpBuildings` on and the dialog opened twice; with the five-place file, five showed. A bad argument logged
  `unknown option` and `FAILED`. 497 fps and no frame over 50 ms while the dialog was open. Not tested: a revolution.
- **Played between two players** on 2026-12-30 (`interface-panels`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### matchPortraitFix

*Your chat lines in a match show your civ's portrait instead of a Chinese monk.*

**Added:** Friday 2026-12-18 13:04 · **Filmed in WoL:** Friday 2026-12-18 13:04

![matchPortraitFix in WoL](media/matchPortraitFix-wol.gif)

*In WoL, with `matchPortraitFix`:* an AI and then the player, who is Chinese, send a chat line. The player's line has
the Chinese portrait; the AI's has the picture of its personality, as always.
[Full video (MP4)](media/matchPortraitFix-wol.mp4).

![matchPortraitFix in WoL, key off](media/matchPortraitFix-wol-control.gif)

*In WoL, key off (the same map and messages):* the player's line has the monk. [Full video (MP4)](media/matchPortraitFix-wol-control.mp4).

```
matchPortraitFix
```

- **In WoL today:** the monk shows beside each chat line of a human player, whatever the civ. The game has a setting for
  a player's avatar that only the old online service filled. When a match starts, the game looks the empty name up and
  gets the first avatar of its table, `ui\eso\avatars\avatarY52-sm`, the monk. The chat already knows how to show the
  civ's portrait for a player with no avatar, but it never gets there.
- **Effect:** a player with no avatar stays with no avatar, and the chat shows the `<smallportraittexture>` of the
  player's civ in `civs.xml`, the same picture as in the lobby, at the size of the other chat pictures (WoL's portraits
  are 128 × 128, the avatars 64 × 64). An avatar that is set (by
  [`playerIcon`](modding-guide.md#playericon)) still shows.
- **Where it shows:** only the chat. The AI's lines have their personality's picture with or without the key. The player
  summary shows flags, and the tribute, objectives and chat dialogs and the menu do not read the avatar either.
- **WoL needs:** nothing.
- **Saved games:** a game saved with the key shows the right portrait after it is loaded. A game saved without it has
  the monk written in it, and keeps it.
- **Log:** `hook reached: matchPortraitFix: a player with no avatar shows the civ's portrait`, at the start of a match.
- **Simulation:** no, display only.
- **Status:** confirmed in WoL on 2026-12-18, in single player: the player's and an AI's chat line, with the key and
  without it, and a line typed after loading a saved game in a new start of the game. In a LAN game hosted alone, with
  `playerIcon` and an avatar of its own: the chat shows that avatar. Also as `dinput8.dll` beside WoL's own DLL.
- **Played between two players** on 2026-12-30 (`interface-world`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

## Performance

Fewer stutters, faster loading and more frames per second. A player can switch some of them on or off
in the options menu ([`menuOptions`](#menuoptions)). The benchmark keys `perfStats`, `perfAutoExec`, `perfExecFile`
and `perfFileLog` are for measuring, not for players: they are in [performance.md](performance.md#benchmark-harness).

| Key | What it does | WoL's DLL | WoL also needs | In-game status |
|---|---|---|---|---|
| [`bufferedFileReads`](#bufferedfilereads) | Reads the game's files through a read-ahead buffer instead of millions of tiny reads, for fewer and shorter stutters and faster loading. | **new** | Nothing. | confirmed (single player) |
| [`fastVertexFill`](#fastvertexfill) | Builds the waving flags' vertices without reading back from video memory, for more frames per second when flags are on screen. | **new** | Nothing. | confirmed (single player) |
| [`fastLastInLine`](#fastlastinline) | Removes the freeze of a third of a second after each home city shipment of any player: the game's check of which tech of each line is the last one runs through a list instead of testing every tech against every other. | **new** | Nothing. | confirmed (single player) |
| [`rendererOption`](#rendereroption) | Adds a Renderer entry to the options menu: DirectX 9 or Vulkan, the second through DXVK for more frames per second, from the next start. | **new** | The field in `data\options.xml` and the `dxvk` folder. | confirmed (single player) |
| [`menuOptions`](#menuoptions) | Lets the player switch `bufferedFileReads`, `fastVertexFill` and `fastLastInLine` on or off in the options menu, from the next start, and the range rings of `displayedRange`, the control groups of `overlappingGroups` and the circles of `filledDecals` at once, also during a match. | **new** | A field per key in `data\options.xml` (the packs `wol-fixes/options-menu`, `wol-fixes/control-groups` and `wol-fixes/filled-decals` add those of the last three). | confirmed (single player) |

#### bufferedFileReads

*The game reads its files more efficiently, so it loads faster and stutters less.*

**Added:** Wednesday 2026-10-28 16:34

```
bufferedFileReads [<KB>] [readahead] [verify]      default 64 KB
```

- **In WoL today:** the exe reads the archives (`art\Art*.bar`, `data\Data*.bar`, `sound\*.bar`, …) and
  the loose files a few bytes at a time, with one Windows read call for every 1 to 16 bytes. WoL reads
  far more loose files than the stock game (all its XML and 622 tactics files). When a match needs a
  model or an animation it has not loaded yet, those reads run inside the frame, and the frame stalls
  (a stutter).
- **Effect:** every file the game opens for reading only gets a read-ahead buffer. One Windows read
  fills the buffer, and the game's small reads are served from memory. The game receives the
  same bytes.
- **Measured** ([performance.md](performance.md), §9, "readahead, and the first measurement in WoL"),
  150 s recordings of a late save, two runs per setting, on a PC that other tests shared:

  | | Stock, without | Stock, with | WoL, without | WoL, with |
  |---|---|---|---|---|
  | Frames over 100 ms | 3, 3 | 0, 0 | 13, 9 | 10, 11 |
  | Frames over 50 ms | 4, 4 | 2, 2 | 17, 13 | 15, 14 |
  | Longest frame | 189, 190 ms | 94, 97 ms | 508, 386 ms | 570, 396 ms |
  | Time in file reads, whole session | 8.5, 8.7 s | 0.35, 0.35 s | 3.9, 3.9 s | 0.38, 0.40 s |
  | Loading the save | 10.1, 10.0 s | 5.1, 5.5 s | 11.6, 11.4 s | 9.6, 9.4 s |

- **What it does not fix:**
  - **WoL's stutters are not file reads.** In WoL's slow frames, file reads and granny are 2 % each;
    the time is in two pieces of the game's own code, not identified yet. So in WoL the key makes
    loading faster and cuts the time spent reading, but it does not remove the stutters.
  - In the stock game, most of what remains is the animation library (granny) unpacking a model or an
    animation it meets for the first time: granny stores them compressed, and unpacking is processing
    work, not reading ([performance.md](performance.md), §9, "The remaining stutters").
- **WoL needs:** only the line `bufferedFileReads` in `engine-ext\engine-ext.cfg` (our `dinput8.dll` beside WoL's `uhc.dll`), or in `wol.cfg` only where our `UHC.dll` replaces WoL's. To let players switch it in the options menu, see
  [`menuOptions`](#menuoptions).
  - `<KB>` (4 to 1024) is the buffer size per open file.
  - `readahead` adds a worker thread: while the game uses one block of a file, the worker reads
    the next one. It reads through a second handle of its own, so the game's file handle is never
    touched, and a block is used only for the place in the file it was read from. **It moves about
    30 % of the block reads off the game's thread in the stock game** (2,930 of ~10,450 per session),
    and 14 % in WoL (2,450 of ~18,000); the rest are the first read after the game jumps to another place in an archive, which it
    cannot guess. It changed no frame count in the runs above, so it is optional.
  - `verify` also reads every buffered request from the file for real and compares the two. It is
    a correctness test and makes reading slower.
- **Log:**
  - at startup, `bufferedFileReads: read-only files get a 64 KB read-ahead buffer (multiplayer-safe: same bytes)`,
    followed by `; readahead: a worker thread reads the next block of each file` with `readahead`;
  - with `verify`, at exit: `bufferedFileReads verify: N buffered reads checked, M mismatches`.
    M must be 0;
  - with `readahead`, at exit: `bufferedFileReads readahead: N blocks asked of the worker, N read,
    N used by the game (N waited for, N ms in all); N buffer refills read on the game's thread; N files
    without a second handle`.
- **Simulation:** no. It changes how the bytes are fetched, not which bytes, so players do not
  need the same setting.
- **Status:** confirmed in single player, on the stock game and in WoL. `verify` found no mismatch:
  7.5 million buffered reads on the stock game's 25-minute save, and with `readahead` 6.9 million there
  and 3.0 million on a 32-minute WoL save.
- **Played between two players** on 2026-12-30 (`interface-files`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### fastVertexFill

*The game draws its waving flags with less work, so it runs at more frames per second when flags are on screen.*

**Added:** Tuesday 2026-11-10 12:54 · **Filmed in WoL:** Tuesday 2026-11-10 17:34

![fastVertexFill in WoL](media/fastVertexFill-wol.gif)

*In WoL, with `fastVertexFill` (the 32-minute five-player save of the tables below, map revealed, the camera still on
Queen Victoria's first Town Center, 1920×1080, Direct3D 9):* the British flags on the Town Center and the houses
wave as usual. The picture is the same as without the key by design, since the same bytes reach the video card; only
the frame rate changes. The overlay at the top gives the frame rate once a second: 184 FPS on average over the 32 s
take, the render part 3.1 ms per frame.
[Full video (MP4)](media/fastVertexFill-wol.mp4).

![fastVertexFill in WoL, key off](media/fastVertexFill-wol-control.gif)

*In WoL, key off (the same save, camera and window):* the same flags and the same picture, at 155 FPS on average,
the render part 4.0 ms: the key gave +19 % in this pair of takes (one take each, measured while the video was being
recorded; the tables below have the 60 s runs).
[Full video (MP4)](media/fastVertexFill-wol-control.mp4).

```
fastVertexFill [log] [verify]
```

- **In the game today:** the flags that wave on Town Centers, other buildings and ships are cloth: a grid of
  points the game moves every frame. To draw a flag, the exe writes the grid into video memory twice, once for
  each side of the cloth, and it builds the second side by reading back the first one it has just written. Video
  memory of that kind is made for writing; reading from it is very slow. With flags on screen, that reading
  alone took 5.5 to 7.8 % of the game's main thread in the test below.
- **Effect:** the second side is built from the game's own copy of the grid. The flags get the same bytes, so
  the picture is the same, and the frame is shorter.
- **Measured** in a late 8-AI game of the stock game ([performance.md](performance.md), §11, "fastVertexFill"),
  60 s per run, with stock Direct3D 9 on an NVIDIA RTX 4090; each number is one run:

  | Window | Without | With | Change | Render time per frame | The flags' share of the main thread |
  |---|---|---|---|---|---|
  | 1920×1080 | 188.7 / 193.5 FPS | 203.4 / 204.0 FPS | **+7 %** | 3.05 → 2.72 ms | 6.5–7.0 % → 0.0 % |
  | 2560×1600 | 201.8 / 203.7 FPS | 217.9 / 216.8 FPS | **+7 %** | 2.80 → 2.49 ms | 5.5–5.6 % → 0.0 % |
  | 3840×2160 | 190.5 / 188.5 FPS | 198.8 / 210.7 FPS | **+8 %** (+4 % and +12 %) | 3.05 → 2.70 ms | 7.4–7.8 % → 0.0 % |
  | 1280×720 (no flag drawn) | 253.4 FPS | 256.9 FPS | none (within noise) | 1.79 → 1.76 ms | 0.0 % → 0.0 % |

  The simulation's time per frame, the frames over 50 ms (0 or 1 per run either way) and the memory did not
  change.
- **Measured in WoL** (2026-11-10, [performance.md](performance.md), §11, "fastVertexFill in WoL"): a 32-minute
  five-player save (four European AIs, 456 units), 60 s per run, stock Direct3D 9, the same PC. WoL keeps the
  window inside the monitor, so the runs asked at 2560×1600 and 3840×2160 drew 2560×1440. The flags take more of
  the frame in WoL than in the stock game, so the gain is larger:

  | View | Window | Without | With | Change | Render time per frame | The flags' share of the main thread |
  |---|---|---|---|---|---|---|
  | A Town Center, map revealed | 1920×1080 | 162.5 / 161.8 FPS | 180.0 / 185.7 FPS | **+13 %** | 3.90 → 3.27 ms | 12–13 % → 0.0 % |
  | A Town Center, map revealed | 2560×1440 (four pairs) | 141.8–166.5 FPS (mean 152.6) | 174.6–182.6 FPS (mean 178.5) | **+17 %** (+8 to +24 % per pair) | 3.72–4.34 → 3.17–3.36 ms | 11.5–13.6 % → 0.0 % |
  | A battle in a town | 2560×1440 | 126.0 FPS | 147.3 FPS | **+17 %** | 5.33 → 4.30 ms | 7.7 % → 0.0 % |
  | The save's own camera (player 1's base) | 2560×1440 | 276.0 FPS | 316.4 FPS | **+15 %** (lowest 5 %: 135 → 238) | 1.55 → 1.26 ms | 4.2 % → 0.0 % |

  The simulation's time per frame did not rise, and the frames over 50 ms (4–12 per run, WoL's own file loads)
  were the same with and without the key. Most runs had another program using up to 1.6 cores of the 16.
- **With DXVK** (a Direct3D 9 to Vulkan wrapper some players use): the same reading made DXVK 3.1.1 slower
  than stock Direct3D 9 in this test (179.6 FPS). With the key it gave 237.2 FPS, with no `dxvk.conf` (one run each).
  In WoL, at 2560×1440 on the Town Center (one run each): DXVK with no `dxvk.conf` 97.0 FPS without the key (the
  flags 38.5 % of the main thread) and **194.3 FPS with it**; with `d3d9.cachedWriteOnlyBuffers = True`, 179.6 and
  187.0 FPS. With the key on, DXVK needs no `dxvk.conf` in WoL either, and both are ahead of stock Direct3D 9 with
  the key (178.5 FPS).
- **Limits:**
  - it only helps while cloth flags are on screen; with none, the code does not run and nothing changes;
  - the gain follows how many flags are drawn, in the view or in the water's reflection: in the test, one Town
    Center's flag was on screen at 2560×1600, and at 1280×720 the camera showed none;
  - it was measured on one PC. How slow that reading is depends on the video driver, so the gain can be smaller
    or larger on another card.
- **WoL needs:** only the line `fastVertexFill` in `engine-ext\engine-ext.cfg` (our `dinput8.dll` beside WoL's `uhc.dll`), or in `wol.cfg` only where our `UHC.dll` replaces WoL's. To let players switch it in the options menu, see
  [`menuOptions`](#menuoptions).
  - `verify` is a correctness test: the stock code fills the flags, and every fill is compared, byte for byte,
    with what the key would have written. It is slower than stock.
  - `log` writes the session's counts at exit.
- **Log:**
  - at startup, `fastVertexFill: the cloth flags' vertices are built without reading the locked vertex buffer
    (display only: same bytes)`;
  - `hook reached: fastVertexFill cloth flag fill (0x40D523)` the first time a flag is drawn;
  - with `verify`, at exit: `fastVertexFill verify: N fills checked against the stock loops (V vertices), M
    mismatches, …`. M must be 0.
- **Simulation:** no. It changes how the flags' vertices reach the video card, not which vertices, and it
  touches nothing the game rules read, so players do not need the same setting.
- **Status:** confirmed in single player (2026-11-10).
  - On the stock game: `verify` compared 76,365 fills (10.5 million vertices) of a 60 s run of a 25-minute
    save with the stock code and found no mismatch; the game also changed resolution twice (a new Direct3D
    device each time) and was minimized and restored with the key on.
  - In WoL, beside the other keys of this guide: `verify` compared 105,340 fills (15.6 million vertices) of a
    five-player skirmish (a Dutch player and German, British, French and Spanish AIs, 2.4 game minutes) with no
    mismatch and no XS error; with the key on, Highlanders and Jaegers fought beside an Ethiopian Town Center
    and its flag was drawn. On the 32-minute save of the table above, `verify` compared 158,397 fills (17.5
    million vertices): no mismatch.
  - Beside WoL's own `uhc.dll` (2026-11-10), with the `dinput8.dll` of this project in a WoL install (WoL's
    `uhc.dll`, `wol.cfg` and `data\uhc` untouched, their hashes the same after): `dinput8.dll 0.3.0`,
    `fastVertexFill: applied`, no FAILED; the hook was reached; `verify` compared 129,140 fills (15.4 million
    vertices) with no mismatch; in a skirmish against a German AI (Otto von Bismarck, 29 units after 4 minutes)
    `xsErrorLog` logged no XS message, the Town Center's flag was drawn, and two resolution changes and a
    minimize and restore went on drawing. Frame rate on the same save, the key line on and off, two runs each:
    152.5 → 176.0 FPS (**+15 %**) at 1920×1080 and 153.8 → 174.8 FPS (**+14 %**) at 2560×1440. That install has
    ReShade's `d3d9.dll`, so these numbers include ReShade: compare them with each other, not with the table above.
    Removing `dinput8.dll` and `engine-ext\` gives WoL's main menu again.
  - Not tested: a full-length game, other video cards and drivers.
- **Played between two players** on 2026-12-30 (`interface-files`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### fastLastInLine

*The game no longer freezes for a third of a second each time a player gets a home city shipment.*

**Added:** Thursday 2026-11-12 08:17

```
fastLastInLine [log] [verify]
```

- **In the game today:** after a home city shipment (or a card that becomes available again), the game works out
  for that player which tech of each line is "last in line", the one the command panels show. It does it by
  testing every tech against every other tech and its prerequisites. With WoL's 10,542 techs that is about
  170 million tests: a frame of 340–590 ms, once per shipment of any player, AI or human. In a 32-minute
  five-player save these frames were 74 % of all the time spent in frames over 50 ms
  ([performance.md](performance.md), §9, "What WoL's stutters are").
- **Effect:** the DLL builds once, when the data loads, the list of which techs require which tech, and tests
  only those, with the game's own tests. The result is the same bits; the work takes 0.4–1.6 ms.
- **`verify`** lets the game's own code run as well and compares every bit with the DLL's; each recompute logs
  a line with the bits that differ (must be 0) and both times. `log` writes a line per recompute.
- **WoL needs:** the line `fastLastInLine` in `engine-ext\engine-ext.cfg` (our `dinput8.dll` beside WoL's `uhc.dll`), or in `wol.cfg` only where our `UHC.dll` replaces WoL's: then it is on for everyone. To let players turn it off in
  the options menu, also name it on the [`menuOptions`](#menuoptions) line and add its `OptionFastLastInLine` field;
  it still starts on, and stays on until a player switches it off. Checked in WoL (2026-11-12): with no choice
  stored the entry shows On and the key applies; Off chosen in Graphics Options is stored, the next start does not
  apply the key, and the entry reads back Off.
- **Multiplayer:** the game computes exactly the same thing, so players may set it differently.
- **Measured in WoL** (the 32-minute five-player save, 150 s per run, key off and on in turns):

  | | Off | On | Off | On |
  |---|---|---|---|---|
  | Frames over 50 ms | 12 | **3** | 15 | **3** |
  | Frames over 100 ms | 6 | **1** | 11 | **2** |
  | Longest frame | 382 ms | **191 ms** | 384 ms | **243 ms** |

  What is left over 100 ms is mostly the AI's `towerManager` rule, whose `sin` and `cos` are slow in
  `aiWoLMain.xs`; a fixed copy of that file is described in [performance.md](performance.md), §9, "What WoL's
  stutters are".
- **Status:** confirmed in single player. `verify` found 0 differing bits in 31 recomputes: 14 on the save, 7 in a
  new skirmish, 6 with WoL's own DLL and our `dinput8.dll` (applied, hooks reached, nothing failed), 4 in the stock
  game. No video: the change is a freeze that no longer happens, which a GIF does not
  show; the frame times are above.
- **Played between two players** on 2026-12-30 (`interface-files`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### rendererOption

*Adds a Renderer choice to the options menu: DirectX 9, or Vulkan for more frames per second.*

**Added:** Tuesday 2026-11-10 14:43 · **Filmed in WoL:** Sunday 2026-11-29 17:32

![rendererOption in WoL: the menu](media/rendererOption-wol.gif)

*In WoL, with `fastVertexFill` and `rendererOption log`, at the main menu (1920×1080):* Options → Graphics Options
shows the Renderer entry on DirectX 9. The cursor rests on it and its tooltip shows; the list opens, Vulkan (DXVK) is
picked, and OK goes back to the main menu with the choice stored (`uhc-options.cfg`: `renderer vulkan`; the log:
`Vulkan chosen in the menu; it takes effect at the next start`).
[Full video (MP4)](media/rendererOption-wol.mp4).

![rendererOption in WoL: the game with Vulkan](media/rendererOption-vulkan-wol.gif)

*The next start, with Vulkan (DXVK 3.1.1 loaded from `dxvk\`, no DXVK option since `fastVertexFill` is on), in the
late save and Town Center view of `fastVertexFill`'s videos:* 203 FPS on average over the 32 s take, the render part
2.7 ms per frame. The picture is the same as with DirectX 9.
[Full video (MP4)](media/rendererOption-vulkan-wol.mp4).

![rendererOption in WoL, control: DirectX 9](media/rendererOption-wol-control.gif)

*Control, DirectX 9 chosen (both keys on, the same scene):* the same picture at 182 FPS on average, the render part
3.2 ms: Vulkan gave +12 % in this pair of takes (one take each, filmed while the video was being recorded).
[Full video (MP4)](media/rendererOption-wol-control.mp4).

![rendererOption in WoL: the start-up screen's coin with Vulkan](media/rendererOption-coin-wol.gif)

*The start-up screen with Vulkan (2026-11-29), beside WoL's `uhc.dll` with our `dinput8.dll`, DXVK 3.1.1 and the
Engine Ext Manager's Recommended keys; filmed by desktop duplication, the area around the coin at native pixels:* the
gold coin turns, as with DirectX 9 (log: `the loading-screen coin's lock covers the whole buffer (0x538B60)`).
[Full video (MP4)](media/rendererOption-coin-wol.mp4).

![rendererOption in WoL, control: the start-up screen with Vulkan before the fix](media/rendererOption-coin-wol-control.gif)

*Control, the same setup with the 0.11.6 `dinput8.dll` (no fix):* the picture shows, the coin never does.
[Full video (MP4)](media/rendererOption-coin-wol-control.mp4).

```
rendererOption [vulkan|dx9] [folder=<dir>] [log] [conf=<DXVK options>]
```

- **In WoL today:** the game draws with Direct3D 9. A player can install DXVK (a free library that runs Direct3D 9
  games on Vulkan) by hand, two files next to the exe, and with the right option it is faster
  ([performance.md](performance.md), §11, "DXVK in WoL"); nothing in the game offers it.
- **Effect:** Options → Graphics shows a **Renderer** list with *DirectX 9* and *Vulkan (DXVK)*. The choice is used
  from the next start. With Vulkan, the DLL loads DXVK's `d3d9.dll` from the `dxvk` folder next to the exe. No file
  next to the exe changes and the profile is not touched: the choice is kept in `uhc-options.cfg` next to `UHC.log`.
  DirectX 9 stays the default. The same menu can switch other keys on or off: [`menuOptions`](#menuoptions).
- **DXVK's option:** without [`fastVertexFill`](#fastvertexfill), DXVK is only fast with
  `d3d9.cachedWriteOnlyBuffers = True`, so the DLL gives it that option. With `fastVertexFill` on, the slow read-back
  that option works around is gone, and DXVK gets no option. The log says which one and why.
- **WoL needs:**
  1. the `dxvk` folder of the release zip (DXVK 3.1.1's 32-bit `d3d9.dll` and its license) next to `age3y.exe`;
  2. the field in `data\options.xml`, in the Graphics group (here after Anti-alias Quality). Plain text works; the
     first `<value>` is DirectX 9, the second Vulkan:

     ```xml
     <field>
         DropDown
         <name>OptionRenderer</name>
         <label>Renderer</label>
         <value>DirectX 9</value>
         <value>Vulkan (DXVK)</value>
         <tooltip>Vulkan draws the game through DXVK (the dxvk folder): usually more frames per second. Takes effect when the game starts again.</tooltip>
     </field>
     ```
  3. WoL's large-address-aware exe, which WoL ships: DXVK takes about 250 MB more address space.
- **Arguments:** `vulkan` or `dx9` is the choice of a player who never picked one (default `dx9`); `folder=<dir>` is
  where `d3d9.dll` is, relative to the exe or absolute (default `dxvk`); `log` logs every read and write of the entry;
  `conf=` replaces DXVK's options and takes the rest of the line (several options separated by `;`). A player who
  sets `DXVK_CONFIG` in Windows' environment keeps it.
- **The start-up screen's coin** (JTMaston, 2026-11-29: "starting the game with dxvk set in graphics options has
  disabled the spinning coin from the loading screen"): with Vulkan the screen the game shows while it starts (one of
  the `loading1024y*` pictures) had its picture but not its spinning gold coin. The cause is in the stock game:
  that screen locks its vertex buffer for fewer bytes than it writes, and the coin's four vertices lie past the locked
  range. Direct3D 9 keeps every byte; DXVK uploads only the locked bytes, so the coin was never drawn. When DXVK is in
  use, the key makes that one Lock cover the whole buffer (12 bytes of the exe, checked against the stock bytes first;
  bytes another DLL changed are left alone and logged). It runs once per start, before the main menu; with DirectX 9
  nothing is written. Details: [how-it-works.md](how-it-works.md#rendereroption).
- **During a match** the entry can be changed in single player, as every row of the options screen (the screen greys a
  row only when a session value is set that is 0 in a scenario and in a skirmish, seen 2026-11-25); the choice is used
  from the next start.
- **If Vulkan fails:** no `dxvk` folder, a broken `d3d9.dll`, or no Vulkan on the PC: the game starts with DirectX 9
  and the log says why. If a start with Vulkan crashes or hangs before its first frame, the next start uses DirectX 9
  and stores it, so the player can always get back to the menu.
- **Log:**
  - at startup, `rendererOption: <path>\uhc-options.cfg: Vulkan` (or `DirectX 9`, or `no choice stored yet`), then
    `rendererOption: Vulkan: <path>\dxvk\d3d9.dll loaded at 0x…; the game's Direct3DCreate9 is DXVK's`; then
    `rendererOption: no DXVK options (fastVertexFill is on, …)` or `rendererOption: DXVK_CONFIG=d3d9.cachedWriteOnlyBuffers
    = True (fastVertexFill is off, failed or in verify mode)`, `Direct3DCreate9(0x20) answered by DXVK`,
    `rendererOption: Vulkan: the loading-screen coin's lock covers the whole buffer (0x538B60)`,
    `CreateDevice -> hr 0x00000000` and `first frame presented (hr 0x00000000); start marker removed`;
  - when the options screen opens, `rendererOption: options screen field OptionRenderer (…); shows Vulkan`;
  - on Apply, `rendererOption: Vulkan chosen in the menu; it takes effect at the next start`;
  - DXVK's own log, `dxvk\age3y_d3d9.log`: `Found config env: d3d9.cachedWriteOnlyBuffers = True` near its top when
    the option is given.
- **Limits:**
  - **a restart is needed** to change the renderer;
  - one PC was measured (an NVIDIA RTX 4090): another card or driver, an integrated GPU (DXVK needs Vulkan 1.3) and
    exclusive fullscreen with Alt+Tab are untested;
  - about 250 MB more address space, so only with a large-address-aware exe;
  - it does not touch the stutters (the frames over 100 ms), which come from the game's file loads.
- **Simulation:** no. It changes which library draws, not what the game computes, and the x87 control word of the
  game's main thread stays as with Direct3D 9. Players may choose differently: on 2026-12-30 one played 14 minutes with DXVK
  and the other with Direct3D 9, in step (`long-levant`).
- **Measured** in WoL ([performance.md](performance.md), §11, "rendererOption"), a late five-player save, the camera on
  a Town Center, 60 s per run, on an NVIDIA RTX 4090:

  | Window | Direct3D 9 + `fastVertexFill` | Vulkan from the menu + `fastVertexFill` (the default: no DXVK option) | the same with the option | DXVK installed by hand, with the option, no `fastVertexFill` |
  |---|---|---|---|---|
  | 1920×1080 | 180.6 FPS | **196.5 / 194.4** (+8 %) | 182.8 / 178.9 | 181.3 |
  | 2560×1440 | 180.7 FPS | **200.2 / 194.0** (+9 %) | 184.5 / 190.0 | 188.6 |

  Vulkan chosen in the menu is as fast as DXVK installed by hand (178.7 and 191.2 FPS with the same option, within
  1.5 %). The PC was not idle during these runs (a browser used about half a core), so take the numbers as a
  comparison between the variants.
- **Status:** confirmed in single player (2026-11-10), on WoL's exe and data:
  - the menu: the entry shows in Graphics Options (English and Spanish copies), the choice survives a restart, and
    the profile written after Options → OK is byte for byte the one a game without the key writes (both change
    only `optionrefreshrate`, which the stock screen rewrites);
  - the switch: Vulkan → restart → DXVK 3.1.1 loaded from `dxvk\`, the device created, the first frame presented; back
    to DirectX 9 → restart → the system's Direct3D 9;
  - the safety net: no `dxvk` folder, a `d3d9.dll` that is not a DLL, and a start marker left behind: all three
    started with DirectX 9 and said why in the log (the third also stored DirectX 9);
  - with Vulkan from the menu: a 32-minute save with four AIs played 3.5 game minutes (the AIs fought and built), then
    minimize and restore, two resolution changes, a save and its load: no fault, frames and the game clock went on;
    with every key of `examples\Startup\uhc.cfg` and `fastVertexFill`: 40 keys applied, none failed; the x87 control
    word 0x007F after CreateDevice and 0x027F in play, as with Direct3D 9;
  - beside WoL's own DLL (`dinput8.dll`, with `engine-ext\`): the entry shows and switches, DXVK loads and draws, and
    removing it leaves WoL's folder byte for byte as it was. ReShade, which that copy has as `d3d9.dll` next to the
    exe, is not used with Vulkan (DXVK is loaded by its full path), so ReShade's effects are off while Vulkan is
    chosen.
  - Not tested: another video card or driver, exclusive fullscreen and Alt+Tab, a stock (not
    large-address-aware) exe with DXVK.
  - **The start-up screen's coin (2026-11-29, WoL's exe and data, 1920×1080 windowed):**
    - **Reproduced** with the previous version, beside WoL's `uhc.dll` and with our `UHC.dll` alone, with and
      without DXVK's option: the picture showed and the coin never did. DirectX 9 showed it turning (filmed by
      desktop duplication; PrintWindow cannot see that screen, since the main thread does not answer while it
      loads).
    - **With the fix**, beside WoL's `uhc.dll` (our `dinput8.dll`) and with our `UHC.dll` alone: the log line above,
      the 12 bytes read back from the running game as the new ones, and the coin's frames 1 to 19 turning. With
      DirectX 9: no line, and the stock bytes in the running game.
    - **Bytes another DLL changed** (written there before the start in a test): the key logs that it leaves them,
      and Vulkan works as before.
  - **The fix costs nothing measurable.** Measured the WoL way: WoL's `uhc.dll`, the 0.11.6 `dinput8.dll` and
    `dxvk`, the Engine Ext Manager's Recommended keys, the Town Center view of a 32-minute save, two interleaved 60 s
    runs per case.

    | Case | FPS | Render ms | Frames over 50 ms | Start-up screen |
    |---|---|---|---|---|
    | Vulkan, before the fix | 224.1 / 207.1 | 2.57 / 2.77 | 3 / 4 | 6.6 / 6.4 s |
    | Vulkan, the whole-buffer Lock (the same 12 bytes, written before the start) | 221.5 / 211.8 | 2.61 / 2.71 | 6 / 7 | 12.2 / 5.8 s |
    | Vulkan, DXVK's `d3d9.ignoreDefaultBufferLockRange = True` instead | 232.2 / 217.5 | 2.43 / 2.67 | 7 / 1 | 6.6 / 7.0 s |
    | DirectX 9, the whole-buffer Lock | 209.4 / 208.3 | 2.82 / 2.85 | 5 / 2 | 5.3 / 5.7 s |

    - Two runs of one case differ by 10 to 17 FPS, so none of these differences is the fix's.
    - The frames over 50 ms are the game's file loads.
    - Then the key itself, the same view, interleaved against the 0.11.6 `dinput8.dll`: 224.4 / 225.9 FPS, render
      2.58 / 2.56 ms, frames over 50 ms 7 / 6, start-up screen 6.5 / 6.6 s, against 223.8 / 227.0 FPS, 2.58 / 2.53 ms,
      3 / 4 and 6.2 / 6.4 s.
    - The one 12.2 s start-up had the same patch as the 5.8 s one. The DXVK option also brings the coin back, but it
      changes every buffer lock of the game, so the key uses the Lock instead.
- **Played between two players** on 2026-12-30 (`interface-files`, `interface-vulkan`, `long-levant`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

#### menuOptions

*Lets the player switch some of the performance keys, and the range rings, on or off in the game's options menu.*

**Added:** Thursday 2026-11-12 11:40

**Changed on 2026-11-25:** `displayedRange` can be named too. It is a *live* switch: a check box "Show Range Rings"
on the UI Options page, and the rings come or go as soon as the player clicks OK, also during a match (the pack
`wol-fixes/options-menu` adds the field). A row of the options screen may now be a CheckBox as well as a DropDown. In
single player every row of the screen can be changed during a match; the line here said they were greyed out, which
is not so.

![The range rings switched in the options menu during a match](media/displayedRange-menu-wol.gif)

*In WoL, with the pack `wol-fixes/options-menu` (`menuOptions displayedRange`, `displayedRange`; test data
`<AlwaysDisplayRange>1</AlwaysDisplayRange>` on the Fort; a scenario, the Fort selected):* the rings start off (the
player's stored choice). Menu (the game pauses) → Options → UI Options, "Show Range Rings" ticked, OK: as the match
resumes the Fort's 33 m ring and its dashed 47 m anti-ship ring are there. Then unticked, OK: they are gone. The log
lines at the bottom: `on chosen in the menu; it takes effect at once`, `on from the options menu`, then the same with
`off` (the first lines are from earlier runs). [Full video
(MP4)](media/displayedRange-menu-wol.mp4).

![The options menu without the pack](media/displayedRange-menu-wol-control.gif)

*In WoL as it is (no pack, no `menuOptions` line; the same scene):* the UI Options page has no such row, and the
Fort shows no ring. [Full video (MP4)](media/displayedRange-menu-wol-control.mp4).

![menuOptions in WoL: Graphics Options](media/menuOptions-wol.png)

*In WoL, with `rendererOption` and `menuOptions bufferedFileReads fastVertexFill` (1920×1080):* Options → Graphics
Options with the three entries switched (Vulkan, buffered reads Off, flag drawing On) just before OK. No video: the
switch itself is the same dropdown as the Renderer's, filmed in [`rendererOption`](#rendereroption).

```
menuOptions <key> [<key> ...]        the keys: bufferedFileReads, fastVertexFill, fastLastInLine, displayedRange,
                                     overlappingGroups, filledDecals
```

- **In WoL today:** `bufferedFileReads`, `fastVertexFill` and `fastLastInLine` are on or off for every player as
  the cfg says (`engine-ext\engine-ext.cfg` with our `dinput8.dll`, `wol.cfg` with our `UHC.dll`); a player who wants
  the other setting has to edit the cfg.
- **The range rings, at once** (2026-11-25): `displayedRange` is a *live* switch. Its key is applied whatever the
  choice (a `displayedRange` line with no arguments is added to the cfg when there is none), and the choice only turns
  the drawing on or off: on OK the rings of the selected units and of a building being placed come or go, in the main
  menu or during a match, with no restart. The cfg line's arguments (`noPlacement`, `log`) still hold. Until the player
  chooses, the cfg line decides as for the other keys: with the pack's `displayedRange` line, the rings start on.
- **The control groups, at once** (2026-12-25): [`overlappingGroups`](modding-guide.md#overlappinggroups) is a live
  switch too. Its pack writes no `overlappingGroups` line, so it starts off until the player ticks it.
- **The circles, at once** (2026-12-25): [`filledDecals`](modding-guide.md#filleddecals), the same, with its own pack.
- **Effect:** each key named on the line gets an Off / On entry in the options menu (Options → Graphics, next to
  [`rendererOption`](#rendereroption)'s Renderer). The choice is used from the next start and kept in
  `uhc-options.cfg` next to `UHC.log`, as the renderer's; the profile is not touched.
- **Who decides, in order:**
  1. a key **not** named on a `menuOptions` line: its own line in the cfg alone, as before;
  2. a named key, once the player has chosen in the menu: the player's choice;
  3. a named key the player never switched: its own line in the cfg. With the line (and its arguments, such as
     `bufferedFileReads 64 readahead`), it starts on; without it, it starts off.

  So the mod keeps control: it decides which keys players may switch, what each starts as, and the arguments a key
  applies with. A key switched on in the menu with no line in the cfg applies with its defaults.
- **WoL needs:** a field per key in `data\options.xml`. The name is fixed per key (`OptionBufferedReads`,
  `OptionFastVertexFill`, `OptionFastLastInLine`, `OptionDisplayedRange`, `OptionOverlappingGroups`,
  `OptionFilledDecals`); the label and tooltip are free text. A field
  may be a `CheckBox` (ticked = on) or a `DropDown` whose first `<value>` is Off and second On. Keep the file's Windows
  line ends: a field written with Unix line ends into WoL's `options.xml` is left off the screen with no error (seen
  2026-11-25).
  - The rings: `python wol-fixes/options-menu/apply_fix.py "<WoL folder>"` adds the check box on the UI Options page,
    right after "ALT key shows hitpoint bars", and the lines `menuOptions displayedRange` and `displayedRange` to
    `wol.cfg` (and to `engine-ext\engine-ext.cfg` when there is one) when they are missing; `--restore` undoes it.
    The field:

    ```xml
    <field>
        CheckBox
        <name>OptionDisplayedRange</name>
        <label>Show Range Rings</label>
        <tooltip>Shows how far the selected units and buildings shoot, as rings on the ground, and the range of a building while you place it. Takes effect at once.</tooltip>
    </field>
    ```
  - The performance keys, in the Graphics group (here after the Renderer field):

  ```xml
  <field>
      DropDown
      <name>OptionBufferedReads</name>
      <label>Buffered file reads</label>
      <value>Off</value>
      <value>On</value>
      <tooltip>Reads the game's files through a buffer instead of many tiny reads: faster loading, shorter stutters. Takes effect when the game starts again.</tooltip>
  </field>
  <field>
      DropDown
      <name>OptionFastVertexFill</name>
      <label>Fast flag drawing</label>
      <value>Off</value>
      <value>On</value>
      <tooltip>Draws the waving flags without reading back from video memory: more frames per second with flags on screen. Takes effect when the game starts again.</tooltip>
  </field>
  <field>
      DropDown
      <name>OptionFastLastInLine</name>
      <label>No freeze on shipments</label>
      <value>Off</value>
      <value>On</value>
      <tooltip>Removes the short freeze after each home city shipment. Takes effect when the game starts again.</tooltip>
  </field>
  ```

  Add a field only for a key named on the `menuOptions` line: a field whose key is not named shows as an empty list
  (or an unticked check box that does nothing), as any `<name>` the game does not know. Without the fields, the menu
  is the stock one. "Restore Defaults" leaves these options as they are (it resets the game's own, the screen
  resolution included).
- **Example** (`engine-ext\engine-ext.cfg`, or `wol.cfg` with our `UHC.dll`): `bufferedFileReads` and
  `fastLastInLine` start on, `fastVertexFill` starts off, and players
  can switch all three:

  ```
  menuOptions bufferedFileReads fastVertexFill fastLastInLine
  bufferedFileReads
  fastLastInLine
  ```
- **During a match:** in single player every row of the options screen can be changed, these too (the screen greys a
  row only when a session value is set that is 0 in a scenario and in a skirmish). A performance key's choice is used
  from the next start; the rings' takes effect at once. Where the screen does grey rows, the rings' row says it may
  change during a match, as the game's own such rows do, and the others not.
- **Log:**
  - at startup, before the keys: `menuOptions: bufferedFileReads follows OptionBufferedReads: on (no choice stored
    yet: its cfg line)` (or `(the player's choice)`), one line per key (the rings' adds `; live: a change takes effect
    at once, also during a match`), then `menuOptions: applied (2 keys follow the options menu)`; then the key's own
    `applied` line, or none when it is off (`displayedRange` always applies, and says `on in the options menu` or `off
    in the options menu (none drawn until it is on)`);
  - when the options screen opens, `bufferedFileReads: options screen field OptionBufferedReads (…); shows on`;
  - on Apply, `bufferedFileReads: off chosen in the menu; it takes effect at the next start`, and the line
    `bufferedFileReads off` in `uhc-options.cfg`; for the rings `displayedRange: off chosen in the menu; it takes effect
    at once`, `displayedRange: off from the options menu`, and with `log` `rings off unit <id>`;
  - a name that cannot follow the menu: `menuOptions: <name> cannot follow the options menu (these can: …); ignored`,
    and `menuOptions: FAILED`; the other names still work.
- **Simulation:** no. `bufferedFileReads` and `fastVertexFill` change how the game reads its files or feeds the video
  card, `fastLastInLine` computes the same bits as stock faster, not what the game computes, and the rings are models
  drawn for this machine's selection, so players may choose differently. Only such keys can be named (one line each in
  the DLL's list).
- **Status:** confirmed in single player (2026-11-12), in WoL with this DLL, beside `rendererOption`, over seven
  starts:
  - the three entries show in Graphics Options with the start values (Renderer DirectX 9, buffered reads On from its
    cfg line, flag drawing Off with no cfg line); switched to Vulkan / Off / On and OK: `uhc-options.cfg` holds
    `renderer vulkan`, `bufferedFileReads off`, `fastVertexFill on`;
  - the next start: DXVK loaded and drew, `fastVertexFill: applied` (no cfg line: its defaults) and its hook reached,
    no `bufferedFileReads` line; the menu showed the stored values;
  - switched back (DirectX 9 / On / Off), with a `fastVertexFill` line added to the cfg: the system's `d3d9.dll`,
    `bufferedFileReads: applied`, and `fastVertexFill` not applied despite its cfg line (the player's choice wins);
  - `menuOptions bogusKey`: logged, `menuOptions: FAILED`, and both keys followed their cfg lines alone although the
    file said `fastVertexFill off`; the fields of keys not named showed as empty lists, as with no hook at all;
  - WoL's own `options.xml` (no fields) with the line: the stock Graphics Options;
  - the profile was byte for byte the same after every OK.

  The rings (2026-11-25, WoL with this DLL and the pack, a scenario with a Fort, an Outpost placed by a Settler):
  - the check box shows the start value (ticked from the `displayedRange` line, then the stored choice); unticked and
    OK in the main menu: `displayedRange off` in `uhc-options.cfg`, `it takes effect at once`;
  - during the match, from Menu → Options: ticked, the Fort's 33 m filled ring and 47 m dashed ring are there as the
    game resumes; unticked, they are gone (`rings off unit 0`); while an Outpost was being placed, its ghost had no
    ring with the rings off, got its 27 m and dashed 43 m rings when they were turned on, and lost them when turned off
    again, the placement still going on;
  - the next start: `off (the player's choice)`; with `displayedRange log noPlacement`, noPlacement still held;
  - beside the three performance keys as dropdowns in Graphics Options: their stored values showed, and one OK stored a
    dropdown (`at the next start`) and the check box (`at once`); after a restart `bufferedFileReads` and
    `fastLastInLine` applied and `fastVertexFill` (stored off) did not;
  - with no `menuOptions` line none of the menu hooks is written; the rings' field, left in `options.xml`, showed as an
    unticked box that stored nothing, and the game went on;
  - the pack applied, `--check`ed and `--restore`d to byte-identical files.

  Not tested: `dinput8.dll` beside WoL's DLL.
- **Played between two players** on 2026-12-30 (`interface-layout`): the same match in step on both, and with the key in one copy alone ([all results](multiplayer-tests.md)).

