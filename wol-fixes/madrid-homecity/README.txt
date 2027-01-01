MADRID, THE SPANISH HOME CITY, FOR WARS OF LIBERTY: TEST VERSION (2026-12-31)
=============================================================================

What it does
------------
The Spanish home city goes from Seville to Madrid (request #156). No DLL key is needed.

  Tab in Customize         It was                 It stands
  Palacio Real             Colonial Office        over the terrace, on the right
  Cuartel de la Montana    Torre del Oro          behind the station
  Ermitas de San Antonio   Cathedral              two twin hermitages by the river
  Puerta de San Vicente    Manufacturing Plant    in the place of the fountain, facing the water
  Estacion del Norte       Harbor                 behind the gate

The Estate has no tab in the game, so it stays as WoL has it. The galleon and the harbour are gone: a steam aviso
lies at a new pier and floats. Units of a shipment muster at the Cuartel and march past the gate to the aviso.
Tall houses stand on both quays, before the hermitages and beside the gate, and make a street with the hermitages and
the station. They are closed on every side.
Each of the five buildings has its own camera, 4:3 and widescreen, with the whole building in the part of the screen
that the cards and the Customize panel leave free. Spanish flags fly from the poles of the Cuartel and
the palace, and smaller ones from the station's two domes.
The station stands at 0.8 of its first size since 2026-12-28, drawn in towards its corner by the ramp, and the block of
three tall houses beside it stands closer to it.
Since 2026-12-30 the gate stands at 0.8 of its first size too, with its round island, flowers and the ground people walk on
drawn in around it. The houses between the gate and the water have floors a quarter taller on the same plan, the block on
the far quay has the red tiles of the Cuartel (its turrets keep their slate), and some roofs of the painted city behind
it, on the left, are slate.
Since 2026-12-31 the quay's boardwalk is 3 m wide on both sides of the corner by the pier: the post, the wall and the
balustrade stand 2.7 m further out, and the pier's root, two bollards and the rocks beside it moved with them.

Trams and carriages (since 2026-12-29): a horse tram on two dark iron rails, from the hermitages to the gate, along the
quay's balustrade and back before the palace, in one wide loop; and a black brougham, on the streets and on the ramp between the station and the palace. A lacquered brougham and a
hansom cab are to unlock (until 2026-12-31 a red, a green and the lacquered one drove there from the start). All of them leave the city by its west end, and the carriages also behind the palace, and come
back. They follow a timetable of five minutes, so they never meet. (Until 2026-12-31 a vehicle slid out of place, or
sank into the street, for a quarter of a second when it stopped; their clips hold the last place now. And what the
player unlocks appears where the timetable has it: the electric tram used to begin its way again and then jump.) The townspeople let them pass, each in their own way: they wait on the
pavement, cross while there is time, or step out of the way (since 2026-12-31); so do the units of a shipment, which then go on
to the ship. The sign says "WoL Trams Co.", so that another city can use the same tram.

Townspeople (since 2026-12-30, asked for by JTMaston). These do not belong to Madrid alone: every city that shares the game's
European townspeople gets them. The units keep their names; only their model and texture are new.
  PeasantMale         a worker with a flat cap. The game shows this unit's name nowhere, so there is no text to change to "Worker".
                      The street seller (PeasantVendor) and the Aztec and Sioux peasants keep the old art
  MiddleClassMale     a grey coat, a waistcoat and a homburg
  MiddleClassFemale   a walking dress in plum and a straw hat
  TechGuy             the man who brings the techs of a shipment: a scholar's red gown and square cap; his books are the game's
  FoodCrate, WoodCrate, GoldCrate   the men who carry the crates, the logs and the chests of a shipment: the worker, with the
                      game's own loads and clips
  UpperClassKid       new, to unlock at the Cathedral's tab from level 0, in Madrid and in London: two to four children in sailor suits
  ColdstreamGuard     the guard for London's "Musketeers", to unlock at the Academy's tab from level 5, with the same name and text on
                      the screen. A unit of its own, because Australia and Denmark have London's old one, redmusketeer, in their cities:
                      there it stays as it was. A British city saved with the old musketeers on keeps them
The passengers of both trams are these people too, with a lady in green, and their drivers wear a dark blue uniform and a cap. The
coachman of the carriages is an older man with grey whiskers, all in black, with a top hat.

What the player can unlock in Madrid:
  - an electric tram instead of the horse tram, with the iron poles and the wires it runs under, a second brougham, of lacquered
    wood, and a hansom cab, all three at the
    Puerta de San Vicente (Manufacturing Plant). The line is a unit of its own, madrid_tram_wires, and nothing else needs it: to take
    it out, delete the three lines of madrid_city.xs that name gWires;
  - a red and yellow bunting for each building;
  - Royal Guards: two halberdiers at the gate of the Cuartel, and two at the palace, in the uniform and the gala tricorne
    of WoL's Guard Alabardero (the pack has its own copies of both models);
  - Ermita de la Virgen del Puerto: the left hermitage in exposed brick with a dark slate roof;
  - Ermita de San Isidro: the right one with white walls and Spanish shingle roofs;
  - the street lamps of the whole city: Fernandinas instead of Madrid's own. Both sets stand in the same 37 places, many in
    line with the thick pillars of the balustrades. Madrid's own are all single; of the Fernandinas 28 are single, 6 double
    and 3 triple, the last two only where they form no row. None is nearer than half a metre to a tram or a
    carriage. A city saved with the Berlin, Saint Petersburg or Amsterdam lamps of an earlier version shows Madrid's own;
  - the station as the Estacion del Mediodia or the Estacion de Delicias;
  - the Cuartel as the Cuartel de Monteleon;
  - Upper Class Kid, at the Ermitas (see above).
The lamps, and the looks of one building, are one at a time. Seville's colours, planters, statues and signs are out of the list:
they stood where its buildings were. A city saved with some of them on does not show them. The people, the speech
bubble and the morning light stay.

Installing
----------
  python apply_fix.py "<WoL folder>"             applies it, with a backup in <WoL folder>\madrid-homecity-backup
  python apply_fix.py "<WoL folder>" --check     says what is applied
  python apply_fix.py "<WoL folder>" --restore   puts every file back as it was

A mod that already has an older version of this pack among its own files gets this one over it, with the same command: what the old
one added and this one does not have is taken out, and --restore brings the old one back.

A Spanish home city that already exists shows Madrid too, and keeps the name its player gave it.

Files it adds or changes:
  art\homecity\WoL\Spanish\     180 new files: the models, their textures and icons, the scene files and the cameras. No model
                                or texture of WoL is changed: the city uses some of them, read from where they are,
                                and has its own lighter copies of two (madrid_churches, madrid_colony_houses)
  art\homecity\WoL\western\     new files: the vehicles, their horses, drivers and passengers, and the townspeople, for any western city.
                                The horses have a shine map of their own: the game's makes them look like metal in a city's light
                                The clips that carry them along Madrid's streets are among Madrid's own files. The red and the green brougham
                                are here for other cities: Madrid does not use them
  data\homecity\                5 new scripts: madrid_city.xs moves the vehicles, and the other four belong to units
  data\homecityspanish.xml      the city's scene, its script (madrid_city, no longer generic_city), its walkable mesh, the five
                                buildings with their names and cameras, the list of what can be unlocked, and two places for the script:
                                the middle of the city and one far behind the houses, where the locked vehicles go round unseen
  data\homecityprotounits.xml   3 new units, Western_ElectricTram, Western_BroughamWood and Western_Hansom, which tell the script what is unlocked; the
                                visual of the townspeople in new clothes; and the townspeople above that are new units
  data\homecitybritish.xml      what London can unlock: the new townspeople above that London has
  data\homecityprops.xml        new props after the others: Madrid_*, Western_* and the townspeople to unlock. The Spanish_* props stay for the
                                other civilizations that use them
  data\stringtabley.xml and the translations' own: string 36890, the city's name, says Madrid; 33 new strings,
                                690970 to 690994 and 691001 to 691008 (the names of Madrid's buildings in Spanish, the rest in English)

Only the Spanish civilization gets a new city; the others only get the townspeople. Colombia, Central America, Mexico, Peru and the others that share Seville's
cathedral, props or cameras keep them.

Drawing cost
------------
55,932 triangles with the tram's rails (58,829 with the Fernandinas), against 60,133 of Seville; 57,216 with the electric
tram's line. What no camera of the city shows, in its reflection in the water or by its shadow either, is out of the models. The
vehicles with their horses and people come on top while they are in the city: 1,822 the horse tram, 1,257 the electric one
and 1,284 its line, 865 a brougham and 815 the hansom.
Frames a second on the test PC, the mean of three starts each, from the gate's camera (from the palace's): 448 (436) before
the vehicles, 413 (395) with the horse tram and four broughams, 388 (368) with the electric tram, its line, the hansom and the same four.
There are two broughams at most since 2026-12-31. Each model has at most 10,700 vertices, and the sizes are spread, because the game keeps the vertices
of a model in one of a few drawers of its size (8 of 512 KB, 16 of 256 KB, 40 of 128 KB): a larger model is not drawn,
and more models of one size than drawers make the game copy them again every frame.
