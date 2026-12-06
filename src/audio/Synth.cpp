// SPDX-License-Identifier: GPL-3.0-or-later
#include "Synth.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include <fluidsynth.h>

namespace rt::audio {
namespace {

std::mutex g_logMutex;
std::string g_lastError;

void logError(int, const char* message, void*) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    g_lastError = message ? message : "";
}

void quiet(int, const char*, void*) {}

// FluidSynth writes its messages to the console by default; here errors are kept for the user's
// message and the rest is dropped (a GUI application has no console on Windows).
void installLog() {
    static std::once_flag once;
    std::call_once(once, [] {
        fluid_set_log_function(FLUID_PANIC, logError, nullptr);
        fluid_set_log_function(FLUID_ERR, logError, nullptr);
        fluid_set_log_function(FLUID_WARN, quiet, nullptr);
        fluid_set_log_function(FLUID_INFO, quiet, nullptr);
        fluid_set_log_function(FLUID_DBG, quiet, nullptr);
    });
}

} // namespace

Synth::Synth(double sampleRate) : m_rate(sampleRate) {
    installLog();
    m_settings = new_fluid_settings();
    if (!m_settings) return;
    fluid_settings_setnum(m_settings, "synth.sample-rate", sampleRate);
    fluid_settings_setint(m_settings, "synth.polyphony", 256);
    // FluidSynth renders at unity gain; the master volume is applied in render() (same behaviour whatever the
    // FluidSynth version, and without clicks).
    fluid_settings_setnum(m_settings, "synth.gain", 1.0);
    // Reverb and chorus as the author of GeneralUser GS recommends for FluidSynth
    // (GeneralUser GS v2.0.3, support/FluidSynth).
    fluid_settings_setnum(m_settings, "synth.reverb.damp", 0.3);
    fluid_settings_setnum(m_settings, "synth.reverb.level", 0.7);
    fluid_settings_setnum(m_settings, "synth.reverb.room-size", 0.5);
    fluid_settings_setnum(m_settings, "synth.reverb.width", 0.8);
    fluid_settings_setnum(m_settings, "synth.chorus.depth", 3.6);
    fluid_settings_setnum(m_settings, "synth.chorus.level", 0.55);
    fluid_settings_setint(m_settings, "synth.chorus.nr", 4);
    fluid_settings_setnum(m_settings, "synth.chorus.speed", 0.36);
    m_synth = new_fluid_synth(m_settings);
    // The rate FluidSynth really took (it refuses rates out of its range and keeps its default).
    double rate = 0;
    if (fluid_settings_getnum(m_settings, "synth.sample-rate", &rate) == FLUID_OK && rate > 0) m_rate = rate;
}

Synth::~Synth() {
    if (m_synth) delete_fluid_synth(m_synth);
    if (m_settings) delete_fluid_settings(m_settings);
}

std::string Synth::lastError() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_lastError;
}

bool Synth::load(const std::string& path, std::string& error) {
    if (!m_synth) {
        error = "The synthesizer could not be created: " + lastError();
        return false;
    }
    const int id = fluid_synth_sfload(m_synth, path.c_str(), 1);
    if (id == FLUID_FAILED) {
        error = lastError();
        if (error.empty()) error = "Cannot read " + path;
        return false;
    }
    if (m_sfont >= 0) fluid_synth_sfunload(m_synth, m_sfont, 1);
    m_sfont = id;

    std::vector<Sound> all;
    fluid_sfont_t* sf = fluid_synth_get_sfont_by_id(m_synth, id);
    if (sf) {
        fluid_sfont_iteration_start(sf);
        while (fluid_preset_t* p = fluid_sfont_iteration_next(sf)) {
            Sound s;
            s.bank = fluid_preset_get_banknum(p);
            s.program = fluid_preset_get_num(p);
            const char* name = fluid_preset_get_name(p);
            s.name = name ? name : "";
            all.push_back(s);
        }
    }
    sortSounds(all, m_sounds, m_kits);
    if (m_sounds.empty() && m_kits.empty()) {
        error = "No sound in " + path;
        return false;
    }
    return true;
}

void Synth::select(int channel, const Sound& s) {
    if (m_synth && m_sfont >= 0) fluid_synth_program_select(m_synth, channel, m_sfont, s.bank, s.program);
}

void Synth::noteOn(int channel, int key, int velocity) {
    if (m_synth) fluid_synth_noteon(m_synth, channel, key, velocity);
}

void Synth::noteOff(int channel, int key) {
    if (m_synth) fluid_synth_noteoff(m_synth, channel, key);
}

void Synth::controlChange(int channel, int controller, int value) {
    if (m_synth) fluid_synth_cc(m_synth, channel, controller, value);
}

void Synth::pitchBend(int channel, int value) {
    if (m_synth) fluid_synth_pitch_bend(m_synth, channel, std::clamp(value + 8192, 0, 16383));
}

void Synth::keyPressure(int channel, int key, int value) {
    if (m_synth) fluid_synth_key_pressure(m_synth, channel, key, value);
}

void Synth::channelPressure(int channel, int value) {
    if (m_synth) fluid_synth_channel_pressure(m_synth, channel, value);
}

void Synth::allNotesOff() {
    if (!m_synth) return;
    for (int ch = 0; ch < 16; ++ch) {
        fluid_synth_cc(m_synth, ch, 64, 0);
        fluid_synth_all_notes_off(m_synth, ch);
    }
}

void Synth::send(uint8_t status, uint8_t d1, uint8_t d2) {
    const int ch = status & 0x0F;
    switch (status & 0xF0) {
    case 0x90:
        if (d2) noteOn(ch, d1, d2);
        else noteOff(ch, d1);
        break;
    case 0x80:
        noteOff(ch, d1);
        break;
    case 0xB0:
        controlChange(ch, d1, d2);
        break;
    case 0xE0:
        pitchBend(ch, ((d2 & 0x7F) << 7 | (d1 & 0x7F)) - 8192);
        break;
    default:
        break;
    }
}

void Synth::channelOff(int channel) {
    if (!m_synth || channel < 0 || channel > 15) return;
    fluid_synth_cc(m_synth, channel, 64, 0);
    fluid_synth_pitch_bend(m_synth, channel, 8192);
    fluid_synth_all_notes_off(m_synth, channel);
}

void Synth::allSoundsOff() {
    if (!m_synth) return;
    for (int ch = 0; ch < 16; ++ch) fluid_synth_all_sounds_off(m_synth, ch);
}

void Synth::setGain(float gain) { m_gain.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed); }

void Synth::render(float* out, unsigned frames) {
    if (!m_synth || m_sfont < 0) {
        std::memset(out, 0, sizeof(float) * frames * 2);
        return;
    }
    fluid_synth_write_float(m_synth, static_cast<int>(frames), out, 0, 2, out, 1, 2);
    // Master volume, moved linearly over the buffer when it changed (no click).
    const float target = m_gain.load(std::memory_order_relaxed);
    const float start = m_appliedGain;
    const float step = frames ? (target - start) / static_cast<float>(frames) : 0.0f;
    for (unsigned i = 0; i < frames; ++i) {
        const float g = start + step * static_cast<float>(i + 1);
        out[2 * i] *= g;
        out[2 * i + 1] *= g;
    }
    m_appliedGain = target;
    softLimit(out, static_cast<size_t>(frames) * 2);
}

void Synth::softLimit(float* s, size_t count) {
    constexpr float knee = 0.8f, room = 1.0f - knee;
    for (size_t i = 0; i < count; ++i) {
        const float a = std::fabs(s[i]);
        if (a <= knee) continue;
        const float bent = knee + room * std::tanh((a - knee) / room);
        s[i] = s[i] < 0 ? -bent : bent;
    }
}

} // namespace rt::audio
