Cohete and Mussak on the shoulder, for Wars of Liberty

In Engine Ext Manager, open Packs, select Cohete and Mussak on the shoulder
and press Apply. The manager turns on two keys for it (below); without the
DLL the pack works too.

Without the pack the launcher of the Cohete and the Mussak stands unfolded
beside the gunner all the time, also when he walks. With it he carries the
launcher on his right shoulder with its legs folded, as the Abus gunner
carries his gun, and has one mode: no Limber and no Bombard. To fire, its two
front legs stand on the ground, the tube rests on his shoulder and points up
20 degrees, and he stays so until he moves. After the shot he lowers the tube,
takes a rocket from behind his hip, pushes it into the muzzle and lifts the
tube again. At rest the launcher stands upright beside him. He cheers as the
game's infantry does, his fist shaken with the whole body.

The sticks of the stand are dark wood with their grain, lashed with jute here
and there.

They move as the Abus gunner does: at 4 metres a second (3 in Limber and 1.2
in Bombard before) and up to 6 to catch up with their group. The Cohete, which
still turned as slowly as a cannon and took as much room as one, also gets his
turn rate and his width. They need no change of mode to fire. Damage, range, rate
of fire and cost stay the same: the shot and the reload last what they lasted
(3 seconds for the Cohete, 5 for the Mussak) and the rocket leaves at the same
moment.

groupKeepsPace: several of them chosen together turn and walk on at their pace
after an order. Without the key they walk round each other to form up again
first, as they did before the pack. It also keeps their walk steady: without
it the game goes back and forth between the walk and the run and starts the
clip again each time. And it lets each of them fire at a far target: without
it a few, sent to attack a building from far away, stop a step short of their
range and stand there. It changes where the units go: in multiplayer every
player needs it.

hideInactiveMode takes away the Limber button, which has nothing to choose.
Without it the button stays there, ticked.

The torch in his hand and the stick of dynamite are gone, because both hands
hold the tube. The third leg of the stand stays folded, because the shoulder
holds that end. The dark blotch under the unit is gone too.

The pack replaces cohete.xml, mussak.xml and coheteHowitzer.tactics, a tactics
file that only these two units use. In protoy.xml it takes the two buttons of
the modes out of both units and gives the Cohete the turn rate and the width
of the Abus gun. Their speed stays the one of your copy. If your copy of one
of them has other changes, the pack refuses it and writes nothing; MANUAL.md
says what to do by hand.

Remove in Engine Ext Manager puts the previous files back.

For console use, keep this folder beside wol-fixes/_common and run
python apply_fix.py <WoL folder>. Use --check to inspect or --restore to undo
the installation. The script does not write the keys: add these lines to
engine-ext/engine-ext.cfg.

groupKeepsPace Cohete Mussak
hideInactiveMode Cohete Mussak
