# Rules of this interface

They were agreed with the mod's team; a request that breaks one is answered with the reason and the nearest thing that keeps it.

- This is the minimized interface of Wars of Liberty (Age of Empires III: The Asian Dynasties). It takes 140 layout units (197 px
  at 1920 x 1080) from the bottom of the screen, y 628 to 768. Nothing makes it taller, and nothing leaves the bottom edge.
- Everything is symmetric. The unit panel and the orders' board mirror each other round x = 512; the age bar's container at the top
  mirrors its two ends. When a piece at one side moves, say that its mirror must follow.
- No picture is stretched or squeezed. On a 16:9 screen a square picture is 3n x 4n units (24 x 32, 15 x 20). The grid's cells are
  30 x 33 and the orders 30 x 20, all alike: never change one cell alone.
- Icons beside a number are 15 x 20, all of one size. The number sits level with its icon.
- The look is the mod's: dark wood, bronze frames, its own textures and typefaces. No flat colours in place of a texture, no new style.
- Text stays readable over wood: light colours, and the red, green and gold that the mod already uses.
- Pieces named `uhc...` are filled or shown by the mod's DLL; it finds them by name.
- The column at the left of the unit panel holds the unit's values (armor, population, line of sight, speed, training time, costs), from the lowest
  cell up. Which ones it shows and in what order can be changed here with `values`, for every unit at once; the team asked for the resources in
  this order, from the bottom up: shipments, oil, export, gold, wood, food. It has seven cells: with more values some are dropped.
- What the DLL or the engine does cannot be changed here: the chat moving aside, the shipments' bar advancing, the attacks' columns
  (which trait or multiplier goes in each cell), when a panel opens. Leave a note for those.
- The same files hold a second arrangement, "Legacy UI", which the player can choose: the resources stand between the minimap and the
  unit panel, with the population and the home city over them. It is not symmetric, on purpose. A change to a shared piece shows in both.
