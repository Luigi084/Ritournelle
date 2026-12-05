// SPDX-License-Identifier: GPL-3.0-or-later
#include "Identity.h"

#include <cstdio>

namespace rt::device {

std::vector<uint8_t> identityRequest() { return {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7}; }

bool DeviceIdentity::isArturia() const {
    return manufacturer.size() == 3 && manufacturer[0] == 0x00 && manufacturer[1] == 0x20 && manufacturer[2] == 0x6B;
}

std::string DeviceIdentity::manufacturerHex() const { return toHex(manufacturer.data(), manufacturer.size()); }

std::string DeviceIdentity::versionString() const {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", version[0], version[1], version[2], version[3]);
    return buf;
}

DeviceIdentity parseIdentityReply(const uint8_t* msg, size_t len) {
    DeviceIdentity id;
    if (!msg || len < 15 || msg[0] != 0xF0 || msg[len - 1] != 0xF7) return id;
    if (msg[1] != 0x7E || msg[3] != 0x06 || msg[4] != 0x02) return id;
    size_t p = 5;
    if (msg[p] == 0x00) {
        id.manufacturer = {msg[p], msg[p + 1], msg[p + 2]};
        p += 3;
    } else {
        id.manufacturer = {msg[p]};
        p += 1;
    }
    // family (2) + model (2) + version (4) + F7
    if (len != p + 2 + 2 + 4 + 1) return DeviceIdentity{};
    for (size_t k = 1; k + 1 < len; ++k)
        if (msg[k] & 0x80) return DeviceIdentity{};   // data bytes are 7-bit
    id.deviceId = msg[2];
    id.family = msg[p] | (msg[p + 1] << 7);
    id.model = msg[p + 2] | (msg[p + 3] << 7);
    for (int k = 0; k < 4; ++k) id.version[k] = msg[p + 4 + k];
    id.valid = true;
    return id;
}

std::string toHex(const uint8_t* data, size_t len) {
    static const char* digits = "0123456789ABCDEF";
    std::string s;
    s.reserve(len * 3);
    for (size_t i = 0; i < len; ++i) {
        if (i) s += ' ';
        s += digits[data[i] >> 4];
        s += digits[data[i] & 0x0F];
    }
    return s;
}

} // namespace rt::device
