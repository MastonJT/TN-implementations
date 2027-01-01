The armoured cart, Carreta blindada (request: Punchline, 2026-12-05)
====================================================================

ENGLISH
-------

What it is
- Wars of Liberty's WoLWarWagon fires as a ship does: it turns its side to its target and fires musket shots from
  the two loopholes of that side, one after another. With enemies on both sides, each side fires at its own target.
- A rifle stands out of each of the four loopholes, and each shot leaves its muzzle (2026-12-28; until then a gun of the
  stock wagon stood in each). With the key broadsideAim each side's rifles follow that side's target, up to 12 degrees, and
  kick at each shot, and the turn of the whole cart at a new target is drawn eased; without it the rifles stay straight. The
  four Lleulle who fire them, on their knees, are only in the damaged model and in the wreck, where they can be seen: the
  whole cart stays light for a player who has many (JTMaston).
- The model is the game's war wagon with three looks: age 2, wooden walls; Guard, the walls mended with riveted plates;
  Imperial, clad in riveted plates all over. The roof is of metal plates in the three, and the front wall's band has the
  player's colour (2026-12-28).
- The cart breaks (2026-12-28). From the first hit point lost it shows a damaged model with 3 pieces on 3 impact points: the
  back half of the left wall, the front half of the right wall and the back half of the roof. A shot throws a piece, then
  one more for every sixth of its hit points that it loses, from a side drawn at random. Under them there is a charred
  inside and the four men. Healed in full, the whole cart comes back; the pieces it had already lost then stay on until it
  dies.
- When it dies the last plates fall first and nothing else of the cart moves; after 0.7 s its two left wheels come off and it
  drops on its left side in one movement; three of the men are thrown out with their rifles and the fourth is left under the
  roof. The walls and half of the roof lie around a burnt wreck with fire and
  smoke until the body fades. The horse dies as before.
- It turns as the Armoured Cannon does (2026-12-28, asked by the user): the horse walks a curve, stepping sideways into it, and
  the cart rolls in behind, bent at the shafts; before, the whole cart swung round at once. In a group the rows stand far
  enough apart for the horses, so the carts no longer go through one another on the march.
- Each shot shows a small flash and a puff of smoke at the muzzle of its gun (the particle set carreta_blindada_shot,
  made of the game's own particles) and plays the musket sound (RifleShot), not a ship's cannon smoke and roar.
- In the Melee stance and at a building the flash and the smoke leave the way the rifle points, too (2026-12-31; before, they
  ran along the wall to the horse).
- Damage: 15 a shot, about one shot a second a side (the stock cart: 44 every 3 s, in one direction). Range 16, as
  before. The hand attack and the attack on buildings are unchanged. The German War Wagon, which uses the same
  stock files, is left alone.

What it needs
- Our dinput8.dll (Engine Ext Manager) or UHC.dll with these keys, all of them in the versions of 2026-12-28 or later:
    landBroadside           a land unit may use a BroadsideAttack (stock: ships only)
    broadsideBothSides      each side fires at its own target
    broadsideSoundSet       the shot's sound from the attack (RifleShot)
    broadsideMuzzleEffect   the shot's flash from the attack (carreta_blindada_shot)
    broadsideAim            the rifles turn to the target (the tag <BroadsideAim>12</BroadsideAim>). Older versions do not
                            have it: the rest works with those of 2026-12-21 or later
    towTurn, towBend, groupKeepsPace   the turn in a curve, the bend at the shafts and the rows of a group. Three lines that
                            name WoLWarWagon; 0.14.0 has them. Without them the cart turns as the stock one does
  towTurn and groupKeepsPace change where the carts walk: every player of a game needs the same lines.
  Without landBroadside the cart does not fire its ranged attack at all: apply the pack only with the keys.

Files it adds
- art\WoL\units\carreta_blindada\: carreta_blindada.xml (its anim file); the whole cart, _age1.gr2 and _age2.gr2 (577 and
  583 triangles, 2 meshes, 3 draw groups); _damaged_age1/2.gr2 (1,245 and 1,234 with the four men, 5 meshes, 6 groups, only on
  a cart that is hurt); _wreck_age1/2.gr2 (1,016 triangles and 1,001, one mesh, 2 groups) and its clip (_wreck.gr2);
  carreta_blindada.dmg (what breaks and where); three particles (fire, smoke and dust of the wreck, made from WoL's own)
  and eight for the flash of the Melee stance and at a building (the game's four pistol particles, turned to the right and to
  the left); 9 textures of its own: one sheet a look for the cart, the men and the rifles, its bump map, and the sheet burnt (the stock
  files are not touched); and six clips (attackL, attackR, idle_110/120/130, walk): the stock ones under new names, the two
  attacks with the kick of the man who fires. Also the horse's anim file (_horse.xml, the stock one plus two animations) and its
  two clips for the turns (_horse_left.gr2, _horse_right.gr2: the walk of the stock horse, stepping to a side). The clips
  of the cart are copies on purpose: the stock clips come with .precomp files whose tags
  have no muzzle points, and the game reads the muzzle points from the model only for a clip without one.
- data\tactics\carretablindada.tactics: warwagon.tactics with both ranged attacks made BroadsideAttack (accuracy 1,
  aim bonus 5, as the frigate), damage 15, ROF 1, and the tags above.

Files it changes
- data\protoy.xml, WoLWarWagon only: its AnimFile and Tactics point at the files above; Damage 15 and ROF 1 in its
  two ranged ProtoActions; the flag RotateInPlace added (without it the cart never turns to fire, as a moving unit
  must be allowed to turn on the spot).
- art\effects\particlesets_wol.xml: four particle sets added at the end: carreta_blindada_shot (the four pistol particles of
  the game, which start at the muzzle; the musket's start 1.15 to 1.5 m ahead of it), one a side for the shots of the Melee
  stance and at a building (_shot_r, _shot_l), with this pack's turned particles, and carreta_blindada_dust. A mod that has
  _shot_r and _shot_l from an older version of this pack gets the turned particles in them.
- The cfg: the eight key lines, in engine-ext\engine-ext.cfg when that folder exists, else in Startup\wol.cfg.
  --no-cfg leaves every cfg alone (Engine Ext Manager writes the keys itself).

Install
- python apply_fix.py "<WoL folder>"           apply (backup in <WoL folder>\carreta-blindada-backup)
- python apply_fix.py "<WoL folder>" --check   say whether it is applied
- python apply_fix.py "<WoL folder>" --restore put back every file it changed, remove the ones it added
- A folder under steamapps is refused unless --force is given.

Tested (2026-12-21, single player, minimized interface)
- A copy of WoL with our UHC.dll, and a copy with WoL's own uhc.dll and our dinput8.dll: every key "applied",
  their hooks reached; 2 muzzle points a side found on the cart.
- One cart against a musketeer in front and two on each side: it turns its side, fires, and the other side fires
  at its own target (18 shots in 17 s). Filmed against the stock cart in the same fight: the stock cart died with 3
  musketeers left, the armoured cart with 2 left, wounded.
- A skirmish with three AI players: the AI scripts compile and play.
- A game saved before the fight and loaded in a new process: the cart turns and fires as before.
- The side guns (2026-12-27, single player, minimized interface): the guns stay in their loopholes when the cart stands,
  turns, walks, dies and fades, and the flash and smoke leave each muzzle. Against four WOLLineInfantry, two a side,
  the cart killed two and hurt the other two before it died, 17 s after they came; the stock cart, in the same fight,
  killed one, hurt another and died after 16 s. The game's own Granny DLL reads both models.
- The men, the damage and the wreck (2026-12-28, single player, minimized interface, a copy of WoL with our UHC.dll, without
  broadsideAim and again with it): age 2, Guard and Imperial looks, shot down from both sides; walking, turning, firing on
  both sides, the Melee stance, a building attacked; a Surgeon who heals it in full brings the whole cart back; death
  standing, on the move, by one volley and with no attacker; 12 carts at once. While the plates fall the cart does not move:
  read from the running game, its place and heading are the same at each of the 20 losses of hit points of a fight.
- At a new target the game turns the whole cart to face it with its side, about 8 to 11 degrees at once: that is the turn of
  the broadside, not the damage. With broadsideAim the turn is drawn eased, over about 0.4 s; without it, it shows as a
  jerk.
- A plate that falls lies about a second on the ground and fades. In a death with no attacker the game gives the plates no
  push: the walls stand and the piece of roof hangs for under a second in the smoke, then they fade.
- The turning rifles (broadsideAim, 2026-12-28): with these models, whole and damaged, they follow the enemy of their side up
  to 12 degrees and keep their angle when the model changes.
- The cost (2026-12-28, whole carts, no other game open, 1920x1080, two runs each): a frame with 40 carts takes 2.04 ms still
  and 3.75 ms firing; with the cart of 2026-12-27, 2.40 and 4.12. With 6 carts: 0.67 and 1.03 ms; before, 0.80 and 1.12.
- The final pack (2026-12-28) in a skirmish against a French AI, with our UHC.dll and with WoL's own uhc.dll and our
  dinput8.dll: the five keys applied, the carts fought and the AI trained its army with no script error.
- The turn (2026-12-28, single player, minimized interface): one cart round corners and back the way it came, a cart shot to
  pieces that goes on turning and bending, one killed in the middle of a turn, a fight, the Melee stance and a building attacked.
  Twelve carts ordered together, four turns, with the three lines and without them: a cart is inside another 22 % of the time
  (92 % without), a horse inside a cart 48 % (76 %). The rows are longer, so they take longer to form again after a turn: 6 to
  8 s, or not before the next order (2 to 3 s without). After 4 s the group is as far on. The hindmost runs at up to 9.0 m/s
  (8.4). Damage a second against the same infantry, two runs each: standing, 181.8 and 170.4 (175.7 and 165.9 without); on the
  move, 115.3 and 116.1 (119.2 and 118.3). 12 carts fighting: about 0.03 ms more a frame.
- The final pack with its eight keys beside WoL's own uhc.dll, with our dinput8.dll, in a short skirmish against an AI: all applied,
  the carts turned and fought, no script error.
- Played between two players on 2026-12-30, in step.
- The flash of the Melee stance and at a building (2026-12-31, matches between two copies on one PC): seen on both sides, against
  the pack as it was; the match stays in step.

ESPAÑOL
-------

Qué es
- La WoLWarWagon de Wars of Liberty dispara como un barco: pone su costado frente al objetivo y dispara tiros de
  mosquete por las dos troneras de ese costado, una tras otra. Con enemigos a los dos lados, cada costado dispara a
  su propio objetivo.
- De cada una de las cuatro troneras sale un rifle, y cada tiro sale de su boca (2026-12-28; antes había en cada una un arma
  del carro original). Con la clave broadsideAim los rifles de cada lado siguen al objetivo de ese lado, hasta 12 grados, y
  retroceden en cada tiro, y el giro de la carreta entera ante un objetivo nuevo se ve suave; sin ella los rifles se quedan
  rectos. Los cuatro Lleulle que los disparan, de rodillas, solo están en el modelo
  dañado y en los restos, donde se les ve: la carreta entera se queda ligera para quien tenga muchas (JTMaston).
- El modelo es el carro de guerra del juego con tres aspectos: edad 2, paredes de madera; Guard, las paredes remendadas con
  chapas remachadas; Imperial, todo chapado. El techo es de chapa en los tres, y la banda de la pared delantera lleva el
  color del jugador (2026-12-28).
- La carreta se rompe (2026-12-28). Desde el primer punto de vida perdido muestra un modelo dañado con 3 trozos en 3 puntos
  de impacto: la mitad de atrás de la pared izquierda, la mitad de delante de la derecha y la mitad de atrás del techo. Un
  tiro arranca un trozo, y luego otro por cada sexta parte de su vida que pierde, de un lado al azar. Debajo hay un interior
  quemado y los cuatro hombres. Curada del todo, vuelve la carreta entera; los trozos que ya había perdido no se sueltan
  otra vez hasta que muere.
- Al morir caen primero las últimas chapas y nada más de la carreta se mueve; a los 0,7 s se le salen las dos ruedas
  izquierdas y cae sobre su lado izquierdo de una vez; tres de los hombres salen despedidos con sus rifles y el cuarto queda
  bajo el techo. Las paredes y medio techo quedan alrededor de unos restos quemados,
  con fuego y humo, hasta que desaparece el cuerpo. El caballo muere como antes.
- Gira como el Armoured Cannon (2026-12-28, pedido por el usuario): el caballo anda en curva, con pasos de lado, y la carreta
  rueda detrás, doblada por las varas; antes giraba entera de golpe. En grupo las filas dejan sitio a los caballos, así que las
  carretas ya no se atraviesan en la marcha.
- Cada tiro muestra un fogonazo pequeño y un poco de humo en la boca de su arma (el juego de partículas
  carreta_blindada_shot, hecho con partículas del propio juego) y suena a mosquete (RifleShot), no el humo y el
  estruendo del cañón de un barco.
- En la postura cuerpo a cuerpo y contra un edificio el fogonazo y el humo también salen por donde apunta el rifle (2026-12-31;
  antes corrían por la pared hacia el caballo).
- Daño: 15 por tiro, más o menos un tiro por segundo por costado (la carreta original: 44 cada 3 s, en una sola
  dirección). Alcance 16, como antes. El ataque cuerpo a cuerpo y el ataque a edificios no cambian. La War Wagon
  alemana, que usa los mismos archivos originales, no se toca.

Qué necesita
- Nuestro dinput8.dll (Engine Ext Manager) o UHC.dll del 2026-12-28 o posterior, con las claves landBroadside,
  broadsideBothSides, broadsideSoundSet, broadsideMuzzleEffect y broadsideAim. Sin landBroadside la carreta no dispara a
  distancia: aplica el paquete solo con las claves. broadsideAim gira los rifles; las versiones anteriores no la tienen, y
  con las del 2026-12-21 o posteriores funciona todo lo demás.
- Y tres líneas con WoLWarWagon: towTurn (el giro en curva), towBend (se dobla por las varas) y groupKeepsPace (las filas del
  grupo). La 0.14.0 las tiene; sin ellas la carreta gira como la original. towTurn y groupKeepsPace cambian por dónde andan las
  carretas: todos los jugadores necesitan las mismas líneas.

Archivos
- Añade art\WoL\units\carreta_blindada\ (el archivo de animación, los modelos enteros, dañados y de los restos, el .dmg, una
  hoja de textura por aspecto, el fuego, el humo y el polvo, ocho partículas para el fogonazo de la postura cuerpo a cuerpo (las de pistola del
  juego, giradas a cada lado), el clip de los restos, el archivo de animación del caballo con sus
  dos clips de giro y seis clips copiados de los originales con
  otro nombre, sin .precomp, para que el juego lea los puntos del modelo) y data\tactics\carretablindada.tactics.
- Cambia data\protoy.xml (solo WoLWarWagon: su AnimFile y Tactics, daño 15 y ROF 1 en sus dos ataques a distancia,
  y la bandera RotateInPlace, sin la que no gira para disparar), art\effects\particlesets_wol.xml (los fogonazos y
  el polvo, añadidos al final) y el cfg (las ocho claves; --no-cfg no lo toca).

Instalar
- python apply_fix.py "<carpeta de WoL>" aplica; --check dice si está aplicado; --restore lo deshace todo.

Probado (2026-12-21, un jugador, interfaz minimizada)
- Con nuestro UHC.dll y junto al uhc.dll de WoL con nuestro dinput8.dll: todas las claves "applied" y sus hooks
  alcanzados. Contra mosqueteros delante y a los dos lados: gira, dispara, y el otro costado dispara a su objetivo.
  Grabado contra la carreta original. La IA compila y juega en una escaramuza. Guardar y cargar: sigue igual.
- Las armas de los costados (2026-12-27): las armas siguen en sus troneras al estar quieta, girar, andar, morir y
  desaparecer, y el fogonazo y el humo salen de cada boca. Contra cuatro WOLLineInfantry, dos por lado, la carreta mató
  a dos e hirió a los otros dos antes de morir, 17 s después de que llegaran; la original, en la misma pelea, mató a
  uno, hirió a otro y murió a los 16 s. El Granny del propio juego lee los dos modelos.
- Los hombres, los daños y los restos (2026-12-28, un jugador, interfaz minimizada, una copia de WoL con nuestro UHC.dll,
  sin broadsideAim y otra vez con ella): los tres aspectos, derribada desde los dos lados; andar, girar, disparar a los dos
  lados, la postura cuerpo a cuerpo, atacar un edificio; un cirujano que la cura del todo devuelve la carreta entera; muerte
  parada, andando, de una descarga y sin atacante; 12 carretas a la vez. Mientras caen las chapas la carreta no se mueve:
  leído del juego, su sitio y su rumbo son los mismos en las 20 pérdidas de vida de una pelea.
- Ante un objetivo nuevo el juego gira la carreta entera para darle el costado, entre 8 y 11 grados de golpe: es el giro del
  disparo de costado, no el daño. Con broadsideAim se dibuja suave, en unos 0,4 s; sin ella se ve como un tirón.
- La chapa que cae queda alrededor de un segundo en el suelo y desaparece. En una muerte sin atacante el juego no empuja las
  chapas: las paredes se quedan en pie y el trozo de techo cuelga menos de un segundo entre el humo, y desaparecen.
- Los rifles que giran (broadsideAim, 2026-12-28): con estos modelos, entero y dañado, siguen al enemigo de su lado hasta 12
  grados y conservan el ángulo cuando cambia el modelo.
- El coste (2026-12-28, carretas enteras, sin otro juego abierto, 1920x1080, dos pasadas de cada una): un fotograma con 40
  carretas tarda 2,04 ms quietas y 3,75 ms disparando; con la carreta del 2026-12-27, 2,40 y 4,12. Con 6: 0,67 y 1,03 ms; antes,
  0,80 y 1,12.
- El paquete final (2026-12-28) en una escaramuza contra una IA francesa, con nuestro UHC.dll y con el uhc.dll de WoL y
  nuestro dinput8.dll: las cinco claves aplicadas, las carretas combatieron y la IA entrenó su ejército sin errores de script.
- El giro (2026-12-28, un jugador, interfaz minimizada): una carreta por esquinas y media vuelta, una rota a tiros que sigue
  girando y doblándose, otra muerta a mitad del giro, un combate, la postura cuerpo a cuerpo y un edificio atacado. Doce carretas a
  la vez, cuatro giros, con las tres líneas y sin ellas: una carreta está dentro de otra el 22 % del tiempo (92 % sin ellas) y un
  caballo dentro de una carreta el 48 % (76 %). Las filas son más largas y tardan más en rehacerse: 6 a 8 s, o no antes de la
  orden siguiente (2 a 3 s sin ellas). A los 4 s el grupo ha avanzado lo mismo. La última corre a 9,0 m/s como mucho (8,4).
  Daño por segundo contra la misma infantería, dos pasadas: parada, 181,8 y 170,4 (175,7 y 165,9 sin ellas); en
  movimiento, 115,3 y 116,1 (119,2 y 118,3). 12 carretas en combate: unos 0,03 ms más por fotograma.
- El paquete final con sus ocho claves junto al uhc.dll de WoL, con nuestro dinput8.dll, en una escaramuza corta contra una IA: todas
  aplicadas, las carretas giraron y combatieron, sin errores de script.
- Jugado entre dos jugadores el 2026-12-30, sin desincronizarse.
- El fogonazo de la postura cuerpo a cuerpo y contra un edificio (2026-12-31, partidas entre dos copias en un PC): visto en los
  dos lados, frente al paquete anterior; la partida no se desincroniza.
