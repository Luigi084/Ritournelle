// SPDX-License-Identifier: GPL-3.0-or-later
// Tests of the sound layer without a sound card: the sound list, the pads' drum notes, and, when the
// GeneralUser GS bank was downloaded at configure time, notes actually rendered by FluidSynth.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <thread>
#include <chrono>
#include <atomic>
#include "audio/AudioOutput.h"
#include "audio/Sounds.h"
#include "audio/Synth.h"

using namespace rt::audio;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        ++g_checks;                                                                    \
        if (!(cond)) {                                                                 \
            ++g_failures;                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                              \
    } while (0)

static Sound sound(int bank, int program, const char* name) {
    Sound s;
    s.bank = bank;
    s.program = program;
    s.name = name;
    return s;
}

static void catalogue() {
    const std::vector<Sound> all = {sound(0, 1, "Bright"), sound(128, 25, "TR-808"), sound(8, 0, "Piano var"),
                                    sound(0, 0, "Piano"), sound(0, 40, "Violin"), sound(128, 0, "Standard"),
                                    sound(0, 33, "Bass")};
    std::vector<Sound> melodic, kits;
    sortSounds(all, melodic, kits);
    CHECK(melodic.size() == 7);                  // the five sounds, then the two kits (for the keys)
    CHECK(melodic[5].isDrumKit() && melodic[6].isDrumKit());
    CHECK(melodic[5].category() == Sound::kDrumKitCategory);
    CHECK(kits.size() == 2);
    CHECK(melodic[0].name == "Piano");        // program 0 bank 0, then its variation (bank 8)
    CHECK(melodic[1].name == "Piano var");
    CHECK(melodic[2].name == "Bright");
    CHECK(melodic[3].name == "Bass");
    CHECK(kits[0].name == "Standard");
    CHECK(kits[1].isDrumKit());
    CHECK(melodic[3].category() == 4);        // Basses
    CHECK(std::string(categoryName(0)) == "Pianos");
    CHECK(std::string(categoryName(15)) == "Sound effects");
    CHECK(std::string(categoryName(16)) == "80s synths");
    CHECK(std::string(categoryName(17)) == "Drum kits");
    CHECK(std::string(categoryName(18)).empty());
    CHECK(nextCategoryStart(melodic, 0) == 3);   // pianos -> basses
    CHECK(nextCategoryStart(melodic, 3) == 4);   // basses -> strings
    CHECK(nextCategoryStart(melodic, 4) == 5);   // strings -> drum kits
    CHECK(nextCategoryStart(melodic, 5) == 0);   // wraps
    CHECK(previousCategoryStart(melodic, 4) == 3);   // strings -> basses
    CHECK(previousCategoryStart(melodic, 3) == 0);   // basses -> the first piano
    CHECK(previousCategoryStart(melodic, 1) == 5);   // within the pianos: the family before (wraps)
    CHECK(previousCategoryStart(melodic, 0) == 5);
    CHECK(previousCategoryStart({}, 0) == -1);
    CHECK(drumNoteName(81) != nullptr && drumNoteName(82) == nullptr);
    CHECK(nextCategoryStart({}, 0) == -1);

    // Pads: every one plays a named General MIDI drum, and no two the same.
    for (int p = 0; p < 16; ++p) {
        CHECK(drumNoteName(padDrumNote(p)) != nullptr);
        for (int q = 0; q < p; ++q) CHECK(padDrumNote(p) != padDrumNote(q));
    }
    CHECK(padDrumNote(0) == 36);   // pad 1: kick
    CHECK(padDrumNote(1) == 38);   // pad 2: snare
}

static double rms(const std::vector<float>& b) {
    double s = 0;
    for (float v : b) s += double(v) * v;
    return b.empty() ? 0.0 : std::sqrt(s / b.size());
}

static double peak(const std::vector<float>& b) {
    double p = 0;
    for (float v : b) p = std::max(p, double(std::fabs(v)));
    return p;
}

static void rendering(const char* bank) {
    if (!bank || !*bank || !std::ifstream(bank).good()) {
        std::printf("SKIP rendering: no sound bank (%s)\n", bank ? bank : "");
        return;
    }
    Synth synth(48000);
    CHECK(synth.ok());
    std::string error;
    const bool loaded = synth.load(bank, error);
    if (!loaded) std::printf("load: %s\n", error.c_str());
    CHECK(loaded);
    if (!loaded) return;
    CHECK(synth.sounds().size() >= 128);
    CHECK(!synth.drumKits().empty());
    std::printf("%zu sounds, %zu drum kits; first: %s, kit: %s\n", synth.sounds().size(), synth.drumKits().size(),
                synth.sounds().front().name.c_str(), synth.drumKits().front().name.c_str());
    CHECK(synth.sounds().front().program == 0 && synth.sounds().front().bank == 0);

    std::vector<float> buf(4800 * 2);
    synth.render(buf.data(), 4800);
    CHECK(peak(buf) < 1e-4);                       // nothing played yet: silence (FluidSynth 2.3's reverb adds
                                                   // a tiny offset against denormals, far below hearing)

    synth.select(0, synth.sounds().front());
    synth.noteOn(0, 60, 100);
    synth.render(buf.data(), 4800);                // 0.1 s of piano
    const double piano = rms(buf);
    std::printf("piano C4: rms %.4f, peak %.4f\n", piano, peak(buf));
    CHECK(piano > 0.005);
    CHECK(peak(buf) < 1.0);                        // no clipping at the default gain
    synth.noteOff(0, 60);
    synth.allSoundsOff();
    for (int i = 0; i < 10; ++i) synth.render(buf.data(), 4800);
    CHECK(peak(buf) < 1e-3);                       // silence again (reverb tail gone after 1 s)

    synth.select(9, synth.drumKits().front());
    synth.noteOn(9, padDrumNote(0), 127);
    synth.render(buf.data(), 4800);
    std::printf("kick: rms %.4f\n", rms(buf));
    CHECK(rms(buf) > 0.005);

    synth.allSoundsOff();
    for (int i = 0; i < 10; ++i) synth.render(buf.data(), 4800);
    synth.setGain(0.0f);
    synth.render(buf.data(), 4800);                // the volume reaches zero over this buffer
    synth.noteOn(0, 64, 127);
    synth.render(buf.data(), 4800);
    CHECK(peak(buf) == 0.0);                       // master volume at zero

    // Loud: a full chord on every channel at the highest gain never goes past full scale.
    synth.setGain(1.0f);
    for (int ch = 0; ch < 8; ++ch) {
        synth.select(ch, synth.sounds()[static_cast<size_t>(ch) * 20]);
        for (int k = 48; k < 72; k += 3) synth.noteOn(ch, k, 127);
    }
    double loudest = 0;
    for (int i = 0; i < 5; ++i) {
        synth.render(buf.data(), 4800);
        loudest = std::max(loudest, peak(buf));
    }
    std::printf("64 notes at full gain: peak %.3f\n", loudest);
    CHECK(loudest <= 1.0);
    CHECK(loudest > 0.5);
}

static void limiter() {
    std::vector<float> b = {0.0f, 0.5f, -0.5f, 0.8f, 1.0f, -3.0f, 50.0f};
    Synth::softLimit(b.data(), b.size());
    CHECK(b[0] == 0.0f && b[1] == 0.5f && b[2] == -0.5f && b[3] == 0.8f);   // untouched below 0.8
    CHECK(b[4] > 0.8f && b[4] < 1.0f);
    CHECK(b[5] < -0.8f && b[5] >= -1.0f);
    CHECK(b[6] > 0.99f && b[6] <= 1.0f);
}

// The main bank and Ritournelle 80s together: the 80s sounds come last, in their family, and play.
static void twoBanks(const char* bank, const char* synth80) {
    if (!bank || !synth80 || !std::ifstream(bank).good() || !std::ifstream(synth80).good()) {
        std::printf("SKIP two banks: a bank is missing\n");
        return;
    }
    Synth s(48000);
    std::string error;
    CHECK(s.load(std::vector<std::string>{bank, synth80}, error));
    CHECK(s.bankCount() == 2);
    int n80 = 0;
    bool after = true, seen80 = false;
    for (const Sound& snd : s.sounds()) {
        if (snd.isDrumKit()) continue;   // the kits at the very end, for the keys
        if (snd.sfont == Sound::kSynth80Bank) {
            ++n80;
            seen80 = true;
            CHECK(snd.category() == Sound::kSynth80Category);
        } else if (seen80) {
            after = false;
        }
    }
    std::printf("80s synths: %d sounds\n", n80);
    CHECK(n80 == 20);
    CHECK(after);
    CHECK(!s.drumKits().empty());
    for (const Sound& snd : s.drumKits()) CHECK(snd.sfont == 0);
    // Every 80s sound plays, in tune enough to be heard, without exceeding full scale.
    for (const Sound& snd : s.sounds()) {
        if (snd.sfont != Sound::kSynth80Bank) continue;
        s.select(0, snd);
        s.noteOn(0, 60, 100);
        std::vector<float> buf(2 * 24000);
        s.render(buf.data(), 24000);
        s.noteOff(0, 60);
        float peak = 0;
        for (float v : buf) peak = std::max(peak, std::fabs(v));
        if (peak < 0.01f || peak > 1.0f) std::printf("%s: peak %.3f\n", snd.name.c_str(), peak);
        CHECK(peak > 0.01f && peak <= 1.0f);
        s.allSoundsOff();
        s.render(buf.data(), 24000);
    }
    // Sound controls: brightness darkens and brightens, attack slows the start.
    const Sound* lead = nullptr;
    for (const Sound& snd : s.sounds())
        if (snd.name == "Saw Lead") lead = &snd;
    CHECK(lead != nullptr);
    if (lead) {
        const auto play = [&](int cc, int value, float* firstPeak) {
            s.allSoundsOff();
            std::vector<float> quiet(2 * 4800);
            s.render(quiet.data(), 4800);
            s.select(0, *lead);
            s.controlChange(0, cc, value);
            s.noteOn(0, 57, 100);
            std::vector<float> buf(2 * 24000);
            s.render(buf.data(), 24000);
            s.noteOff(0, 57);
            s.controlChange(0, cc, Synth::controlDefault(cc == 73 ? Synth::Attack : Synth::Brightness));
            if (firstPeak) {
                *firstPeak = 0;
                for (int i = 0; i < 2 * 480; ++i) *firstPeak = std::max(*firstPeak, std::fabs(buf[i]));   // 10 ms
            }
            // High frequencies: the energy of the differences against the energy of the signal.
            double d = 0, e = 0;
            for (size_t i = 2 * 12000; i + 2 < buf.size(); i += 2) {
                d += (buf[i + 2] - buf[i]) * (buf[i + 2] - buf[i]);
                e += buf[i] * buf[i];
            }
            return e > 0 ? d / e : 0.0;
        };
        const double dark = play(74, 0, nullptr), normal = play(74, 64, nullptr), bright = play(74, 127, nullptr);
        // (Fully open, the filter's resonant peak goes away: brighter is not more "high" energy here, but it
        // must sound different.)
        std::printf("brightness: dark %.5f, as is %.5f, bright %.5f\n", dark, normal, bright);
        CHECK(dark < normal * 0.5);
        CHECK(std::fabs(bright - normal) > normal * 0.1);
        float fast = 0, slow = 0;
        play(73, 64, &fast);
        play(73, 127, &slow);
        std::printf("attack: first 10 ms peak %.3f, slow %.3f\n", fast, slow);
        CHECK(slow < fast * 0.3);
    }

    // A missing extra bank: the main one still loads.
    Synth t(48000);
    CHECK(t.load(std::vector<std::string>{bank, "/nonexistent/none.sf2"}, error));
    CHECK(t.bankCount() == 1);
}

// The output chosen: a device by its id, the buffer size, a device gone and the exclusive mode refused fall back
// and say so. Needs a device (miniaudio's silent "null" one in the tests' build); skipped without one.
static void outputChoice() {
    const auto list = AudioOutput::devices();
    std::printf("output devices: %zu\n", list.size());
    if (list.empty()) {
        std::printf("no output device: choice not tested\n");
        return;
    }
    std::atomic<unsigned long long> frames{0};
    AudioOutput out([&frames](float* buf, unsigned n) {
        std::memset(buf, 0, sizeof(float) * n * 2);
        frames += n;
    }, nullptr);
    std::string error, notes;
    AudioOutput::Choice c;
    c.deviceId = list.front().id;
    c.bufferFrames = 128;
    if (!out.open(error, c, notes)) {
        std::printf("the device does not open (%s): choice not tested\n", error.c_str());
        return;
    }
    std::printf("opened %s \"%s\"\n", out.apiName().c_str(), out.deviceName().c_str());
    CHECK(notes.empty());
    CHECK(out.deviceName() == list.front().name);
    CHECK(out.periodFrames() == 128u);
    CHECK(out.latencyMs() > 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    CHECK(frames.load() > 0);
    const AudioOutput::Stats st = out.stats();
    const double expected = 1000.0 * out.periodFrames() / out.sampleRate();
    std::printf("period %u frames at %u Hz: %.2f ms expected, %.2f ms measured\n", out.periodFrames(), out.sampleRate(), expected, st.meanGapMs);
    // A real device keeps time; ALSA's "null" device (CI machines) takes the samples at once.
    if (out.deviceName().find("Discard") == std::string::npos) CHECK(st.meanGapMs > expected * 0.5 && st.meanGapMs < expected * 2.0);
    // A device that is not there, and the exclusive mode outside WASAPI: both fall back, and say so.
    c.deviceId = "00ff00ff";
    c.bufferFrames = 0;
    c.exclusive = true;
    const bool again = out.open(error, c, notes);
    std::printf("notes: %s\n", notes.c_str());
    CHECK(notes.find("not there") != std::string::npos);
    CHECK(out.apiName() == "WASAPI" || notes.find("Exclusive mode exists with WASAPI only") != std::string::npos);
    bool hasDefault = false;
    for (const auto& d : list) hasDefault = hasDefault || d.isDefault;
    if (hasDefault) {   // no default output on some machines (CI): then the fallback cannot open
        CHECK(again);
        CHECK(!out.exclusive() || out.apiName() == "WASAPI");
        CHECK(out.periodFrames() == AudioOutput::automaticFrames(out.exclusive()));
    }
    out.close();
}

int main(int argc, char** argv) {
    catalogue();
    limiter();
    rendering(argc > 1 ? argv[1] : nullptr);
    twoBanks(argc > 1 ? argv[1] : nullptr, argc > 2 ? argv[2] : nullptr);
    outputChoice();
    const std::vector<std::string> apis = AudioOutput::compiledApis();
    std::printf("audio systems:");
    for (const std::string& a : apis) std::printf(" %s", a.c_str());
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
