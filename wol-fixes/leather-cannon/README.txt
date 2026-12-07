Cuban Leather Cannon for Wars of Liberty

In Engine Ext Manager, install the latest Engine Extensions DLL, then open
Packs, select Cuban Leather Cannon and press Apply. In the Scenario Editor,
place Leather Cannon under Units. Its faction training roster is supplied by
the receiving mod.

The pack installs the cannon, projectile, icons, animations and the Bombard
tactic. The gunner sets down his rammer in half a second, pushes with both
hands and retrieves it on arrival. The two death variants are weighted 80/20.

The manager turns on moveStartAnimation for this cannon. The engine supports
one entry for this key, so clear a conflicting configuration before applying.
Remove in Engine Ext Manager restores the previous files and its managed
configuration. Any superseded XMB caches are backed up with the original XML.

For console use, keep this folder beside wol-fixes/_common and run
python apply_fix.py <WoL folder>. Use --check to inspect or --restore to undo
the installation. Use --no-cfg when installing only the art and data.

See MANUAL.md for the file paths and XML merge steps for a fully manual install.
