# Make the Cuetero and the Fire Lance light artillery by hand

Work on a copy of Wars of Liberty with the game closed. Back up `art/WoL/units/artillery/cohetero/cohetero.xml`,
`art/WoL/units/infantry_ranged/fire_lance/fire_lance.xml`, `data/tactics/wolCuetero.tactics`,
`data/tactics/wolInfantryRangedFireLance.tactics`, `data/protoy.xml` and `data/stringtabley.xml` first.

1. Copy the `shoulder_*` files of [`files/art/`](files/art/) into the game's `art/` directory, keeping their subdirectories. Both units
   use the one `shoulder_launcher.ddt` of the `cohetero` folder.
2. Replace [`cohetero.xml`](files/art/WoL/units/artillery/cohetero/cohetero.xml) and
   [`fire_lance.xml`](files/art/WoL/units/infantry_ranged/fire_lance/fire_lance.xml) with the pack's. Every animation of the two files
   changes, so if yours have other changes, add yours to the pack's files.
3. Replace [`wolCuetero.tactics`](files/data/tactics/wolCuetero.tactics) and
   [`wolInfantryRangedFireLance.tactics`](files/data/tactics/wolInfantryRangedFireLance.tactics). Each has one tactic, `Limber`, not active, in
   place of the four of infantry, with the attacks `GroundAttack` (`VolleyRangedAttack` before) and `SiegeAttack` (`BuildingAttack` before).
   Keep the three names: the game asks artillery for a tactic called `Limber` when it is sent more than 50 m away, and a unit without one
   stands still; WoL's artillery upgrades look for the names of the attacks.
4. In `data/protoy.xml`, in the units `WOLCuetero` and `WOLFireLance`:

   | Line | Before | After |
   |---|---|---|
   | `<FormationCategory>` | `Ranged` | `Protected` |
   | `<MaxVelocity>` | 4.0000 | 3.0000 |
   | `<MaxRunVelocity>` | 6.0000 | 5.0000 |
   | `<Armor type="Ranged">` | 0.2000 (Cuetero), 0.3000 (Fire Lance) | 0.7500 |
   | `<PhysicsInfo>dude</PhysicsInfo>` | there | out |

   - Take out the types `AbstractInfantry`, `AbstractWoLInfantry`, `AbstractHeavyInfantry`, `AbstractSiegeTrooper`,
     `AbstractCavalryInfantry`, `AbstractRangedInfantry`, `AbstractWoLRangedInfantry` and `AbstractGunpowderTrooper`, and add
     `<UnitType>AbstractArtillery</UnitType>`.
   - Rename the `<ProtoAction>` `VolleyRangedAttack` to `GroundAttack` and `BuildingAttack` to `SiegeAttack`, with their numbers as they
     are, and take out the other six.
5. In `data/stringtabley.xml`, the editor names (9000902 and 83392) and the descriptions (9000903, 9000904, 83393 and 83394). The new
   texts are in `TEXTS`, at the top of [`apply_fix.py`](apply_fix.py).

Keep the Windows line endings of the files. With Unix line endings the game shows no unit, and a tactics file can
stop the AI from compiling. Rebuild any compiled `.xmb` file beside them, or move the stale copies out of the game folder.

For the rest, install Engine Extensions beside WoL's DLL and add these lines to `engine-ext/engine-ext.cfg`:

```cfg
groupKeepsPace WOLCuetero WOLFireLance
hideInactiveMode WOLCuetero WOLFireLance
```

- `groupKeepsPace`: a group of them turns without forming up again first, and their walk is steady. Each one also starts its attack on a far target as
  infantry does; without it a few stop a step short of their range and never fire.
- `hideInactiveMode`: no `Limber` button.

The first changes where the units go, so in multiplayer every player needs the same line. The models
and clips work without either of them.

Place a `WOLCuetero` and a `WOLFireLance` from the Scenario Editor to try it.

To remove a manual install, restore the six files and delete the `shoulder_*` files.
