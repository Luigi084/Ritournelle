// SPDX-License-Identifier: GPL-3.0-or-later
#include "Score.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>

namespace rt::score {
namespace {

constexpr double kGrid = 0.125;   // a 32nd note: the finest value written
constexpr double kEps = 1e-6;

double snap(double beats) { return std::round(beats / kGrid) * kGrid; }

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// One voice of the text: tokens one after the other.
bool parseVoice(const std::string& line, int staff, double bar, double& pos, double& lastLen, std::vector<Note>& notes,
                std::map<int, size_t>& open, std::string& error) {
    std::istringstream in(line);
    std::string tok;
    while (in >> tok) {
        if (tok == "|" || tok == "||" || tok == "|]") {
            // A bar line where a bar ends: checks the text.
            const double r = std::fmod(pos, bar);
            if (r > kEps && bar - r > kEps) {
                error = "a bar line in the middle of a bar (at beat " + std::to_string(pos) + ")";
                return false;
            }
            continue;
        }
        bool tie = false;
        if (!tok.empty() && tok.back() == '~') {
            tie = true;
            tok.pop_back();
        }
        // Length after the slash.
        std::string pitches = tok, len;
        if (const size_t slash = tok.find('/'); slash != std::string::npos) {
            pitches = tok.substr(0, slash);
            len = tok.substr(slash + 1);
        }
        double length = lastLen;
        if (!len.empty()) {
            size_t i = 0;
            int value = 0;
            while (i < len.size() && std::isdigit(static_cast<unsigned char>(len[i]))) value = value * 10 + (len[i++] - '0');
            if (value != 1 && value != 2 && value != 4 && value != 8 && value != 16 && value != 32) {
                error = "bad length in \"" + tok + "\"";
                return false;
            }
            length = 4.0 / value;
            double add = length / 2;
            for (; i < len.size(); ++i) {
                if (len[i] == '.') {
                    length += add;
                    add /= 2;
                } else if (len[i] == 't') {
                    length = length * 2.0 / 3.0;
                } else {
                    error = "bad length in \"" + tok + "\"";
                    return false;
                }
            }
            lastLen = length;
        }
        // The notes of the chord.
        std::vector<int> keys;
        bool rest = false;
        std::istringstream ps(pitches);
        std::string p;
        while (std::getline(ps, p, '+')) {
            if (p == "r") {
                rest = true;
                continue;
            }
            static const int base[7] = {9, 11, 0, 2, 4, 5, 7};   // a b c d e f g
            if (p.empty() || p[0] < 'a' || p[0] > 'g') {
                error = "bad note \"" + tok + "\"";
                return false;
            }
            int key = base[p[0] - 'a'];
            size_t i = 1;
            while (i < p.size() && (p[i] == '#' || p[i] == 'b')) key += p[i++] == '#' ? 1 : -1;
            if (i >= p.size() || !std::isdigit(static_cast<unsigned char>(p[i]))) {
                error = "no octave in \"" + tok + "\"";
                return false;
            }
            const int octave = std::stoi(p.substr(i));
            key += (octave + 1) * 12;
            if (key < 0 || key > 127) {
                error = "note out of range in \"" + tok + "\"";
                return false;
            }
            keys.push_back(key);
        }
        if (!rest) {
            for (int key : keys) {
                // Tied from before: the same note goes on.
                if (auto it = open.find(key); it != open.end() && std::fabs(notes[it->second].start + notes[it->second].length - pos) < kEps) {
                    notes[it->second].length += length;
                    if (!tie) open.erase(it);
                    continue;
                }
                Note n;
                n.start = pos;
                n.length = length;
                n.key = key;
                n.staff = staff;
                n.velocity = staff == 0 ? 80 : 66;
                notes.push_back(n);
                if (tie) open[key] = notes.size() - 1;
            }
        }
        pos += length;
    }
    const double r = std::fmod(pos, bar);
    if (r > kEps && bar - r > kEps) {
        error = "the line does not end at the end of a bar";
        return false;
    }
    return true;
}

} // namespace

double Score::endBeat() const {
    double e = 0;
    for (const Note& n : notes) e = std::max(e, n.start + n.length);
    return e;
}

int Score::barCount() const {
    const double bar = barBeats();
    return bar > 0 ? std::max(1, static_cast<int>(std::ceil(endBeat() / bar - kEps))) : 1;
}

void Score::sort() {
    std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) {
        return a.start != b.start ? a.start < b.start : a.key < b.key;
    });
}

bool parseText(const std::string& text, Score& out, std::string& error) {
    out = Score();
    std::istringstream in(text);
    std::string line;
    double pos[4] = {0, 0, 0, 0};
    double lastLen[4] = {1, 1, 1, 1};
    std::map<int, size_t> open[4];
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const size_t colon = line.find(':');
        if (colon == std::string::npos) {
            error = "line " + std::to_string(lineNo) + ": no \"name:\"";
            return false;
        }
        const std::string key = trim(line.substr(0, colon));
        const std::string value = trim(line.substr(colon + 1));
        try {
            if (key == "title") out.title = value;
            else if (key == "composer") out.composer = value;
            else if (key == "genre") out.genre = value;
            else if (key == "level") out.level = std::clamp(std::stoi(value), 0, 3);
            else if (key == "tempo") out.bpm = std::clamp(std::stod(value), 20.0, 300.0);
            else if (key == "key") out.keyFifths = std::clamp(std::stoi(value), -7, 7);
            else if (key == "time") {
                const size_t s = value.find('/');
                out.beatsPerBar = std::clamp(std::stoi(value.substr(0, s)), 1, 16);
                out.beatUnit = s == std::string::npos ? 4 : std::stoi(value.substr(s + 1));
                if (out.beatUnit != 2 && out.beatUnit != 4 && out.beatUnit != 8) out.beatUnit = 4;
            } else if (key == "right" || key == "left" || key == "right2" || key == "left2") {
                const int voice = key == "right" ? 0 : key == "left" ? 1 : key == "right2" ? 2 : 3;
                std::string e;
                if (!parseVoice(value, voice % 2, out.barBeats(), pos[voice], lastLen[voice], out.notes, open[voice], e)) {
                    error = "line " + std::to_string(lineNo) + ": " + e;
                    return false;
                }
            }
        } catch (...) {
            error = "line " + std::to_string(lineNo) + ": bad number";
            return false;
        }
    }
    if (out.notes.empty()) {
        error = "no note";
        return false;
    }
    out.sort();
    return true;
}

Score fromMidi(const audio::MidiFileData& midi, const std::string& title) {
    Score s;
    s.title = title;
    s.bpm = std::clamp(midi.bpm, 20.0, 300.0);
    s.beatsPerBar = std::clamp(midi.beatsPerBar, 1, 16);
    s.beatUnit = (midi.beatUnit == 2 || midi.beatUnit == 8) ? midi.beatUnit : 4;
    s.keyFifths = midi.keyFifths;
    const double ppq = std::max(1, midi.ppq);
    struct TrackNotes {
        std::vector<Note> notes;
        double average = 0;
    };
    std::vector<TrackNotes> tracks;
    for (const audio::MidiTrack& t : midi.tracks) {
        TrackNotes tn;
        std::map<int, std::pair<uint64_t, int>> on;   // (channel << 8 | key) -> (tick, velocity)
        for (const audio::MidiMessage& m : t.messages) {
            const int type = m.status & 0xF0, ch = m.status & 0x0F;
            if (ch == 9 || (type != 0x80 && type != 0x90)) continue;   // drums and the rest: not written
            const int k = ch << 8 | m.d1;
            if (type == 0x90 && m.d2 > 0) {
                on[k] = {m.tick, m.d2};
                continue;
            }
            auto it = on.find(k);
            if (it == on.end()) continue;
            Note n;
            n.start = snap(it->second.first / ppq);
            n.length = std::max(kGrid, snap((m.tick - it->second.first) / ppq));
            n.key = m.d1;
            n.velocity = it->second.second;
            tn.notes.push_back(n);
            on.erase(it);
        }
        if (tn.notes.empty()) continue;
        for (const Note& n : tn.notes) tn.average += n.key;
        tn.average /= static_cast<double>(tn.notes.size());
        tracks.push_back(std::move(tn));
    }
    for (size_t i = 0; i < tracks.size(); ++i) {
        for (Note n : tracks[i].notes) {
            // One track: by pitch. Several: a whole track on the staff its average pitch belongs to.
            if (tracks.size() == 1) n.staff = n.key < 60 ? 1 : 0;
            else n.staff = tracks[i].average < 60 ? 1 : 0;
            s.notes.push_back(n);
        }
    }
    s.sort();
    return s;
}

int keyAlter(int step, int keyFifths) {
    // Sharps are added in the order F C G D A E B, flats in the reverse order. step % 7: 0 = C.
    static const int sharpOrder[7] = {3, 0, 4, 1, 5, 2, 6};
    const int letter = ((step % 7) + 7) % 7;
    if (keyFifths > 0) {
        for (int i = 0; i < keyFifths && i < 7; ++i)
            if (sharpOrder[i] == letter) return 1;
    } else if (keyFifths < 0) {
        for (int i = 0; i < -keyFifths && i < 7; ++i)
            if (sharpOrder[6 - i] == letter) return -1;
    }
    return 0;
}

Spelling spell(int key, int keyFifths) {
    // Each pitch class written as the key would have it: the key's own notes first, then sharps in sharp keys
    // (and C major), flats in flat keys.
    static const int natural[7] = {0, 2, 4, 5, 7, 9, 11};
    const int pc = ((key % 12) + 12) % 12;
    const int octave = key / 12 - 1;
    for (int letter = 0; letter < 7; ++letter) {
        const int alter = keyAlter(letter, keyFifths);
        if ((natural[letter] + alter + 12) % 12 == pc) {
            int o = octave;
            if (natural[letter] + alter < 0) ++o;      // C flat
            if (natural[letter] + alter > 11) --o;     // B sharp
            return {o * 7 + letter, alter};
        }
    }
    for (int letter = 0; letter < 7; ++letter) {
        if (natural[letter] == pc) return {octave * 7 + letter, 0};
    }
    // Black key not in the key: sharp of the note below, or flat of the note above.
    for (int letter = 0; letter < 7; ++letter) {
        if (keyFifths >= 0 && (natural[letter] + 1) % 12 == pc) return {octave * 7 + letter, 1};
        if (keyFifths < 0 && (natural[letter] + 11) % 12 == pc) return {octave * 7 + letter, -1};
    }
    return {octave * 7, 0};
}

Notation layout(const Score& score) {
    Notation out;
    const double bar = score.barBeats();
    out.bars = score.barCount();
    for (int staff = 0; staff < 2; ++staff) {
        // Chords: the notes starting together.
        struct Chord {
            double start, length;
            std::vector<int> keys;
        };
        std::vector<Chord> chords;
        for (const Note& n : score.notes) {
            if (n.staff != staff) continue;
            const double st = snap(n.start), len = std::max(kGrid, snap(n.length));
            if (!chords.empty() && std::fabs(chords.back().start - st) < kEps) {
                chords.back().keys.push_back(n.key);
                chords.back().length = std::max(chords.back().length, len);
            } else {
                chords.push_back({st, len, {n.key}});
            }
        }
        // One voice per staff: a chord lasts until the next one at most.
        for (size_t i = 0; i + 1 < chords.size(); ++i) chords[i].length = std::min(chords[i].length, chords[i + 1].start - chords[i].start);
        // Events with rests in the gaps, up to the end of the last bar.
        struct Event {
            double start, length;
            std::vector<int> keys;
        };
        std::vector<Event> events;
        double pos = 0;
        for (const Chord& c : chords) {
            if (c.start > pos + kEps) events.push_back({pos, c.start - pos, {}});
            events.push_back({c.start, c.length, c.keys});
            pos = c.start + c.length;
        }
        const double end = out.bars * bar;
        if (end > pos + kEps) events.push_back({pos, end - pos, {}});
        // Cut at the bar lines, then into note values.
        static const double values[] = {4, 3, 2, 1.5, 1, 0.75, 0.5, 0.375, 0.25, 0.1875, 0.125};
        static const int valueOf[] = {1, 2, 2, 4, 4, 8, 8, 16, 16, 32, 32};
        static const int dotsOf[] = {0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0};
        for (const Event& e : events) {
            double at = e.start, left = e.length;
            while (left > kEps) {
                const int barIndex = static_cast<int>(std::floor(at / bar + kEps));
                const double barEnd = (barIndex + 1) * bar;
                double piece = std::min(left, barEnd - at);
                // A whole bar of rest: one whole rest, whatever the time signature.
                if (e.keys.empty() && std::fabs(piece - bar) < kEps && std::fabs(at - barIndex * bar) < kEps) {
                    Glyph g;
                    g.bar = barIndex, g.start = at, g.length = piece, g.value = 1, g.rest = true;
                    out.staff[staff].push_back(g);
                    at += piece, left -= piece;
                    continue;
                }
                size_t v = 0;
                while (v + 1 < std::size(values) && values[v] > piece + kEps) ++v;
                piece = std::min(piece, values[v]);
                Glyph g;
                g.bar = barIndex;
                g.start = at;
                g.length = piece;
                g.value = valueOf[v];
                g.dots = dotsOf[v];
                g.rest = e.keys.empty();
                g.keys = e.keys;
                at += piece;
                left -= piece;
                g.tied = !g.rest && left > kEps;
                out.staff[staff].push_back(g);
            }
        }
    }
    return out;
}

int estimateLevel(const Score& score) {
    if (score.notes.empty()) return 0;
    const double seconds = std::max(1.0, score.endBeat() * 60.0 / std::max(20.0, score.bpm));
    // Onsets a second (chords counted once), the largest chord, the largest jump of the right hand.
    std::vector<double> onsets;
    std::map<double, int> chord;
    for (const Note& n : score.notes) {
        const double t = std::round(n.start * 48) / 48;
        if (++chord[t] == 1) onsets.push_back(t);
    }
    int maxChord = 0;
    for (const auto& [t, c] : chord) maxChord = std::max(maxChord, c);
    const double rate = onsets.size() / seconds;
    int jump = 0, prev = -1;
    for (const Note& n : score.notes) {
        if (n.staff != 0) continue;
        if (prev >= 0) jump = std::max(jump, std::abs(n.key - prev));
        prev = n.key;
    }
    int points = 0;
    points += rate > 6 ? 2 : rate > 3 ? 1 : 0;
    points += maxChord >= 5 ? 2 : maxChord >= 3 ? 1 : 0;
    points += jump > 14 ? 1 : 0;
    return points <= 1 ? 1 : points <= 3 ? 2 : 3;
}

} // namespace rt::score
