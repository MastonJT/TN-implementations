# Age-up windows: by hand

This pack replaces three whole layout files, because it moves nearly every piece of them. To keep changes of your own in one
of them, apply the pack first and make your changes on top of its copy: each gadget the game looks for keeps its name.

| File | What the pack changes |
|---|---|
| `data\uipoliticianEuropeandlg.xml` | The generic window (also for a revolution). `PoliticianDlg` has no picture of its own; `PoliticianDlg-Border0` to `Border10` and the three pieces of the title are gone; `PoliticianDlg-TitleParent` holds two new gadgets, `uhcAgeUpTitle` and `uhcAgeUpFooter`; `Politician0` to `3` are opaque, with their card from `ui\ingame\uhc_ageup`; the names use `TeamText` 16; `Size1Politicians` to `Size4Politicians` go from the title to the buttons. |
| `data\uipoliticianNativedlg.xml` | The same for the native window, whose title is now inside `TitleParent`'s stone container; the five portraits have one size and the shape of their picture. |
| `data\uipoliticianAsiandlg.xml` | The same for the Asian window. |

One picture is new: `art\ui\ingame\uhc_ageup.ddt`, with the cards, the titles and the containers of the buttons.

Three things to know when you edit them:

- **The container of the buttons hangs from `PoliticianDlg-TitleParent`.** With one, two or three candidates the game moves the
  generic window's cards, its title and its buttons to the middle, and nothing else. `TitleParent` is one of the pieces it
  moves, so what is inside goes along.
- **A revolution fills the place of the name with its flag.** `PoliticianDlg-Poli0Name` to `Poli3Name` therefore stay inside the
  ropes of the card.
- **The place of a name is at least 43 units high.** On a screen 768 pixels high that is what two lines need; in a lower place
  the game leaves out the second one.

To undo by hand: put back the three copies in `age-up-ui-backup\` and delete `art\ui\ingame\uhc_ageup.ddt`.
