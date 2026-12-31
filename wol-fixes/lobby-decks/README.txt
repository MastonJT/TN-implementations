Deck building in the LAN lobby (request: JTMaston, 2026-12-21)
==============================================================

ENGLISH
-------

What it is
- In Wars of Liberty's LAN game setup lobby, the player's own slot gets a "Decks" button under its Ready box. It
  opens the game's own deck builder (the one of the Home City screen) for the home city chosen in that slot: create,
  copy, view, change and delete decks without leaving the lobby.
- The button is grey and does nothing while the player is Ready: untick Ready to change a deck.
- Close (or OK) saves the home city file at once and brings the lobby back. When the game starts, every player reads
  that file, as for any home city, so the decks saved in the lobby are the ones offered in the match's deck choice.
- Other players' slots show no button: each player edits only their own home city.

What it needs
- Our dinput8.dll (Engine Ext Manager) or UHC.dll of 2026-12-21 or later, with the key:
    lobbyDecks              the Decks button opens the deck builder
  Without the key the button stays hidden (the layout keeps it hidden; the DLL shows it). Without the pack the key
  finds no button: it logs that once and the lobby is the stock one.

Files it changes
- data\uiMPGameSetupPage.xml: after each slot's Ready box (mpsetup-player<N>-Ready), a hidden button
  mpsetup-player<N>-Decks, 82 x 20 under the Ready box, with the game's large button art. Only these 8 buttons are
  added; the rest of the file stays byte for byte, with its Windows line ends. The button, to add it by hand (slot 1,
  Ready box at y 77):

    <gadget name="mpsetup-player1-Decks" type="stateButton" hidden="" statebuttonuseinternalstates="" textfont="ScrollFont" textfontsize="14" textcolor="255 255 255" textcenterhoriz="" textcentervert="" size1024="585 102 667 122" z="12" mouseovertext="Build and change the decks of your home city. Not while you are Ready." texturecoords="0 0 0.625 1">
        Decks
        <stateentry background="ui\core_ui\button_large_normal"/>
        <stateentry background="ui\core_ui\button_large_clicked"/>
        <stateentry background="ui\core_ui\button_large_high"/>
        <stateentry background="ui\core_ui\button_large_disable"/>
    </gadget>

  The name is fixed (mpsetup-player<slot>-Decks, slot 1 to 8); the place, the size, the label and the tooltip are
  free. Keep the file's Windows line ends (CRLF).
- The cfg: a line `lobbyDecks`, in engine-ext\engine-ext.cfg when that folder exists, else in Startup\wol.cfg.

Install
- python apply_fix.py "<WoL folder>"           apply (backup in <WoL folder>\lobby-decks-backup)
- python apply_fix.py "<WoL folder>" --check   say whether it is applied
- python apply_fix.py "<WoL folder>" --restore take the buttons out again and put the cfg back
- A folder under steamapps is refused unless --force is given. --no-cfg leaves the cfg alone.

Tested (2026-12-21, a LAN game hosted alone, minimized interface)
- A copy of WoL with our UHC.dll: the button in the player's slot; it opens the deck builder of the chosen home city
  (Parihaka). A new deck made, cards added, Close: the file has the deck. The game restarted: the deck is still
  there. A card added to it, a second deck made and deleted (the game's own confirmation). Ready ticked: the button
  greys and a click does nothing; Ready unticked: it works again.
- A game started from that lobby with an AI player: the match's deck choice offers the new deck, with its cards. The
  AI scripts compile.
- A copy with WoL's own uhc.dll and our dinput8.dll: the key is applied and its hooks are written; the lobby itself
  was not reached there (that copy's profile has no home city the game accepts).
- Played on 2026-12-30 with a second player in the lobby, in step. Not tested with people on other PCs.

ESPAÑOL
-------

Qué es
- En la sala de partida LAN de Wars of Liberty, la casilla del propio jugador tiene un botón "Decks" bajo su casilla
  Ready. Abre el editor de mazos del juego (el de la pantalla de la ciudad metrópoli) para la ciudad metrópoli elegida
  en esa casilla: crear, copiar, ver, cambiar y borrar mazos sin salir de la sala.
- El botón está gris y no hace nada mientras el jugador está Ready: quita Ready para cambiar un mazo.
- Close (u OK) guarda en el acto el archivo de la ciudad metrópoli y vuelve a la sala. Al empezar la partida, cada
  jugador lee ese archivo, como con cualquier ciudad metrópoli, así que los mazos guardados en la sala son los que se
  ofrecen al elegir mazo en la partida.
- Las casillas de los demás jugadores no tienen botón: cada uno edita solo su propia ciudad metrópoli.

Qué necesita
- Nuestro dinput8.dll (Engine Ext Manager) o UHC.dll del 2026-12-21 o posterior, con la clave `lobbyDecks`. Sin la
  clave el botón queda oculto. Sin el paquete la clave no encuentra el botón: lo dice una vez en el log y la sala es
  la original.

Archivos que cambia
- data\uiMPGameSetupPage.xml: tras la casilla Ready de cada jugador, un botón oculto mpsetup-player<N>-Decks (el
  bloque de arriba). El resto del archivo queda byte a byte, con sus finales de línea de Windows.
- El cfg: una línea `lobbyDecks`, en engine-ext\engine-ext.cfg si esa carpeta existe, si no en Startup\wol.cfg.

Instalar
- python apply_fix.py "<carpeta de WoL>"            aplicar (copia en <carpeta>\lobby-decks-backup)
- python apply_fix.py "<carpeta de WoL>" --check    decir si está aplicado
- python apply_fix.py "<carpeta de WoL>" --restore  quitar los botones y devolver el cfg

Probado (2026-12-21, partida LAN abierta por uno solo, interfaz minimizada): crear, cambiar y borrar un mazo; el
botón gris con Ready; empezar la partida con una IA y ver el mazo nuevo con sus cartas al elegir mazo. Sin probar:
multijugador con otras personas.
