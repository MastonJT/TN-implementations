MADRID, THE SPANISH HOME CITY, FOR WARS OF LIBERTY: TEST VERSION (2026-12-27)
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

What the player can unlock:
  - a red and yellow bunting for each building;
  - Royal Guards: two halberdiers at the gate of the Cuartel, and two at the palace;
  - Ermita de la Virgen del Puerto: the left hermitage in exposed brick with a dark slate roof;
  - Ermita de San Isidro: the right one with white walls and Spanish shingle roofs;
  - the street lamps of the whole city: Fernandinas, Berlin, Saint Petersburg or Amsterdam, instead of Madrid's own;
  - the station as the Estacion del Mediodia or the Estacion de Delicias;
  - the Cuartel as the Cuartel de Monteleon.
The lamps, and the looks of one building, are one at a time. Seville's colours, planters, statues and signs are out of the list:
they stood where its buildings were. A city saved with some of them on does not show them. The people, the speech
bubble and the morning light stay.

Installing
----------
  python apply_fix.py "<WoL folder>"             applies it, with a backup in <WoL folder>\madrid-homecity-backup
  python apply_fix.py "<WoL folder>" --check     says what is applied
  python apply_fix.py "<WoL folder>" --restore   puts every file back as it was

A Spanish home city that already exists shows Madrid too, and keeps the name its player gave it.

Files it adds or changes:
  art\homecity\WoL\Spanish\     143 new files: the models, their textures and icons, the scene files and the cameras. No model
                                or texture of WoL is changed: the city uses some of them, read from where they are
  data\homecityspanish.xml      the city's scene, its walkable mesh, the five buildings with their names and cameras, and the
                                list of what can be unlocked
  data\homecityprops.xml        19 new props after the others, named Madrid_*. The Spanish_* props stay for the
                                other civilizations that use them
  data\stringtabley.xml and the translations' own: string 36890, the city's name, says Madrid; 31 new strings,
                                690970 to 691000 (the names of Madrid's buildings in Spanish, the rest in English)

Only the Spanish civilization changes. Colombia, Central America, Mexico, Peru and the others that share Seville's
cathedral, props or cameras keep them.

Drawing cost
------------
61,400 triangles (66,500 with the largest set of street lamps), against 60,133 of Seville; about 430 frames a second
on the test PC. Each model has at most 10,700 vertices, and the sizes are spread, because the game keeps the vertices
of a model in one of a few drawers of its size (8 of 512 KB, 16 of 256 KB, 40 of 128 KB): a larger model is not drawn,
and more models of one size than drawers make the game copy them again every frame.
