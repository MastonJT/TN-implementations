PLAYER COLOR CIRCLES IN THE OPTIONS MENU FOR WARS OF LIBERTY (2026-12-25)
==========================================================================

What it does
------------
A check box in the game's options menu for the DLL key `filledDecals`, and the pictures it needs:

  Options -> Game Options -> In-Game -> "Player Color Circles", with the tooltip "Every player's unit always shows its
  circle in its owner's color, and a selected unit shows it filled. When this is off, only selected units show a circle.
  Takes effect at once."

It is OFF until the player ticks it: the game then works as it always has.

With it on:
  - a unit that is not selected shows the circle that selecting it shows today, in its owner's color;
  - a selected unit shows the same circle filled. In the star of heroes and mercenaries only the star is filled;
  - soldiers, villagers, ships, heroes, wagons and livestock have one, of every player, while they are alive and in
    sight. Buildings, trees, mines, crates and wild animals stay as they are.

The change works as soon as the player clicks OK, also during a match. The choice is kept in uhc-options.cfg next to
UHC.log (engine-ext\ with our dinput8.dll), not in the profile, and is used at every start.

Installing
----------
  python apply_fix.py "<WoL folder>"             applies it, with a backup in <WoL folder>\filled-decals-backup
  python apply_fix.py "<WoL folder>" --check     says what is applied
  python apply_fix.py "<WoL folder>" --restore   takes the pictures, the check box and the cfg line out again

Files it adds or changes:
  art\...\<picture>_filled.ddt  41 new files, one beside each selection picture of WoL's units. WoL's own pictures and
                              anim files are not changed
  data\options.xml            the field OptionFilledDecals, after OptionOverlappingGroups when it is there, else after
                              OptionEasyDragMilitary (or at the end of the first section of Game Options)
  engine-ext\engine-ext.cfg   the line `menuOptions filledDecals`, when no menuOptions line names the key. This file
                              when the folder has an engine-ext folder (our dinput8.dll beside WoL's own uhc.dll, the
                              usual WoL setup)
  Startup\wol.cfg             the same, in its place, when there is no engine-ext folder (our UHC.dll in place of WoL's)

A picture of your own
---------------------
The filled version of art\<picture>.ddt is the file art\<picture>_filled.ddt. For a new selection picture, draw one with
the same size, or make it from the picture with aoe3-blender-tools:

  python tools/make_filled_decals.py "<WoL folder>\art" pictures.txt --out <folder> --level 0.7

pictures.txt (here) is the list these files were made from; add a line with the new picture's name, as the anim file's
<SelectedTexture> has it. A picture with no filled version uses the plain filled circle, and the log says which one.
0.7 is how solid the fill is, from 0 to 1.

The field, if you prefer to add it by hand:

    <field>
        CheckBox
        <name>OptionFilledDecals</name>
        <label>Player Color Circles</label>
        <tooltip>Every player's unit always shows its circle in its owner's color, and a selected unit shows it filled. When this is off, only selected units show a circle. Takes effect at once.</tooltip>
    </field>

The label and the tooltip are free text (a $$<id>$$ string ID works too, as in the other fields). The <name> is fixed.

IMPORTANT: keep the file's Windows line ends (CRLF). A field written with Unix line ends (LF only) in WoL's options.xml
is left off the screen, with no error and no log line. apply_fix.py keeps the file's line ends and encoding.

Good to know
------------
- To start with it ON for a player who never chose, add a line `filledDecals` to the cfg.
- A unit whose anim file gives no <SelectedTexture> has no circle, with the option on or off (the Ninja is one).
- It works beside the packs control-groups and options-menu, in any order.
- It changes only what each player sees on their own PC, so each player may choose. Played so between
  two players on 2026-12-30, in step.
