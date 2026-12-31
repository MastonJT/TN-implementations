# Install the Plasencia Mountain Gun by hand

Work on a copy of Wars of Liberty with the game closed. Before editing, back up `data/protoy.xml` and any file that already exists under `art/WoL/units/immigrants/plasencia/` in the copy.

1. Copy [`files/art/`](files/art/) into the game's `art/` directory, keeping its subdirectories. Copy
   [`plasencia500.tactics`](files/data/tactics/plasencia500.tactics) to `data/tactics/`.
2. In `data/protoy.xml`, in the unit `IMPlasenciaCannon`, change `<Tactics>dynamitecannon.tactics</Tactics>` to
   `<Tactics>plasencia500.tactics</Tactics>`, and in its `CannonAttack` change `<ROF>5.000000</ROF>` to
   `<ROF>6.000000</ROF>`: the shot and the reload are made for 6 s. Change `<MaxVelocity>3.0000</MaxVelocity>` to
   `<MaxVelocity>4.0000</MaxVelocity>` and `<MaxRunVelocity>5.0000</MaxRunVelocity>` to
   `<MaxRunVelocity>6.0000</MaxRunVelocity>`, the falconet's speed: the steps are made for it. Nothing else of the unit changes: its `AnimFile` already names
   `WoL\units\immigrants\plasencia\cannon.xml`.
3. Rebuild any compiled `.xmb` file of `protoy.xml` and of the tactics, or move the stale copies out of the game
   folder so the game reads the loose data. Keep them with your backup for removal.
4. Install Engine Extensions beside WoL's DLL and add these lines to `engine-ext/engine-ext.cfg`. The clips that hitch the gun up
   and lay it down where it stands are made for `hitchBehind`: without that line the gun jumps half round as it is hitched up, and the
   second clip never plays. In multiplayer every player needs all of them. If the file already has
   `groupKeepsPace IMPlasenciaCannon inTow 2.5 2.1` or `towTurn IMPlasenciaCannon 70 1.2`, from the pack as it was before 2026-12-31,
   delete those two lines: they keep the guns apart and make them turn slowly.

   ```cfg
   moveStartAnimation IMPlasenciaCannon Bombard Bombard_push_start Bombard_push_stop combat Bombard_push_hurry blend
   keepModeChange IMPlasenciaCannon
   hitchBehind IMPlasenciaCannon 1.74 Bombard_lay
   towBend IMPlasenciaCannon
   fadeAttached IMPlasenciaCannon Bombard_unlimber Bone_mule 1 0 0.90 1.60
   fadeAttached IMPlasenciaCannon Bombard_lay Bone_mule 1 0 0.90 1.60
   fadeAttached IMPlasenciaCannon Bombard_limber Bone_mule 0 1 0.20 0.85
   modeCheer
   ```

Keep the Windows line endings of `cannon.xml`: saved with Unix line endings, the game shows no unit at all (seen
on 2026-12-18).

Place the unit from the Scenario Editor to try it. With Engine Extensions, check the launch log for
`moveStartAnimation: applied`, `hitchBehind: applied` and no `FAILED`.

To remove a manual install, restore the backed-up table, XMBs and configuration, and remove the files you added.

## What it looks like

The start, the march and the stop are filmed in the modding guide, under `moveStartAnimation`; the smoke, the turns and a group beside
falconets, under "The Plasencia Mountain Gun".
