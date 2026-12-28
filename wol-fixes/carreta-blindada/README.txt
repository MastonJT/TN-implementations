The armoured cart, Carreta blindada (request: Punchline, 2026-12-05)
====================================================================

ENGLISH
-------

What it is
- Wars of Liberty's WoLWarWagon fires as a ship does: it turns its side to its target and fires musket shots from
  the two loopholes of that side, one after another. With enemies on both sides, each side fires at its own target.
- The model is the game's war wagon, the same three looks by age, with its guns on the sides (2026-12-27, asked by
  JTMaston): a gun comes out of each of the two openings of each side, and each shot leaves its muzzle. The stock
  wagon's two guns, which point forward, are gone, and a board of the same wood closes each of their two holes.
  None of the textures' pixels is changed.
- Each shot shows a small flash and a puff of smoke at the muzzle of its gun (the particle set carreta_blindada_shot,
  made of the game's own particles) and plays the musket sound (RifleShot), not a ship's cannon smoke and roar.
- Damage: 15 a shot, about one shot a second a side (the stock cart: 44 every 3 s, in one direction). Range 16, as
  before. The hand attack and the attack on buildings are unchanged. The German War Wagon, which uses the same
  stock files, is left alone.

What it needs
- Our dinput8.dll (Engine Ext Manager) or UHC.dll of 2026-12-21 or later, with these keys:
    landBroadside           a land unit may use a BroadsideAttack (stock: ships only)
    broadsideBothSides      each side fires at its own target
    broadsideSoundSet       the shot's sound from the attack (RifleShot)
    broadsideMuzzleEffect   the shot's flash from the attack (carreta_blindada_shot)
  Without landBroadside the cart does not fire its ranged attack at all: apply the pack only with the keys.

Files it adds
- art\WoL\units\carreta_blindada\: carreta_blindada.xml (its anim file), carreta_blindada_age1.gr2 and _age2.gr2
  (the stock models with the four side guns, a muzzle point at the end of each, and the two boards at the front:
  654 and 668 triangles, the stock ones 590 and 604), and seven clips (attackL, attackR, death, idle_110/120/130, walk):
  copies of the stock ones under new names. They are copies on purpose: the stock clips come with .precomp files
  whose tags have no muzzle points, and the game reads the muzzle points from the model only for a clip without one.
- data\tactics\carretablindada.tactics: warwagon.tactics with both ranged attacks made BroadsideAttack (accuracy 1,
  aim bonus 5, as the frigate), damage 15, ROF 1, and the three tags above.

Files it changes
- data\protoy.xml, WoLWarWagon only: its AnimFile and Tactics point at the files above; Damage 15 and ROF 1 in its
  two ranged ProtoActions; the flag RotateInPlace added (without it the cart never turns to fire, as a moving unit
  must be allowed to turn on the spot).
- art\effects\particlesets_wol.xml: the particle set carreta_blindada_shot added at the end (the four pistol particles of
  the game, which start at the muzzle; the musket's start 1.15 to 1.5 m ahead of it).
- The cfg: the four key lines, in engine-ext\engine-ext.cfg when that folder exists, else in Startup\wol.cfg.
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
- Not seen in game: multiplayer.

ESPAÑOL
-------

Qué es
- La WoLWarWagon de Wars of Liberty dispara como un barco: pone su costado frente al objetivo y dispara tiros de
  mosquete por las dos troneras de ese costado, una tras otra. Con enemigos a los dos lados, cada costado dispara a
  su propio objetivo.
- El modelo es el carro de guerra del juego, con sus tres aspectos por edad y las armas en los costados (2026-12-27,
  lo pidió JTMaston): por cada una de las dos aberturas de cada costado sale un arma, y cada tiro sale de su boca.
  Las dos armas del original, que apuntan hacia delante, se quitan, y una tabla de la misma madera tapa cada uno de
  sus dos huecos. No cambia ningún píxel de las texturas.
- Cada tiro muestra un fogonazo pequeño y un poco de humo en la boca de su arma (el juego de partículas
  carreta_blindada_shot, hecho con partículas del propio juego) y suena a mosquete (RifleShot), no el humo y el
  estruendo del cañón de un barco.
- Daño: 15 por tiro, más o menos un tiro por segundo por costado (la carreta original: 44 cada 3 s, en una sola
  dirección). Alcance 16, como antes. El ataque cuerpo a cuerpo y el ataque a edificios no cambian. La War Wagon
  alemana, que usa los mismos archivos originales, no se toca.

Qué necesita
- Nuestro dinput8.dll (Engine Ext Manager) o UHC.dll del 2026-12-21 o posterior, con las claves landBroadside,
  broadsideBothSides, broadsideSoundSet y broadsideMuzzleEffect. Sin landBroadside la carreta no dispara a
  distancia: aplica el paquete solo con las claves.

Archivos
- Añade art\WoL\units\carreta_blindada\ (el archivo de animación, los dos modelos con las cuatro armas de los costados,
  sus puntos de disparo y las dos tablas del frente, y siete clips copiados de los originales con otro nombre, sin
  .precomp, para que el juego lea los puntos del modelo) y data\tactics\carretablindada.tactics.
- Cambia data\protoy.xml (solo WoLWarWagon: su AnimFile y Tactics, daño 15 y ROF 1 en sus dos ataques a distancia,
  y la bandera RotateInPlace, sin la que no gira para disparar), art\effects\particlesets_wol.xml (el fogonazo,
  añadido al final) y el cfg (las cuatro claves; --no-cfg no lo toca).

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
- No probado: multijugador.
