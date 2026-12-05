// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class RtAudio;

namespace rt::audio {

// The sound card: a stereo output stream on the system's default output device (WASAPI on Windows,
// Core Audio on macOS, PulseAudio / PipeWire or ALSA on Linux), through RtAudio. No Qt here.
//
// render is called on the audio thread for every buffer: it must fill frames * 2 interleaved floats and
// never wait (no lock that the GUI may hold for long, no allocation, no file).
class AudioOutput {
public:
    using RenderFn = std::function<void(float* interleaved, unsigned frames)>;
    // A problem while the stream runs (device unplugged, driver error...): called on any thread.
    using ProblemFn = std::function<void(const std::string& text)>;

    AudioOutput(RenderFn render, ProblemFn problem);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Opens and starts the default output device. bufferFrames: wished size of a buffer (the system
    // may choose another; bufferFrames() tells). On failure, error says why (English, technical) and
    // noDevice() tells whether there was simply no output device.
    bool open(std::string& error, unsigned bufferFrames = 256);
    void close();
    bool isOpen() const;
    bool noDevice() const { return m_noDevice; }

    unsigned sampleRate() const { return m_rate; }
    unsigned bufferFrames() const { return m_frames; }
    double latencyMs() const;              // buffer + what the system reports
    const std::string& deviceName() const { return m_device; }
    std::string apiName() const;
    unsigned long long underruns() const { return m_underruns.load(); }

    // Audio systems compiled into the application ("WASAPI", "PulseAudio", "ALSA"...), for the self-test.
    static std::vector<std::string> compiledApis();

private:
    static int callback(void* out, void* in, unsigned frames, double time, unsigned status, void* user);

    RenderFn m_render;
    ProblemFn m_problem;
    std::unique_ptr<RtAudio> m_dac;
    std::vector<float> m_mono;             // when the device has a single channel
    unsigned m_channels = 2;
    unsigned m_rate = 0;
    unsigned m_frames = 0;
    std::string m_device;
    std::string m_openError;
    std::atomic<bool> m_opening{false};   // errors while opening or closing are not reported as problems
    bool m_noDevice = false;
    std::atomic<unsigned long long> m_underruns{0};
};

} // namespace rt::audio
