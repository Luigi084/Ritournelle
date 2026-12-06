// SPDX-License-Identifier: GPL-3.0-or-later
#include "AudioOutput.h"

#include <chrono>
#include <cstring>

#include "miniaudio.h"

namespace rt::audio {

struct AudioOutput::Device {
    ma_device device{};
    bool initialised = false;
};

namespace {

long long nowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void raise(std::atomic<double>& a, double v) {
    double cur = a.load(std::memory_order_relaxed);
    while (v > cur && !a.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
}

} // namespace

struct Callbacks {
    static void data(ma_device* d, void* out, const void*, ma_uint32 frames) {
        auto* self = static_cast<AudioOutput*>(d->pUserData);
        const long long start = nowNs();
        if (self->m_lastStart) raise(self->m_maxGap, (start - self->m_lastStart) / 1e6);
        self->m_lastStart = start;
        self->m_render(static_cast<float*>(out), frames);
        raise(self->m_maxRender, (nowNs() - start) / 1e6);
        self->m_lastFrames.store(frames, std::memory_order_relaxed);
        self->m_buffers.fetch_add(1, std::memory_order_relaxed);
    }

    static void notification(const ma_device_notification* n) {
        auto* self = static_cast<AudioOutput*>(n->pDevice->pUserData);
        // A stop that Ritournelle did not ask for: the device went away.
        if (n->type == ma_device_notification_type_stopped && !self->m_closing.load() && self->m_problem)
            self->m_problem("The sound output stopped (device unplugged or taken by another program)");
    }
};

AudioOutput::AudioOutput(RenderFn render, ProblemFn problem) : m_render(std::move(render)), m_problem(std::move(problem)) {}

AudioOutput::~AudioOutput() { close(); }

std::vector<std::string> AudioOutput::compiledApis() {
    ma_backend backends[ma_backend_null + 1];
    size_t count = 0;
    std::vector<std::string> out;
    if (ma_get_enabled_backends(backends, sizeof backends / sizeof backends[0], &count) != MA_SUCCESS) return out;
    for (size_t i = 0; i < count; ++i)
        if (backends[i] != ma_backend_null && backends[i] != ma_backend_custom) out.push_back(ma_get_backend_name(backends[i]));
    return out;
}

bool AudioOutput::isOpen() const { return m_dev && m_dev->initialised; }

double AudioOutput::latencyMs() const {
    if (!isOpen()) return 0.0;
    const auto& p = m_dev->device.playback;
    if (p.internalSampleRate == 0) return 0.0;
    return 1000.0 * p.internalPeriodSizeInFrames * p.internalPeriods / p.internalSampleRate;
}

AudioOutput::Stats AudioOutput::stats() const {
    Stats s;
    s.buffers = m_buffers.load();
    s.maxRenderMs = m_maxRender.load();
    s.maxGapMs = m_maxGap.load();
    s.lastFrames = m_lastFrames.load();
    return s;
}

void AudioOutput::resetStats() {
    m_maxRender.store(0);
    m_maxGap.store(0);
}

bool AudioOutput::open(std::string& error, unsigned bufferFrames) {
    close();
    m_noDevice = false;
    m_buffers.store(0);
    resetStats();
    m_lastStart = 0;
    auto dev = std::make_unique<Device>();

    for (int attempt = 0; attempt < 2; ++attempt) {
        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 2;                       // miniaudio adapts to mono or surround devices
        cfg.sampleRate = attempt == 0 ? 0 : 48000;       // 0: the device's own rate (no conversion)
        cfg.performanceProfile = ma_performance_profile_low_latency;
        cfg.periodSizeInFrames = bufferFrames;
        cfg.periods = 2;
        cfg.dataCallback = &Callbacks::data;
        cfg.notificationCallback = &Callbacks::notification;
        cfg.pUserData = this;
        cfg.noPreSilencedOutputBuffer = MA_TRUE;         // render() writes every sample
        cfg.noClip = MA_TRUE;                            // render() limits already
        const ma_result r = ma_device_init(nullptr, &cfg, &dev->device);
        if (r != MA_SUCCESS) {
            m_noDevice = r == MA_NO_DEVICE || r == MA_DEVICE_NOT_INITIALIZED;
            error = m_noDevice ? std::string("No audio output device") : std::string(ma_result_description(r));
            return false;
        }
        dev->initialised = true;
        // FluidSynth renders up to 96 kHz: above, the device is opened again at 48 kHz (converted).
        if (dev->device.sampleRate <= 96000 && dev->device.sampleRate >= 22050) break;
        ma_device_uninit(&dev->device);
        dev->initialised = false;
    }
    if (!dev->initialised) {
        error = "No usable sample rate";
        return false;
    }
    m_rate = dev->device.sampleRate;
    m_api = ma_get_backend_name(dev->device.pContext->backend);
    ma_device_info info{};
    if (ma_device_get_info(&dev->device, ma_device_type_playback, &info) == MA_SUCCESS) m_device = info.name;
    else m_device = dev->device.playback.name;
    m_closing.store(false);
    m_dev = std::move(dev);
    const ma_result r = ma_device_start(&m_dev->device);
    if (r != MA_SUCCESS) {
        error = ma_result_description(r);
        close();
        return false;
    }
    return true;
}

void AudioOutput::close() {
    if (!m_dev) return;
    m_closing.store(true);   // the stop that follows is not a problem to report
    if (m_dev->initialised) ma_device_uninit(&m_dev->device);   // stops the stream and waits for the audio thread
    m_dev.reset();
}

} // namespace rt::audio
