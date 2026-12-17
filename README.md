# KOF14Access (KOFXIVAccess)

Accessibility mod for blind players of **THE KING OF FIGHTERS XIV STEAM EDITION**.
Spoken menus, an opponent locator and fight help for playing with a screen reader or SAPI voices.

**English** · [Deutsch](#deutsch)

> **Pre-release / test version.** The mod is in an early stage and is being improved with every test. See [Known limitations](#known-limitations).

## About the game

THE KING OF FIGHTERS XIV is SNK's 3D fighting game from 2016 (PC version 2017). It brings back the classic three-on-three team battles of the series with 58 fighters, a story mode against the computer, versus, training, missions and online play.

Steam page: https://store.steampowered.com/app/571260/

## Features

- **Mod menu** with all switches, shown before the game at the first start. Afterwards F11, or View and R3 together on the controller. The game is paused while it is open.
- **Spoken menus:** menu items with position ("VERSUS, 2 of 10") and description, options, questions, messages, handicap and color select, controller select ("Left: player 1"), character select ("MAI SHIRANUI chosen, place 1"), order select with the buttons of your team members, the pause menu when it opens.
- **Subtitles** of the movies and of the conversations before a fight, win quotes after the fight (the characters only speak Japanese).
- **Language:** mod language and voice follow the game language automatically (English or German).
- **Fight help:**
  - Opponent locator: a short tone from the opponent's direction. Faster = closer, lower = opponent weakened, a fifth higher = opponent in the air. It starts at "Go" and is silent in the pause menu.
  - Side switch: three bells from the opponent's new direction (optionally with speech), following the direction your fighter faces.
  - Short low tone when the opponent crouches. Rising two-tone at the start of each fight and round.
  - Announcements "Low energy" (with warning tone), "Opponent weakened", K.O.
  - F5 or L3: side, distance and energy of both fighters.
- **Speech output:** SAPI voices, OneCore voices or your screen reader (NVDA, JAWS and others) via [Prism](https://github.com/ethindp/prism).

## Installation

1. Download `KOFXIVAccess_<version>.zip` from the [releases](../../releases).
2. Open the game folder: in Steam right-click the game, Manage, Browse local files.
3. Unpack the ZIP file into this folder. Afterwards `version.dll` and the folder `KOFXIVAccess` are next to `kofxiv.exe`.
4. Start the game as usual. At the first start the mod menu appears before the game window.

Uninstall: delete `version.dll`, the folder `KOFXIVAccess`, `KOFXIVAccess_README.txt` and `KOFXIVAccess_Daten_sammeln.exe`.

## Keys

| Key | Function |
| --- | --- |
| F11 / View + R3 | Mod menu |
| Ctrl or F10 | Stop speech |
| F9 / R3 | Repeat the last announcement |
| F2 | Read all texts of the current screen again |
| F3 | Repeat the last menu announcement |
| F4 / Shift+F4 | The game's key bar / list of the mod keys |
| F5 / L3 | Status; in a fight side, distance and energy |
| F7 / Shift+F7 | Speech faster / slower |
| F12 | Marker in the log |

In the mod menu: arrow keys or D-pad choose, Enter or A changes, F1 or Y explains, Backspace, Escape or B goes back, F11 or Start saves.

## Known limitations

- Early test version (pre-release), made for the Steam version **1.26** of the game.
- Mod announcements and voices in English and German only. With another game language the mod speaks English.
- Fight help so far tested in VERSUS (single and team) against the computer. STORY, TRAINING, MISSION and local two-player fights are not tested yet.
- Not yet available: power gauge, MAX mode and stun information, round and time-over announcements, projectile warnings, name of the active team fighter.
- Not read yet: the cursor in the stage select (only the list of stages), the button inputs in the command list (they are pictures), the numbers on result and record screens.

## Online play

The mod only reads game data; it does not change the game. The mod menu pauses the game and is therefore locked in online lobbies and fights. No anti-cheat is known for this game, but SNK has not made any statement about mods. Use the mod online at your own risk.

This is an unofficial fan project, not affiliated with or endorsed by SNK CORPORATION. The mod contains no game files, keys or game texts.

## Building

`build.sh` builds `version.dll` (MinGW-w64, x86_64), the speech servers (Go, 386 for SAPI and amd64 for Prism) and the log collector. `PRISM=<unpacked prism-windows-x64> ./package.sh <version>` creates the release ZIP.

## License and credits

GPL-3.0 (see `LICENSE`). The core (speech server, mod menu, input, ducking) comes from [USF4-Access](https://github.com/grybyx/USF4-Access). Hit box patterns from [kofbox](https://github.com/WydD/kofbox) by Loic Petit (MIT). Third-party notices: `THIRD_PARTY_NOTICES.md`.

Donation: https://buymeacoffee.com/blindretrogamer/ · More mods: [Accessibility Mods by Grybyx](https://github.com/grybyx/)

---

## Deutsch

Zugänglichkeits-Mod für blinde Spieler von **THE KING OF FIGHTERS XIV STEAM EDITION**: gesprochene Menüs, Gegner-Peilton und Kampfhilfen für das Spiel mit Screenreader oder SAPI-Stimmen.

> **Vorabversion / Testversion.** Der Mod ist in einem frühen Stadium und wird mit jedem Test verbessert. Siehe [Bekannte Einschränkungen](#bekannte-einschränkungen).

### Über das Spiel

THE KING OF FIGHTERS XIV ist SNKs 3D-Kampfspiel von 2016 (PC-Fassung 2017). Es bringt die klassischen Drei-gegen-drei-Teamkämpfe der Reihe zurück, mit 58 Kämpfern, einem Story-Modus gegen den Computer, Versus, Training, Missionen und Online-Spiel.

Steam-Seite: https://store.steampowered.com/app/571260/

### Funktionen

- **Mod-Menü** mit allen Schaltern, beim ersten Start vor dem Spiel. Danach F11 oder am Controller Ansicht und R3 zusammen. Das Spiel ist angehalten, solange es offen ist.
- **Gesprochene Menüs:** Menüpunkte mit Position („VERSUS, 2 von 10“) und Beschreibung, Optionen, Rückfragen, Meldungen, Handicap- und Farbwahl, Controller-Auswahl („Links: Spieler 1“), Kämpferwahl („MAI SHIRANUI gewählt, Platz 1“), Reihenfolge mit den Tasten deiner Teammitglieder, das Pausenmenü beim Öffnen.
- **Untertitel** der Filme und der Gespräche vor einem Kampf, Siegersprüche nach dem Kampf (die Figuren sprechen nur Japanisch).
- **Sprache:** Sprache und Stimme des Mods folgen automatisch der Spielsprache (Deutsch oder Englisch).
- **Kampfhilfen:**
  - Gegner-Peilton: kurzer Ton aus der Richtung des Gegners. Schneller = näher, tiefer = Gegner geschwächt, eine Quinte höher = Gegner in der Luft. Er startet bei „Go“ und schweigt im Pausenmenü.
  - Seitenwechsel: drei Glockentöne aus der neuen Richtung des Gegners (auf Wunsch mit Ansage), nach der Blickrichtung deiner Figur.
  - Kurzer tiefer Ton, wenn der Gegner sich duckt. Steigender Zweiklang zu Beginn jedes Kampfs und jeder Runde.
  - Ansagen „Wenig Energie“ (mit Warnton), „Gegner geschwächt“, K. o.
  - F5 oder L3: Seite, Abstand und Energie beider Kämpfer.
- **Sprachausgabe:** SAPI-Stimmen, OneCore-Stimmen oder dein Screenreader (NVDA, JAWS und andere) über [Prism](https://github.com/ethindp/prism).

### Installation

1. `KOFXIVAccess_<Version>.zip` unter [Releases](../../releases) herunterladen.
2. Spielordner öffnen: in Steam Rechtsklick auf das Spiel, Verwalten, Lokale Dateien durchsuchen.
3. Die ZIP-Datei in diesen Ordner entpacken. Danach liegen `version.dll` und der Ordner `KOFXIVAccess` neben `kofxiv.exe`.
4. Das Spiel wie gewohnt starten. Beim ersten Start erscheint das Mod-Menü vor dem Spielfenster.

Entfernen: `version.dll`, den Ordner `KOFXIVAccess`, `KOFXIVAccess_README.txt` und `KOFXIVAccess_Daten_sammeln.exe` löschen.

### Tasten

| Taste | Funktion |
| --- | --- |
| F11 / Ansicht + R3 | Mod-Menü |
| Strg oder F10 | Sprache stoppen |
| F9 / R3 | Letzte Ansage wiederholen |
| F2 | Alle Texte des Bildschirms noch einmal lesen |
| F3 | Letzte Menüansage wiederholen |
| F4 / Umschalt+F4 | Tastenleiste des Spiels / Liste der Mod-Tasten |
| F5 / L3 | Status; im Kampf Seite, Abstand und Energie |
| F7 / Umschalt+F7 | Schneller / langsamer sprechen |
| F12 | Markierung im Protokoll |

Im Mod-Menü: Pfeiltasten oder Steuerkreuz wählen, Eingabe oder A ändert, F1 oder Y erklärt, Rücktaste, Escape oder B zurück, F11 oder Start speichert.

### Bekannte Einschränkungen

- Frühe Testversion (Vorabversion), gemacht für die Steam-Fassung **1.26** des Spiels.
- Ansagen und Stimmen des Mods nur auf Deutsch und Englisch. Bei einer anderen Spielsprache spricht der Mod Englisch.
- Kampfhilfen bisher in VERSUS (Einzel und Team) gegen den Computer getestet. STORY, TRAINING, MISSION und lokale Zwei-Spieler-Kämpfe sind noch nicht getestet.
- Noch nicht vorhanden: Power-Leiste, MAX-Modus und Benommenheit, Runden- und Zeitablauf-Ansagen, Warnung vor Geschossen, Name des aktiven Teamkämpfers.
- Noch nicht vorgelesen: der Cursor in der Stage-Wahl (nur die Liste der Stages), die Tasteneingaben in der Befehlsliste (sie sind Bilder), die Zahlen auf Ergebnis- und Statistikbildschirmen.

### Online-Spiel

Der Mod liest nur Spieldaten und verändert das Spiel nicht. Das Mod-Menü hält das Spiel an und ist deshalb in Online-Lobbys und -Kämpfen gesperrt. Für das Spiel ist kein Anti-Cheat bekannt, SNK hat sich aber nicht zu Mods geäußert. Online-Nutzung auf eigenes Risiko.

Inoffizielles Fan-Projekt, nicht mit SNK CORPORATION verbunden und nicht von SNK unterstützt. Der Mod enthält keine Spieldateien, Schlüssel oder Spieltexte.

### Lizenz und Dank

GPL-3.0 (siehe `LICENSE`). Der Kern (Sprachserver, Mod-Menü, Eingabe, Ducking) stammt aus [USF4-Access](https://github.com/grybyx/USF4-Access). Muster für die Trefferflächen aus [kofbox](https://github.com/WydD/kofbox) von Loic Petit (MIT). Hinweise zu Fremdteilen: `THIRD_PARTY_NOTICES.md`.

Spenden: https://buymeacoffee.com/blindretrogamer/ · Weitere Mods: [Accessibility Mods by Grybyx](https://github.com/grybyx/)
