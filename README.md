<p align="center"><img src="src/resources/icons/ritournelle.png" width="128" alt="Ritournelle"></p>

# Ritournelle

**Free software for the Arturia MiniLab 3: play, loop and record — on Windows, Linux and macOS.**
*[Version française plus bas](#français).*

Ritournelle wants to use **100 % of the MiniLab 3**: choose sounds from the keyboard itself, play them, loop
them, record in high quality (up to 24 bit / 192 kHz, FLAC and Ogg Opus), with the best free sound libraries.
A kind of GarageBand made for a 25-key keyboard, open to everyone.

## Status: alpha 0.01 — the foundations

What works today:

- the MiniLab 3 is found automatically and followed when it is plugged in or out;
- the keyboard is drawn live: knobs, faders, pads with their lights, keys, touch strips, pedal, main encoder;
- Ritournelle writes on the MiniLab's display and lights its pads;
- MIDI diagnostic window (every message, saved to a text file for bug reports);
- 9 languages, automatic updates.

Coming next (see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)): sound engine (SFZ / SF2), sound browser on the
display, looper, recording, library manager.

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

- **Linux (Fedora)**: `sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel alsa-lib-devel python3` then `./build_linux.sh`
- **Linux (Ubuntu/Debian)**: `sudo apt install cmake ninja-build g++ qt6-base-dev libasound2-dev python3` then `./build_linux.sh`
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

**État : alpha 0.01, les fondations.** Le MiniLab 3 est détecté automatiquement, dessiné en direct (boutons,
faders, pads, touches, bandes tactiles, pédale, encodeur), Ritournelle écrit sur son écran et allume ses pads, une
fenêtre de diagnostic MIDI enregistre tous les messages, 9 langues, mises à jour automatiques.
À venir : moteur de sons (SFZ / SF2), navigation dans les sons depuis l'écran, looper, enregistrement.

**Le MiniLab 3 doit être en mode DAW** : appuyez sur **Shift + Pad 3** jusqu'à ce que l'écran affiche **DAW**
(l'ordinateur ne peut pas changer le mode lui-même). Ritournelle vous prévient si ce n'est pas le cas.

**Téléchargement** : [dernière version](https://github.com/Luigi084/Ritournelle/releases/latest) — installateur
Windows, AppImage Linux, image disque macOS universelle (non notarisée : première ouverture par *Réglages Système >
Confidentialité et sécurité > Ouvrir quand même*).

**Traduire** : voir [docs/TRANSLATING.md](docs/TRANSLATING.md), sans programmer. **Contribuer** :
[CONTRIBUTING.md](CONTRIBUTING.md). **Licence** : GNU GPL version 3 ou ultérieure.
