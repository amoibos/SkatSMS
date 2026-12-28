# Skat für SEGA Master System

Ein klassisches **Skat-Spiel** (**Farbspiele, Grand, Null, Handspiele & Ramsch**) für das SEGA Master System, programmiert in C mit **devkitSMS**, **PSGlib** und **SDCC**, inklusive lokalem `Makefile`-Buildsystem, **4-Farben-Turnierbild** und umschaltbarem **Altenburger Deutschen Blatt**.

## Features
- **Zwei umschaltbare Kartenblätter in `56×80` SMS-Auflösung (256 KB ROM)**:
  - **4-Farben-Turnierbild** (Kreuz, Pik, Herz, Karo; Bube/Dame/König/Ass; blaue Kartenrückseite — ROM-Bänke 2–6).
  - **Altenburger Deutsches Blatt** (Eichel, Grün, Herz, Schellen; Unter `U` / Ober `O` / König `K` / Daus `A`; rot-goldene Kartenrückseite — ROM-Bänke 8–12).
  - Umschaltbar sowohl in der **Regel-Auswahl** als auch jederzeit live im **Pause-Menü** (wechselt Tischkarten, Handkarten, HUD-Symbole und Namen).
- **Vollständige Skat-Regeln & Regel-Auswahl**:
  - **Regel-Menü beim Start**: Wahl zwischen **Turnier-Skat (ISkO)** und **Kneipen-Skat** (mit **Ramsch** inkl. Durchmarsch/Jungfrau sowie **Kontra & Re** `×2`/`×4`), Listenlänge (**Endlos / 12 / 18 / 36 Spiele** mit Endstand/Siegerehrung) und **Kartenblatt**.
  - **Farbspiele** (9/10/11/12), **Grand** (24) und **Null** (23 / 35 / 46 / 59).
  - **Handspiele** inkl. **Schneider angesagt**, **Schwarz angesagt** und **Ouvert** (`2:ANSAGE` / `2:OUVERT` im Spielwahl-Dialog); spielt ein KI-Gegner Ouvert, liegen alle verbleibenden Karten offen im Seitenstapel.
  - **Runden-History (`2:KARTEN` in der Abrechnung)**: Zeigt alle drei ausgeteilten Starthände sowie Ur-Skat und Gedrückt.
- **Dezente PSG-Chiptune-Musik & Echtes SMS-Pause-Menü (lokales `PSGlib`)**:
  - Ruhige 3-Kanal-Skatstuben-Melodie (3/4-Walzer in G-Dur) + nahtlos darübergelegte PSG-Soundeffekte aus ROM-Bank 13.
  - **SMS-Pause-Taste** (bzw. `Steuerkreuz Hoch` im Stichspiel) öffnet das **Pause-Menü**: **Weiter**, **Musik an/aus**, **Blatt (Turnier/Deutsch)**, **Letzter Stich**, **Aufgeben** und **Runde neu starten**.
- **Karten-Animationen**:
  - Beim Austeilen klappen die 10 Handkarten nacheinander auf und die Gegner-Stapel wachsen mit (per Taste überspringbar).
  - Beim Abräumen eines Stichs gleiten alle 3 Stichkarten optisch in Richtung des Stichgewinners (`LINKS`, `DU` oder `RECHTS`).
- **Faire KI-Gegner (`LINKS` & `RECHTS`) mit echtem Kartengedächtnis**:
  - Zählen gefallene Buben, Trümpfe und hohe Karten mit, erkennen promovierte Boss-Karten (z. B. Zehnen/Könige nach gefallenem Ass) und merken sich Fehlfarben-Abwürfe — 100 % fair nur auf Basis öffentlich gespielter Karten.

## Steuerung (Master System Controller 1)
- **Steuerkreuz (Links / Rechts / Hoch / Runter)**: Karte, Regel oder Spielart auswählen
- **Steuerkreuz Hoch (im Stichspiel) / SMS-Pause-Taste**: Pause-Menü (Musik, Blatt, Letzter Stich, Aufgeben, Runde neu)
- **Button 1**: Bestätigen / Reizen / Ja / Karte ausspielen / Weiter
- **Button 2**: Weg (Passen) / Handspiel / Ansage / Großansicht der gewählten Handkarte (`56×80`)

## Bauen mit Make (lokale Bibliotheken)
Alle benötigten Bibliotheken und Tools liegen lokal im Repository unter `libs/devkitSMS/`:
- `libs/devkitSMS/SMSlib/src` (`SMSlib.lib` wird automatisch passend zur lokalen SDCC-Version gebaut)
- `libs/devkitSMS/PSGlib/src` (`PSGlib.lib` wird automatisch lokal gebaut)
- `libs/devkitSMS/crt0/crt0_sms.rel`
- `libs/devkitSMS/tools/makesms/`

Voraussetzungen im `PATH`: `sdcc`, `make`, `python`.

```sh
make          # Baut SMSlib.lib & PSGlib.lib (falls nötig) und erzeugt skat.sms (256 KB ROM)
make assets   # Erzeugt beide Kartendecks (Banks 2-12) und PSGlib-Musik/SFX (Bank 13) neu
make clean    # Entfernt build/ und skat.sms
```

Die fertige ROM-Datei `skat.sms` kann direkt in Emulatoren wie **Emulicious**, **MEKA**, **Genesis Plus GX** oder auf echter Hardware (EverDrive / Cartridge) gespielt werden.

## Lizenzen & Quellen
- **Skat SMS**: MIT-Lizenz (siehe `LICENSE`)
- **devkitSMS & PSGlib** (`libs/devkitSMS`): Copyright sverx — siehe `libs/devkitSMS/LICENSES.txt`
