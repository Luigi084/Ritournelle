// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <string>
#include <vector>

#include "audio/MidiTarget.h"
#include "audio/Sounds.h"

struct _fluid_hashtable_t;
struct _fluid_synth_t;

namespace rt::audio {

// The synthesizer: FluidSynth playing a SoundFont (.sf2) bank. No Qt and no audio device here: render()
// fills a buffer, AudioOutput sends it to the sound card (or a test listens to it).
//
// Every method may be called from any thread: FluidSynth serialises the calls itself (its
// "synth.threadsafe-api" setting, on by default). render() is meant for the audio thread.
class Synth : public MidiTarget {
public:
    // Sample rate of the sound card the synth will feed.
    explicit Synth(double sampleRate);
    ~Synth() override;
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    bool ok() const { return m_synth != nullptr; }
    double sampleRate() const { return m_rate; }

    // Loads a SoundFont bank (several seconds for a large one: not on the GUI thread). Replaces the
    // bank loaded before. On failure, error says why (English, technical).
    bool load(const std::string& path, std::string& error);
    bool loaded() const { return m_sfont >= 0; }
    const std::vector<Sound>& sounds() const { return m_sounds; }      // melodic, in browsing order
    const std::vector<Sound>& drumKits() const { return m_kits; }

    void select(int channel, const Sound& s);
    void noteOn(int channel, int key, int velocity);
    void noteOff(int channel, int key);
    void controlChange(int channel, int controller, int value);
    void pitchBend(int channel, int value);         // -8192..8191
    void keyPressure(int channel, int key, int value);
    void channelPressure(int channel, int value);
    void allNotesOff();                             // every channel: notes released, sustain lifted
    void allSoundsOff();                            // every channel: silence at once
    // MidiTarget, for the looper (audio thread): a channel message, and one channel's notes released.
    void send(uint8_t status, uint8_t d1, uint8_t d2) override;
    void channelOff(int channel) override;
    void setGain(float gain);                       // master volume, 0..1, applied smoothly in render()

    // Interleaved stereo float, frames * 2 values, never past full scale (softLimit). Silence until a bank
    // is loaded.
    void render(float* interleaved, unsigned frames) override;
    // Leaves samples up to 0.8 untouched and bends louder ones smoothly towards 1.0 instead of clipping.
    static void softLimit(float* samples, size_t count);

    // The last error FluidSynth reported (English), for messages and logs.
    static std::string lastError();

private:
    _fluid_hashtable_t* m_settings = nullptr;
    _fluid_synth_t* m_synth = nullptr;
    double m_rate;
    int m_sfont = -1;
    std::atomic<float> m_gain{0.5f};   // wanted master volume (any thread)
    float m_appliedGain = 0.5f;        // audio thread only: ramps towards m_gain
    std::vector<Sound> m_sounds;
    std::vector<Sound> m_kits;
};

} // namespace rt::audio
