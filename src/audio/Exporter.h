// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

#include "audio/Performance.h"

namespace rt::audio {

// Where and how to write a take.
struct ExportOptions {
    enum Format { Flac, OggOpus, Mp3 };
    Format format = Flac;
    int bits = 24;              // FLAC: 16 or 24
    int rate = 48000;           // FLAC: 44100 to 192000; MP3: 44100 or 48000; Ogg Opus: always 48000
    std::filesystem::path path;
    std::string title;          // written in the file's tags
    bool tail = true;           // let the sound die out after the end (reverb); false: stop exactly at the end
    uint64_t skip = 0;          // take frames rendered but not written (a turn of a loop played first, so that
                                // its echoes are there from the start: a seamless loop)
};

// Writes takes as files: the take is played again on a synthesizer of its own, faster than real time, at the
// file's rate (above 96 kHz, the synthesizer's limit, at half the rate then upsampled twice). FLAC (lossless),
// Ogg Opus about 260 kbit/s, MP3 320 kbit/s; 16-bit FLAC is dithered. No Qt here.
class Exporter {
public:
    static const std::vector<int>& flacRates();         // 44100, 48000, 88200, 96000, 176400, 192000
    static ExportOptions normalized(ExportOptions o);   // the closest rate / bits the format takes
    static bool available(ExportOptions::Format f);    // the library on this computer can write it
    static const char* extension(ExportOptions::Format f);   // "flac", "opus", "mp3"

    // progress: 0..1; cancel: checked often. Returns false with error (English) on failure or cancel.
    // banks: the same files, in the same order, as the synthesizer the take was played on.
    static bool write(const Performance& take, const std::vector<std::string>& banks, const ExportOptions& options,
                      std::atomic<double>* progress, const std::atomic<bool>* cancel, std::string& error);
};

// Twice the sample rate, for 176.4 and 192 kHz: zeros between the samples, then a long linear-phase low-pass
// (windowed sinc, Kaiser) that keeps everything below the original Nyquist frequency.
class Upsampler2x {
public:
    Upsampler2x();
    // Interleaved stereo in (frames), interleaved stereo out (2 * frames).
    void process(const float* in, size_t frames, std::vector<float>& out);

private:
    std::vector<float> m_taps;
    std::vector<float> m_hist[2];   // last input samples of each side
};

} // namespace rt::audio
