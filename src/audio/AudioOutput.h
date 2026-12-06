// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace rt::audio {

// The sound card: a stereo output stream on the system's default output device, through miniaudio
// (WASAPI then DirectSound on Windows, Core Audio on macOS, PulseAudio / PipeWire then ALSA on Linux).
// On Windows and macOS the stream follows the default device when the user changes it. No Qt here.
//
// render is called on the audio thread for every buffer: it must fill frames * 2 interleaved floats and
// never wait (no lock that the GUI may hold for long, no allocation, no file).
class AudioOutput {
public:
    using RenderFn = std::function<void(float* interleaved, unsigned frames)>;
    // The stream stopped by itself (device unplugged, driver error...): called on any thread.
    using ProblemFn = std::function<void(const std::string& text)>;

    AudioOutput(RenderFn render, ProblemFn problem);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Opens and starts the default output device. bufferFrames: wished size of a buffer (the system
    // may choose another). On failure, error says why (English, technical) and noDevice() tells whether
    // there was simply no output device.
    bool open(std::string& error, unsigned bufferFrames = 256);
    void close();
    bool isOpen() const;
    bool noDevice() const { return m_noDevice; }

    unsigned sampleRate() const { return m_rate; }
    double latencyMs() const;              // what the system really uses: period x periods
    const std::string& deviceName() const { return m_device; }
    std::string apiName() const { return m_api; }

    // What the audio thread did, for the diagnostic: buffers rendered, longest time spent rendering one
    // (ms), and the longest gap between two (ms). The gap should stay close to a period.
    struct Stats {
        unsigned long long buffers = 0;
        double maxRenderMs = 0;
        double maxGapMs = 0;
        unsigned lastFrames = 0;
    };
    Stats stats() const;
    void resetStats();

    // Audio systems compiled into the application ("WASAPI", "PulseAudio"...), for the self-test.
    static std::vector<std::string> compiledApis();

    struct Device;   // miniaudio's device (opaque here)

private:
    friend struct Callbacks;
    RenderFn m_render;
    ProblemFn m_problem;
    std::unique_ptr<Device> m_dev;
    unsigned m_rate = 0;
    std::string m_device;
    std::string m_api;
    bool m_noDevice = false;
    std::atomic<bool> m_closing{false};
    // Written by the audio thread only.
    std::atomic<unsigned long long> m_buffers{0};
    std::atomic<double> m_maxRender{0};
    std::atomic<double> m_maxGap{0};
    std::atomic<unsigned> m_lastFrames{0};
    long long m_lastStart = 0;            // audio thread only
};

} // namespace rt::audio
