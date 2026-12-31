Plasencia Mountain Gun for Wars of Liberty

In Engine Ext Manager, install the latest Engine Extensions DLL, then open
Packs, select Plasencia Mountain Gun and press Apply. The unit is the mod's
own IMPlasenciaCannon: the pack gives it its own art and tactics, the
culverin's times and the falconet's speed, and leaves its other statistics,
cost and roster as the mod has them. In tow it goes at 4 (it was 3) and runs at 6
(it was 5); pushed by hand it goes at 2. It fires every 6 s (it was 5), and each
change of mode takes 3 s (it was 2). It is trained in Limber, as the falconet is. A
speed or a rate of fire the team has changed since is kept.

The pack installs a 500-triangle gun with one gunner and a pack mule. The gunner
stands at the gun's left, between the wheel and the end of the trail, breathing,
his weight going from one leg to the other. In Bombard mode the barrel points
about 20 degrees up; it rises by itself while the gun is unhitched and comes
down while it is hitched. To fire he pays a cord out of his fist to the gun,
jerks it and ducks from the shot. The gun rolls back until its wheel is at his
foot, its trail lifts and falls; he takes the wheel and pushes the gun home with
his body. To reload he opens the breech by its handle, takes a charge out of the
pouch on his belt, rams it and shuts the breech. To move he goes round to the
trail's end, lifts it and pushes the gun at a walk, both hands on the trail,
which rises and falls with his steps; when he stops he sets it down and goes
back to his place. Told to move in the middle of a fight, he drops what he is at
and runs to the trail. In Limber mode the mule tows the gun. To be hitched up
the gun stays where it stands: he goes to the trail's end and lifts it, the mule
comes in backwards, straight up to it, and he hooks it on. The team then looks
to the rear, so an order to go back leaves in a straight line and one to go
forward begins with a turn. Unhitched with the Bombard button, the mule trots
off and he lays the gun down where it stands: he lowers the trail, leans on the
breech with both hands and the barrel comes up. It then points to the rear, as it did in tow.
Unhitched by an order to attack something ahead, he swings the trail half a turn
round by hand, so the gun fires at once. Both take 3 s. The mule comes and goes
little by little. It is the game's own Missionary's mule, with its blanket in
the player's colour and its textures read from the game. On the move the mule
trots and the gunner jogs at its side with a hand on the harness. Standing still
they breathe, the mule moves its tail, and now and then he pats it on the back.
Told to go another way, the team turns on the spot as fast as the falconet does,
and the gun bends at the hitch, by up to 65 degrees, and follows it. The gun has
a death for each mode (the gun tips over; in tow the mule rears and falls), a
bored gesture and a cheer. The
selection ellipse is centred on the gun and reaches back to the gunner. The
gun's metal is worn: a dull shine, with a little rust, grime and damage.

The gunner wears the striped uniform with blue cuffs, shoulder flaps and
trouser stripes, a belt with no braces, and JTMaston's jipijapa straw hat:
yellow, with a satin band and the red, yellow and red cockade high on the
right side of its crown.

The manager turns on moveStartAnimation for this unit, with its start and stop
clips, a quick start for a fight, and blend. The gun waits 0.9 s, while he takes
the trail, before it moves, and 0.55 s in a fight. Where the game moves the gun
by itself, blend makes him walk to the trail and back, and step round with the
gun when it turns on the spot to aim. The key takes one line per unit, so another unit's line stays as it is. Without the key
the unit still works: he is behind the trail at once when the gun moves.

In a group, in tow and in Bombard, the guns stand and move as the game's own
cannons do: as close to each other as falconets, with their mules and guns
overlapping a little. Until 2026-12-31 the pack also turned on groupKeepsPace and
towTurn for it, which kept the rows farther apart and made the team turn slowly,
in a curve. Applying the pack takes those two lines out of the configuration
when they are exactly the pack's own; a line that lists other units too, or has
other values, stays.

modeCheer lets its gunner celebrate a battle won: without the key the game does
not find his celebration.

The flame and the smoke of a shot leave along the raised barrel: cannon.xml
attaches them on the muzzle's bone in the shot. The six muzzle_*.particle files
are the game's own small cannon's, each delayed to the shot. As a Particles tag
they came out level, below the barrel.

hitchBehind is what lets the gun stay still while it is hitched up, and while
the Bombard button lays it down; without the key it jumps half round at the end
of the first and is swung round every time in the second. towBend bends the gun
behind the mule at any frame rate, keepModeChange lets a change of mode go on
when a new order comes in the middle of it, and the three fadeAttached lines
fade the mule in and out. All of them but modeCheer change the game's play or go with one that does, so every player
needs the same lines.

Remove in Engine Ext Manager restores the previous files and its managed
configuration. Any superseded XMB caches are backed up with the original XML.
To update an installed pack, use Remove, then Apply the updated pack.

For console use, keep this folder beside wol-fixes/_common and run
python apply_fix.py <WoL folder>. Use --check to inspect or --restore to undo
the installation. Use --no-cfg when installing only the art and data.

See MANUAL.md for the file paths and the one line of protoy.xml for a fully
manual install.
