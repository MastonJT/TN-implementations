# Install the Cohete and Mussak animations by hand

Work on a copy of Wars of Liberty with the game closed. Back up `art/WoL/units/artillery/cohete/cohete.xml`,
`art/WoL/units/artillery/Mussak/mussak.xml`, `data/tactics/coheteHowitzer.tactics` and `data/protoy.xml` first.

1. Copy the `shoulder_*` files of [`files/art/`](files/art/) into the game's `art/` directory, keeping their subdirectories.
2. Replace [`cohete.xml`](files/art/WoL/units/artillery/cohete/cohete.xml) and
   [`mussak.xml`](files/art/WoL/units/artillery/Mussak/mussak.xml) with the pack's. Every animation of the two files
   changes, so if yours have other changes, add yours to the pack's files.
3. Replace `data/tactics/coheteHowitzer.tactics` with [the pack's](files/data/tactics/coheteHowitzer.tactics). It has one tactic,
   `Limber`, not active, in place of `Limber` and `Bombard`; the action `CannonAttack` is as it was. Keep that name: the game asks artillery
   for a tactic called `Limber` when it is sent more than 50 m away, and a unit without one stands still.
4. In `data/protoy.xml`, take these two lines out of the units `Cohete` and `Mussak`:

   ```xml
   <Command column="0" page="9">Tactic4</Command>
   <Command column="1" page="9">Tactic3</Command>
   ```
5. In the same file, give `Cohete` the turn rate and the width of the `AbusGun`: `<TurnRate>` 18.0000 (3 before),
   `<ObstructionRadiusX>` and `<ObstructionRadiusZ>` 0.4900 (0.99 before). The speeds of both units stay as they are.

Keep the Windows line endings of the files. With Unix line endings the game shows no unit, and a tactics file can
stop the AI from compiling. Rebuild any compiled `.xmb` file beside them, or move the stale copies out of the game folder.

For the rest, install Engine Extensions beside WoL's DLL and add these lines to `engine-ext/engine-ext.cfg`:

```cfg
groupKeepsPace Cohete Mussak
hideInactiveMode Cohete Mussak
```

- `groupKeepsPace`: a group of them turns without forming up again first, and their walk is steady. Each one also starts its attack on a far target as
  infantry does; without it a few stop a step short of their range and never fire.
- `hideInactiveMode`: no `Limber` button.

The first changes where the units go, so in multiplayer every player needs the same line. The models
and clips work without either of them.

Place a `Cohete` and a `Mussak` from the Scenario Editor to try it.

To remove a manual install, restore the four files and delete the `shoulder_*` files.
