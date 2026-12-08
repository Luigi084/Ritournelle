// SPDX-License-Identifier: GPL-3.0-or-later
// The looper without a sound card: a fake instrument notes every message with the frame at which it
// arrives, and a test clock makes "now" the end of what was rendered (50 kHz: one frame = 20 us exactly).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "audio/Looper.h"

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

struct Message {
    uint64_t frame;
    uint8_t status, d1, d2;
};

class Recorder : public MidiTarget {
public:
    void send(uint8_t status, uint8_t d1, uint8_t d2) override { log.push_back({frame, status, d1, d2}); }
    void channelOff(int channel) override { offs.push_back(channel); }
    void render(float* out, unsigned n) override {
        for (unsigned i = 0; i < 2 * n; ++i) out[i] = 0.0f;
        frame += n;
    }
    std::vector<Message> notesOn(uint8_t status) const {
        std::vector<Message> v;
        for (const Message& m : log)
            if (m.status == status && m.d2 > 0) v.push_back(m);
        return v;
    }
    uint64_t frame = 0;
    std::vector<Message> log;
    std::vector<int> offs;
};

static int64_t g_now = 1;
static int64_t testClock() { return g_now; }
static int64_t ns(uint64_t frame) { return 1 + static_cast<int64_t>(frame) * 20000; }   // 50 kHz

static void run(Looper& l, Recorder& r, unsigned frames) {
    std::vector<float> buf(2 * 500);
    while (frames) {
        const unsigned n = frames < 500 ? frames : 500;
        g_now = ns(r.frame);          // the buffer starts now
        l.render(r, buf.data(), n);
        frames -= n;
    }
    g_now = ns(r.frame);              // and "now" is when it has been rendered
}

static Sound sound(int program, const char* name) {
    Sound s;
    s.program = program;
    s.name = name;
    return s;
}

// Redo and quantize: a layer undone comes back as it was, the loop going on; quantize places the notes of the
// last layer on a sixteenth of the loop (a free loop: of its first recording) and gives them back as played.
static void redoAndQuantize() {
    Looper l;
    l.setTiming(50000, 0);
    Recorder r;
    LoopGrid free;
    l.setGrid(free);
    run(l, r, 500);
    // A free loop of 16000 frames: a sixteenth is 1000 frames.
    l.record(sound(0, "Piano"));
    l.input(0x90, 60, 100);
    run(l, r, 4000);
    l.input(0x80, 60, 0);
    run(l, r, 12000);
    l.record(sound(0, "Piano"));
    CHECK(l.state() == Looper::State::Playing);
    CHECK(l.length() == 16000);
    // A second layer: a note 2300 frames into the turn, held 1500.
    const uint64_t turn = r.frame;
    CHECK((turn - (turn - turn % 16000)) % 16000 == r.frame % 16000);
    l.record(sound(33, "Bass"));
    run(l, r, 2300);
    l.input(0x90, 40, 100);
    run(l, r, 1500);
    l.input(0x80, 40, 0);
    run(l, r, 16000 - 3800);
    l.record(sound(33, "Bass"));
    CHECK(l.layers().size() == 2);
    const auto noteOn = [&l](int layer) -> int64_t {
        for (const LoopEvent& e : l.layers()[layer].events)
            if ((e.status & 0xF0) == 0x90 && e.d2 > 0) return e.frame;
        return -1;
    };
    const auto noteOff = [&l](int layer) -> int64_t {
        for (const LoopEvent& e : l.layers()[layer].events)
            if ((e.status & 0xF0) == 0x80 || ((e.status & 0xF0) == 0x90 && e.d2 == 0)) return e.frame;
        return -1;
    };
    const int64_t played = noteOn(1);
    std::printf("bass note at %lld, off at %lld\n", static_cast<long long>(played), static_cast<long long>(noteOff(1)));
    CHECK(played >= 2200 && played <= 2400);
    CHECK(l.quantizeLast() == 1);
    CHECK(noteOn(1) == 2000);                           // the nearest sixteenth
    CHECK(noteOff(1) - noteOn(1) == 1500);              // the same length
    CHECK(noteOn(0) == 0);                              // the other layer untouched
    CHECK(l.quantizeLast() == -1);                      // again: as played
    CHECK(noteOn(1) == played);
    CHECK(l.quantizeLast() == 1);
    // Undo, then redo: the bass back (quantized as it was), the loop playing all along.
    CHECK(!l.canRedo());
    CHECK(l.undo());
    CHECK(l.layers().size() == 1 && l.canRedo());
    CHECK(l.redo());
    CHECK(l.layers().size() == 2 && l.layers()[1].sound.name == "Bass" && noteOn(1) == 2000);
    CHECK(l.state() == Looper::State::Playing);
    CHECK(!l.redo());
    r.log.clear();
    run(l, r, 32000);
    CHECK(r.notesOn(0x92).size() == 2);                 // heard again, every turn
    // Undo everything: the loop is gone; redo brings it back, playing.
    CHECK(l.undo() && l.undo());
    CHECK(l.state() == Looper::State::Empty);
    CHECK(l.redo());
    CHECK(l.layers().size() == 1 && l.state() == Looper::State::Playing && l.length() == 16000);
    CHECK(l.redo());
    CHECK(l.layers().size() == 2);
    // A new recording forgets what was undone.
    CHECK(l.undo());
    l.record(sound(48, "Strings"));
    CHECK(!l.canRedo());
    l.undo();
    CHECK(!l.redo());
    // A loop in bars: a sixteenth of a beat (120 a minute at 50 kHz: a beat is 25000 frames, 6250 a sixteenth).
    l.clear();
    LoopGrid bars;
    bars.bars = true;
    bars.bpm = 120;
    bars.beatsPerBar = 4;
    bars.barCount = 1;
    l.setGrid(bars);
    CHECK(l.quantizeLast() == 0);                       // nothing yet
}

int main() {
    Looper::setTestClock(&testClock);
    Looper l;
    l.setTiming(50000, 0);
    Recorder r;
    const unsigned L = 15000;                       // the loop: 0.3 s

    // --- First loop: armed by Rec, started by the first note, closed by Rec.
    CHECK(l.state() == Looper::State::Empty);
    CHECK(!l.undo());
    l.record(sound(0, "Piano"));
    CHECK(l.state() == Looper::State::Armed);
    run(l, r, 5000);
    CHECK(!l.input(0xB0, 1, 30));                   // not a note: still waiting
    CHECK(l.state() == Looper::State::Armed);
    CHECK(l.input(0x90, 60, 100));                  // the loop starts on this note
    CHECK(l.state() == Looper::State::RecordingFirst);
    CHECK(l.layers().size() == 1);
    CHECK(l.layers()[0].channel == 1);
    run(l, r, 5000);
    l.input(0x80, 60, 0);                           // released 5000 frames later
    run(l, r, 2500);
    l.input(0x99, 36, 90);                          // a pad (drums, channel 10) at 7500
    run(l, r, 500);
    l.record(sound(0, "Piano"));                    // 8000 frames: 0.16 s, too short
    CHECK(l.state() == Looper::State::RecordingFirst);
    run(l, r, 2000);
    l.record(sound(0, "Piano"));                    // 0.2 s, still too short
    CHECK(l.state() == Looper::State::RecordingFirst);
    run(l, r, 5000);                                // 15000 frames = 0.3 s: long enough
    l.record(sound(0, "Piano"));
    CHECK(l.state() == Looper::State::Playing);
    CHECK(l.lengthSeconds() > 0.299 && l.lengthSeconds() < 0.301);
    CHECK(l.layers()[0].hasKeys && l.layers()[0].hasDrums);

    // --- Playing: the piano note at the start of every turn, the pad 7500 frames in, exactly.
    const uint64_t start = r.frame;                 // the next buffer starts the loop
    run(l, r, L * 3);
    auto piano = r.notesOn(0x91);                   // keys moved to the layer's channel (2 in MIDI terms)
    CHECK(piano.size() == 3);
    if (piano.size() == 3) {
        CHECK(piano[0].frame == start);
        CHECK(piano[1].frame == start + L);
        CHECK(piano[2].frame == start + 2 * L);
    }
    auto pads = r.notesOn(0x99);
    CHECK(pads.size() == 3);
    if (!pads.empty()) CHECK(pads[0].frame == start + 7500);
    size_t offs = 0;
    for (const Message& m : r.log) offs += (m.status == 0x81 && m.d1 == 60) ? 1 : 0;
    CHECK(offs == 3);                               // the note-off was recorded too

    // --- Overdub: a bass layer on channel 3, a note 5000 frames into the turn.
    r.log.clear();
    CHECK((r.frame - start) % L == 0);              // at the start of a turn
    const uint64_t turn = r.frame;
    const int ch = l.record(sound(33, "Bass"));
    CHECK(ch == 2);
    CHECK(l.overdubbing());
    run(l, r, 5000);
    l.input(0x90, 40, 110);
    run(l, r, 2500);
    l.input(0x90, 40, 0);
    run(l, r, L - 7500);                             // the rest of the turn
    l.record(sound(33, "Bass"));                     // end of the layer
    CHECK(!l.overdubbing());
    CHECK(l.layers().size() == 2);
    CHECK(l.layers()[1].sound.name == "Bass");
    run(l, r, L);
    auto bass = r.notesOn(0x92);
    CHECK(bass.size() == 1);                         // not played twice in the turn it was recorded
    if (!bass.empty()) CHECK(bass[0].frame == turn + L + 5000);
    CHECK(r.notesOn(0x91).size() == 2);              // the piano went on

    // --- Overdub that plays nothing: no layer added.
    l.record(sound(0, "Piano"));
    run(l, r, 5000);
    l.record(sound(0, "Piano"));
    CHECK(l.layers().size() == 2);

    // --- Mute the piano layer: its notes stop and it is no longer heard.
    r.log.clear();
    r.offs.clear();
    l.setMuted(0, true);
    run(l, r, L * 2);
    CHECK(r.notesOn(0x91).empty());
    CHECK(r.notesOn(0x92).size() == 2);
    CHECK(!r.offs.empty() && r.offs[0] == 1);
    l.setMuted(0, false);

    // --- Undo: the bass layer goes, its channel is silenced.
    r.offs.clear();
    CHECK(l.undo());
    run(l, r, 500);
    CHECK(l.layers().size() == 1);
    CHECK(!r.offs.empty() && r.offs[0] == 2);

    // --- Undo while recording a layer: only that layer goes.
    l.record(sound(10, "Bells"));
    run(l, r, 500);
    l.input(0x90, 70, 100);
    CHECK(l.layers().size() == 2);
    CHECK(l.undo());
    CHECK(l.layers().size() == 1);
    CHECK(l.state() == Looper::State::Playing);

    // --- Stop: nothing plays; Play starts again from the start of the loop.
    l.togglePlay();
    CHECK(l.state() == Looper::State::Stopped);
    run(l, r, 500);
    r.log.clear();
    run(l, r, L * 2);
    CHECK(r.log.empty());
    l.togglePlay();
    CHECK(l.state() == Looper::State::Playing);
    const uint64_t again = r.frame;
    run(l, r, 500);
    piano = r.notesOn(0x91);
    CHECK(piano.size() == 1);
    if (!piano.empty()) CHECK(piano[0].frame == again);

    // --- Rec while stopped: plays and records a new layer at once.
    l.stop();
    l.record(sound(48, "Strings"));
    CHECK(l.state() == Looper::State::Playing && l.overdubbing());
    l.record(sound(48, "Strings"));

    // --- Up to 8 layers; channels never shared, never the drums' one.
    for (int i = 0; i < 10; ++i) {
        l.record(sound(i, "Layer"));
        run(l, r, 500);
        l.input(0x90, static_cast<uint8_t>(50 + i), 100);
        l.input(0x80, static_cast<uint8_t>(50 + i), 0);
        l.record(sound(i, "Layer"));
    }
    CHECK(static_cast<int>(l.layers().size()) == Looper::kMaxLayers);
    for (size_t i = 0; i < l.layers().size(); ++i) {
        CHECK(l.layers()[i].channel != Looper::kDrumChannel && l.layers()[i].channel >= 1);
        for (size_t j = 0; j < i; ++j) CHECK(l.layers()[i].channel != l.layers()[j].channel);
    }
    CHECK(l.record(sound(0, "One too many")) == -1);

    // --- Clear: empty again, nothing plays.
    l.clear();
    CHECK(l.state() == Looper::State::Empty);
    CHECK(l.layers().empty());
    run(l, r, 500);
    r.log.clear();
    run(l, r, L);
    CHECK(r.log.empty());

    // --- A sustain pedal pressed before the first note is part of the loop; Play closes the loop too;
    //     the note and the pedal still held are released at its end.
    l.record(sound(0, "Piano"));
    l.input(0xB0, 64, 127);
    l.input(0x90, 64, 80);
    CHECK(l.layers().size() == 1 && l.layers()[0].events.size() == 2);
    if (!l.layers().empty() && !l.layers()[0].events.empty())
        CHECK(l.layers()[0].events[0].status == 0xB1 && l.layers()[0].events[0].d1 == 64);
    run(l, r, 25000);
    l.togglePlay();
    CHECK(l.state() == Looper::State::Playing);
    const auto& ev = l.layers()[0].events;
    CHECK(ev.size() == 4);
    if (ev.size() == 4) CHECK(ev[2].frame == 25000 - 1 && ev[3].frame == 25000 - 1);

    // --- What is heard is placed where it was heard: with 1000 frames of output latency, a note played
    //     "now" belongs 1000 frames earlier in the loop.
    l.clear();
    l.setTiming(50000, 1000);
    run(l, r, 5000);
    l.record(sound(0, "Piano"));
    l.input(0x90, 60, 100);
    run(l, r, L);
    l.record(sound(0, "Piano"));
    run(l, r, 5000);
    const int ch2 = l.record(sound(1, "Piano 2"));
    run(l, r, 5000);
    l.input(0x90, 62, 100);                          // 5000 frames rendered since the turn began: heard at 4000
    l.record(sound(1, "Piano 2"));
    const auto& ev2 = l.layers().back().events;
    CHECK(ch2 == 2);
    CHECK(!ev2.empty());
    if (!ev2.empty()) CHECK(ev2[0].frame == 10000 - 1000);   // 5000 + 5000 rendered into the turn, minus the latency

    // --- Loop in bars: 120 BPM, 4/4, one bar = 100000 frames at 50 kHz. A bar of count-in (clicks on every
    //     beat, the first one accented), then a recording that closes itself after the bar.
    l.clear();
    l.setTiming(50000, 0);
    LoopGrid grid;
    grid.bars = true;
    grid.bpm = 120;
    grid.beatsPerBar = 4;
    grid.barCount = 1;
    l.setGrid(grid);
    run(l, r, 500);
    r.log.clear();
    const uint64_t armed = r.frame;
    CHECK(l.record(sound(0, "Piano")) == 1);
    CHECK(l.state() == Looper::State::Playing && l.overdubbing());
    CHECK(l.hasGrid());
    CHECK(l.lengthSeconds() > 1.999 && l.lengthSeconds() < 2.001);
    run(l, r, 500);
    CHECK(l.countingIn());
    run(l, r, 90000 - 500);
    l.input(0x90, 62, 90);                          // a pickup, 10000 frames before the downbeat
    run(l, r, 10000);
    CHECK(!l.countingIn());
    run(l, r, 25000);
    l.input(0x90, 64, 100);                          // on beat 2
    run(l, r, 1000);
    l.input(0x80, 64, 0);
    l.input(0x80, 62, 0);
    CHECK(!l.poll());                                // not the end of the bar yet
    auto clicks = r.notesOn(0x9F);
    CHECK(clicks.size() >= 6);                       // 4 of count-in, then beats 1 and 2 of the loop
    if (clicks.size() >= 6) {
        CHECK(clicks[0].frame == armed && clicks[0].d1 == 76);   // accented
        CHECK(clicks[1].frame == armed + 25000 && clicks[1].d1 == 77);
        CHECK(clicks[3].frame == armed + 75000);
        CHECK(clicks[4].frame == armed + 100000 && clicks[4].d1 == 76);   // the loop starts on a bar
        CHECK(clicks[5].frame == armed + 125000);
    }
    run(l, r, 100000 - 26000);                       // to the end of the bar
    CHECK(l.poll());                                 // closed by itself
    CHECK(!l.overdubbing());
    CHECK(!l.poll());
    const auto& gl = l.layers()[0].events;
    CHECK(gl.size() == 4);
    if (gl.size() == 4) {
        CHECK(gl[0].frame == 25000 && gl[0].d1 == 64);
        CHECK(gl[3].frame == 90000 && gl[3].d1 == 62 && (gl[3].status & 0xF0) == 0x90);   // the pickup, at the end
    }
    // Second turn: the note on beat 2, exactly; without the metronome, no click.
    r.log.clear();
    l.setMetronome(false);
    const uint64_t turn2 = armed + 200000;
    run(l, r, static_cast<unsigned>(turn2 + 50000 - r.frame));
    auto beat2 = r.notesOn(0x91);
    CHECK(!beat2.empty());
    if (!beat2.empty()) CHECK(beat2[0].frame == turn2 + 25000);
    CHECK(r.notesOn(0x9F).empty());
    l.setMetronome(true);

    // --- Remove a layer in the middle: the others stay, the one being recorded keeps its place.
    l.record(sound(33, "Bass"));                     // layer 2, recording
    CHECK(l.recordingLayer() == 1);
    l.remove(0);
    CHECK(l.layers().size() == 1 && l.recordingLayer() == 0);
    CHECK(l.remove(0));                              // the last one: the loop is empty again
    CHECK(l.state() == Looper::State::Empty);

    // --- Pads 9 to 16: one pad per layer, the pad's slot is the layer's channel (and colour).
    l.clear();
    grid.bars = false;
    l.setGrid(grid);
    run(l, r, 500);
    using PA = Looper::PadAction;
    CHECK(l.padPress(2, sound(0, "Piano")) == PA::Armed);           // pad 11: the loop is ready
    l.input(0x90, 60, 100);
    CHECK(l.layers().size() == 1 && l.layers()[0].channel == 3);   // on the pad's channel
    run(l, r, 20000);
    l.input(0x80, 60, 0);
    CHECK(l.padPress(2, sound(0, "Piano")) == PA::Closed);          // the same pad closes the free loop
    CHECK(l.padRelease(2, 100) == PA::None);
    CHECK(l.state() == Looper::State::Playing);
    CHECK(l.padPress(5, sound(33, "Bass")) == PA::Recording);       // an empty pad: a new layer there
    CHECK(l.overdubbing() && l.layers()[l.recordingLayer()].channel == 6);
    run(l, r, 1000);
    l.input(0x90, 40, 100);
    CHECK(l.padPress(5, sound(33, "Bass")) == PA::Kept);            // pressed again: kept
    CHECK(!l.overdubbing());
    CHECK(l.padPress(2, sound(0, "Piano")) == PA::None);            // a layer: decided on release
    CHECK(l.padRelease(2, 200) == PA::Muted);
    CHECK(l.layers()[l.layerOnChannel(3)].muted);
    l.padPress(2, sound(0, "Piano"));
    CHECK(l.padRelease(2, 200) == PA::Unmuted);
    CHECK(l.padPress(7, sound(48, "Strings")) == PA::Recording);    // recording on pad 16...
    CHECK(l.padPress(4, sound(10, "Bells")) == PA::Recording);      // ...another empty pad: the first stops
    CHECK(l.layerOnChannel(8) < 0);                                  // nothing was played on it: no layer
    CHECK(l.layers()[l.recordingLayer()].channel == 5);
    l.padPress(4, sound(10, "Bells"));
    l.padPress(5, sound(33, "Bass"));
    CHECK(l.padRelease(5, 1600) == PA::Removed);                    // held: removed
    CHECK(l.layerOnChannel(6) < 0);
    l.stop();
    l.padPress(2, sound(0, "Piano"));
    CHECK(l.padRelease(2, 100) == PA::Started);                     // stopped: a layer's pad plays again
    CHECK(l.state() == Looper::State::Playing);
    CHECK(l.record(sound(1, "x"), 3) >= 0);                          // a taken channel: another one
    CHECK(l.layers()[l.recordingLayer()].channel != 3);

    // --- Volume and pan of the keys kept by the layer; blocks duplicated, moved, removed.
    {
        Looper a;
        a.setTiming(50000, 0);
        Recorder q;
        const unsigned U = 15000;
        a.setKeysMix(70, 30);
        a.record(sound(0, "Piano"));
        run(a, q, 1000);
        a.input(0x90, 60, 100);
        CHECK(a.layers()[0].volume == 70 && a.layers()[0].pan == 30);
        CHECK(a.setKeysMix(80, 40) == a.layers()[0].channel);         // followed while it records
        CHECK(a.layers()[0].volume == 80 && a.layers()[0].pan == 40);
        run(a, q, 5000);
        a.input(0x80, 60, 0);
        run(a, q, 10000);
        a.record(sound(0, "Piano"));
        CHECK(a.state() == Looper::State::Playing);
        CHECK(a.length() == U && a.unitCount() == 1 && a.unitFrames() == U);
        CHECK(a.setKeysMix(90, 50) == -1);                            // not recording: the layer keeps its own
        CHECK(a.layers()[0].volume == 80);
        a.setMix(0, 127, 0);
        CHECK(a.layers()[0].volume == 127 && a.layers()[0].pan == 0);

        // A layer whose note is held over the end of the loop.
        CHECK(a.record(sound(5, "Bass")) == 2);
        CHECK(a.layers()[1].volume == 90 && a.layers()[1].pan == 50);
        CHECK(!a.canArrange());
        CHECK(a.duplicate(0, 0, 1) == 0);                             // not while recording
        run(a, q, 12000);
        a.input(0x90, 64, 100);
        run(a, q, 6000);
        a.input(0x80, 64, 0);
        a.record(sound(5, "Bass"));
        CHECK(a.canArrange());
        CHECK(a.layers()[1].events.size() == 2);
        if (a.layers()[1].events.size() == 2) CHECK(a.layers()[1].events[0].frame == 3000 && a.layers()[1].events[1].frame == 12000);

        CHECK(a.duplicate(1, 0, 1) == 1);
        CHECK(a.layers()[1].clips == std::vector<int>({0, 1}));
        CHECK(a.length() == 2 * U);
        CHECK(a.arranged(1).size() == 4);                             // joined blocks: nothing added
        CHECK(a.moveClip(1, 1, 3) == 1);
        CHECK(a.layers()[1].clips == std::vector<int>({0, 3}));
        CHECK(a.unitCount() == 4 && a.length() == 4 * U);             // a gap is kept
        const auto arr = a.arranged(1);
        bool forced = false, late = false;
        for (const LoopEvent& e : arr) {
            forced = forced || (e.frame == U - 1 && e.status == 0x82 && e.d1 == 64);
            late = late || (e.frame == 3 * U + 12000 && e.status == 0x92);
        }
        CHECK(forced);                                                // released at the end of the lone block
        CHECK(late);
        CHECK(arr.size() == 5);                                       // the last block goes over the end to the first
        CHECK(a.moveClip(1, 0, 3) == -1);                             // taken
        CHECK(a.moveClip(1, 0, -1) == -1);
        CHECK(a.moveClip(1, 0, Looper::kMaxUnits) == -1);

        q.offs.clear();
        CHECK(a.moveClip(1, 0, 1) == 0);                              // while playing: its notes stop
        run(a, q, 100);
        CHECK(std::find(q.offs.begin(), q.offs.end(), 2) != q.offs.end());
        CHECK(a.duplicate(0, 0, 3) == 3);
        CHECK(a.layers()[0].clips == std::vector<int>({0, 1, 2, 3}));

        a.stop();
        run(a, q, 100);
        a.play();
        const uint64_t s1 = q.frame;
        q.log.clear();
        run(a, q, 4 * U);
        const auto piano = q.notesOn(0x91);
        CHECK(piano.size() == 4);
        for (size_t k = 0; k < piano.size(); ++k) CHECK(piano[k].frame == s1 + k * U);
        const auto bass = q.notesOn(0x92);
        CHECK(bass.size() == 2);
        if (bass.size() == 2) CHECK(bass[0].frame == s1 + U + 12000 && bass[1].frame == s1 + 3 * U + 12000);

        CHECK(a.removeClip(0, 3));
        CHECK(a.length() == 4 * U);                                   // the bass still ends there
        CHECK(a.removeClip(1, 1));
        CHECK(a.length() == 3 * U);
        CHECK(a.removeClip(1, 0));                                    // its last block: the layer goes
        CHECK(a.layers().size() == 1);
        CHECK(a.duplicate(0, 0, 100000) > 0 && a.unitCount() <= Looper::kMaxUnits);
    }
    // --- Each new layer starts with the keys' sound controls (brightness...), at its very start.
    {
        Looper c;
        c.setTiming(50000, 0);
        Recorder q;
        c.setKeysControllers({{74, 20}, {77, 90}});
        c.record(sound(0, "Piano"));
        run(c, q, 1000);
        c.input(0x90, 60, 100);
        run(c, q, 5000);
        c.input(0xB0, 74, 100);                                      // turned while recording
        c.input(0x80, 60, 0);
        run(c, q, 10000);
        c.record(sound(0, "Piano"));
        const auto& ev = c.layers()[0].events;
        CHECK(ev.size() >= 5);
        if (ev.size() >= 5) {
            CHECK(ev[0].frame == 0 && ev[0].status == 0xB1 && ev[0].d1 == 74 && ev[0].d2 == 20);
            CHECK(ev[1].frame == 0 && ev[1].status == 0xB1 && ev[1].d1 == 77 && ev[1].d2 == 90);
            CHECK(ev[2].status == 0x91);
        }
        // A layer where nothing but a knob was turned is not kept.
        c.record(sound(0, "Piano"));
        run(c, q, 2000);
        c.input(0xB0, 74, 10);
        c.record(sound(0, "Piano"));
        CHECK(c.layers().size() == 1);
    }

    // --- Kept and given back: the same loop, stopped; converted to another rate.
    {
        Looper a;
        a.setTiming(50000, 0);
        Recorder q;
        a.record(sound(0, "Piano"));
        run(a, q, 1000);
        a.input(0x90, 60, 100);
        run(a, q, 5000);
        a.input(0x80, 60, 0);
        run(a, q, 10000);
        a.record(sound(0, "Piano"));
        CHECK(a.duplicate(0, 0, 2) == 2);
        CHECK(a.moveClip(0, 2, 4) == 2);
        a.setMix(0, 90, 30);
        const LoopState st = a.saved();
        CHECK(st.layers.size() == 1 && st.unit == 15000.0 && st.rate == 50000);
        // As a MIDI file: a tempo track and the layer, its three blocks' notes, its volume and pan.
        {
            MidiFileData back;
            std::string e;
            CHECK(MidiFile::parse(MidiFile::build(a.toMidi()), back, e));
            CHECK(back.tracks.size() == 2 && back.bpm == 120.0);
            int ons = 0;
            bool volume = false, pan = false;
            uint64_t last = 0;
            for (const MidiMessage& m : back.tracks[1].messages) {
                ons += (m.status == 0x91 && m.d2 > 0) ? 1 : 0;
                volume = volume || (m.status == 0xB1 && m.d1 == 7 && m.d2 == 90);
                pan = pan || (m.status == 0xB1 && m.d1 == 10 && m.d2 == 30);
                last = std::max(last, m.tick);
            }
            CHECK(ons == 3 && volume && pan);
            CHECK(last == 5 * 15000 * 480 / 25000);   // the whole loop: 5 units of 0.3 s at 120 bpm
        }

        Looper b;
        b.setTiming(50000, 0);
        CHECK(b.restore(st));
        CHECK(b.state() == Looper::State::Stopped);
        CHECK(b.length() == a.length() && b.unitCount() == 5);
        CHECK(b.layers()[0].clips == std::vector<int>({0, 1, 4}));
        CHECK(b.layers()[0].volume == 90 && b.layers()[0].pan == 30);
        CHECK(b.layers()[0].events.size() == a.layers()[0].events.size());

        Looper c;
        c.setTiming(100000, 0);                                       // twice the rate: frames doubled
        CHECK(c.restore(st));
        CHECK(c.unitFrames() == 30000.0 && c.length() == 150000);
        bool off = false;
        for (const LoopEvent& e : c.layers()[0].events) off = off || (e.status == 0x81 && e.frame == 10000);
        CHECK(off);

        LoopState bad = st;
        bad.layers[0].channel = 12;                                   // not a layer channel
        CHECK(!c.restore(bad));
        CHECK(c.layers().size() == 1);                                // unchanged
        LoopState overlap = st;
        overlap.layers[0].clips = {0, 0, 1};                          // the same place twice: once
        CHECK(c.restore(overlap));
        CHECK(c.layers()[0].clips == std::vector<int>({0, 1}));
        CHECK(c.restore(LoopState()));                                // nothing: empty
        CHECK(c.state() == Looper::State::Empty);
    }

    // --- Cut: a slip at the start and at the end taken away, nothing deleted.
    {
        Looper a;
        a.setTiming(50000, 0);
        Recorder q;
        a.setKeysControllers({{74, 30}});
        a.record(sound(0, "Piano"));
        run(a, q, 1000);
        a.input(0x90, 40, 100);                                       // the slip, at 0
        run(a, q, 1000);
        a.input(0x80, 40, 0);
        run(a, q, 2000);
        a.input(0x90, 60, 100);                                       // the music, at 3000
        run(a, q, 8000);                                              // held until 11000
        a.input(0x90, 64, 100);                                       // another slip at 11000, held to the end
        run(a, q, 4000);
        a.record(sound(0, "Piano"));                                  // closed at 15000
        CHECK(a.length() == 15000);
        CHECK(!a.setTrim(0, 3000, 3100));                             // less than 0.05 s kept
        CHECK(a.setTrim(0, 2500, 10000));
        CHECK(a.layers()[0].trimStart == 2500 && a.layers()[0].trimEnd == 10000);
        const auto arr = a.arranged(0);
        bool slip = false, music = false, ccMoved = false, forced = false;
        for (const LoopEvent& e : arr) {
            slip = slip || ((e.status & 0xF0) == 0x90 && (e.d1 == 40 || e.d1 == 64) && e.d2 > 0);
            music = music || (e.status == 0x91 && e.d1 == 60 && e.frame == 3000);
            ccMoved = ccMoved || (e.status == 0xB1 && e.d1 == 74 && e.d2 == 30 && e.frame == 2500);
            forced = forced || (e.status == 0x81 && e.d1 == 60 && e.frame == 9999);
            CHECK(e.frame >= 2500 && e.frame < 10000);
        }
        CHECK(!slip && music && ccMoved && forced);
        CHECK(a.layers()[0].events.size() >= 5);                      // still all there
        // Played: nothing but the kept note, released at the cut.
        a.stop();
        run(a, q, 100);
        a.play();
        const uint64_t s1 = q.frame;
        q.log.clear();
        run(a, q, 15000);
        const auto on = q.notesOn(0x91);
        CHECK(on.size() == 1);
        if (!on.empty()) CHECK(on[0].d1 == 60 && on[0].frame == s1 + 3000);
        CHECK(a.setTrim(0, 0, 0));                                    // back to the whole recording
        CHECK(a.arranged(0).size() == a.layers()[0].events.size());
        // Kept in a saved loop, converted with the rate.
        CHECK(a.setTrim(0, 1000, 12000));
        Looper c;
        c.setTiming(100000, 0);
        CHECK(c.restore(a.saved()));
        CHECK(c.layers()[0].trimStart == 2000 && c.layers()[0].trimEnd == 24000);
    }

    // --- In bars, the unit is a bar.
    {
        Looper b;
        b.setTiming(50000, 0);
        LoopGrid g;
        g.bars = true;
        g.bpm = 120;
        g.barCount = 2;
        b.setGrid(g);
        b.record(sound(0, "Piano"));
        CHECK(b.unitFrames() == 100000.0);
        CHECK(b.layers()[0].units == 2 && b.length() == 200000);
    }

    redoAndQuantize();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
