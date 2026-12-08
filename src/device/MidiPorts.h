// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <vector>

#include "labsupport.h"

namespace rt::device {

// The model and the roles (CS_ROLE_KEYS, _CONTROLS, _DISPLAY) of a MIDI port, from the name the
// system gives it. Each system spells port names its own way:
//   Linux (ALSA, RtMidi):   "Minilab3:Minilab3 MIDI 24:0"     client:port client-id:port-id
//                           "Minilab3:Minilab3 Minilab3 MIDI 24:0"
//   macOS (CoreMIDI):       "Minilab3 MIDI", "Minilab3 Minilab3 MIDI"
//   Windows (WinMM):        "Minilab3", "MIDIIN2 (Minilab3)" (RtMidi is built with
//                           RTMIDI_DO_NOT_ENSURE_UNIQUE_PORTNAMES: no port number added)
// so several spellings are tried (see nameCandidates) before asking labsupport.
struct PortMatch {
    const cs_model* model = nullptr;   // nullptr: not a supported device
    int roles = 0;                     // 0: a port of the device the application does not use
};
PortMatch identifyPort(const std::string& systemName);

// The spellings tried for a system port name, most specific first (exposed for the tests).
std::vector<std::string> nameCandidates(const std::string& systemName);

// The ports to open for the first supported device found among the system's ports.
struct DevicePorts {
    const cs_model* model = nullptr;
    int input = -1;    // carries the controls (and the keys, but on the KeyLab mk3)
    int output = -1;   // takes the display and the lights
    int keysInput = -1;   // the keys when they come on a port of their own (KeyLab mk3: "MIDI" beside "DAW")
    std::string inputName, outputName, keysInputName;
    bool found() const { return model != nullptr && input >= 0; }
    bool canDisplay() const { return found() && output >= 0; }
};
// With several devices plugged in, one of the preferred family (cs_family) comes first; 0 (automatic) prefers
// the MiniLab 3, then any other.
DevicePorts chooseDevicePorts(const std::vector<std::string>& inputs, const std::vector<std::string>& outputs,
                              int preferredFamily = 0);
// A model's keys, from its name: "KeyLab Essential 61 mk3" 61, "KeyLab 88 mk3" 88; the MiniLab 3 and any
// name without a size, 25.
int keyCountOf(const cs_model* model);
// The supported devices among the system's input ports, each once, in the order of the ports.
std::vector<const cs_model*> modelsPresent(const std::vector<std::string>& inputs);

} // namespace rt::device
