// SPDX-License-Identifier: GPL-3.0-or-later
#include "AudioOutput.h"

#include <algorithm>
#include <cstring>

#include "RtAudio.h"

namespace rt::audio {

AudioOutput::AudioOutput(RenderFn render, ProblemFn problem) : m_render(std::move(render)), m_problem(std::move(problem)) {}

AudioOutput::~AudioOutput() { close(); }

std::vector<std::string> AudioOutput::compiledApis() {
    std::vector<RtAudio::Api> apis;
    RtAudio::getCompiledApi(apis);
    std::vector<std::string> out;
    for (RtAudio::Api a : apis)
        if (a != RtAudio::RTAUDIO_DUMMY) out.push_back(RtAudio::getApiDisplayName(a));
    return out;
}

std::string AudioOutput::apiName() const {
    return m_dac ? RtAudio::getApiDisplayName(m_dac->getCurrentApi()) : std::string();
}

bool AudioOutput::isOpen() const { return m_dac && m_dac->isStreamOpen(); }

double AudioOutput::latencyMs() const {
    if (!isOpen() || m_rate == 0) return 0.0;
    const long extra = m_dac->getStreamLatency();
    return 1000.0 * (static_cast<double>(m_frames) + static_cast<double>(std::max(0L, extra))) / m_rate;
}

bool AudioOutput::open(std::string& error, unsigned bufferFrames) {
    close();
    m_noDevice = false;
    m_openError.clear();
    m_opening = true;
    // RtAudio reports its errors through this callback (it throws no exception): while opening they are
    // kept for the caller; afterwards they are problems of the running stream.
    m_dac = std::make_unique<RtAudio>(RtAudio::UNSPECIFIED, [this](RtAudioErrorType type, const std::string& text) {
        if (type == RTAUDIO_WARNING) return;
        if (m_opening) {
            m_openError = text;
            return;
        }
        if (m_problem) m_problem(text);
    });
    m_dac->showWarnings(false);

    const std::vector<unsigned> ids = m_dac->getDeviceIds();
    unsigned id = m_dac->getDefaultOutputDevice();
    RtAudio::DeviceInfo info;
    if (id != 0) info = m_dac->getDeviceInfo(id);
    if (id == 0 || info.outputChannels == 0) {
        // No default: the first device that can play.
        id = 0;
        for (unsigned candidate : ids) {
            info = m_dac->getDeviceInfo(candidate);
            if (info.outputChannels > 0) {
                id = candidate;
                break;
            }
        }
    }
    if (id == 0) {
        m_opening = false;
        m_noDevice = true;
        error = "No audio output device";
        m_dac.reset();
        return false;
    }

    m_channels = std::min(2u, info.outputChannels);
    m_rate = info.preferredSampleRate ? info.preferredSampleRate : info.currentSampleRate ? info.currentSampleRate : 48000;
    // FluidSynth renders up to 96 kHz: above (or for an odd rate), 48 or 44.1 kHz if the device takes them
    // (the system converts).
    if (m_rate > 96000 || m_rate < 22050) {
        const auto has = [&info](unsigned r) { return std::find(info.sampleRates.begin(), info.sampleRates.end(), r) != info.sampleRates.end(); };
        m_rate = has(48000) || !has(44100) ? 48000 : 44100;
    }
    m_frames = bufferFrames;
    m_device = info.name;
    m_mono.assign(m_channels == 1 ? 8192 : 0, 0.0f);

    RtAudio::StreamParameters out;
    out.deviceId = id;
    out.nChannels = m_channels;
    RtAudio::StreamOptions options;
    options.streamName = "Ritournelle";
    // A few buffers in the system's queue: without this, PulseAudio queues up to two seconds.
    options.numberOfBuffers = 4;
    options.flags = RTAUDIO_SCHEDULE_REALTIME;
    if (m_dac->openStream(&out, nullptr, RTAUDIO_FLOAT32, m_rate, &m_frames, &AudioOutput::callback, this, &options) !=
            RTAUDIO_NO_ERROR ||
        !m_dac->isStreamOpen()) {
        error = m_openError.empty() ? std::string("Cannot open ") + m_device : m_openError;
        m_opening = false;
        m_dac.reset();
        return false;
    }
    m_rate = m_dac->getStreamSampleRate();
    if (m_channels == 1 && m_mono.size() < 2 * m_frames) m_mono.assign(2 * m_frames, 0.0f);
    if (m_dac->startStream() != RTAUDIO_NO_ERROR) {
        error = m_openError.empty() ? std::string("Cannot start ") + m_device : m_openError;
        m_opening = false;
        m_dac->closeStream();
        m_dac.reset();
        return false;
    }
    m_opening = false;
    return true;
}

void AudioOutput::close() {
    if (!m_dac) return;
    m_opening = true;   // errors of a stream being closed are not problems to report
    if (m_dac->isStreamRunning()) m_dac->abortStream();
    if (m_dac->isStreamOpen()) m_dac->closeStream();
    m_dac.reset();
    m_opening = false;
}

int AudioOutput::callback(void* out, void*, unsigned frames, double, unsigned status, void* user) {
    auto* self = static_cast<AudioOutput*>(user);
    if (status & RTAUDIO_OUTPUT_UNDERFLOW) self->m_underruns.fetch_add(1, std::memory_order_relaxed);
    auto* buf = static_cast<float*>(out);
    if (self->m_channels == 2) {
        self->m_render(buf, frames);
        return 0;
    }
    // Single-channel device: the two sides mixed.
    if (self->m_mono.size() < 2 * static_cast<size_t>(frames)) {
        std::memset(buf, 0, sizeof(float) * frames);
        return 0;
    }
    self->m_render(self->m_mono.data(), frames);
    for (unsigned i = 0; i < frames; ++i) buf[i] = 0.5f * (self->m_mono[2 * i] + self->m_mono[2 * i + 1]);
    return 0;
}

} // namespace rt::audio
