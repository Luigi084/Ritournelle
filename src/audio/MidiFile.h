// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace rt::audio {

// Standard MIDI Files (.mid, format 0 or 1): read for the scores, written for the loop. No Qt here.
struct MidiMessage {
    uint64_t tick = 0;            // from the start, in ticks of the file (ppq per quarter note)
    uint8_t status = 0;           // channel message (0x80..0xEF); meta events below are kept apart
    uint8_t d1 = 0, d2 = 0;
};

struct MidiTrack {
    std::string name;
    std::vector<MidiMessage> messages;   // in time order
};

struct MidiFileData {
    int ppq = 480;
    double bpm = 120.0;           // the first tempo of the file
    int beatsPerBar = 4;          // the first time signature
    int beatUnit = 4;
    int keyFifths = 0;            // the first key signature (-7..7)
    std::vector<MidiTrack> tracks;
};

class MidiFile {
public:
    // False with a reason (English) for a file that is not a standard MIDI file.
    static bool read(const std::filesystem::path& path, MidiFileData& out, std::string& error);
    static bool parse(const std::vector<uint8_t>& bytes, MidiFileData& out, std::string& error);
    // Format 1: a first track with the tempo and time signature, then one track per MidiTrack.
    static std::vector<uint8_t> build(const MidiFileData& data);
    static bool write(const std::filesystem::path& path, const MidiFileData& data, std::string& error);
};

} // namespace rt::audio
