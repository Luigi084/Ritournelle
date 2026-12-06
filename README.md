<p align="center"><img src="src/resources/icons/ritournelle.png" width="128" alt="Ritournelle"></p>

# Ritournelle

**Free software for the Arturia MiniLab 3: play, loop and record — on Windows, Linux and macOS.**
*[Version française plus bas](#français).*

**Download for Windows, Linux and macOS: <https://ritournelle.arden-hifi.fr/>** — by **Luigi LAPLACE**.

Ritournelle wants to use **100 % of the MiniLab 3**: choose sounds from the keyboard itself, play them, loop
them, record in high quality (up to 24 bit / 192 kHz, FLAC and Ogg Opus), with the best free sound libraries.
A kind of GarageBand made for a 25-key keyboard, open to everyone.

## Status: alpha 0.09 — blocks along the loop, volume per layer

What works today:

- **sound**: plug the MiniLab 3, play. 274 sounds and 13 drum kits (the free *GeneralUser GS* bank, included),
  through the computer's default sound output;
- **main encoder**: turn it to change the sound, press it to jump to the next family (pianos, organs,
  guitars...); the name is shown on the MiniLab's display, and the window lists every sound by family;
- **pads, bank A**: drums (kick, snare, hi-hats, clap, toms, crash);
- **pads, bank B** (Shift + Pad 2): one pad per layer of the loop, in the colour of its track: press an empty pad
  to record, press again to keep, short press to mute or hear, hold 1.5 s to remove;
- **faders**: volume, reverb, chorus, drums; **knobs 1 and 2**: volume and pan of the keys; touch strips (pitch
  and vibrato) and the sustain pedal play too;
- **loop**: Shift + Pad 7 (Rec) arms it, the first note starts it, Rec again closes it; then each Rec records a
  new layer over it with the current sound (drums, bass, chords...); Shift + Pad 6 plays or stops, Shift + Pad 4
  undoes the last layer; up to 8 layers (also keys R, Space, Ctrl+Z);
- **loops in bars**: tempo (or tap tempo, Shift + Pad 8) and 1 to 8 bars; a bar of count-in, the loop closes by
  itself on time; metronome;
- **tracks**: one lane per layer with the instrument's name and its notes, the play head, the beats; each layer
  keeps the volume and pan it was recorded with (right click: Volume and pan...); its **blocks** can be copied
  (Ctrl+C / Ctrl+V), duplicated N times and dragged along the loop, snapping to the bars; double click to mute;
  stereo output meter;
- **recording to a file**: Record (Ctrl+R) takes everything played, keys, pads and loop; Export (Ctrl+E) writes it
  as **FLAC** (24 bits / 48 kHz by default, 16 or 24 bits from 44.1 to 192 kHz), **Ogg Opus** or **MP3** 320 kbit/s;
  the loop alone can be exported too, played as many times as wanted (once: a seamless loop);
- the MiniLab 3 is found automatically and followed when it is plugged in or out, drawn live in the window;
- MIDI diagnostic window, 9 languages, automatic updates.

Coming next (see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)): saving loops, choice of the sound output and latency, more sound libraries (SFZ).

### The MiniLab 3 must be in DAW mode

Press **Shift + Pad 3** until the display shows **DAW** (the computer cannot switch the mode itself).
Ritournelle tells you when the keyboard is in another mode.

## Download

The simplest: **<https://ritournelle.arden-hifi.fr/>**. Or the
[latest release on GitHub](https://github.com/Luigi084/Ritournelle/releases/latest):

- **Windows 10/11 (64-bit)**: `Ritournelle-Setup-….exe`
- **Linux** (distributions of 2024 and later, x86_64): `Ritournelle-…-x86_64.AppImage` — make it executable, then run it
- **macOS 14.4+** (Apple Silicon and Intel): `Ritournelle-…-macos-universal.dmg` — the application is not notarised:
  the first time, open it from *System Settings > Privacy & Security > Open Anyway*

Ritournelle checks for updates at start-up (it can be turned off in the Help menu).

## Languages

English, Français, Deutsch, Español, Italiano, Português (Brasil), Русский, 简体中文, 日本語.
Your language is missing, or a translation could be better? See [docs/TRANSLATING.md](docs/TRANSLATING.md):
no programming needed.

## Build from source

- **Linux (Fedora)**: `sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel alsa-lib-devel fluidsynth-devel libsndfile-devel pkgconf python3` then `./build_linux.sh`
- **Linux (Ubuntu/Debian)**: `sudo apt install cmake ninja-build g++ qt6-base-dev libasound2-dev libfluidsynth-dev libsndfile1-dev pkg-config python3` then `./build_linux.sh`
- **macOS**: vcpkg, then `VCPKG_ROOT=~/vcpkg ./build_macos.sh`
- **Windows**: Visual Studio 2022 and vcpkg, then `build_windows.bat`

Packages (AppImage, installer, dmg) are made by GitHub Actions: see [docs/PUBLIER.md](docs/PUBLIER.md).

## Contributing

Bug reports (with the MIDI diagnostic file), translations, code, sound libraries: all welcome.
See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

GNU GPL version 3 or later. Third-party software: [THIRD_PARTY.md](THIRD_PARTY.md).
MiniLab and Arturia are trademarks of Arturia; Ritournelle is not affiliated with Arturia.

---

## Français

**Logiciel libre pour l'Arturia MiniLab 3 : jouer, boucler, enregistrer — sous Windows, Linux et macOS.**

**Téléchargement pour Windows, Linux et macOS : <https://ritournelle.arden-hifi.fr/>** — par **Luigi LAPLACE**.

Ritournelle veut exploiter **100 % du MiniLab 3** : choisir les sons depuis le clavier lui-même, les jouer, les
boucler, enregistrer en haute qualité (jusqu'à 24 bits / 192 kHz, FLAC et Ogg Opus), avec les meilleures banques
de sons libres. Une sorte de GarageBand pensé pour un clavier 25 touches, ouvert à tous.

**État : alpha 0.09, blocs dans la boucle, volume par couche.** Branchez le MiniLab 3 et jouez : 274 sons et 13 kits de batterie (la
banque libre *GeneralUser GS*, fournie) sur la sortie son par défaut de l'ordinateur. L'encodeur principal change
de son (tourner) ou de famille (appuyer), le nom s'affiche sur l'écran du MiniLab et la fenêtre liste tous les sons
par famille. Les pads de la banque A jouent la batterie ; ceux de la banque B (Shift + Pad 2) portent les couches
de la boucle, un pad par couche dans la couleur de sa piste (appuyer pour enregistrer, couper ou entendre,
maintenir pour effacer) ; les faders règlent volume, réverbération, chorus et batterie, les
encodeurs 1 et 2 le volume et le panoramique du clavier ; bandes tactiles et pédale de sustain fonctionnent.
**Boucle** : Shift + Pad 7 (Rec) l'arme, la première note la démarre, Rec la referme ; chaque Rec suivant enregistre
une nouvelle couche par-dessus avec le son du moment (batterie, basse, accords…) ; Shift + Pad 6 lit ou arrête,
Shift + Pad 4 annule la dernière couche ; jusqu'à 8 couches, chacune entendue ou coupée depuis la fenêtre
(aussi touches R, Espace, Ctrl+Z). **En mesures** : tempo (ou tap tempo, Shift + Pad 8) et 1 à 8 mesures,
une mesure de décompte, la boucle se referme toute seule pile à la fin ; métronome. **Pistes** : une ligne
par couche avec le nom de l'instrument et ses notes, la barre de lecture ; chaque couche garde le volume et le
panoramique de son enregistrement (clic droit : Volume et panoramique...) ; ses **blocs** se copient
(Ctrl+C / Ctrl+V), se dupliquent N fois et se glissent le long de la boucle, calés sur les mesures ; double clic
pour couper ; vumètre stéréo. **Enregistrement** : Enregistrer (Ctrl+R) prend tout ce qui est joué, clavier, pads
et boucle ; Exporter (Ctrl+E) l'écrit en **FLAC** (24 bits / 48 kHz par défaut, 16 ou 24 bits de 44,1 à
192 kHz), **Ogg Opus** ou **MP3** 320 kbit/s ; la boucle seule s'exporte aussi, jouée autant de fois que voulu
(une fois : boucle sans blanc).
Détection automatique, clavier dessiné en direct, diagnostic MIDI, 9 langues, mises à jour automatiques.
À venir : sauvegarde des boucles, choix de la
sortie son et de la latence, banques SFZ.

**Le MiniLab 3 doit être en mode DAW** : appuyez sur **Shift + Pad 3** jusqu'à ce que l'écran affiche **DAW**
(l'ordinateur ne peut pas changer le mode lui-même). Ritournelle vous prévient si ce n'est pas le cas.

**Téléchargement** : <https://ritournelle.arden-hifi.fr/>, ou la
[dernière version sur GitHub](https://github.com/Luigi084/Ritournelle/releases/latest) — installateur
Windows, AppImage Linux, image disque macOS universelle (non notarisée : première ouverture par *Réglages Système >
Confidentialité et sécurité > Ouvrir quand même*).

**Traduire** : voir [docs/TRANSLATING.md](docs/TRANSLATING.md), sans programmer. **Contribuer** :
[CONTRIBUTING.md](CONTRIBUTING.md). **Licence** : GNU GPL version 3 ou ultérieure.
