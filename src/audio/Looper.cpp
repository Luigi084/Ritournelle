// SPDX-License-Identifier: GPL-3.0-or-later
#include "Looper.h"

#include <algorithm>
#include <chrono>

namespace rt::audio {
namespace {

int64_t steadyNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

constexpr uint8_t kSustainMark = 128;   // in the held set: the sustain pedal is down

} // namespace

Looper::ClockFn Looper::s_clock = &steadyNs;

Looper::Looper() = default;

Looper::~Looper() {
    delete m_current;
    delete m_pending;
    delete m_retired;
    delete m_oldToGive;
}

void Looper::setTestClock(ClockFn clock) { s_clock = clock ? clock : &steadyNs; }

void Looper::setTiming(unsigned sampleRate, unsigned latencyFrames) {
    if (sampleRate) m_rate = sampleRate;
    m_latency = latencyFrames;
}

double Looper::lengthSeconds() const { return m_rate ? static_cast<double>(m_length) / m_rate : 0.0; }

double Looper::recordedSeconds() const {
    if (m_state != State::RecordingFirst || !m_rate) return 0.0;
    return std::max<int64_t>(0, audibleFrame() - m_firstStart) / static_cast<double>(m_rate);
}

double Looper::position() const {
    const uint32_t len = m_audioLength.load(std::memory_order_relaxed);
    if (!len || m_state != State::Playing) return 0.0;
    return static_cast<double>(m_audioPos.load(std::memory_order_relaxed) % len) / len;
}

int64_t Looper::audibleFrame() const {
    const int64_t blockNs = m_blockNs.load(std::memory_order_acquire);
    const auto blockFrame = static_cast<int64_t>(m_blockFrame.load(std::memory_order_acquire));
    int64_t elapsed = blockNs ? s_clock() - blockNs : 0;
    // A stalled or stopped output must not make the clock run away: at most a quarter of a second.
    elapsed = std::clamp<int64_t>(elapsed, 0, 250000000);
    return blockFrame + elapsed * static_cast<int64_t>(m_rate) / 1000000000 - static_cast<int64_t>(m_latency);
}

uint32_t Looper::loopOffset() const {
    const uint64_t zero = m_zeroFrame.load(std::memory_order_acquire);
    if (!m_length || zero == UINT64_MAX) return 0;   // the loop starts this very moment
    const int64_t d = audibleFrame() - static_cast<int64_t>(zero);
    const int64_t len = m_length;
    return static_cast<uint32_t>(((d % len) + len) % len);
}

int Looper::freeChannel() const {
    for (int ch = 1; ch <= kMaxLayers; ++ch) {
        bool used = false;
        for (const LoopLayer& l : m_layers) used = used || l.channel == ch;
        if (!used) return ch;
    }
    return -1;
}

void Looper::insertSorted(std::vector<LoopEvent>& v, const LoopEvent& e) {
    const auto at = std::upper_bound(v.begin(), v.end(), e.frame, [](uint32_t f, const LoopEvent& x) { return f < x.frame; });
    v.insert(at, e);
}

void Looper::publish() {
    auto* s = new Snapshot;
    s->length = m_length;
    s->layers = m_layers;
    std::lock_guard<std::mutex> lock(m_swap);
    delete m_pending;      // never seen by the audio thread
    m_pending = s;
    delete m_retired;      // given back by the audio thread: no longer used
    m_retired = nullptr;
    m_hasPending.store(true, std::memory_order_release);
}

int Looper::record(const Sound& keysSound) {
    switch (m_state) {
    case State::Empty:
        m_armedSound = keysSound;
        m_armedSustain = false;
        m_state = State::Armed;
        return -1;
    case State::Armed:
        m_state = State::Empty;
        return -1;
    case State::RecordingFirst:
        closeFirstLoop();
        return -1;
    case State::Playing:
        if (overdubbing()) {
            finishOverdub();
            return -1;
        }
        break;
    case State::Stopped:
        if (full()) return -1;
        play();
        break;
    }
    if (full()) return -1;
    LoopLayer layer;
    layer.channel = freeChannel();
    layer.sound = keysSound;
    m_layers.push_back(layer);
    m_recLayer = static_cast<int>(m_layers.size()) - 1;
    m_held.clear();
    publish();
    return layer.channel;
}

void Looper::closeFirstLoop() {
    if (m_state != State::RecordingFirst || m_recLayer < 0) return;
    const int64_t end = audibleFrame() - m_firstStart;
    if (end < static_cast<int64_t>(kMinLoopSeconds * m_rate)) return;   // too short: a press by mistake
    m_length = static_cast<uint32_t>(end);
    LoopLayer& layer = m_layers[m_recLayer];
    layer.events.erase(std::remove_if(layer.events.begin(), layer.events.end(),
                                      [this](const LoopEvent& e) { return e.frame >= m_length; }),
                       layer.events.end());
    releaseHeld(m_length - 1);
    m_recLayer = -1;
    m_state = State::Playing;
    publish();
    m_zeroFrame.store(UINT64_MAX, std::memory_order_release);
    m_command.store(PlayFromStart, std::memory_order_release);
}

void Looper::releaseHeld(uint32_t frame) {
    if (m_recLayer < 0) return;
    LoopLayer& layer = m_layers[m_recLayer];
    for (const auto& [channel, note] : m_held) {
        LoopEvent e;
        e.frame = frame;
        if (note == kSustainMark) {
            e.status = static_cast<uint8_t>(0xB0 | channel);
            e.d1 = 64;
            e.d2 = 0;
        } else {
            e.status = static_cast<uint8_t>(0x80 | channel);
            e.d1 = note;
            e.d2 = 0;
        }
        insertSorted(layer.events, e);
    }
    m_held.clear();
}

void Looper::finishOverdub() {
    if (m_recLayer < 0) return;
    releaseHeld(loopOffset());
    if (m_layers[m_recLayer].events.empty()) m_layers.erase(m_layers.begin() + m_recLayer);   // nothing played
    m_recLayer = -1;
    publish();
}

void Looper::play() {
    if (m_state == State::RecordingFirst) {
        closeFirstLoop();
        return;
    }
    if (m_state != State::Stopped || !m_length) return;
    m_state = State::Playing;
    m_zeroFrame.store(UINT64_MAX, std::memory_order_release);
    m_command.store(PlayFromStart, std::memory_order_release);
}

void Looper::stop() {
    switch (m_state) {
    case State::Armed:
        m_state = State::Empty;
        return;
    case State::RecordingFirst:
        closeFirstLoop();
        if (m_state != State::Playing) return;   // too short to make a loop: still recording
        break;
    case State::Playing:
        break;
    default:
        return;
    }
    finishOverdub();
    m_state = State::Stopped;
    m_command.store(Stop, std::memory_order_release);
}

void Looper::togglePlay() {
    switch (m_state) {
    case State::Playing: stop(); break;
    case State::Stopped: play(); break;
    case State::RecordingFirst: closeFirstLoop(); break;
    default: break;
    }
}

bool Looper::undo() {
    switch (m_state) {
    case State::Empty:
        return false;
    case State::Armed:
    case State::RecordingFirst:
        clear();
        return true;
    default:
        break;
    }
    if (m_recLayer >= 0) {
        m_layers.erase(m_layers.begin() + m_recLayer);
        m_recLayer = -1;
        m_held.clear();
    } else if (!m_layers.empty()) {
        m_layers.pop_back();
    }
    if (m_layers.empty()) {
        clear();
        return true;
    }
    publish();
    return true;
}

void Looper::clear() {
    m_layers.clear();
    m_length = 0;
    m_recLayer = -1;
    m_held.clear();
    m_state = State::Empty;
    m_command.store(Stop, std::memory_order_release);
    publish();
}

void Looper::setMuted(int layer, bool muted) {
    if (layer < 0 || layer >= static_cast<int>(m_layers.size()) || m_layers[layer].muted == muted) return;
    m_layers[layer].muted = muted;
    publish();
}

bool Looper::input(uint8_t status, uint8_t d1, uint8_t d2) {
    const uint8_t type = status & 0xF0;
    const uint8_t channel = status & 0x0F;
    if (type != 0x80 && type != 0x90 && type != 0xB0 && type != 0xE0) return false;
    bool changed = false;

    if (m_state == State::Armed) {
        if (type == 0xB0 && d1 == 64) {   // the pedal pressed before the first note counts
            m_armedSustain = d2 >= 64;
            return false;
        }
        if (type != 0x90 || d2 == 0) return false;
        // The first note starts the first recording: the loop begins on it.
        m_firstStart = audibleFrame();
        LoopLayer layer;
        layer.channel = freeChannel();
        layer.sound = m_armedSound;
        m_layers.assign(1, layer);
        m_recLayer = 0;
        m_held.clear();
        m_state = State::RecordingFirst;
        changed = true;
        if (m_armedSustain) {
            LoopEvent e;
            e.status = static_cast<uint8_t>(0xB0 | layer.channel);
            e.d1 = 64;
            e.d2 = 127;
            m_layers[0].events.push_back(e);
            m_held.insert({static_cast<uint8_t>(layer.channel), kSustainMark});
        }
    }

    uint32_t frame;
    if (m_state == State::RecordingFirst) frame = static_cast<uint32_t>(std::max<int64_t>(0, audibleFrame() - m_firstStart));
    else if (m_state == State::Playing && m_recLayer >= 0) frame = loopOffset();
    else return changed;

    LoopLayer& layer = m_layers[m_recLayer];
    const bool drums = channel == kDrumChannel;
    const uint8_t target = drums ? static_cast<uint8_t>(kDrumChannel) : static_cast<uint8_t>(layer.channel);
    LoopEvent e;
    e.frame = frame;
    e.status = static_cast<uint8_t>(type | target);
    e.d1 = d1;
    e.d2 = d2;
    insertSorted(layer.events, e);
    if (type == 0x90 && d2 > 0) {
        m_held.insert({target, d1});
        (drums ? layer.hasDrums : layer.hasKeys) = true;
    } else if (type == 0x80 || type == 0x90) {
        m_held.erase({target, d1});
    } else if (type == 0xB0 && d1 == 64) {
        if (d2 >= 64) m_held.insert({target, kSustainMark});
        else m_held.erase({target, kSustainMark});
    }
    // While overdubbing, what was just played is heard from the next turn of the loop on.
    if (m_state == State::Playing) publish();
    return changed;
}

void Looper::render(MidiTarget& target, float* out, unsigned frames) {
    const int64_t ns = s_clock();

    // The version of the loop replaced last time goes back to the GUI, which frees it (never here).
    const auto giveBack = [this] {
        if (!m_oldToGive || !m_swap.try_lock()) return;
        if (!m_retired) {
            m_retired = m_oldToGive;
            m_oldToGive = nullptr;
        }
        m_swap.unlock();
    };
    giveBack();
    // A new version of the loop, if the GUI made one and is not handing it over right now.
    if (!m_oldToGive && m_hasPending.load(std::memory_order_acquire) && m_swap.try_lock()) {
        Snapshot* old = m_current;
        m_current = m_pending;
        m_pending = nullptr;
        m_hasPending.store(false, std::memory_order_relaxed);
        m_swap.unlock();
        // Layers removed or muted: their notes stop. (old stays this thread's until given back.)
        if (old && m_playing) {
            for (size_t i = 0; i < old->layers.size(); ++i) {
                const LoopLayer& l = old->layers[i];
                if (l.muted) continue;
                const bool kept = m_current && i < m_current->layers.size() && m_current->layers[i].channel == l.channel &&
                                  !m_current->layers[i].muted;
                if (kept) continue;
                target.channelOff(l.channel);
            }
        }
        m_oldToGive = old;
        giveBack();
        m_seek = true;
    }

    switch (m_command.exchange(None, std::memory_order_acq_rel)) {
    case PlayFromStart:
        m_playing = true;
        m_pos = 0;
        m_seek = true;
        m_sentAtPos = false;
        m_zeroFrame.store(m_frame, std::memory_order_release);
        break;
    case Stop:
        if (m_playing && m_current)
            for (const LoopLayer& l : m_current->layers) target.channelOff(l.channel);
        m_playing = false;
        break;
    default:
        break;
    }
    m_blockFrame.store(m_frame, std::memory_order_release);
    m_blockNs.store(ns, std::memory_order_release);

    const Snapshot* s = m_current;
    const uint32_t len = s ? s->length : 0;
    m_audioLength.store(len, std::memory_order_relaxed);
    if (!m_playing || len == 0) {
        target.render(out, frames);
        m_frame += frames;
        return;
    }
    if (m_pos >= len) {
        m_pos %= len;
        m_seek = true;
        m_sentAtPos = false;
    }
    const size_t n = std::min(s->layers.size(), m_cursor.size());
    if (m_seek) {
        // From the messages at the current place, or after them when they were already sent (a new version
        // of the loop arriving in the middle of a turn).
        for (size_t i = 0; i < n; ++i) {
            const auto& ev = s->layers[i].events;
            const auto at = m_sentAtPos
                                ? std::upper_bound(ev.begin(), ev.end(), m_pos, [](uint32_t f, const LoopEvent& x) { return f < x.frame; })
                                : std::lower_bound(ev.begin(), ev.end(), m_pos, [](const LoopEvent& x, uint32_t f) { return x.frame < f; });
            m_cursor[i] = static_cast<size_t>(at - ev.begin());
        }
        m_seek = false;
    }

    // Render up to the next message, send it, and so on: every message lands on its exact frame.
    unsigned done = 0;
    while (done < frames) {
        uint32_t step = std::min<uint32_t>(frames - done, len - m_pos);
        for (size_t i = 0; i < n; ++i) {
            const auto& ev = s->layers[i].events;
            if (m_cursor[i] < ev.size()) step = std::min(step, ev[m_cursor[i]].frame - m_pos);
        }
        if (step > 0) {
            target.render(out + 2 * static_cast<size_t>(done), step);
            done += step;
            m_pos += step;
        }
        for (size_t i = 0; i < n; ++i) {
            const LoopLayer& l = s->layers[i];
            size_t& c = m_cursor[i];
            while (c < l.events.size() && l.events[c].frame <= m_pos) {
                if (!l.muted) target.send(l.events[c].status, l.events[c].d1, l.events[c].d2);
                ++c;
            }
        }
        m_sentAtPos = true;
        if (m_pos >= len) {   // round again
            m_pos = 0;
            m_cursor.fill(0);
            m_sentAtPos = false;
        }
    }
    m_frame += frames;
    m_audioPos.store(m_pos, std::memory_order_relaxed);
}

} // namespace rt::audio
