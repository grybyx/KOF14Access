KOFXIVAccess 0.1.3 – Accessibility mod for THE KING OF FIGHTERS XIV STEAM EDITION
==================================================================================

New in version 0.1.3
- Side switch now follows the direction your fighter faces, as the game turns it. No more quick left-right-left when fighters only overlap for a moment during hits, dashes or jumps.
- Character select: the opponent's picks are announced too ("Opponent: IORI YAGAMI chosen, place 1").

Version 0.1.2 (fight help, first version)
- Opponent locator: a short tone from the opponent's direction. Faster = closer, lower = opponent weakened, a fifth higher = opponent in the air. It starts with the fight ("Go") and is silent in the pause menu.
- Side switch: three bells from the opponent's new direction (optionally with speech). Short low tone when the opponent crouches.
- Rising two-tone at the start of each fight and round. Announcements "Low energy" (below a quarter, with warning tone), "Opponent weakened" and K.O.
- F5 or L3 in a fight: side, distance and energy of both fighters.
- New mod menu page "Fight help" (the menu appears once more at the next start).
- Menus: confirming opens a new screen (whole list read); handicap select reads only the new level; color select says "Color 2"; the pause menu is read when it opens, no longer while the fight loads; the name to a description comes from the menu itself.

Version 0.1.1
- Menus: only the newly selected item is read, with its position (for example "VERSUS, 2 of 10", then the description). Questions such as YES/NO announce only the chosen answer.
- F4 reads the game's key bar with button names (for example "A: Enter, B: Back"); Shift+F4 lists the mod keys.
- Character select: "SYLVIE PAULA PAULA chosen, place 1".
- Order select: the buttons of your team members ("X: Sylvie, Y: Daimon, A: Dinosaur") and the opponents; each chosen place and the finished order.
- Controller select (Versus): which side your controller is on ("Left: player 1 …").
- Fewer stray texts (placeholders, empty fields, CPU tiles, key bars).
- The mod announces its version at the start.

Version 0.1.0 (first test version)
- Mod menu with all switches, shown before the game at the first start. Afterwards F11, or View and R3 together on the controller.
- Mod language and voice follow the game language automatically (German or English).
- The game's texts are read aloud: menu items, descriptions, options, questions and messages. With the description of a menu item the mod also says its name. First version, it will be improved with your tests.
- Subtitles of the movies and of the conversations before a fight are read (the characters only speak Japanese). Win quotes are read after the fight.

About the game
THE KING OF FIGHTERS XIV is SNK's 3D fighting game from 2016 (PC version 2017) with the classic three-on-three team battles, 58 fighters, a story mode, training, missions and online play.
Steam page: https://store.steampowered.com/app/571260/

Installation
1. Open the game folder: in Steam right-click the game, Manage, Browse local files. Usually D:\SteamLibrary\steamapps\common\THE KING OF FIGHTERS XIV.
2. Unpack the ZIP file into this folder. Afterwards the folder contains version.dll and the folder KOFXIVAccess next to kofxiv.exe.
3. Start the game as usual. At the first start the mod menu appears before the game window.
Uninstall: delete version.dll, the folder KOFXIVAccess and the files KOFXIVAccess_README.txt and KOFXIVAccess_Daten_sammeln.exe.

Keys
- F11: mod menu (the game is paused while it is open). Controller: View and R3 together (adjustable).
- Ctrl alone or F10: stop speech.
- F9 or R3: repeat the last announcement.
- F2: read all texts of the current screen again. F3: repeat the last menu announcement.
- F4: the game's key bar, Shift+F4: list of the mod keys. F5: status (in a fight: side, distance and energy; controller: L3). F7 faster, Shift+F7 slower speech.
- F12: marker in the log (please press it when something goes wrong and mention it).
In the mod menu: arrow keys or D-pad choose, Enter or A changes, F1 or Y explains, Backspace, Escape or B goes back, F11 or Start saves.

Speech output
SAPI voices (default), OneCore voices or your screen reader (NVDA, JAWS and others) via the Prism library. Choose it in the mod menu under Language and voice.

Test data
After a test, start KOFXIVAccess_Daten_sammeln.exe in the game folder. It puts a ZIP file with the logs on your desktop.

Known limitations (test version)
- Early test version (pre-release), made for the Steam version 1.26 of the game.
- Mod announcements and voices in English and German only. With another game language the mod speaks English.
- Fight help so far tested in VERSUS (single and team) against the computer. STORY, TRAINING, MISSION and local two-player fights are not tested yet.
- Not yet available: power gauge, MAX mode and stun information, round and time-over announcements, projectile warnings, name of the active team fighter.
- Not read yet: the cursor in the stage select (only the list of stages), the button inputs in the command list (they are pictures), the numbers on result and record screens.
- The mod menu is locked while playing online.

Online play
The mod only reads game data; it does not change the game. The mod menu pauses the game and is locked in online lobbies and fights. No anti-cheat is known for this game, but SNK has not made any statement about mods. Use the mod online at your own risk.

This is an unofficial fan project, not affiliated with or endorsed by SNK CORPORATION.

Support and more mods
Donation: https://buymeacoffee.com/blindretrogamer/
Accessibility Mods by Grybyx: https://github.com/grybyx/

License: GPL-3.0 (KOFXIVAccess\LICENSE.txt), third-party notices in KOFXIVAccess\THIRD_PARTY_NOTICES.txt.


Deutsch
=======

KOFXIVAccess 0.1.3 – Zugänglichkeits-Mod für THE KING OF FIGHTERS XIV STEAM EDITION

Neu in Version 0.1.3
- Der Seitenwechsel richtet sich jetzt nach der Blickrichtung deiner Figur, so wie das Spiel sie umdreht. Kein schnelles Links-Rechts-Links mehr, wenn sich die Figuren bei Treffern, Sprints oder Sprüngen nur kurz überlappen.
- Kämpferwahl: Auch die Wahl für den Gegner wird angesagt („Gegner: IORI YAGAMI gewählt, Platz 1“).

Version 0.1.2 (Kampfhilfen, erste Fassung)
- Gegner-Peilton: kurzer Ton aus der Richtung des Gegners. Schneller = näher, tiefer = Gegner geschwächt, eine Quinte höher = Gegner in der Luft. Er startet mit dem Kampf („Go“) und schweigt im Pausenmenü.
- Seitenwechsel: drei Glockentöne aus der neuen Richtung des Gegners (auf Wunsch mit Ansage). Kurzer tiefer Ton, wenn der Gegner sich duckt.
- Steigender Zweiklang zu Beginn jedes Kampfs und jeder Runde. Ansagen „Wenig Energie“ (unter einem Viertel, mit Warnton), „Gegner geschwächt“ und K. o.
- F5 oder L3 im Kampf: Seite, Abstand und Energie beider Kämpfer.
- Neue Seite „Kampfhilfen“ im Mod-Menü (das Menü erscheint beim nächsten Start einmal).
- Menüs: Bestätigen öffnet einen neuen Bildschirm (ganze Liste); bei der Handicap-Wahl nur die neue Stufe; Farbwahl „Farbe 2“; das Pausenmenü wird beim Öffnen gelesen, nicht mehr beim Laden des Kampfs; der Name zur Beschreibung kommt aus dem Menü selbst.

Version 0.1.1
- Menüs: Es wird nur der neu gewählte Punkt mit Position gelesen (zum Beispiel „VERSUS, 2 von 10“, dann die Beschreibung). Bei Rückfragen wie JA/NEIN kommt nur die gewählte Antwort.
- F4 liest die Tastenleiste des Spiels mit Tastennamen (zum Beispiel „A: Bestätigen, B: Zurück“); Umschalt+F4 nennt die Mod-Tasten.
- Kämpferwahl: „SYLVIE PAULA PAULA gewählt, Platz 1“.
- Reihenfolge: die Tasten deiner Teammitglieder („X: Sylvie, Y: Daimon, A: Dinosaur“) und die Gegner; jeder gewählte Platz und die fertige Reihenfolge.
- Controller-Auswahl (Versus): auf welcher Seite dein Controller steht („Links: Spieler 1 …“).
- Weniger Störtexte (Platzhalter, leere Felder, CPU-Kacheln, Tastenleisten).
- Der Mod sagt beim Start seine Version an.

Version 0.1.0 (erste Testversion)
- Mod-Menü mit allen Schaltern, beim ersten Start vor dem Spiel. Danach F11 oder am Controller Ansicht und R3 zusammen.
- Sprache und Stimme des Mods folgen automatisch der Spielsprache (Deutsch oder Englisch).
- Die Texte des Spiels werden vorgelesen: Menüpunkte, Beschreibungen, Optionen, Rückfragen und Meldungen. Zur Beschreibung eines Menüpunkts sagt der Mod auch dessen Namen. Erste Fassung, sie wird mit deinen Tests verbessert.
- Untertitel der Filme und der Gespräche vor einem Kampf werden vorgelesen (die Figuren sprechen nur Japanisch). Nach dem Kampf der Siegerspruch.

Über das Spiel
THE KING OF FIGHTERS XIV ist SNKs 3D-Kampfspiel von 2016 (PC-Fassung 2017) mit den klassischen Drei-gegen-drei-Teamkämpfen, 58 Kämpfern, Story-Modus, Training, Missionen und Online-Spiel.
Steam-Seite: https://store.steampowered.com/app/571260/

Installation
1. Spielordner öffnen: in Steam Rechtsklick auf das Spiel, Verwalten, Lokale Dateien durchsuchen. Meist D:\SteamLibrary\steamapps\common\THE KING OF FIGHTERS XIV.
2. Die ZIP-Datei in diesen Ordner entpacken. Danach liegen version.dll und der Ordner KOFXIVAccess neben kofxiv.exe.
3. Das Spiel wie gewohnt starten. Beim ersten Start erscheint das Mod-Menü vor dem Spielfenster.
Entfernen: version.dll, den Ordner KOFXIVAccess sowie KOFXIVAccess_README.txt und KOFXIVAccess_Daten_sammeln.exe löschen.

Tasten
- F11: Mod-Menü (das Spiel ist angehalten, solange es offen ist). Controller: Ansicht und R3 zusammen (einstellbar).
- Strg allein oder F10: Sprache stoppen.
- F9 oder R3: letzte Ansage wiederholen.
- F2: alle Texte des aktuellen Bildschirms noch einmal lesen. F3: letzte Menüansage wiederholen.
- F4: Tastenleiste des Spiels, Umschalt+F4: Liste der Mod-Tasten. F5: Status (im Kampf: Seite, Abstand und Energie; Controller: L3). F7 schneller, Umschalt+F7 langsamer sprechen.
- F12: Markierung im Protokoll (bitte drücken, wenn etwas schiefgeht, und im Chat erwähnen).
Im Mod-Menü: Pfeiltasten oder Steuerkreuz wählen, Eingabe oder A ändert, F1 oder Y erklärt, Rücktaste, Escape oder B zurück, F11 oder Start speichert.

Sprachausgabe
SAPI-Stimmen (Standard), OneCore-Stimmen oder dein Screenreader (NVDA, JAWS und andere) über die Bibliothek Prism. Auswahl im Mod-Menü unter Sprache und Stimme.

Testdaten
Nach einem Test KOFXIVAccess_Daten_sammeln.exe im Spielordner starten. Es legt eine ZIP-Datei mit den Protokollen auf den Desktop.

Bekannte Einschränkungen (Testversion)
- Frühe Testversion (Vorabversion), gemacht für die Steam-Fassung 1.26 des Spiels.
- Ansagen und Stimmen des Mods nur auf Deutsch und Englisch. Bei einer anderen Spielsprache spricht der Mod Englisch.
- Kampfhilfen bisher in VERSUS (Einzel und Team) gegen den Computer getestet. STORY, TRAINING, MISSION und lokale Zwei-Spieler-Kämpfe sind noch nicht getestet.
- Noch nicht vorhanden: Power-Leiste, MAX-Modus und Benommenheit, Runden- und Zeitablauf-Ansagen, Warnung vor Geschossen, Name des aktiven Teamkämpfers.
- Noch nicht vorgelesen: der Cursor in der Stage-Wahl (nur die Liste der Stages), die Tasteneingaben in der Befehlsliste (sie sind Bilder), die Zahlen auf Ergebnis- und Statistikbildschirmen.
- Das Mod-Menü ist im Online-Spiel gesperrt.

Online-Spiel
Der Mod liest nur und verändert das Spiel nicht. Das Mod-Menü hält das Spiel an und ist in Online-Lobbys und -Kämpfen gesperrt. Für das Spiel ist kein Anti-Cheat bekannt, SNK hat sich aber nicht zu Mods geäußert. Online-Nutzung auf eigenes Risiko.

Inoffizielles Fan-Projekt, nicht mit SNK CORPORATION verbunden und nicht von SNK unterstützt.

Unterstützung und weitere Mods
Donation: https://buymeacoffee.com/blindretrogamer/
Accessibility Mods by Grybyx: https://github.com/grybyx/

Lizenz: GPL-3.0 (KOFXIVAccess\LICENSE.txt), Hinweise zu Fremdteilen in KOFXIVAccess\THIRD_PARTY_NOTICES.txt.
