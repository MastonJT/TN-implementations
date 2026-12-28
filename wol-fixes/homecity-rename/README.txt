Renaming home cities and heroes (request: MastonJT, 2026-12-27)
===============================================================

ENGLISH
-------

What it is
- The Home City screen (from Skirmish and from LAN) gets a "Rename Home City" button in its options panel. It opens a
  dialog with the names of the home city shown and of its hero, in fields to edit. The button takes the place of
  Customize in a home city that has nothing to customize, and the panel's buttons are centred.
- A civ that starts with two heroes has a field for each (in WoL 1.2.0e: Indians, Japanese and Koreans); the others have
  one. The Chinese have one: their second unit is a disciple with no name of its own in the home city.
- "Use Random" puts another name of the civ's list in the field: the list is the civ's in data\randomnamesy.xml, the one
  the game uses when a home city is created.
- OK (or Enter) saves the home city file at once. Cancel (or Escape) changes nothing. Tab goes to the next field. A name
  cannot be empty and holds up to 20 characters: letters, numbers, spaces and - ' . (an & would damage the player's
  profile: the game writes the name there without escaping it).

What it needs
- Our dinput8.dll (Engine Ext Manager) or UHC.dll with the key:
    homeCityRename          the Rename button and its dialog
  Without the key the two layouts are never read. Without the pack the key adds nothing: it logs that once.

Files it adds
- data\uiHomeCityRenameButton.xml: the button. Its name, HomeCityRename-Open, is fixed; the place, the size, the art and
  the texts are free.
- data\uiHomeCityRename.xml: the dialog. The names of its gadgets are fixed (HomeCityRename-CityText, -HeroText,
  -Hero2Text, -HeroRandom, -Hero2Random, -Second, -Message, -Characters, -OK, -Cancel, -Column); the rest is free.
  HomeCityRename-Second holds everything of the second hero and is hidden for a civ with one. HomeCityRename-Column is
  not drawn: it gives the rows in which the panel's buttons are centred.
- No file of the game or of WoL changes.
- The cfg: a line `homeCityRename`, in engine-ext\engine-ext.cfg when that folder exists, else in Startup\wol.cfg.

Install
- python apply_fix.py "<WoL folder>"           apply (backup in <WoL folder>\homecity-rename-backup)
- python apply_fix.py "<WoL folder>" --check   say whether it is applied
- python apply_fix.py "<WoL folder>" --restore take the files out again and put the cfg back
- A folder under steamapps is refused unless --force is given. --no-cfg leaves the cfg alone.

Good to know
- The file keeps its name: sp_Delhi_homecity.xml stays that after the city is called something else. The game then
  refuses to create a new home city called Delhi, because that file exists.
- Civs with no names of their own in randomnamesy.xml (UnitedStates, Australians, Canadians, Tawantinsuyu) get the
  game's default ones, as when their home city is created. Own names go under <protounit> Explorer, one <civ> each.
- Zulu, Ethiopians and Egyptians have one name in the list, so Use Random does nothing once the field shows it.

Tested (2026-12-27, one copy, minimized interface)
- British, Indians, Koreans, Chinese, Ethiopians and Australians: the right fields, Use Random, OK, Cancel, the keys, and
  the names after a restart. In a match the British explorer and both monks of the Indians and Koreans show their names.
- A LAN game hosted alone with an AI: the names in the lobby's tooltip and on the units.
- Not seen: a game between two people, the Japanese, other resolutions.

ESPAÑOL
-------

Qué es
- La pantalla de la ciudad metrópoli (desde Escaramuza y desde LAN) tiene un botón "Rename Home City" en su panel de
  opciones. Abre un cuadro con los nombres de la ciudad metrópoli mostrada y de su héroe, en campos que se pueden editar.
  El botón ocupa el sitio de Customize en una ciudad que no tiene nada que personalizar, y los botones van centrados.
- Una civilización que empieza con dos héroes tiene un campo para cada uno (en WoL 1.2.0e: indios, japoneses y
  coreanos); las demás, uno. Los chinos tienen uno: su segunda unidad es un discípulo sin nombre en la ciudad metrópoli.
- "Use Random" pone en el campo otro nombre de la lista de la civilización: la suya en data\randomnamesy.xml, la que usa
  el juego al crear una ciudad metrópoli.
- OK (o Intro) guarda en el acto el archivo de la ciudad metrópoli. Cancel (o Escape) no cambia nada. Tab pasa al campo
  siguiente. Un nombre no puede estar vacío y tiene hasta 20 caracteres: letras, números, espacios y - ' . (un & dañaría el perfil
  del jugador: el juego escribe ahí el nombre sin escaparlo).

Qué necesita
- Nuestro dinput8.dll (Engine Ext Manager) o UHC.dll con la clave:
    homeCityRename          el botón y su cuadro
  Sin la clave, los dos archivos no se leen nunca. Sin el paquete, la clave no añade nada: lo dice una vez en el log.

Archivos que añade
- data\uiHomeCityRenameButton.xml: el botón. Su nombre, HomeCityRename-Open, es fijo; el sitio, el tamaño, el arte y los
  textos son libres.
- data\uiHomeCityRename.xml: el cuadro. Los nombres de sus elementos son fijos (HomeCityRename-CityText, -HeroText,
  -Hero2Text, -HeroRandom, -Hero2Random, -Second, -Message, -Characters, -OK, -Cancel, -Column); lo demás es libre.
  HomeCityRename-Second contiene todo lo del segundo héroe y se oculta en una civilización con uno. HomeCityRename-Column
  no se dibuja: da las filas entre las que se centran los botones del panel.
- No cambia ningún archivo del juego ni de WoL.
- El cfg: una línea `homeCityRename`, en engine-ext\engine-ext.cfg si existe esa carpeta; si no, en Startup\wol.cfg.

Instalar
- python apply_fix.py "<carpeta de WoL>"           aplicar (copia en <carpeta de WoL>\homecity-rename-backup)
- python apply_fix.py "<carpeta de WoL>" --check   decir si está aplicado
- python apply_fix.py "<carpeta de WoL>" --restore quitar los archivos y devolver el cfg
- Una carpeta dentro de steamapps se rechaza salvo con --force. --no-cfg no toca el cfg.

Conviene saber
- El archivo conserva su nombre: sp_Delhi_homecity.xml se sigue llamando así aunque la ciudad cambie de nombre. El juego
  no deja entonces crear otra ciudad metrópoli llamada Delhi, porque ese archivo existe.
- Las civilizaciones sin nombres propios en randomnamesy.xml (UnitedStates, Australians, Canadians, Tawantinsuyu)
  reciben los del juego por defecto, como al crear su ciudad metrópoli. Los propios van en <protounit> Explorer.
- Zulu, Ethiopians y Egyptians tienen un solo nombre en la lista: Use Random no hace nada si el campo ya lo muestra.

Probado (2026-12-27, una copia, interfaz minimizada)
- Británicos, indios, coreanos, chinos, etíopes y australianos: los campos correctos, Use Random, OK, Cancel, las teclas y
  los nombres tras reiniciar. En partida, el explorador británico y los dos monjes de indios y coreanos los muestran.
- Una partida LAN alojada en solitario con una IA: los nombres en la sala y en las unidades.
- Sin ver: una partida entre dos personas, los japoneses, otras resoluciones.
