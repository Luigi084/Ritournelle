// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace rt::audio {

// What the looper plays into: the synthesizer, or a recorder in the tests. Called on the audio thread.
class MidiTarget {
public:
    virtual ~MidiTarget() = default;
    virtual void send(uint8_t status, uint8_t d1, uint8_t d2) = 0;   // note on / off, controller, pitch bend
    virtual void channelOff(int channel) = 0;                       // notes released, sustain lifted
    virtual void render(float* interleaved, unsigned frames) = 0;     // the next frames of sound
};

} // namespace rt::audio
