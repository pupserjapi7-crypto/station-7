# STATION 7 – First-Person-Horror in C++ mit raylib

[![Build](https://github.com/pupserjapi7-crypto/station-7/actions/workflows/build.yml/badge.svg)](https://github.com/pupserjapi7-crypto/station-7/actions/workflows/build.yml)

Ein verlassenes Krankenhaus bei Nacht. Du hast eine Taschenlampe mit begrenztem
Akku, fünf Schlüsselkarten fehlen und irgendwo im Flügel läuft etwas herum, das
deine Schritte hört.

Alles ist in C++17 mit raylib 5.5 umgesetzt. Das Ergebnis ist **eine einzelne
ausführbare Datei**: Die GLSL-Shader sind einkompiliert, Texturen und Geräusche
werden zur Laufzeit erzeugt. Es gibt keine Assets, die daneben liegen müssen –
Doppelklick, und das Spiel startet.

---

## Bauen

Voraussetzungen: CMake ≥ 3.20 und ein C++17-Compiler. raylib wird beim ersten
Konfigurieren automatisch aus dem Quellcode gebaut, wenn es nicht installiert
ist (dafür wird einmalig Internet benötigt).

### Windows

**Mit Visual Studio 2022** (Developer Command Prompt oder normale Konsole):

```bat
cmake -S . -B build
cmake --build build --config Release
build\Release\station7.exe
```

**Mit MinGW-w64**:

```bat
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
build\station7.exe
```

Unter Windows entsteht eine GUI-Anwendung (kein Konsolenfenster) mit statisch
gelinkter C++-Runtime. Die EXE lässt sich frei kopieren, sie braucht außer
Windows selbst nichts.

### Linux

```bash
sudo apt install build-essential cmake libgl1-mesa-dev    # Debian/Ubuntu
# Fedora: sudo dnf install gcc-c++ cmake mesa-libGL-devel
# Arch:   sudo pacman -S base-devel cmake mesa

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/station7
```

Wer eine System-raylib bevorzugt (`sudo apt install libraylib-dev`), kann sie
einfach installieren – `CMakeLists.txt` findet sie über `find_package` bzw.
`pkg-config` und baut dann nichts selbst.

---

## Steuerung

| Taste | Funktion |
|---|---|
| `W A S D` | Laufen |
| Maus | Umsehen |
| `Shift` | Rennen (verbraucht Ausdauer) |
| `F` | Taschenlampe ein/aus |
| `E` | Karte/Batterie nehmen, Spind öffnen/verlassen, Flucht antreten |
| `Esc` | Pause (mit Neustart und Hauptmenü) |
| `F12` | Bildschirmfoto als `station7-shot.png` neben der EXE |
| `Enter` / `W` `S` | Menübedienung |

**Ziel:** fünf Schlüsselkarten finden, dann zum Notausgang am Nordende des
Hauptkorridors. Berührt dich das Monster, ist die Nacht vorbei.

---

## Einstellungen

Alle Werte lassen sich im Spiel unter **EINSTELLUNGEN** ändern (Hauptmenü oder
Pause). Gespeichert wird in `%APPDATA%\Station7\settings.ini` – die Datei kann
auch von Hand bearbeitet werden; fehlt sie, gelten die Defaults aus
`src/config.h`.

| Einstellung | Wirkung |
|---|---|
| Gesamtlautstärke | Master-Volume der ganzen Anwendung |
| Effekte | Lautstärke aller Spielgeräusche relativ dazu |
| Maus-Empfindlichkeit | Faktor 0,3–2,5 auf die Grundempfindlichkeit |
| Sichtfeld | Kamera-FOV 60–100° |
| Vollbild, VSync | Fenstermodus und Bildsynchronisation |
| Flackern reduzieren | dämpft Stroboskop, Blitze und Lampenflattern |
| Kamera-Schütteln | schaltet das Zittern bei Panik und Jumpscare ab |
| Filmkorn | deaktiviert Filmkorn und Farbfehler (PostFX) |

Beim ersten Start erscheint ein Hinweis zu Jump Scares, lautem Ton und
flackerndem Licht. Zusätzlich zeigt `F3` jederzeit ein Debug-Overlay (FPS,
Monsterzustand, Entfernung).

## Projektstruktur

```
CMakeLists.txt          Build für Windows + Linux, Shader-Einbettung, statisches Linken
assets/shaders/         GLSL-Quellen (werden beim Bauen in die EXE eingebettet)
  world.vs / world.fs   Beleuchtung: Spotlight, Ambient, Nebel
  post.fs               Filmkorn, Vignette, Aberration, Gefahren-Flackern
cmake/
  embedded_shaders.h.in Vorlage für den generierten String-Header
  patch_glfw_dinput.cmake  DirectInput-Ausfall wird beim Start ignoriert
src/
  main.cpp              Einstiegspunkt, Fehler-Log für GUI-Builds
  game.h/.cpp           Zustandsautomat (Menü, Spiel, Pause, Tod, Sieg)
  config.h              alle Tuning-Werte (Geschwindigkeit, KI, Akku, Nebel ...)
  levelmap.h            Grundriss des Krankenhauses als ASCII-Karte
  level.h/.cpp          Raster, Kollision, A*-Wegfindung, Geometrie, Pickups
  player.h/.cpp         Bewegung, Kamera-Bob, Atmen, Ausdauer, Akku, Verstecken
  monster.h/.cpp        Patrouille, Hören, Sichtkegel, Jagd, Suche, Darstellung
  lighting.h/.cpp       Shader-Uniforms (Lampe, Kamera, Nebel, Gefahr)
  postfx.h/.cpp         Render-Textur + Post-Processing-Shader
  textures.h/.cpp       prozedurale Wand-, Boden-, Metall-, Karten-Texturen
  audio.h/.cpp          synthetisierte Sounds + 3D-Positionierung
  meshbuilder.h/.cpp    Quader/Flächen zu einem Mesh zusammenfassen
  ui.h/.cpp             HUD, Menüs, Steuerungsseite
  utils.h/.cpp          Zufall, Kamera-/Texthelfer
```

`assets/shaders` ist die **editierbare Quelle**: CMake liest die Dateien beim
Konfigurieren und schreibt daraus `build/generated/embedded_shaders.h`. Änderst
du einen Shader, löst der nächste Build automatisch einen neuen Configure-Lauf
aus. Zur Laufzeit wird keine Datei mehr geöffnet.

---

## Wie es funktioniert

### Licht (Spotlight mit weichen Kanten)

raylib hat keine eingebaute Beleuchtung. Stattdessen bekommen alle Modelle einen
eigenen Shader (`lighting.cpp` setzt ihn auf jedes Material). raylib liefert pro
`DrawModel` automatisch `mvp`, `matModel`, `matNormal`, `colDiffuse` und
`texture0`; die übrigen Werte setzt das Spiel jeden Frame:

* `flashPos` / `flashDir` – Position und Blickrichtung der Kamera
* `flashInner` / `flashOuter` – Kosinus von Kern- und Randwinkel; dazwischen
  blendet `smoothstep` die Kante weich ab
* `flashRange`, `flashIntensity`, `flashOn` – Reichweite, Akkuleistung, Schalter
* `viewPos`, `dangerLevel`, `timeSec` – Kamera, Gefahrenpuls, Flackern
* `ambientColor`, `fogColor`, `fogDensity` – einmalig beim Laden gesetzt

Der Fragment-Shader rechnet pro Pixel: Kegelanteil × quadratische
Distanzdämpfung × Lambert + kleiner Glanz, dazu eine sehr dunkle
Hemisphären-Grundhelligkeit. Der Nebel ist exponentiell und wird vom
Lampenkegel leicht durchdrungen, damit ein Halo entsteht.

### Post-Processing

Die 3D-Szene geht in eine `RenderTexture2D`, danach wird ein Fullscreen-Quad mit
`post.fs` darübergelegt: chromatische Aberration (zum Rand hin stärker),
Vignette, animiertes Filmkorn, dezente Scanlines sowie ein rotes Pulsieren und
Bildzittern, das mit der Nähe des Monsters zunimmt (`dangerLevel`).

### Kamera

Kopfwackeln beim Gehen (vertikal + seitlich + leichte Rollneigung), ruhiges
Atmen im Stand (schneller, wenn die Ausdauer leer ist) und zusätzliches Zittern
bei Gefahr. Beim Rennen wächst das Sichtfeld leicht.

### Monster-Modell

Bucklige Gestalt aus gedrehten Quadern (`MeshBuilder::AddBoxRotated`): nach vorn
gestaffelte Wirbel, hochgezogene Schultern mit dem tief dazwischen gesenkten
Schädel, Rippen und Wirbelknöpfe unter der Haut sowie unnatürlich lange Arme mit
Krallenfingern, die bis unter die Knie reichen. Augen und Fratze liegen nicht in
der 3D-Szene – Billboards verschwinden in dieser Renderkette hinter dem
Kopfquader –, sondern werden als Bildschirmraum-Zeichnung auf den projizierten
Kopf gelegt (`Monster::DrawFace`, aufgerufen nach `EndMode3D`). Gezeichnet wird
nur bei bestehender Sichtlinie, sonst würden die Augen durch Wände leuchten. Aus
der Ferne glühen nur die Augen; Schlund, Zähne und Blutrinnsale kommen erst aus
der Nähe dazu.

### Monster-KI

Vier Zustände in `monster.cpp`:

* **Patrouille** – läuft eine Liste von Wegpunkten ab
* **Untersuchen** – ist ein Schritt gehört worden, geht es dorthin und schaut sich um
* **Jagd** – Sichtkegel (80°), Sichtlinie und Reichweite erfüllt, dann A*-Pfad zum Spieler
* **Suche** – nach 4 s ohne Sicht wird die letzte bekannte Position abgesucht

Rennen ist bis 12 m hörbar, Gehen bis 4,5 m. Ist die Taschenlampe aus, sieht das
Monster nur halb so weit. Wegfindung ist A* auf dem Raster (8 Nachbarn, kein
Ecken-Abschneiden) mit anschließender Sichtlinien-Glättung.

### Verstecken

Spinde blockieren ihre Rasterzelle. Mit `E` schlüpft die Kamera hinein, der
Blickwinkel ist begrenzt und das Monster kann dich im Spind nicht sehen. Sucht
es allerdings direkt davor (unter 1,6 m), findet es dich.

### Sound

`audio.cpp` synthetisiert alle Klänge beim Start in einem Worker-Thread: Ambient-Drohne (14-s-Loop aus
Teiltönen mit ganzzahligen Zyklen, damit nahtlos), drei Schrittvarianten,
Herzschlag, Monsteratmen, Knarzen, Brüllen, Karten-/Batterie-Pickup, Spind,
Tür und Menü-Klick. Da raylib keine 3D-Audio-API hat, wird die Positionierung
selbst gerechnet: Distanz → Lautstärke, Winkel zur Blickrichtung → Stereo-Pan.
Die Schritte sind dreilagig: kurzer Fersenklick, dumpfer Körperstoß mit
fallender Frequenz und nachziehendes Sohlen-Rauschen mit kurzem Gang-Nachhall;
ein zweiter, leiserer Aufschlag simuliert Ferse und Sohle. Das Monsteratmen
wechselt zwischen kurzem, zischendem Einatmen und langem, feuchtem Ausatmen mit
rasselnder Lunge und Gurgeln im Hals (4-s-Loop mit Stille an der Naht). Das
Kreischen ist eine Stimme aus drei verstimmten Sägezähnen, die über drei
State-Variable-Filter (Rachen, Mund, Brust) Formanten bekommt; der Ton schießt
in den ersten Millisekunden nach oben und fällt dann ab, dazu Raspeln und
Vibrato.

Die Synthese (reine PCM-Mathematik, etwa 3 s) läuft in einem `std::thread` und
overlappt sich mit dem Levelaufbau; das Menü ist sofort bedienbar. Nur das
Erzeugen der raylib-Sounds passiert im Hauptthread (`UploadSounds`), der sie im
ersten `Update` übernimmt. Bis dahin bleibt das Spiel stumm.

Der Herzschlag wird mit zunehmender Nähe schneller und lauter.

### Tod und Jumpscare

Vor dem Sprung gibt es einen Vorlauf von 1,6 s (`State::Panic`, `kPanicDuration`):
Die Taschenlampe flackert unregelmäßig und fällt zum Ende fast aus, kurze
schwarze Aussetzer legen das Bild weg, die Kamera zittert mit wachsendem
Sichtfeld, das HUD verschwindet und eine rote Sicht zieht sich zusammen. Der
Herzschlag läuft dabei auf Hochtouren – er kommt aus dem normalen Audio-Update,
weil das Monster direkt vor dir steht – und ein einmaliges Brüllen setzt den
Startschuss. Danach springt es.

Berührt dich das Monster, übernimmt es für 1,5 s den Bildschirm: Es springt
direkt vor die Kamera, wird dabei größer, die Kamera zittert und das Sichtfeld
reißt auf. Die Fratze – glühende Schlitzaugen mit senkrechter Pupille, dunkler
Schlund mit Zähnen, Bluttränen und Rinnsale – wird als Bildschirmraum-Zeichnung
auf den projizierten Kopf gelegt (`Monster::DrawJumpscareFace`); 3D-Billboards
verschwinden in dieser Renderkette hinter dem Kopfquader. Dazu kommen ein
synthetisiertes Kreischen (`MakeScream` in `audio.cpp`) und eine prozedurale
Bluttextur (`textures::Blood`), die ins Bild spritzt: Spritzer nehmen zu den
Rändern hin zu, dazu laufen Rinnsale nach unten. Ein roter Blitz läuft aus, das
Bild blendet schwarz, danach sackt die Kamera zu Boden und das Tod-Menü
erscheint mit Blut an den Rändern.

---

## Anpassen

* **Schwierigkeit, Tempo, Akku, Nebel:** `src/config.h` – alles an einer Stelle.
* **Level:** `src/levelmap.h`. Zeichen: `#` Wand, `.` Boden, `D` Tür, `b` Bett
  (blockiert), `L` Spind (blockiert), `K` Schlüsselkarte, `B` Batterie,
  `X` Ausgang, `P` Spielerstart, `M` Monsterstart. Zeilen müssen gleich lang
  bleiben und der Rand geschlossen sein; eine Zelle ist `cfg::CELL_SIZE` breit
  (2,6 m).
* **Patrouillenroute:** `kPatrolCells` in `src/level.cpp` (Zellkoordinaten).

---

## Fehlersuche

* **Fenster blitzt kurz auf und schließt sich sofort**
  → Dann ist meist die DirectInput-Registrierung von Windows beschädigt:
  `DirectInput8Create` liefert `E_FAIL`, GLFW meldet `Win32: Failed to create
  interface`, und raylib hält diesen gespeicherten GLFW-Fehler für einen
  gescheiterten Grafikaufbau (`PLATFORM: Failed to initialize graphics
  device`) – danach baut es ohne Kontext weiter und stürzt ab. Der Build patcht
  die Stelle in GLFW (`cmake/patch_glfw_dinput.cmake`), sodass fehlendes
  DirectInput nur „keine Gamepads“ bedeutet. Das Spiel nutzt keine Gamepads.
* **Fehlender OpenGL-3.3-Kontext** (alter Treiber, Remotedesktop)
  → Ebenfalls in `station7-log.txt` neben der EXE erkennbar. Grafiktreiber
  aktualisieren und lokal statt über eine Remotesitzung starten.
* **Kein Ton** → Es wurde kein Ausgabegerät gefunden; das Spiel läuft dann
  stumm weiter.
* **Menüschrift** → Es wird eine Systemschrift gesucht (Segoe UI unter Windows,
  DejaVu unter Linux). Fehlt sie, greift raylibs Bitmap-Font.
* **Konsolenausgabe zum Debuggen** → einmalig mit
  `-DSTATION7_CONSOLE=ON` konfigurieren (Windows).

---

## Hinweis zum Stand der Prüfung

Verifiziert: CMake-Konfiguration und Kompilierung mit GCC 16.2 (MinGW-w64,
`-Wall -Wextra`) gegen raylib 5.5, Exit-Code 0. Die erzeugte EXE ist
eigenständig – sie importiert nur Windows-Systembibliotheken
(`KERNEL32`, `USER32`, `GDI32`, `SHELL32`, `WINMM`, `msvcrt`) und läuft als
GUI-Anwendung; die Shader sind nachweislich einkompiliert, der `assets`-Ordner
wird zur Laufzeit nicht mehr benötigt.

Geprüft auf echter Hardware: Die EXE startet per Doppelklick, das Menü und die
Spielszene werden gerendert (1280×720, HUD, Hinweistext, Nebel, Taschenlampe),
und das Spiel lief ohne Absturz; beendet wurde der Prozess nach der Prüfung von
Hand. Ursache des vorherigen „Fenster blitzt auf und verschwindet“ war das
defekte DirectInput des Systems (siehe Fehlersuche), nicht die Grafikkarte.

Geometrie und Texturen wurden anhand von Spiel-Screenshots (`F12`) geprüft:
Wände, Boden und Decke sind geschlossen, die Boden- und Deckenkacheln fluchten
mit den Zellgrenzen, und das Fliesenband der Wand sitzt genau einmal unten.

Startzeit gemessen (Windows, Release-Build, Zeitmarken relativ zum
Prozessstart, je drei Läufe): Vor dem Umbau war das Menü nach 3217 ms da, davon
rund 3040 ms allein für die Sound-Synthese im Hauptthread. Jetzt erscheint das Menü
nach 373–467 ms, die Klänge sind nach 3327–3403 ms im Hintergrund übernommen.

Seit dem Umbau zusätzlich geprüft: Der Start zeigt sofort einen Ladebildschirm
mit Fortschritt, der Optionsbildschirm
ist erreichbar und die Einstellungsdatei wird beim Ändern angelegt. Jeder Push
baut die EXE automatisch über GitHub Actions (Windows/MSVC und Linux/GCC) und
legt sie als Artefakt ab.

Nicht geprüft: ein vollständiger Durchlauf (alle fünf Karten, Monsterkontakt,
Tod und Sieg), die genaue Wirkung der Audio-Occlusion im Spiel sowie der Klang
auf echter Ausgabe-Hardware.

---

## Lizenz

MIT – siehe [LICENSE](LICENSE).
