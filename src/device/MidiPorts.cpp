// SPDX-License-Identifier: GPL-3.0-or-later
#include "MidiPorts.h"

#include <algorithm>
#include <cctype>

namespace rt::device {
namespace {

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool isDigits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// "... 24:0" (ALSA client and port numbers added by RtMidi) removed.
std::string stripAlsaIds(const std::string& s) {
    const size_t sp = s.rfind(' ');
    if (sp == std::string::npos) return s;
    const std::string tail = s.substr(sp + 1);
    const size_t colon = tail.find(':');
    if (colon == std::string::npos) return s;
    if (isDigits(tail.substr(0, colon)) && isDigits(tail.substr(colon + 1))) return trim(s.substr(0, sp));
    return s;
}

// "Minilab3 Minilab3 MIDI" (device name + port name) -> "Minilab3 MIDI".
std::string dropRepeatedFirstWord(const std::string& s) {
    const size_t sp = s.find(' ');
    if (sp == std::string::npos) return s;
    const std::string first = s.substr(0, sp);
    const std::string rest = trim(s.substr(sp + 1));
    if (lower(rest.substr(0, first.size())) == lower(first)) return rest;
    return s;
}

void add(std::vector<std::string>& v, const std::string& s) {
    const std::string t = trim(s);
    if (!t.empty() && std::find(v.begin(), v.end(), t) == v.end()) v.push_back(t);
}

// Name of a port that is not the main one (Windows numbers the extra ports of a device MIDIIN2, MIDIOUT3...).
bool looksSecondary(const std::string& name) {
    const std::string n = lower(name);
    for (const char* w : {"din", "thru", "mcu", "hui", "alv", "midiin", "midiout"})
        if (n.find(w) != std::string::npos) return true;
    return false;
}

} // namespace

std::vector<std::string> nameCandidates(const std::string& systemName) {
    std::vector<std::string> out;
    const std::string s = stripAlsaIds(trim(systemName));
    std::vector<std::string> bases;
    // ALSA: "client:port" -> the port part first (it carries the suffix), then the whole.
    const size_t colon = s.find(':');
    if (colon != std::string::npos) bases.push_back(trim(s.substr(colon + 1)));
    bases.push_back(s);
    for (const std::string& b : bases) {
        add(out, b);
        add(out, dropRepeatedFirstWord(b));
    }
    return out;
}

PortMatch identifyPort(const std::string& systemName) {
    PortMatch any;
    for (const std::string& c : nameCandidates(systemName)) {
        const cs_model* m = cs_model_by_name(c.c_str());
        if (!m) continue;
        const int roles = cs_port_roles(m, c.c_str());
        if (roles) return {m, roles};
        if (!any.model) any.model = m;
    }
    return any;
}

namespace {

// The ports of the first device found whose family passes the filter (0: any).
DevicePorts choosePorts(const std::vector<std::string>& inputs, const std::vector<std::string>& outputs, int family) {
    DevicePorts d;
    const auto wanted = [family](const cs_model* m) { return m && (family == 0 || m->family == family); };
    // 1. By role, as labsupport knows the device's ports.
    for (size_t i = 0; i < inputs.size(); ++i) {
        const PortMatch p = identifyPort(inputs[i]);
        if (wanted(p.model) && (p.roles & CS_ROLE_CONTROLS)) {
            d.model = p.model;
            d.input = static_cast<int>(i);
            d.inputName = inputs[i];
            break;
        }
    }
    // 2. A spelling no candidate explains: the first port of a known device that does not look like
    //    one of its extra ports.
    if (!d.found()) {
        for (size_t i = 0; i < inputs.size(); ++i) {
            const PortMatch p = identifyPort(inputs[i]);
            if (wanted(p.model) && !looksSecondary(inputs[i])) {
                d.model = p.model;
                d.input = static_cast<int>(i);
                d.inputName = inputs[i];
                break;
            }
        }
    }
    if (!d.found()) return d;
    // The keys on a port of their own, when the device's controls port does not carry them.
    if (!(identifyPort(d.inputName).roles & CS_ROLE_KEYS)) {
        for (size_t i = 0; i < inputs.size(); ++i) {
            const PortMatch p = identifyPort(inputs[i]);
            if (static_cast<int>(i) != d.input && p.model == d.model && (p.roles & CS_ROLE_KEYS)) {
                d.keysInput = static_cast<int>(i);
                d.keysInputName = inputs[i];
                break;
            }
        }
    }
    for (int pass = 0; pass < 2 && d.output < 0; ++pass) {
        for (size_t i = 0; i < outputs.size(); ++i) {
            const PortMatch p = identifyPort(outputs[i]);
            if (p.model != d.model) continue;
            const bool ok = pass == 0 ? (p.roles & CS_ROLE_DISPLAY) != 0 : !looksSecondary(outputs[i]);
            if (ok) {
                d.output = static_cast<int>(i);
                d.outputName = outputs[i];
                break;
            }
        }
    }
    return d;
}

} // namespace

DevicePorts chooseDevicePorts(const std::vector<std::string>& inputs, const std::vector<std::string>& outputs, int preferredFamily) {
    const DevicePorts first = choosePorts(inputs, outputs, preferredFamily ? preferredFamily : CS_FAMILY_MINILAB3);
    return first.found() ? first : choosePorts(inputs, outputs, 0);
}

int keyCountOf(const cs_model* model) {
    if (!model || !model->name) return 25;
    const std::string name = model->name;
    for (const int size : {25, 37, 49, 61, 88}) {
        const std::string n = std::to_string(size);
        for (size_t at = name.find(n); at != std::string::npos; at = name.find(n, at + 1)) {
            const bool before = at == 0 || name[at - 1] == ' ';
            const bool after = at + n.size() == name.size() || name[at + n.size()] == ' ';
            if (before && after) return size;
        }
    }
    return 25;
}

std::vector<const cs_model*> modelsPresent(const std::vector<std::string>& inputs) {
    std::vector<const cs_model*> out;
    for (const std::string& name : inputs) {
        const PortMatch p = identifyPort(name);
        if (p.model && std::find(out.begin(), out.end(), p.model) == out.end()) out.push_back(p.model);
    }
    return out;
}

} // namespace rt::device
