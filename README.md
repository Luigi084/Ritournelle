<p align="center"><img src="src/resources/icons/ritournelle.png" width="128" alt="Ritournelle"></p>

# Ritournelle

**Free software for the Arturia MiniLab 3: play, loop and record — on Windows, Linux and macOS.**
*[Version française plus bas](#français).*

Ritournelle wants to use **100 % of the MiniLab 3**: choose sounds from the keyboard itself, play them, loop
them, record in high quality (up to 24 bit / 192 kHz, FLAC and Ogg Opus), with the best free sound libraries.
A kind of GarageBand made for a 25-key keyboard, open to everyone.

## Status: alpha 0.02 — first sounds

What works today:

- **sound**: plug the MiniLab 3, play. 274 sounds and 13 drum kits (the free *GeneralUser GS* bank, included),
  through the computer's default sound output;
- **main encoder**: turn it to change the sound, press it to jump to the next family (pianos, organs,
  guitars...); the name is shown on the MiniLab's display, and the window lists every sound by family;
- **pads**: drums (bank A: kick, snare, hi-hats, clap, toms, crash; bank B: more percussion);
- **faders**: volume, reverb, chorus, drums; **knobs 1 and 2**: volume and pan of the keys; touch strips (pitch
  and vibrato) and the sustain pedal play too;
- the MiniLab 3 is found automatically and followed when it is plugged in or out, drawn live in the window;
- MIDI diagnostic window, 9 languages, automatic updates.

Coming next (see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)): choice of the sound output and latency, more
sound libraries (SFZ), looper, recording.

### The MiniLab 3 must be in DAW mode

Press **Shift + Pad 3** until the display shows **DAW** (the computer cannot switch the mode itself).
Ritournelle tells you when the keyboard is in another mode.

## Download

[Latest release](https://github.com/Luigi084/Ritournelle/releases/latest):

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

- **Linux (Fedora)**: `sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel alsa-lib-devel pulseaudio-libs-devel fluidsynth-devel pkgconf python3` then `./build_linux.sh`
- **Linux (Ubuntu/Debian)**: `sudo apt install cmake ninja-build g++ qt6-base-dev libasound2-dev libpulse-dev libfluidsynth-dev pkg-config python3` then `./build_linux.sh`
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

Ritournelle veut exploiter **100 % du MiniLab 3** : choisir les sons depuis le clavier lui-même, les jouer, les
boucler, enregistrer en haute qualité (jusqu'à 24 bits / 192 kHz, FLAC et Ogg Opus), avec les meilleures banques
de sons libres. Une sorte de GarageBand pensé pour un clavier 25 touches, ouvert à tous.

**État : alpha 0.02, premiers sons.** Branchez le MiniLab 3 et jouez : 274 sons et 13 kits de batterie (la
banque libre *GeneralUser GS*, fournie) sur la sortie son par défaut de l'ordinateur. L'encodeur principal change
de son (tourner) ou de famille (appuyer), le nom s'affiche sur l'écran du MiniLab et la fenêtre liste tous les sons
par famille. Les pads jouent la batterie, les faders règlent volume, réverbération, chorus et batterie, les
encodeurs 1 et 2 le volume et le panoramique du clavier ; bandes tactiles et pédale de sustain fonctionnent.
Détection automatique, clavier dessiné en direct, diagnostic MIDI, 9 langues, mises à jour automatiques.
À venir : choix de la sortie son et de la latence, banques SFZ, looper, enregistrement.

**Le MiniLab 3 doit être en mode DAW** : appuyez sur **Shift + Pad 3** jusqu'à ce que l'écran affiche **DAW**
(l'ordinateur ne peut pas changer le mode lui-même). Ritournelle vous prévient si ce n'est pas le cas.

**Téléchargement** : [dernière version](https://github.com/Luigi084/Ritournelle/releases/latest) — installateur
Windows, AppImage Linux, image disque macOS universelle (non notarisée : première ouverture par *Réglages Système >
Confidentialité et sécurité > Ouvrir quand même*).

**Traduire** : voir [docs/TRANSLATING.md](docs/TRANSLATING.md), sans programmer. **Contribuer** :
[CONTRIBUTING.md](CONTRIBUTING.md). **Licence** : GNU GPL version 3 ou ultérieure.
