New minimised interface (WoL request #150, JTMaston's "Min UI revamp", 2026-12-21)
=================================================================================

Another design of the minimised in-game interface, with WoL's own wood, borders and icons. Only the minimised
interface changes (Options > minimised interface). The normal one shares some things with it: the age bar and the home
city's header stand a little more to the left there too, and the menu, the wide pictures of patrol and guard and
the small icons are the same files. The observer's interface stays as it is.

What it does
------------
- The resources are a bar at the top left: each resource with its amount and, in brackets, who gathers it. Oil comes in
  with the Great War, export only for the Asian panel, dancers only for the native one; the bar is only as long as the
  resources it has. The banners of the idle villager and of the army groups hang from it.
    click a resource, on its icon or its amount: selects one who gathers it, the next one with each click
    Shift + click: the whole group that gathers it there
    dancers: the ones at the fire pit
  Tribute and diplomacy are in the menu, as before.
- The middle of the top has the age, with a bar of another colour in each age, and the home city's flag: the green
  bar goes round it as the next shipment comes near, and the number beside it is the shipments to send.
- "Legacy UI" (Options > UI Options, under "Enable Minimized UI"; off at the start, at once, also in a match): the resources
  in a column between the minimap and the unit panel, with the home city's flag and the population over them, and no
  military population. The clicks are the same.
- The population is a box of its own at the top right: used / housing, villagers and how many of them are idle,
  military. Villagers and military are population, not a count of units (a click selects an idle one).
- The minimap has no box around it. Its four buttons (chat, flare, filter, explorer) have the wood of the panels.
- The training queue of all buildings is a column at the left (Options > Show Unit Training Queue): units in training in
  green, shipments on their way in yellow, units that a building musters on its own in blue.
  The chat's text stands beside it while it shows something.
- The unit panel: the unit's name, with its owner's colour in a square; the unit's armor by type, population, line of
  sight, speed, train time and cost in a column; its portrait and hit points; and its
  attacks in four columns, Siege, Ranged, Hand and a fourth one for a special attack or a second one of a type. Each
  has the damage, range, rate of fire, area and projectiles, then the multipliers farthest from 1 (the help text of
  any cell lists them all).
- What a building, an animal, a mine or a tree holds, its gatherers, a nursery's count and what it gathers by itself go in
  those columns too, with the resource's name. Villagers and soldiers have it in the corner, under the owner's name.
- The unit's orders are a row under the grid of buttons, and what a building trains or holds a row over it.
- With nothing selected, the unit panel and the grid of buttons are gone and the map fills the screen.

The pictures of patrol and guard are wide ones, and the menu is of dark wood, also in the normal interface.

What it needs
-------------
Our DLL (dinput8.dll beside WoL's own uhc.dll, or our UHC.dll) with these lines, which apply_fix.py writes:
    minUIStats      fills the unit panel (minuirows.xml says how)
    multiplierDecimals   the multipliers as the data has them, 0.25x and not 0.3x (WoL's own DLL does it already)
    minUILayout     the map behind the panels, the panels hidden with nothing selected, the bar of the next
                    shipment, the age bar's colours, the filter button's pictures, the chat beside the queue and
                    the two populations
    menuOptions legacyMinUI   the Legacy UI check box (apply_fix.py adds it to data\options.xml)
    techGadgets     six lines: the bar with oil from the Great War on, without it before

Installing
----------
    python apply_fix.py "<WoL folder>"              apply (backup in <WoL folder>\min-ui-revamp-backup\)
    python apply_fix.py "<WoL folder>" --check      what is applied
    python apply_fix.py "<WoL folder>" --restore    everything back as it was, byte for byte
Or from Engine Ext Manager's Packs tab.

With other packs
----------------
- Minimised unit panel (min-ui), Oil panel and Faith panel edit the same panels: use this pack or those. Engine Ext
  Manager takes them out first. This pack has no faith row and no income per second yet.
- Select fattened livestock adds a button to uimainnew.xml: apply it after this pack.
- Culture UI works on top, but the panels' wood is this pack's own picture, ui\ingame\uhc_panels, lighter than WoL's:
  a family's look needs its own uhc_panels_<suffix>.ddt (and uhc_corners_<suffix>.ddt, the round corners) beside its
  ingame_ui_small_... ones, with the pieces in the same places.

Files
-----
    data\*.xml       the twelve layouts, made from WoL's current ones by mockup\make_pack.py (do not edit them by
                     hand: change the script and run it again)
    originals.json   the SHA-256 of WoL's own copy of each (null: WoL has none, the game's own is used)
    minuirows.xml    what goes in the unit panel, for minUIStats
    art\             the pictures, made by mockup\make_pack.py: WoL's own small icons, each at the same size and centred,
                     some new ones (train time, dancers, patrol, guard, the letters XP), the costs, the ages, the menu and the
                     shipments' bar. The small icons of the resources and of the unit panel have one size and one
                     sharpness; their colours are WoL's;
                     and ui\ingame\uhc_panels, the wood of the panels: WoL's own, lighter where it is nearly black
                     (the age bar keeps WoL's). WoL's textures stay as they are
