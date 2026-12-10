IMMIGRANT SHIPMENTS FOR WARS OF LIBERTY (researchLimit)
=======================================================

What it does
------------
With the DLL key `researchLimit`, each unit shipment of an immigrant colony (its IMShip* techs: Farrapo,
Legione Agricola, San Patricio, ...) can be sent once for every age-up the player took with that immigrant,
from the age the unit is unlocked in. A card that ships the colony gives at least one shipment of each.
The button of each shipment shows how many are left, in its top-left corner (red at 0, greyed), and its
rollover says it too.

  - Italian age-ups: Farrapo and Legione Agricola are Age III units. The Italian Age II age-up gives
    nothing; each Italian age-up to Age III, IV or V gives one more of each. So a player who aged up with
    the Italians to Age III and Age IV can send each of them twice.
  - Spanish age-ups: Criollo is an Age II unit, Paisano and Plasencia Age III ones. The Spanish Age II
    age-up gives one Criollo; each Spanish age-up from Age III on gives one of all three.
  - Cards: "Colonia Tovar" (German colony), "Defensa de Churubusco" (Irish colony) and "Advanced
    Immigrants" (Spanish colony) give at least one shipment of each unit of their colony (a player who
    already has some gets nothing more). The unit's own age still applies: a card sent in Age II makes
    an Age III unit available once Age III comes.
  - Mexico: San Patricio is the infinite Uruguayan one (IMShipSanPatricioUruguay), as for Uruguay.
  - Uruguay: unchanged, its shipments stay infinite.

Without any age-up or card of an immigrant, its colony's shipments cannot be sent (WoL today: once each,
from the start).

The effects
-----------
The pack writes, for example in LAItalianIIIA (the Italian age-up to Age III):

    <Effect type ='Data' amount ='1.00' subtype ='ResearchLimit' relativity ='Absolute'><Target type ='Tech'>IMShipFarrapo</Target></Effect> <!-- researchLimit -->

and in a card, relativity ='Assign' (at least one). Each shipment gets <Flag>ShowResearchLimit</Flag>
(the number on the button). Every line it adds ends with <!-- researchLimit -->.

It finds everything in WoL's data, so it follows WoL's updates:
  - the colonies: the units of protoy.xml whose name ends in "Colony" with <Tech> rows named IMShip*; a
    shipment is such a tech without YPInfiniteTech. Its age: its TechStatus Active prerequisite
    (Colonialize II, Fortressize III, Industrialize IV, Imperialize V);
  - the age-ups: the techs with <Flag>AgeUpgrade</Flag> and a SetAge effect. The immigrant of an age-up is
    the colony that the wagons and workers it ships build; an age-up that ships none (LAItalianIIIB)
    takes the colony of the other age-ups of its wave (LAItalian...);
  - the cards: the techs with <Flag>HomeCity</Flag> that ship a colony's wagon.
In WoL's data of 2026-12-09: 12 colonies, 23 shipments, 105 age-ups and 3 cards, 200 effects.

Installing
----------
  python apply_fix.py "<WoL folder>"              applies it, with a backup in <WoL folder>\immigrant-shipments-backup
  python apply_fix.py "<WoL folder>" --dry-run    prints the colonies, their shipments and what each age-up and
                                                  card would get, changes nothing
  python apply_fix.py "<WoL folder>" --check      says what is applied
  python apply_fix.py "<WoL folder>" --restore    puts everything back

Files it changes:
  data\techtreey.xml          the effects and flags above, and Mexico's San Patricio swap in Age0Mexican
  engine-ext\engine-ext.cfg   the line `researchLimit` when the file has none (our dinput8.dll beside WoL's own
                              uhc.dll; picked when the folder has an engine-ext folder), else Startup\wol.cfg.
                              With our UHC.dll as WoL's DLL, put the line in Startup\wol.cfg by hand, with
                              showButtonHotkeys and quickArrivalCards if you use them (they share hooks).

Without the key the game drops the effects (an unknown subtype) and the flag, and the shipments are as in WoL
today but for Mexico's San Patricio, which is the infinite one.
