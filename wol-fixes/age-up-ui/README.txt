Age-up windows (WoL request #151, JTMaston's "Age-Up UIs modals", 2026-12-24)
=============================================================================

The three windows where a player chooses how to age up, in the style of the new minimised interface: the generic one
(European civilizations and revolutions), the native one and the Asian one. It works with the normal interface and with
the minimised one, and with or without the pack min-ui-revamp.

What changes
------------
- The outer container is gone: no golden frame and no board behind the cards. The map shows between them, and a click
  there does nothing, as before.
- Each card is opaque and has round corners. Its ropes and corner knots are WoL's own, laid at their size, not stretched.
- The name on a card is a third bigger (TeamText 16 instead of ChatOutline 12, the same letter). 64 candidates have a second
  line, the side they belong to ("James Wolfe", "New England"): WoL's window left it out for lack of room, this one shows it.
- Accept and Cancel are in a container of their own: black rope, corner knots, dark wood, round corners.
- The title is in the grey stone container in the three windows, with round corners. The native and the Asian one had
  their title on the board.
- The portraits keep the shape they have in their picture: WoL's native ones were a third too wide.
- In a revolution the flag stays inside the ropes of its card.
- The native and Asian cards are two units taller and leave more room for the text: in WoL's Asian window 16 of the
  descriptions lose their end on a screen 768 pixels high. A wonder's picture is smaller for it, in its own shape.

The game itself moves the pieces of the generic window: with one, two, three or four candidates the cards, the title and
the buttons stay centred, and the container of the buttons goes with them.

What it needs
-------------
No key and no DLL: three layouts and one picture. WoL's own files are not changed on disk beyond those three layouts.

Installing
----------
    python apply_fix.py "<WoL folder>"              apply (backup in <WoL folder>\age-up-ui-backup\)
    python apply_fix.py "<WoL folder>" --check      what is applied
    python apply_fix.py "<WoL folder>" --restore    everything back as it was, byte for byte
Or from Engine Ext Manager's Packs tab.

With other packs
----------------
- Politician techs (politician-ui) adds its icons to the generic window: apply this pack first, then that one. To take
  this one out, take Politician techs out first.
- Minimised interface (min-ui-revamp) shares no file with this one.
- Culture UI changes the board and the frame that this pack takes away, so its colours no longer show in these windows;
  the green of the chosen card and the grey of one that is not available still follow it.

Five candidates
---------------
WoL's generic window has four places. mockup\make_pack.py --five <folder> writes one with five narrower places too (request
#62). It is not installed: nothing in WoL uses a fifth candidate today, and with it four candidates are not centred.

Files
-----
    data\*.xml       the three layouts, made from WoL's current ones by mockup\make_pack.py (do not edit them by hand:
                     change mockup\make_layout.py and run it again)
    originals.json   the SHA-256 of WoL's own copy of each (null: WoL has none)
    art\             one picture with every container (1024 x 1024, DXT5 with mips), made of WoL's card and title
    mockup\          the scripts that make both, and the scenes of the previews
