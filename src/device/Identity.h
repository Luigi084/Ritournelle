// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rt::device {

// MIDI "Identity Request" (universal non-real-time SysEx), sent to every device on the port.
std::vector<uint8_t> identityRequest();

// Answer of a device to the Identity Request:
//   F0 7E <device> 06 02 <manufacturer: 1 byte, or 00 + 2 bytes> <family: 2 bytes> <model: 2 bytes>
//   <version: 4 bytes> F7
// family and model are 14-bit numbers, least significant byte first.
struct DeviceIdentity {
    bool valid = false;
    int deviceId = 0;
    std::vector<uint8_t> manufacturer;   // 1 or 3 bytes
    int family = 0;
    int model = 0;
    std::array<uint8_t, 4> version{};    // as received: least significant first, like family and model

    bool isArturia() const;              // manufacturer 00 20 6B
    std::string manufacturerHex() const; // "00 20 6B"
    std::string versionString() const;   // most significant first: MiniLab 3 sends 4E 01 01 01 for "1.1.1.78"
};

// The identity in a complete SysEx message (F0 ... F7), or an invalid one when it is not an identity reply.
DeviceIdentity parseIdentityReply(const uint8_t* msg, size_t len);

// "F0 7E 7F 06 01 F7": bytes in hexadecimal, for logs.
std::string toHex(const uint8_t* data, size_t len);

} // namespace rt::device
