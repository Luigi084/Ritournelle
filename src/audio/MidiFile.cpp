// SPDX-License-Identifier: GPL-3.0-or-later
#include "MidiFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

namespace rt::audio {
namespace {

struct Reader {
    const std::vector<uint8_t>& b;
    size_t pos = 0;
    size_t end = 0;
    bool ok = true;
    uint8_t u8() {
        if (pos >= end) {
            ok = false;
            return 0;
        }
        return b[pos++];
    }
    uint32_t be(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = v << 8 | u8();
        return v;
    }
    uint32_t vlq() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const uint8_t c = u8();
            v = v << 7 | (c & 0x7F);
            if (!(c & 0x80)) return v;
        }
        ok = false;   // longer than 4 bytes: not a valid number
        return v;
    }
};

void putBe(std::vector<uint8_t>& v, uint32_t x, int n) {
    for (int i = n - 1; i >= 0; --i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}

void putVlq(std::vector<uint8_t>& v, uint32_t x) {
    uint8_t buf[5];
    int n = 0;
    buf[n++] = x & 0x7F;
    while (x >>= 7) buf[n++] = static_cast<uint8_t>((x & 0x7F) | 0x80);
    while (n) v.push_back(buf[--n]);
}

int dataBytes(uint8_t status) {
    const uint8_t t = status & 0xF0;
    return (t == 0xC0 || t == 0xD0) ? 1 : 2;
}

} // namespace

bool MidiFile::read(const std::filesystem::path& path, MidiFileData& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = "cannot read the file";
        return false;
    }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return parse(bytes, out, error);
}

bool MidiFile::parse(const std::vector<uint8_t>& bytes, MidiFileData& out, std::string& error) {
    out = MidiFileData();
    Reader r{bytes, 0, bytes.size()};
    // Some files start with a RIFF "RMID" wrapper: the MIDI data is inside.
    if (bytes.size() > 20 && std::equal(bytes.begin(), bytes.begin() + 4, "RIFF")) {
        for (size_t i = 12; i + 4 < bytes.size(); ++i)
            if (std::equal(bytes.begin() + static_cast<long>(i), bytes.begin() + static_cast<long>(i) + 4, "MThd")) {
                r.pos = i;
                break;
            }
    }
    if (r.be(4) != 0x4D546864) {   // "MThd"
        error = "not a MIDI file";
        return false;
    }
    const uint32_t hlen = r.be(4);
    const uint32_t format = r.be(2);
    const uint32_t ntracks = r.be(2);
    const uint32_t division = r.be(2);
    if (!r.ok || hlen < 6 || format > 2) {
        error = "not a MIDI file";
        return false;
    }
    r.pos += hlen - 6;
    if (division & 0x8000) {
        error = "MIDI file timed in SMPTE frames (not supported)";
        return false;
    }
    out.ppq = division ? static_cast<int>(division) : 480;
    bool tempoSeen = false, timeSeen = false, keySeen = false;
    for (uint32_t t = 0; t < ntracks && r.pos + 8 <= bytes.size(); ++t) {
        const uint32_t id = r.be(4);
        const uint32_t len = r.be(4);
        const size_t start = r.pos;
        const size_t stop = std::min(bytes.size(), start + len);
        if (id != 0x4D54726B) {   // not "MTrk": skipped
            r.pos = stop;
            continue;
        }
        MidiTrack track;
        Reader tr{bytes, start, stop};
        uint64_t tick = 0;
        uint8_t running = 0;
        while (tr.pos < stop && tr.ok) {
            tick += tr.vlq();
            uint8_t s = tr.u8();
            if (s == 0xFF) {   // meta event
                const uint8_t type = tr.u8();
                const uint32_t n = tr.vlq();
                const size_t at = tr.pos;
                if (type == 0x03 && track.name.empty()) track.name.assign(bytes.begin() + static_cast<long>(at), bytes.begin() + static_cast<long>(std::min(stop, at + n)));
                if (at + n > stop) break;   // cut short: the rest of the track is lost
                if (type == 0x51 && n == 3 && !tempoSeen) {
                    const uint32_t us = static_cast<uint32_t>(bytes[at]) << 16 | bytes[at + 1] << 8 | bytes[at + 2];
                    if (us) out.bpm = 60000000.0 / us;
                    tempoSeen = true;
                }
                if (type == 0x58 && n >= 2 && !timeSeen) {
                    out.beatsPerBar = std::max(1, static_cast<int>(bytes[at]));
                    out.beatUnit = 1 << std::min(4, static_cast<int>(bytes[at + 1]));
                    timeSeen = true;
                }
                if (type == 0x59 && n >= 1 && !keySeen) {
                    out.keyFifths = std::clamp(static_cast<int>(static_cast<int8_t>(bytes[at])), -7, 7);
                    keySeen = true;
                }
                tr.pos = at + n;
                if (type == 0x2F) break;   // end of track
                continue;
            }
            if (s == 0xF0 || s == 0xF7) {   // system exclusive: skipped
                tr.pos += tr.vlq();
                continue;
            }
            uint8_t d1;
            if (s & 0x80) {
                running = s;
                d1 = tr.u8();
            } else {
                if (!running) break;   // data without a status: the track is broken
                d1 = s;
                s = running;
            }
            MidiMessage m;
            m.tick = tick;
            m.status = s;
            m.d1 = d1 & 0x7F;
            if (dataBytes(s) == 2) m.d2 = tr.u8() & 0x7F;
            track.messages.push_back(m);
        }
        out.tracks.push_back(std::move(track));
        r.pos = stop;
    }
    if (out.tracks.empty()) {
        error = "no track in the MIDI file";
        return false;
    }
    return true;
}

std::vector<uint8_t> MidiFile::build(const MidiFileData& data) {
    std::vector<uint8_t> v;
    const auto chunk = [&v](const char* id, const std::vector<uint8_t>& body) {
        v.insert(v.end(), id, id + 4);
        putBe(v, static_cast<uint32_t>(body.size()), 4);
        v.insert(v.end(), body.begin(), body.end());
    };
    std::vector<uint8_t> head;
    putBe(head, 1, 2);
    putBe(head, static_cast<uint32_t>(data.tracks.size() + 1), 2);
    putBe(head, static_cast<uint32_t>(data.ppq), 2);
    chunk("MThd", head);

    // Track 0: tempo, time signature, key signature.
    std::vector<uint8_t> t0;
    const uint32_t us = static_cast<uint32_t>(std::lround(60000000.0 / std::max(1.0, data.bpm)));
    putVlq(t0, 0);
    t0.insert(t0.end(), {0xFF, 0x51, 0x03, static_cast<uint8_t>(us >> 16), static_cast<uint8_t>(us >> 8), static_cast<uint8_t>(us)});
    int unitLog = 0;
    while ((1 << unitLog) < data.beatUnit && unitLog < 6) ++unitLog;
    putVlq(t0, 0);
    t0.insert(t0.end(), {0xFF, 0x58, 0x04, static_cast<uint8_t>(data.beatsPerBar), static_cast<uint8_t>(unitLog), 24, 8});
    putVlq(t0, 0);
    t0.insert(t0.end(), {0xFF, 0x59, 0x02, static_cast<uint8_t>(static_cast<int8_t>(data.keyFifths)), 0});
    putVlq(t0, 0);
    t0.insert(t0.end(), {0xFF, 0x2F, 0x00});
    chunk("MTrk", t0);

    for (const MidiTrack& t : data.tracks) {
        std::vector<uint8_t> body;
        if (!t.name.empty()) {
            putVlq(body, 0);
            body.insert(body.end(), {0xFF, 0x03});
            putVlq(body, static_cast<uint32_t>(t.name.size()));
            body.insert(body.end(), t.name.begin(), t.name.end());
        }
        std::vector<MidiMessage> msgs = t.messages;
        std::stable_sort(msgs.begin(), msgs.end(), [](const MidiMessage& a, const MidiMessage& b) { return a.tick < b.tick; });
        uint64_t last = 0;
        for (const MidiMessage& m : msgs) {
            putVlq(body, static_cast<uint32_t>(m.tick - last));
            last = m.tick;
            body.push_back(m.status);
            body.push_back(m.d1 & 0x7F);
            if (dataBytes(m.status) == 2) body.push_back(m.d2 & 0x7F);
        }
        putVlq(body, 0);
        body.insert(body.end(), {0xFF, 0x2F, 0x00});
        chunk("MTrk", body);
    }
    return v;
}

bool MidiFile::write(const std::filesystem::path& path, const MidiFileData& data, std::string& error) {
    const std::vector<uint8_t> v = build(data);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        error = "cannot create the file";
        return false;
    }
    f.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size()));
    if (!f) {
        error = "cannot write the file";
        return false;
    }
    return true;
}

} // namespace rt::audio
