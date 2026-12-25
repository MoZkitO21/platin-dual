# Platin Dual

**Pokémon Platin auf Handhelds mit zwei Bildschirmen**, gemacht für den **Anbernic RG DDS**.
Das Spiel läuft direkt auf Android, ohne Emulator: oben im Breitbild, unten der Touchscreen des DS.

[English below](#english)

<p>
  <img src="docs/images/kampf.png" width="49%" alt="Kampf: oben Bidiza vor einem Wald bei Nacht, unten die Tasten Kampf, Beutel, Flucht und Pokémon">
  <img src="docs/images/stadt.png" width="49%" alt="Sandgemme: oben die Stadt im Breitbild, unten der Touchscreen">
</p>

## Features

Das ist von Haus aus drin, du brauchst nur deine Platin-ROM.

### Dein Pokémon läuft dir hinterher

Das erste Pokémon in deinem Team begleitet dich, wie in HeartGold und SoulSilver. Sprich es an, dann antwortet es.

<img src="docs/images/folgt.gif" width="600" alt="Pikachu läuft in Sandgemme hinter der Spielfigur her">

### Gemalte Kampfhintergründe

Der Hintergrund passt zum Ort: Wiese, Strand, Höhle, Schnee, Arena und mehr. Draußen wechselt er zwischen Tag, Abend und Nacht.

<img src="docs/images/hintergruende.png" width="700" alt="Übersicht der Kampfhintergründe bei Tag, Abend und Nacht">

### Und außerdem

- **Zwei Bildschirme:** oben Breitbild, unten der originale Touchscreen
- **Deutsch oder Englisch:** läuft mit der deutschen und der US-ROM
- **Flüssiger und schneller:** 60 Bilder pro Sekunde beim Herumlaufen, Texte ohne Wartezeit, Vorspulen
- **Gear:** ein Begleiter auf dem unteren Bildschirm mit Team, Karte, Pokédex und den wilden Pokémon der Gegend (auf Englisch)
- **VM-Attacken ohne Beibringen:** es reicht, wenn die VM im Beutel und der passende Orden da ist
- **Spielstände:** vier Plätze, automatisches Speichern, `.sav`-Dateien laden und sichern
- **Für neue Runden:** Randomizer, Nuzlocke-Helfer und Renegade Platinum (braucht die US-ROM)
- **Verbinden:** tauschen und kämpfen zwischen zwei Geräten

Das meiste davon stammt aus [pokeplatinum-thor](https://github.com/SilasMayes/pokeplatinum-thor), auf dem dieses
Projekt aufbaut. Alles im Einzelnen steht in der [englischen Anleitung](docs/thor/README.md).

## Optionale Features

Dafür brauchst du zusätzlich **deine eigene ROM** von Schwarz, Weiß, Schwarz 2 oder Weiß 2. Die App holt sich die
Bilder daraus, mitgeliefert werden sie nicht.

| Deine ROM | Bewegte Pokémon | Neues Kampfdesign |
|---|---|---|
| Schwarz oder Weiß | ja | nein |
| Schwarz 2 oder Weiß 2 | ja | ja |

### Bewegte Pokémon

Alle Pokémon bewegen sich im Kampf die ganze Zeit, von vorn und von hinten.

<img src="docs/images/animiert.gif" width="600" alt="Panferno und Gallopa bewegen sich im Kampf">

### Neues Kampfdesign

Mit Schwarz 2 oder Weiß 2 bekommst du auch die KP-Kästen der fünften Generation.

| Ohne zusätzliche ROM | Mit Weiß 2 |
|---|---|
| <img src="docs/images/kampf-ohne.png" alt="Kampf mit den Bildern und KP-Kästen von Platin"> | <img src="docs/images/kampf-mit.png" alt="Derselbe Kampf mit den Bildern und KP-Kästen aus Weiß 2"> |

### So schaltest du es ein

Zurück-Taste drücken → **Extras** → **ROM auswählen**. Ab dem nächsten Kampf ist es zu sehen. Mit **Entfernen**
kommst du jederzeit zurück zu den Bildern von Platin.

<img src="docs/images/extras.png" width="600" alt="Die Seite Extras in den Einstellungen">

## Was du brauchst

- Ein Android-Handheld (Android 10 oder neuer, 64 Bit). Getestet nur auf dem **Anbernic RG DDS**.
- **Deine eigene ROM** von Pokémon Platin als `.nds`, deutsch (CPUD) oder englisch (CPUE).
- Wenn du magst: deine eigene ROM von Schwarz, Weiß, Schwarz 2 oder Weiß 2 für die Extras.

In diesem Projekt und in der App stecken **keine ROMs** und keine Dateien daraus. Bitte frag hier auch nicht danach.

## Installieren

1. Lade `Platin-Dual.apk` von der Seite [Releases](https://github.com/MoZkitO21/platin-dual/releases) auf dein Gerät.
2. Öffne die Datei und erlaube die Installation.
3. Starte **Platin Dual**, tippe auf **OK** und wähle deine Platin-ROM aus.
4. Danach fragt die App nach der Schwarz/Weiß-Optik: **ROM auswählen** oder **Später**.

Überspringst du das, findest du es später unter [Optionale Features](#optionale-features).

## Gut zu wissen

- Sichere deinen Spielstand ab und zu: Zurück-Taste → **Saves**. Wer die App deinstalliert, löscht auch die Spielstände.
- Fehler bitte hier melden und nicht beim Originalprojekt.
- Das ist ein Hobbyprojekt. Es kostet nichts, und das bleibt so.

---

## English

**Pokémon Platinum for handhelds with two screens**, made for the **Anbernic RG DDS**. The game runs natively on
Android, without an emulator: widescreen on the upper screen, the DS touch screen on the lower one.

**You need** an Android 10+ handheld (64-bit; only tested on the Anbernic RG DDS) and **your own ROM** of Pokémon
Platinum, German (CPUD) or US (CPUE). This project and the app contain **no ROMs** and no files from them. Please
don't ask for them here.

**To install**, download `Platin-Dual.apk` from the [Releases](https://github.com/MoZkitO21/platin-dual/releases),
open it, start the app and choose your Platinum ROM.

**Features** (only your Platinum ROM needed; pictures [above](#features)): your first Pokémon follows you, painted
battle backgrounds that match the place and the time of day, widescreen and the DS touch screen on two screens, the
German or the US ROM. From [pokeplatinum-thor](https://github.com/SilasMayes/pokeplatinum-thor), which this fork is
based on: 60 FPS on the overworld, instant text, fast-forward, the Gear, field moves without HMs, save slots, a
randomizer, Renegade Platinum, link play and more; see its [manual](docs/thor/README.md) and its
[README](docs/thor/original-readme.md).

**Optional features** (pictures [above](#optionale-features)): with your own ROM of Black or White, the Pokémon move
all the time in battle; Black 2 or White 2 add the Gen 5 HP boxes. The app asks on the first start; later, press the
back button and open **Extras**. It takes the pictures from your ROM; they don't come with the app.

**Building:** as in [docs/thor/building.md](docs/thor/building.md). The changes to libntr are in
`subprojects/packagefiles/libntr_platin_dual.patch` and are applied by meson. The released APK is signed with a
private key, so an APK you build yourself doesn't install over it.

Please report problems here, not to the original project. This fork was made with AI assistance (Claude) and tested
on an RG DDS.

## Credits / Dank an

- [Silas Mayes](https://github.com/SilasMayes/pokeplatinum-thor): the Android port this fork is based on
- [cybervisi0n](https://github.com/cybervisi0n/pokeplatinum): the PC port and libntr
- [pret](https://github.com/pret/pokeplatinum): the decompilation of Pokémon Platinum
- The CFRU team ([Complete Fire Red Upgrade](https://github.com/Skeli789/Complete-Fire-Red-Upgrade)) and Leob0505:
  the battle backgrounds, through [Team Aqua's Asset Repo](https://github.com/Pawkkie/Team-Aquas-Asset-Repo)

Licenses: [LICENSE](LICENSE) and [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Pokémon is © Nintendo, Game Freak and Creatures. This project isn't affiliated with or endorsed by them. Please
support the official games.