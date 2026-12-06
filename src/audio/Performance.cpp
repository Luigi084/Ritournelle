// SPDX-License-Identifier: GPL-3.0-or-later
#include "Performance.h"

#include <algorithm>

namespace rt::audio {

void PerformanceRecorder::beginSetup() {
    m_perf = Performance();
    m_setup = true;
}

std::vector<PerfEvent> PerformanceRecorder::endSetup() {
    m_setup = false;
    std::vector<PerfEvent> out = std::move(m_perf.setup);
    m_perf = Performance();
    return out;
}

void PerformanceRecorder::start(double rate, uint64_t frameNow) {
    m_setup = false;
    m_perf.rate = rate;
    m_startFrame = frameNow;
    m_tail.store(m_head.load(std::memory_order_acquire), std::memory_order_release);   // nothing old
    m_lost.store(false);
    m_on.store(true, std::memory_order_release);
}

double PerformanceRecorder::seconds(uint64_t frameNow) const {
    if (!recording() || m_perf.rate <= 0 || frameNow < m_startFrame) return 0.0;
    return static_cast<double>(frameNow - m_startFrame) / m_perf.rate;
}

void PerformanceRecorder::log(PerfEvent e, uint64_t frameNow) {
    if (m_setup) {
        e.frame = 0;
        m_perf.setup.push_back(e);
        return;
    }
    if (!recording()) return;
    e.frame = frameNow > m_startFrame ? frameNow - m_startFrame : 0;
    m_perf.events.push_back(e);
}

void PerformanceRecorder::logAudio(const PerfEvent& e) {
    if (!m_on.load(std::memory_order_relaxed)) return;
    const size_t head = m_head.load(std::memory_order_relaxed);
    if (head - m_tail.load(std::memory_order_acquire) >= kRing) {
        m_lost.store(true, std::memory_order_relaxed);
        return;
    }
    m_ring[head % kRing] = e;
    m_head.store(head + 1, std::memory_order_release);
}

void PerformanceRecorder::drain() {
    const size_t head = m_head.load(std::memory_order_acquire);
    size_t tail = m_tail.load(std::memory_order_relaxed);
    for (; tail != head; ++tail) {
        PerfEvent e = m_ring[tail % kRing];
        if (e.frame < m_startFrame) continue;   // from before the take
        e.frame -= m_startFrame;
        m_perf.events.push_back(e);
    }
    m_tail.store(tail, std::memory_order_release);
}

Performance PerformanceRecorder::stop(uint64_t frameNow) {
    m_setup = false;
    drain();
    m_on.store(false, std::memory_order_release);
    m_perf.length = frameNow > m_startFrame ? frameNow - m_startFrame : 0;
    m_perf.overflow = m_lost.load();
    // Logged by the audio thread just after the end: not part of the take.
    const uint64_t len = m_perf.length;
    std::erase_if(m_perf.events, [len](const PerfEvent& e) { return e.frame > len; });
    // In time order; at the same frame, the order they were logged in.
    std::stable_sort(m_perf.events.begin(), m_perf.events.end(),
                     [](const PerfEvent& a, const PerfEvent& b) { return a.frame < b.frame; });
    Performance out = std::move(m_perf);
    m_perf = Performance();
    return out;
}

} // namespace rt::audio
