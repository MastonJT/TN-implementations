# New minimised interface: by hand

This pack replaces whole layout files, because it moves nearly every panel of the minimised interface. To keep changes of
your own in one of them, apply the pack first and make your changes on top of its copy: each gadget keeps WoL's own name,
so an edit that finds a gadget by its name still works.

| File | What the pack changes |
|---|---|
| `data\uimainnew.xml` | The six `SettlerCountDialog-*Min` panels become a bar at the top, each with two children, `-postGW` and `-preGW` (`techGadgets`); in each of those, `uhcBarNew*` and `uhcBarOld*`, the bar and the column of `legacyMinUI`; the place of the age bar and of the objectives button. The `Max` panels are untouched. |
| `data\uiminimappanelnewmin.xml` | The minimap without its box; the flag, the shipments and the menu go to the top; the ring `uhcShipsRing` and the marks `uhcAgeBar`, `uhcNoticeBottom` and `uhcPowersMiddle` of `minUILayout`; a new `uhcPopulation` box; `uhcPopulationOld`, `uhcAgeBoardOld` and the hidden places `uhcLegacy-*` of `legacyMinUI`. |
| `data\uiunitselectionmin.xml` | The unit panel: the cells `unitselectionpanel-uhcStat0..6` and `unitselectionpanel-uhcAttack0..3*`, the names and the owner's colour that `minuirows.xml` names. |
| `data\uicommandpanelnewmin.xml` | The orders row under the grid of buttons, and `uhcMinUILayout`, the gadget that switches `minUILayout` on. |
| `data\uiwonderpowerpanelmin.xml` | The powers' place over the unit panel, one for each (WoL's first two share one). |

The other seven files are new in WoL's folder (the game's own copies are in its archives): the banners, the two training
queues, the home city's header, the trade route and native panels over the grid, and the wooden stat panel, which goes off the screen.

`data\options.xml` is not replaced: it gets one field, `OptionLegacyMinUI`, after `OptionMinimizedUI`, with the file's own line ends.

To undo by hand: take that field out; put back the copies in `min-ui-revamp-backup\` and delete the files `manifest.json` lists as `added`.
