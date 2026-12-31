OVERLAPPING CONTROL GROUPS IN THE OPTIONS MENU FOR WARS OF LIBERTY (2026-12-25)
================================================================================

What it does
------------
A check box in the game's options menu for the DLL key `overlappingGroups`:

  Options -> Game Options -> In-Game -> "Overlapping Control Groups" (right under "Enable Easy Drag Military"), with
  the tooltip "A unit added to a control group also stays in its other groups. When this is off, a unit is in one
  control group at a time. Takes effect at once."

It is OFF until the player ticks it: the game then works as it always has.

With it on, for example, group 2 can be Skirmishers and Falconets, and group 3 those same Falconets: 2 selects them
all, 3 only the cannons. In the stock game, making group 3 takes the Falconets out of group 2.

  - Ctrl + number still makes that group anew from the selection. The other groups are not touched.
  - "Remove from any group" takes the unit out of all its groups. A unit that dies or changes owner leaves them all.
  - The change works as soon as the player clicks OK, also during a match. Switched off, the groups already made stay
    as they are; each unit goes back to one group when it is next added to one.

The choice is kept in uhc-options.cfg next to UHC.log (engine-ext\ with our dinput8.dll), not in the profile, and is
used at every start.

Installing
----------
  python apply_fix.py "<WoL folder>"             applies it, with a backup in <WoL folder>\control-groups-backup
  python apply_fix.py "<WoL folder>" --check     says what is applied
  python apply_fix.py "<WoL folder>" --restore   takes the check box and the cfg line out again

Files it changes:
  data\options.xml            the field OptionOverlappingGroups, after the OptionEasyDragMilitary field (or at the end of
                              the first section of Game Options if the file has no such field)
  engine-ext\engine-ext.cfg   the line `menuOptions overlappingGroups`, when no menuOptions line names the key. This
                              file when the folder has an engine-ext folder (our dinput8.dll beside WoL's own
                              uhc.dll, the usual WoL setup)
  Startup\wol.cfg             the same, in its place, when there is no engine-ext folder (our UHC.dll in place
                              of WoL's)

The field, if you prefer to add it by hand:

    <field>
        CheckBox
        <name>OptionOverlappingGroups</name>
        <label>Overlapping Control Groups</label>
        <tooltip>A unit added to a control group also stays in its other groups. When this is off, a unit is in one control group at a time. Takes effect at once.</tooltip>
    </field>

The label and the tooltip are free text (a $$<id>$$ string ID works too, as in the other fields). The <name> is fixed.

IMPORTANT: keep the file's Windows line ends (CRLF). A field written with Unix line ends (LF only) in WoL's options.xml
is left off the screen, with no error and no log line. apply_fix.py keeps the file's line ends and encoding.

Good to know
------------
- To start with it ON for a player who never chose, add a line `overlappingGroups` to the cfg.
- The field does something only with `menuOptions overlappingGroups` in the cfg. Without the field, the menu is the
  stock one and the option stays off.
- It works beside the options-menu pack (the range rings' check box), in either order.
- The groups are each player's own, on their own PC. The game sends the other players the same commands with the option
  on or off, so each player may choose. Played so between two players
  on 2026-12-30, in step.
