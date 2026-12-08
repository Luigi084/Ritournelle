// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace rt::audio {

// One thing that changed the sound during a take: a MIDI message, a sound chosen on a channel, the master
// volume, or notes stopped. frame: in frames of the sound output, from the start of the take.
struct PerfEvent {
    enum Kind : uint8_t { Midi, Select, Gain, ChannelOff, AllNotesOff, AllSoundsOff };
    uint64_t frame = 0;
    Kind kind = Midi;
    uint8_t status = 0, d1 = 0, d2 = 0;   // Midi; Select / ChannelOff: d1 = channel
    int bank = 0, program = 0, sfont = 0; // Select (Sound::sfont: which bank file)
    int sfz = -1;                         // Select: an SFZ instrument (sfzId), else -1
    float gain = 0.0f;                    // Gain
};

// A take: what the synthesizer received, from a known starting state. Rendered again later at any rate and
// in any format, it gives exactly what was heard, without the sound card in between.
struct Performance {
    double rate = 48000.0;                // of the sound output the take was played on
    uint64_t length = 0;                  // frames
    std::vector<PerfEvent> setup;         // the state at the start (sounds, levels)
    std::vector<PerfEvent> events;        // in time order
    bool overflow = false;                // messages were lost (should never happen)
    bool empty() const { return length == 0; }
};

// Collects a take while it is played. The GUI thread logs what it sends to the synthesizer (log()); the
// audio thread logs what the looper sends (logAudio(), into a fixed ring: no allocation, no lock), drained
// by the GUI (drain(), a few times a second, and at stop()).
class PerformanceRecorder {
public:
    // --- GUI thread
    void beginSetup();                    // what is logged until start() is the starting state
    std::vector<PerfEvent> endSetup();    // or: the starting state alone (no take)
    void start(double rate, uint64_t frameNow);
    Performance stop(uint64_t frameNow);
    bool recording() const { return m_on.load(std::memory_order_relaxed); }
    bool capturingSetup() const { return m_setup; }
    double seconds(uint64_t frameNow) const;
    void log(PerfEvent e, uint64_t frameNow);   // frameNow: frames rendered so far (absolute)
    void drain();

    // --- audio thread
    void logAudio(const PerfEvent& e);          // e.frame: absolute frame

private:
    static constexpr size_t kRing = 1 << 15;
    std::atomic<bool> m_on{false};
    bool m_setup = false;
    uint64_t m_startFrame = 0;
    Performance m_perf;
    // On the heap (1.3 MB): a recorder may live on a thread's stack (1 MB on Windows).
    std::vector<PerfEvent> m_ring = std::vector<PerfEvent>(kRing);
    std::atomic<size_t> m_head{0};   // written by the audio thread
    std::atomic<size_t> m_tail{0};   // read by the GUI
    std::atomic<bool> m_lost{false};
};

} // namespace rt::audio
