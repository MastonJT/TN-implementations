# #125 "Double gathering": survey G0 (agent G, round of 2026-12-06, written 2026-11-30)

JTMaston: "We would like to have a way to allow a building to have two resource inventories of different resource types,
and have a flag that would allow gatherers to collect from both at the same time."

**Built after JTMaston's answers (G1, 2026-11-30): see the modding guide, section `gatherBoth`, and [`reply-to-maston-20261206-G.txt`](https://github.com/Gorgorito12/things-new/blob/004004db9fd569046fd24b4dfe0a562a33179d96/wol-fixes/reply-to-maston-20261206-G.txt). The split rate, the pens and the `Data` / `Data2` finding replaced parts of the proposal below.**

Stage 0 only: REA and reading, no game run, no code. The findings with their evidence are in
[`docs/engine-symbols.md`, "Two resources in one inventory, and what a gatherer takes"](../../docs/engine-symbols.md#two-resources-in-one-inventory-and-what-a-gatherer-takes-for-wol-125-double-gathering-survey-g0-2026-11-30)
(REA bundle `rea/evidence/age3y-b1a1dab7/r1206-g-double-gather.json`). Nothing below was seen in game: [O] is observed in
the exe's code or in WoL's data, [I] inferred, [?] unknown.

## 1. What the engine does today

**The inventory.** [O] A unit's inventory is one list with an entry per resource (8: Gold, Wood, Food, Fame/oil,
SkillPoints, XP, Ships, Trade), not one resource and one amount. Each `<InitialResource resourcetype="X">` tag of a proto
sets one entry, so a proto with two such tags starts with two resources. WoL already has 13 protos like that
(`LivestockPen`, `ypRicePaddy`, `Ranch`, `Fazenda`, `HuntingLodge`, `NABarn`, ...: Food 999 and Gold 0, with a
`<CarryCapacity>` of 100 for both). **So the "second inventory" exists in stock: no new tag is needed for it.**

**What a gatherer takes.** [O] A Gather action works on **one** resource, `[action+70h]`: the target's "forced" type if it
has one (the rice paddy's `PaddyFood` / `PaddyCoin` switch, through its `ModifyGather` actions), else the resource the
target holds most of, chosen when the order is given. Each gather tick (one per gather animation loop, about 1 s):

- rate R from the gatherer's `<Rate>` line for the target (the first line for its proto or type, whatever its
  `resource=`; with a forced type, the line with that exact `resource=`), with the techs, the Gathering dance, auras;
- amount = R × the loop's length, clamped to what the target holds of that resource;
- the target loses it (not an `UnlimitedSupply` target), × the player's handicap;
- **added straight to the player's stockpile.** [O] There is no carried load and no drop-off in TAD's gathering: a
  gatherer's own `<CarryCapacity>` only matters for units that gather into their own inventory (herdables fattening).
  A target's `<CarryCapacity>` of its main resource must be above 0, or it is never picked as a next target.

**When the resource runs out.** [O] The action ends and the gatherer looks for the next unit nearby **whose largest
resource is the same one** (or that has a forced type). [I] So on a two-resource building whose larger resource is gone,
the gatherers walk away although the other resource remains.

**Auto-gather target choice.** [O] The order and the next-target search both type a target by its largest held
resource (0x4DBEC1). `autoGatherFrom` and `buildingGather` only give the order; they do not choose the resource.

**The AI.** [O] The AI's knowledge base types a resource unit by the same "largest resource" rule (0x8730DD). [I] It
would see a two-resource building as a source of its larger resource and plan gatherers for that one only.

**The displays.**

| Where | What it shows today | Source |
|---|---|---|
| Selection panel, big and minimized UI: the resource row | the largest resource only: name, icon, held / CarryCapacity (or "Infinite") | [O] 0x69AB0F, 0x698E7A |
| `{currentUnitInvList}` in a `formatText` gadget | **every** resource above 0, "N icon" each | [O] FUN_006F6216 |
| `inventoryBars` (our key, Alt) | one bar: fill = total held / total initial (all resources), colour of the largest | how-it-works |
| A villager's gather rate (`showGatherRate`) | the one resource the action takes | how-it-works |
| Home city, deck builder, "View All Cards", tech tree | no unit inventory; [I] nothing to change there (to confirm with screenshots in G1) | — |
| Observer | the same panels, from the `*observer.xml` minimized files | WoL data |

## 2. Proposed design (key `gatherBoth`)

The simplest design that fits the engine: keep everything stock and **add the other resources to the same gather tick**.

**Data.** The building keeps stock tags for its resources, plus one marker:

```xml
<Unit name="SomeEstate">
  <InitialResource resourcetype="Food">2000</InitialResource>
  <InitialResource resourcetype="Gold">1000</InitialResource>
  <CarryCapacity resourcetype="Food">100</CarryCapacity>
  <CarryCapacity resourcetype="Gold">100</CarryCapacity>
  <UnitType>AbstractGatherBoth</UnitType>
</Unit>
```

The marker is an abstract unit type (`src/unittypes.*`, the repo's rule for per-proto markers), so it needs no new
parser hook and `dataLint` knows it. The cfg key `gatherBoth` turns the mechanic on. It works for any number of
resources, not only two.

**Rate: "at the same time" = each resource at its own full rate.** At each gather tick of a gatherer on a marked target,
every resource the target holds above 0 is paid, each at the gatherer's rate for it:

- the gatherer's `<Rate resource="Gold" type="SomeEstate">` line when it has one (the format the stock rice paddy uses);
- else its ordinary `<Rate type="SomeEstate">` line.

With one ordinary `<Rate>` line both resources come at that rate: double income. To split, the modder writes one
`resource=` line per resource (for example 0.25 and 0.25 instead of 0.5). So the choice is in the data, and no cfg mode
is needed. Everything that scales the stock rate (techs on the gatherer, the Gathering dance, the handicap) scales each resource the same way; `resourceGatherAuras` is applied per
resource (a gold aura must not raise the food), which the hook does by asking the aura factor for each resource.

**Carry and drop-off.** None, as in stock: each resource goes straight to the stockpile at each tick, through the same
add the stock tick uses. Herdables and other units that gather into their own inventory are left alone.

**When one inventory runs out.** The empty resource simply stops paying. If the one the action works on (the larger one
at the order) is empty and another remains, the hook switches the action to the remaining one, so the gatherers stay
instead of leaving (stock would send them away, section 1). When all are empty, stock: the action ends, the gatherers
look for another target, and a building with `DieAtZeroResources` dies (stock tests the total).

**Where.** One new hook after the stock stockpile add, at 0x4ED1F3 (10 bytes, `cmp dword [esi+70h],5 / je 6A8CCBh`,
re-executed by the hook; no branch lands inside; the verified `GatherTickAddResource` ends just before it). It runs only
when the stock tick has just paid (the `[player+338h]`, own-inventory and unbuilt-gatherer cases never reach it; a shrine target
pays 0, and the hook then pays nothing either). The take from the target goes through 0x49A5E6, whose head `linkedResource` hooks, so a linked
building is handled as for the stock take. `incomeRates` and `resourceDebt` recognise the gather tick by the return
address 0x4ED1F3; the extra pays are made from the DLL, so the hook reports them to `incomeRates` directly and they are
positive (no debt case). Order in `kFeatures`: after `showGatherRate`, `resourceGatherAuras`, `resourceDebt`,
`linkedResource` and `incomeRates`.

**UI (coverage rules).**

| Screen | Proposal |
|---|---|
| Selection panel, big UI (stat panel) | one more row per extra resource, the stock format ("Gold (icon): 300/100"), after the stock resource row (row end 0x69AE0F, within the 9-row cap) |
| Selection panel, minimized UI | the same row through the shared `AddUnitPanelRow` (0x699456) |
| `{currentUnitInvList}` | nothing to do: stock already lists every resource |
| A selected villager's gather rate (`showGatherRate`'s row and `{currentUnitGatherRateString}`) | both rates, e.g. "0.50/s (food icon) + 0.34/s (gold icon)" |
| `inventoryBars` | no change: the fill is already the total of all resources; a split bar would be new art (image first) |
| Home city, deck, "View All Cards", tech tree | not applicable (no unit inventory); screenshots in G1 to show it |
| Observer | the same panels; checked with the observer's minimized files |

**AI.** No change in the AI scripts. [I] The AI sends villagers for the larger resource and gets the other as extra
income; when the larger one runs out its villagers now stay on the other. To check in G1 (a skirmish against a European
AI with the building, the XS log, the AI's two stockpiles).

**Performance.** One proto type test per paid gather tick (about once a second per gatherer), the loop over the 8
resources only for marked targets. Measured in G1 with `perfprobe.py` (30 gatherers, key on and off).

**Determinism.** Simulation code in the world update, reading only simulation state (no local player, no clock); the
same on every machine.

## 3. Test plan (G1, in a game copy; single player)

1. A test building (a copy of a Mill) with Food 500 and Gold 300, the marker, `<CarryCapacity>` for both; Settlers with
   one `<Rate>` line. Key off: only the larger resource rises (control). Key on: both rise, each at the expected rate
   (rate × gatherers × seconds × handicap), read from the stockpile and the building's inventory in memory.
2. Per-resource lines (0.4 food, 0.2 gold): measured ratio 2 : 1; the primary follows its own line too.
3. Run-out: Food 50 / Gold 200: food stops, the Settlers stay and gather gold, then leave when both are empty; with
   `DieAtZeroResources` the building dies only then. Also an `UnlimitedSupply` variant.
4. A `WorkRate` tech on the Settler, a Gathering dance, a `resourceGatherAuras` gold aura (only gold rises).
5. With `incomeRates` (both incomes shown), `resourceDebt`, `linkedResource`, `buildingGather` (a Market gathering it),
   `autoGatherFrom`.
6. UI: screenshots of every row in the coverage table, big and minimized UI, observer files, and the screens marked n/a.
7. Beside WoL's DLL (engine-ext bed): `applied` and `hook reached` in the log.
8. AI: a skirmish against a European AI with the building on the map: no XS error, the AI gathers it, both stockpiles rise.
9. Save and load while gathering.
10. `perfprobe.py` A/B; the GIF and its key-off control (gatherers selected, still camera, `--perf`).

## 4. Questions for JTMaston (English)

Draft also in [`reply-to-maston-20261206-G.txt`](https://github.com/Gorgorito12/things-new/blob/004004db9fd569046fd24b4dfe0a562a33179d96/wol-fixes/reply-to-maston-20261206-G.txt).

1. Which WoL building is it for (proto name, or the civ), and which two resources and amounts? Finite, or
   `UnlimitedSupply` like a Mill?
2. "At the same time": should each resource come at the villager's full rate (double income), or should the rate be
   split between them? Our proposal lets you choose in the data: one `<Rate type="X">` line gives both at that rate, and
   `<Rate resource="Food" type="X">` / `<Rate resource="Gold" type="X">` lines give each its own rate (the format TAD
   already uses for the rice paddy).
3. When one inventory runs out, should the villagers stay and gather the other one (our proposal), or leave?
4. Who gathers both: every unit that can gather the building (villagers, also the AI's), or only some units? Should a
   building that gathers it (a Market with `buildingGather`) also get both?
5. Should techs be able to change the second resource's rate separately (for example a tech that raises only the gold
   from this building)?
6. The selection panel: one extra line per resource ("Gold: 300/100") is our proposal. Is that enough, or do you want the
   floating inventory bar split per resource too (that would be new art)?
7. Is it fine that the AI sends villagers for the building's larger resource and gets the other one as extra income, with
   no AI script change?
