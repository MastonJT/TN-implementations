THE LATEST CHANGES BOX OF THE HOME SCREEN, IN THE LOOK OF THE MAP DESCRIPTIONS (2026-12-18)
==========================================================================================

What it does
------------
The box at the bottom right of the home screen ("Current Version: ..." and "What's new: ...") gets the look of the map
descriptions on the loading screen:
  - the same dark panel (ui\core_ui\shaded_dark) instead of the purple bar and the light shade;
  - the same frame with its four corners (ui\core_ui\faded_trim_*);
  - the same fonts: the version as a gold title (SPCLoadingTitle 40) and the changes in SPLoadingScreenText 14.
The box stands 8 units from the right and bottom edges, corners included (in the layout's 1024 x 768 space), and clear of
the main menu's submenus. The menus now open over it: WoL's box is drawn over them.

A long text scrolls. When it does not fit, a thin bar shows at its right: a dark line and a gold thumb. Click on the line,
drag the thumb or turn the mouse wheel over the text. A text that fits shows no bar.

The texts are WoL's own strings, 5000040 (the version) and 5000041 (the changes): write them as until now. At 1920 x 1080
the box shows 19 rows at a time. Keep the text of the changes under 8192 characters: in a longer one the game shows the
line breaks as a written \n. The bar takes a little width from the text, so one line of WoL 1.2.0e's text now ends on the
next row.

The two keys it needs
---------------------
  sliderArt          the thin bar. Without it the game draws its own wide red bar there; it works the same.
  wheelScrollsText   the mouse wheel over the text. Without it only the bar moves the text.
Without our DLL everything else of the box works as it is. The script writes both keys (see below); Engine Ext Manager turns
them on with the pack.

Installing
----------
  python apply_fix.py "<WoL folder>"             applies it, with a backup in <WoL folder>\changelog-box-backup
  python apply_fix.py "<WoL folder>" --check     says whether it is applied
  python apply_fix.py "<WoL folder>" --restore   puts the box back as it was (byte for byte)
  --no-cfg, with any of them, leaves every cfg file alone.

File it changes: data\uipregamenew.xml, the three gadgets "Current version", "latest changes" and "latest changes
background" only. They move inside the main menu, which would take the bar's clicks otherwise.
Files it adds: art\ui\uhc\changelog_track.ddt and changelog_thumb.ddt, the bar's two pictures (ours).
Keys: engine-ext\engine-ext.cfg when the folder has an engine-ext folder, else Startup\wol.cfg.

With the campaign pack, which replaces this file whole: apply the campaign pack first, then this one. Engine Ext Manager
does it in that order.
