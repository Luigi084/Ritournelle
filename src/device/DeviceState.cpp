// SPDX-License-Identifier: GPL-3.0-or-later
#include "DeviceState.h"

namespace rt::device {

DeviceProgram DeviceState::program() const {
    switch (value) {
    case 0: return DeviceProgram::Arturia;
    case 1: return DeviceProgram::User;
    case 2: return DeviceProgram::Daw;
    default: return DeviceProgram::Unknown;
    }
}

DeviceState parseDeviceState(const uint8_t* msg, size_t len) {
    static const uint8_t head[] = {0xF0, 0x00, 0x20, 0x6B, 0x7F, 0x42, 0x02, 0x00, 0x40};
    DeviceState s;
    if (!msg || len != sizeof head + 3 || msg[len - 1] != 0xF7) return s;
    for (size_t i = 0; i < sizeof head; ++i)
        if (msg[i] != head[i]) return s;
    const uint8_t what = msg[sizeof head], v = msg[sizeof head + 1];
    if (v > 0x7F) return s;
    if (what == 0x62) s.kind = DeviceState::Program;
    else if (what == 0x63) s.kind = DeviceState::PadBank;
    else return s;
    s.value = v;
    return s;
}

bool isUserProgramControl(int status, int d1) { return status == 0xB0 && d1 == 9; }

} // namespace rt::device
