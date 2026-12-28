Cuetero and Fire Lance as light artillery, for Wars of Liberty

In Engine Ext Manager, open Packs, select Cuetero and Fire Lance as light
artillery and press Apply. The manager turns on two keys for it (below);
without the DLL the pack works too.

WoL's Cuetero and Fire Lance are infantry with a blowgun and borrowed clips.
With the pack both are light artillery and carry the launcher of the Cohete,
with clips made for the body of each one. He carries it on his right shoulder
with its legs folded. To fire, its two front legs stand on the ground, the
tube rests on his shoulder and points up 20 degrees, and he stays so until he
moves. After the shot he lowers the tube, takes a rocket from behind his hip,
pushes it into the muzzle and lifts the tube again. At rest the launcher
stands upright beside him. The Cuetero keeps his hat, and the Fire Lance the
clothes and hats of its Honored and Exalted upgrades.

                                  Cuetero          Fire Lance
Type                              artillery        artillery
Armour against ranged attacks     75 % (was 20)    75 % (was 30)
Ranged damage it can take         480 (was 150)    800 (was 286)
Speed, and to catch up            3 and 5          3 and 5
                                  (were 4 and 6)   (were 4 and 6)

Hitpoints, damage, range, rate of fire, cost, population and training time
stay the same. So both take about three times more ranged fire for the same
150 resources: ARMOUR, at the top of apply_fix.py, is the number to change.

As artillery they get WoL's upgrades and cards for artillery and no longer the
ones for infantry, and what is strong or weak against artillery is so against
them. The upgrades of their own stay. Their two attacks are called
GroundAttack and SiegeAttack, because the artillery upgrades look for those
names. Their editor names and descriptions say light artillery, in English; a
translated text stays as it is.

What they lose: the blowgun, the attack hand to hand (they do not fire at less
than 4 metres, as before, so they cannot defend themselves there), the
formations of infantry, being thrown by a cannon ball, the gesture when they
are hit, and the choice of several deaths and cheers: there is one of each.

groupKeepsPace: several of them chosen together turn and walk on at their pace
after an order, and their walk is steady. It also lets each of them fire at a
far target: without it a few, sent to attack a building from far away, stop a
step short of their range and stand there. It changes where the units go: in
multiplayer every player needs it.

hideInactiveMode takes away the button of their only mode.

The pack replaces cohetero.xml, fire_lance.xml, wolCuetero.tactics and
wolInfantryRangedFireLance.tactics, which only these two units use, and edits
the two units in protoy.xml and six texts in stringtabley.xml. If your copy of
one of them has other changes, the pack refuses it and writes nothing;
MANUAL.md says what to do by hand. It does not need the pack of the Cohete
and the Mussak, and works beside it.

Remove in Engine Ext Manager puts the previous files back.

For console use, keep this folder beside wol-fixes/_common and run
python apply_fix.py <WoL folder>. Use --check to inspect or --restore to undo
the installation. The script does not write the keys: add these lines to
engine-ext/engine-ext.cfg.

groupKeepsPace WOLCuetero WOLFireLance
hideInactiveMode WOLCuetero WOLFireLance
