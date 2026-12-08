// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <string>
#include <vector>

// SFZ instruments added by the user: their family guessed from their names, their files found in a folder.
// No Qt here (tested alone).
namespace rt::audio {

// The family (Sound::category(), 0 = Pianos ... 15 = Sound effects, 16 = 80s synths) an SFZ instrument
// probably belongs to, from the words of its file name, then of its folders (nearest first): "Salamander Grand
// Piano V3/SalamanderGrandPianoV3.sfz" -> Pianos, "VSCO/Strings/Violin Section.sfz" -> Strings. Words, not
// letters: "bass" finds "Bass" and "Synth_Bass" but not "Bassoon"; plurals too. -1: no word known (the
// caller chooses, the user corrects).
int guessSfzFamily(const std::string& path);

// A name to show for an instrument: its file name without ".sfz", "_" and "-" as spaces.
std::string sfzDisplayName(const std::string& path);

// The .sfz files under FOLDER (its subfolders too, symbolic links not followed), sorted, at most MAX.
std::vector<std::string> findSfzFiles(const std::string& folder, std::size_t max = 1000);

} // namespace rt::audio
