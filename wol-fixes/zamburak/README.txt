The zamburak cannon (request: JTMaston, 2026-11-26)
==================================================

ENGLISH
-------

What it is
- Wars of Liberty's MEZamburak gets a new model and animations.
- The model: the zamburak's camel without its lateral swivel gun. On its withers sits a bronze cannon on a swivel:
  the midfa's barrel cut to 2/3 of its length, at 0.6 of its size. The rider is today's zamburak rider (his model
  and hat by rank, as today). The camel has a dromedary hump under its saddle cloth (the stock camel's back was
  flat), and the rider sits on it.
- One unit with two modes, as the stock field guns (data\tactics\zamburakCannon.tactics):
  - Limber (as trained): it goes at WoL's own speed, 5 and 7 running (7.5 and 9.5 in 0.14.0). It walks, trots and runs with the gun angled down beside the camel's neck, the rider's
    left hand on its cascabel. It cannot fire. An attack order unlimbers it first.
  - Unlimber (4.0 s since 2026-12-25, 6.67 s before): the camel lies down, kneeling with its belly on the ground and its
    legs folded under it, and turns its neck aside. Meanwhile the artillerist, still in the saddle, bends to the holster,
    draws his linstock and swings the gun out over the camel's right side (+90, square to its spine). Then he gets off on
    the left and stands at his station behind the breech. With the DLL of 2026-12-25 or later the camel first turns on its
    feet to put its right side to the target, in quick short steps (0.6 s for 90 degrees, 1.0 s for 180), so it lies down
    ready to fire; with an older one it lies down the way it came and turns lying (1.9 to 2.9 s).
  - Bombard: it moves slowly (2 a second; see "Deployed, it walks" below). To fire (2.0 s) he touches the vent
    with the hot red tip of his linstock, a short
    plain stick, at 0.70 s. The fuse burns on the vent with sparks and a thread of smoke while he takes the
    stick away and turns his head aside, and the gun fires at 1.40 s. The muzzle jumps 15 degrees and the
    kneeling camel rocks 4 degrees away from the shot; both settle before the reload.
    To reload (4.0 s since 2026-12-27, 3.0 s before) he sticks the linstock in the ground and pushes the gun round
    through its back until the muzzle points at him. He takes the ball from the pouch at his hip, shows it over the
    muzzle and pushes it in by hand, in one go (the powder charge before it is gone, and the ball is the bore's size).
    Then he pushes the gun back to its rest and takes the linstock up.
    The kneeling camel is alive meanwhile: it breathes, ducks its head with its ears back at the shot, and in the
    reload chews its cud, flicks its ears and turns its head to watch the gun. Left idle, it looks at the artillerist,
    lays its head on the ground or shakes off flies.
  - Limber (5.5 s, the limber button): he swings the gun back to its travel pose, puts the linstock in its holster,
    gets on, and the camel rises.
  - Deaths: unlimbered, the camel rolls onto its side with the cannon and he falls back. Limbered, three of today's
    camel deaths play on a model with the cannon built in. The other five drove the cannon into the ground and are not
    played.
- With the turretArc key, the gun turns on its swivel from +30 to +150 to a target inside that arc; he stays at his
  station and reaches the turned vent. A target outside the arc turns the camel until it sits at +90. Without the
  key the camel turns its right side to the target.
- That turn (2026-11-27, the DLL of that day or later): the camel rises with its rump high, turns on the spot in
  unhurried steps (its four legs once every 60 degrees, the hind and then the front one of each side, the planted hooves
  never sliding) and lies down again; the artillerist turns to face his way, walks round beside it, hands on his hips,
  and takes his station again. 0.45 s up, 90 degrees a second, 0.45 s down: 1.9 s for 90 degrees, 2.9 s for 180.
  It does not fire until it has knelt again. An older DLL turns it at once, lying.
- Deployed, it walks (2026-11-27, JTMaston: "A slow moving animation is needed for deploy mode. Maybe the gunner
  pushing against the camel and barely moving it"; the DLL of 2026-11-27 or later): the Bombard tactic moves at
  speedmodifier 0.4 (2 of 5; 1.25 until 2026-12-27) and plays the deployed idle as its walk. Over it the turretArc key shows the aim file's WALK
  section: the camel rises rump-high as in its turn, walks as a camel does, by the side (the hind and then the front leg
  of one side, a stride of 1.6 every 0.8 s), the artillerist at its left flank leaning in, his left palm and shoulder on it and
  the linstock low in his right hand, and it lies down again when it stops. The steps follow the way it has gone, so a
  planted hoof stays put at any speed; a new course is shown turning at 120 degrees a second. Without the key (or with
  an older DLL) the kneeling camel slides along.
- The shot's smoke (2026-11-27, JTMaston: "the gun seems to be emitting the smoke rotated by 90 degrees"): the game's
  small cannon smoke (its smallCannonMuzzle set) is attached on the gun's muzzle in the shot, delayed to it, and leaves
  along the barrel whichever way the gun is turned. As the Particles tag it was, the game blew it the way the camel
  faced.
- Round 5 (2026-11-28, JTMaston: "Smoke puffs and sparks are still being pumped out 90 degrees away" and "it should
  use the falconet's"; approved by the user in game): the shot is the falconet's Cannonball. The smoke leaves down the
  barrel turned to its target too: the DLL of 2026-11-28 or later shows the gun's launch bone aimed from the start of
  the shot (an attached effect takes its bone's direction when the clip starts, when the gun is still at its rest after
  the reload). With an older DLL the smoke of a turned shot leaves at the rest's angle.
- Made with aoe3-blender-tools tools/make_zamburak.py (models, clips, every file checked by the game's
  granny2.dll). Every clip passed its check_anim.py:
  - the new clips: 0 failures of 1222 checks;
  - the unlimbered death: 0 of 80;
  - the limbered deaths: 0 of 179.
  Those checks include palms not behind the shoulders, the camel's head and neck clear of the barrel, crossed
  feet, the weapon not into the ground at death, prop sizes against the man, and the camel lying in the kush.

How far apart a group stands (2026-12-27, the user's choice)
- MEZamburak's obstruction radius goes from 0.49 to 0.99, the gatling camel's and the falconet's. At 0.49 a group of 12
  stopped 0.9 m from each other and the gunners stood inside the next camel. Now both camels keep 3.1 to 3.5 m on the
  move. It is one number for both modes: a group takes more room in Limber too, and a shot with an area hits fewer of
  them. To keep WoL's, put 0.4900 back in <ObstructionRadiusX> and <ObstructionRadiusZ>.

A PROPOSAL FOR WARS OF LIBERTY'S TEAM: the ROF and the damage
- The pack sets MEZamburak's CannonAttack ROF from 4.0 to 6.0. That is the fire (2.0 s) and the reload (4.0 s) as
  animated. Until 2026-12-27 it was 5.0, with a reload of 3.0 s that looked hurried.
- It sets its damage from 35 to 42, so it does as much a second as it did with 35 every 5 s (7). WoL's own zamburak,
  with 35 every 4 s, does 8.75: 52.5 would match it.
- Keep a shorter ROF instead and the game cuts the reload short. Tell us the numbers you want and we fit the reload to
  them.

Files it adds
  art\WoL\units\cavalry_ranged\zamburak_cannon\
      zamburak_cannon_camel.gr2        the zamburak's camel without its swivel gun; bone_turret on its withers
                                       carries the launch point and the muzzle
      zamburak_cannon_gun.gr2          the cannon, its swivel and fork, the linstock (bone_match: its tip) and
                                       the ball
      zamburak_cannon_camel_dead.gr2   the camel with the cannon (limbered) built in: the limbered deaths
      zamburak_cannon_camel_*.gr2, _gun_*.gr2, _rider_*.gr2   the clips of the camel, the cannon and the rider
      zamburak_cannon_camel_*.gr2.precomp   the tag files of the camel's clips (ATTACHPOINT, HEAD, ...)
      zamburak_cannon.aim              the turretArc key's aim table (version 2: rest +90, +30..+150 every 2
                                       degrees; the artillerist's arm and head for the idle and the shot; the
                                       turn beyond the arc, TURN and RISE)
      zamburak_cannon.xml (+ _gun, _rider)   the anim files
      fuse_sparks.particle, fuse_smoke.particle   the burning fuse on the vent: the game's grenadier's fuse
                                       sparks and smoke (effects\spc\fusesparks, fusesmoke) timed to the shot
      muzzle_*.particle                the shot's smoke, flash and sparks at the muzzle: the game's smallCannonMuzzle
                                       particles (units\artillery\cannon\cannon_small_*) delayed to the shot
  data\tactics\zamburakCannon.tactics  the two modes; the attack carries
                                       <turret tracking="always" maxTurnAnglePerSecond="100">60</turret>, read by
                                       the turretArc key and ignored by the game
File it changes
  data\protoy.xml                      MEZamburak: <AnimFile>, <Tactics>, CannonAttack <ROF> 4.0 -> 6.0,
                                       <Damage> 35 -> 42,
                                       <ObstructionRadiusX> and <ObstructionRadiusZ> 0.49 -> 0.99
The current files (art\WoL\units\cavalry_ranged\zamburak\, zamburakME.tactics) are not touched; ypZamburak and
ypZamburakMansabdar are not changed.

Install
    python apply_fix.py "<Wars of Liberty folder>"              (a manifest and a backup in
                                                                 <folder>\zamburak-backup)
    python apply_fix.py "<Wars of Liberty folder>" --check      (what is applied)
    python apply_fix.py "<Wars of Liberty folder>" --restore    (everything back as it was, byte for byte)
A folder under steamapps is refused unless --force is given.

The turning gun: the turretArc key of the DLL, one line in engine-ext\engine-ext.cfg (our dinput8.dll beside WoL's
own uhc.dll, the usual WoL setup), or in Startup\wol.cfg only if our UHC.dll is used in place of WoL's (the pack does
not edit the cfg)
    turretArc MEZamburak art\WoL\units\cavalry_ranged\zamburak_cannon\zamburak_cannon.aim
Version 2 of the aim file needs the DLL of 2026-11-26 or later. With the gatling camel pack too:
    turretArc GatlingCamel art\WoL\units\cavalry_ranged\gatling_camel\gatling_camel_A55.aim GatlingCamelDeployed art\WoL\units\cavalry_ranged\gatling_camel\gatling_camel_B55.aim MEZamburak art\WoL\units\cavalry_ranged\zamburak_cannon\zamburak_cannon.aim
Only ONE turretArc line counts: a second turretArc line is ignored, so list every unit in this single line.

Four more keys of the DLL of 2026-12-26 or later, optional, in the same file:
    groupKeepsPace MEZamburak
    keepModeChange MEZamburak
    modeCheer
    attackOrderApproach
groupKeepsPace: standing, a group of only these units walks on at its pace after an order instead of forming up again first;
lying down (Bombard) it moves as the game's own cannons do. With the
gatling camels too, list the three protos. keepModeChange: a new order lets the camel go on lying down or getting up
instead of starting again. modeCheer: lying down, the gunner celebrates beside his gun (Bombard_cheer), instead of in
the saddle. attackOrderApproach (all artillery): when the target of an order dies, the
camel takes the nearest enemy in sight, one that needs no turn first.

Known limits
- The camel's rank skins (Veteran, Guard, Imperial) are not carried over: every rank shows the basic camel. The
  rider keeps his rank models and hats.
- Today's rider carried a carbine on his back in some anims (dragoon_gun); the new anims do not show it.

Also changed in MEZamburak (apply_fix.py): <Flag>RotateInPlace</Flag> (so it turns in place when unlimbered, as the
gatling camel and the falconet do), and the unlimber and limber buttons (Tactic4 and Tactic3 on page 9, as the
falconet has them).

TESTED (2026-11-26, a test copy of Wars of Liberty, single player, the DLL of 2026-11-26)
- Two zamburaks against Houses all round, filmed close and checked frame by frame:
  - the unlimber from the button;
  - shots logged with the gun turned from 60 to 140 degrees, the artillerist's stick on the turned vent;
  - targets at 14 to 29 degrees turning the camel until they sat in the arc;
  - the reload's swing;
  - the limber from the button;
  - both deaths: the corpse with the cannon on it fades with no part left in the air, and the stick lies beside
    him when he dies unlimbered.
  - The same scene filmed with the key off as the control.
  - Again with the hump and the kneeling camel: drawn and shaded as the stock camel beside it; from a side camera
    the limbered barrel points 20 degrees down beside the neck and the unlimbered one is level.
- Fixed in the course of the test:
  - the humped camel edited in the game's packed vertex format was not drawn at all; it is written in the plain
    skinned format of the game's other unit meshes;
  - the rider was missing (his anim file was cut inside an attachment);
  - the cannon stood in the air while an unlimbered corpse faded (now a dead model of its own);
  - apply_fix.py writes the tactics with CRLF whatever the checkout gave (with LF the AI would stop compiling).
- The turn beyond the arc (2026-11-27, approved by the user as a script, a stop-0 sketch and three previews;
  check_anim.py 0 failures for turns of 60, 75, 90 and 180 degrees each way; in game, WoLReal4, the new DLL, single
  player): Houses created and destroyed round it every 20 s, 12 turns of 90 and 180 degrees: the rise, the steps, his
  walk and the settling seen frame by frame, no shot during a turn (logged), and killed mid-turn. Only the aim file
  changed (TURN and RISE appended; every byte before them as before).
- The shot, round 3 (2026-11-26, JTMaston: a slower fuse, more recoil, fuse sparks on the vent; approved by the
  user as a preview; check_anim.py 0 failures; in game, WoLReal8, the DLL of 2026-11-26, single player): the
  sparks seen on the vent from the touch to the shot with the gun at 35 to 150 degrees, off in the reload; the
  first shot 1.40 s after the gun is laid; ROF 5.0 measured (5.00 s between shots); the shot's smoke and flash
  at the muzzle at every yaw (before, they burst at a fixed spot ahead of the camel: the shot's tag file lacked
  LAUNCHPOINT); the ball seen over the muzzle; the camel's tail and head moving.
- Deployed, it walks, and the smoke along the barrel (2026-11-27, approved by the user as a preview; check_anim.py
  0 failures of 176 for the walk; in game, WoLReal8, the DLL of 2026-11-27, single player): orders of 3 to 20 m and
  turns of 90 and 135 degrees, each walk logged; the rise, the steps, the artillerist pushing and the settling seen
  frame by frame; then shots with the gun turned 40 degrees from its rest, the flash and smoke along the barrel. The
  control (the key off): the kneeling camel slides and snaps to each course. A 2-minute skirmish: the AI played.
- A second look at the animations (2026-12-24, asked for and approved by the user as sketches, a beat list and
  previews; every clip is rebuilt):
  - lying: the camel goes down on its front knees first, then its rump, and up the other way; its rump and thighs lie
    on the ground (they stood in the air); its tail, a stiff board fixed to the hips before, hangs and sways;
  - alive: the lying idle lasts 8 s (it chews, breathes, looks about); left idle, it plays one of three gestures (it
    turns to the artillerist, who looks at it; it lays its head on the ground and rests; it shakes off flies);
  - limbered, the rider moves too in the three bored clips. The game showed only one of those three and one of the
    four cheers: the anim files repeated the name, and the game keeps the last one alone. Now it picks among them all;
  - killed lying down, it shakes its head and rolls onto its side, away from him; limbered, his linstock lies on the
    ground (it hung in the air);
  - the steps that slid (the reload's, the climb off and on) are gone.
  In game (2026-12-24, a test copy, single player): unlimbering, the fuse, the shots with the gun turned, the reload,
  the turn, the walk, the idle, the three gestures and the death, seen frame by frame; limbered, getting up, the walk,
  the three bored clips, the four cheers and the death. Then 200 s of a skirmish against three European AIs, with no
  script error.
- The hind legs, lying down (2026-12-27, the user: the right hind leg looked broken and at times it floated; approved as
  previews, as a film and in game). Only in Bombard:
  - each hind hoof lay back to front and the right one stuck out from under the camel; now both rest on their soles and
    do not rise with the breath or the shot (the camel's lying clips are rebuilt; his and the cannon's are the same);
  - the steps of the walk and of the turn asked the hind legs for more than they reach; now it steps by the side;
  - it lies down from the very point of its step it stopped at (the aim file's DOWN sections). This needs the DLL of
    2026-12-27 or later; an older one plays the new walk and lies down the old way.
  check_anim.py: 0 failures. In game (a test copy, single player): every animation in Bombard, killed lying, walking and
  in the middle of a turn, a turn ordered as it stops and a move ordered in the middle of a turn, seen frame by frame;
  12 beside 12 gatling camels, in both modes. Known: the game moves it from the moment of the order, so it slides a
  little in the 0.6 s it takes to rise.
- The slower reload and the ball alone (2026-12-27, the user: the reload went by too fast and he reached into the gun
  several times; chosen from three speeds side by side). Only in Bombard: the same gestures over 4.0 s instead of 3.0,
  no powder charge, and a ball the size of the bore. check_anim.py: 0 failures. In game (a test copy, single player):
  every animation in both modes but the cheer in Limber, which did not come up; the reload seen frame by frame from two
  sides. By the game's clock, 5.92 to 5.99 s between shots and 3.97 s of reload.
- Not tested: an attack order (right click) unlimbering it. The bed could not aim a real click; the tactics are the
  stock pattern (GatlingCamel, falconet). Also not tested: the AI with the pack.
- Played between two players on 2026-12-30, in step.

Beside WoL's own uhc.dll (tested 2026-11-27)
--------------------------------------------
WoL's uhc.dll (c070d138, WoL.dll loaded by preloadDll), our dinput8.dll 0.6.0, the packs applied with their
apply_fix.py (the scripts that write a key put it in engine-ext\engine-ext.cfg by themselves; the other lines were
added there by hand), at the main menu, engine-ext\engine-ext.log (24 keys applied, 1 FAILED of all the packs'
keys):
  turretArc                  applied (the line of both packs: GatlingCamel, GatlingCamelDeployed,
                             MEZamburak, each aim file read); in a scenario (2 GatlingCamel,
                             1 GatlingCamelDeployed, 1 MEZamburak against 4 Skirmishers), hooks
                             reached: turretArc facing (0x48AA9F), attack state (0x48A65A), launch
                             (0x4995D5)
