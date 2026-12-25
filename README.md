# Platin Dual

**Pokémon Platin auf Handhelds mit zwei Bildschirmen**, gemacht für den **Anbernic RG DDS**.
Das Spiel läuft direkt auf Android, ohne Emulator: oben im Breitbild, unten der Touchscreen des DS.

[English below](#english)

<p>
  <img src="docs/images/kampf.png" width="49%" alt="Kampf: oben Bidiza vor einem Wald bei Nacht, unten die Tasten Kampf, Beutel, Flucht und Pokémon">
  <img src="docs/images/stadt.png" width="49%" alt="Sandgemme: oben die Stadt im Breitbild, unten der Touchscreen">
</p>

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

Die Extras kannst du auch später einrichten: Zurück-Taste drücken → **Extras** → **ROM auswählen**.

| Deine ROM | Bewegte Pokémon | KP-Kästen |
|---|---|---|
| Schwarz oder Weiß | ja | nein |
| Schwarz 2 oder Weiß 2 | ja | ja |

## Was anders ist als im Original

- Die deutsche ROM läuft, mit deutschen Texten.
- Beide Bildschirme werden genutzt, der untere zeigt den originalen Touchscreen.
- Gemalte Kampfhintergründe, passend zum Ort und zur Tageszeit.
- Bewegte Pokémon und KP-Kästen der fünften Generation, aus deiner eigenen ROM.
- Dazu alles aus [pokeplatinum-thor](https://github.com/SilasMayes/pokeplatinum-thor), auf dem dieses Projekt
  aufbaut. Die [Anleitung dazu](docs/thor/README.md) ist auf Englisch.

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

**Optional:** the app can take the moving Pokémon of Gen 5 from your own ROM of Black or White, and the HP boxes as
well from Black 2 or White 2. It asks on the first start; later, press the back button and open **Extras**.

**What this fork adds:** the German ROM, layouts for the RG DDS's two screens, painted battle backgrounds that match
the place and the time of day, and the Gen 5 look above. Everything else comes from
[pokeplatinum-thor](https://github.com/SilasMayes/pokeplatinum-thor); see its [manual](docs/thor/README.md) and its
[README](docs/thor/original-readme.md).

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