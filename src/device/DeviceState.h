// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

namespace rt::device {

// State messages the MiniLab 3 sends by itself (measured on firmware 1.1.1.78):
//   F0 00 20 6B 7F 42 02 00 40 62 <program> F7   program chosen with Shift + Pad 3
//   F0 00 20 6B 7F 42 02 00 40 63 <bank> F7      pad bank chosen with Shift + Pad 2 (00 = A, 01 = B)
// Programs seen: 01 User, 02 DAW; 00 is presumably Arturia (not confirmed).
enum class DeviceProgram { Unknown = -1, Arturia = 0, User = 1, Daw = 2 };

struct DeviceState {
    enum Kind { None, Program, PadBank } kind = None;
    int value = 0;                         // the raw byte
    DeviceProgram program() const;         // when kind == Program
};

DeviceState parseDeviceState(const uint8_t* msg, size_t len);

// Controls that only exist outside the DAW program and that labsupport does not know yet:
// Shift sends CC 9 on channel 1 in the User program (CC 27 in DAW).
bool isUserProgramControl(int status, int d1);

} // namespace rt::device
