// SPDX-License-Identifier: GPL-3.0-or-later
// Projects: the engine's state written as JSON (a .ritournelle file, and the session kept between two
// launches), and read back.
#include <QJsonArray>
#include <QJsonValue>
#include <algorithm>

#include "Engine.h"

namespace rt::audio {
namespace {

constexpr int kFormat = 1;

QJsonObject soundJson(const Sound& s) {
    return {{QStringLiteral("bank"), s.bank}, {QStringLiteral("program"), s.program}, {QStringLiteral("sfont"), s.sfont},
            {QStringLiteral("name"), QString::fromStdString(s.name)}};
}

Sound soundFrom(const QJsonObject& o) {
    Sound s;
    s.bank = o.value(QStringLiteral("bank")).toInt();
    s.program = o.value(QStringLiteral("program")).toInt();
    s.sfont = o.value(QStringLiteral("sfont")).toInt();
    s.name = o.value(QStringLiteral("name")).toString().toStdString();
    return s;
}

QJsonObject gridJson(const LoopGrid& g) {
    return {{QStringLiteral("bars"), g.bars}, {QStringLiteral("bpm"), g.bpm}, {QStringLiteral("beatsPerBar"), g.beatsPerBar},
            {QStringLiteral("barCount"), g.barCount}};
}

LoopGrid gridFrom(const QJsonObject& o, const LoopGrid& fallback) {
    LoopGrid g = fallback;
    g.bars = o.value(QStringLiteral("bars")).toBool(g.bars);
    g.bpm = std::clamp(o.value(QStringLiteral("bpm")).toInt(g.bpm), 40, 240);
    g.beatsPerBar = std::clamp(o.value(QStringLiteral("beatsPerBar")).toInt(g.beatsPerBar), 1, 12);
    g.barCount = std::clamp(o.value(QStringLiteral("barCount")).toInt(g.barCount), 1, 16);
    return g;
}

QJsonArray intsJson(const std::vector<int>& v) {
    QJsonArray a;
    for (int x : v) a.append(x);
    return a;
}

// Loop events: four numbers each (frame, status, data 1, data 2), in one flat list.
QJsonArray loopEventsJson(const std::vector<LoopEvent>& ev) {
    QJsonArray a;
    for (const LoopEvent& e : ev) {
        a.append(static_cast<qint64>(e.frame));
        a.append(e.status);
        a.append(e.d1);
        a.append(e.d2);
    }
    return a;
}

std::vector<LoopEvent> loopEventsFrom(const QJsonArray& a) {
    std::vector<LoopEvent> ev;
    for (qsizetype i = 0; i + 3 < a.size(); i += 4) {
        LoopEvent e;
        e.frame = static_cast<uint32_t>(std::max<qint64>(0, a[i].toInteger()));
        e.status = static_cast<uint8_t>(a[i + 1].toInt());
        e.d1 = static_cast<uint8_t>(a[i + 2].toInt() & 0x7F);
        e.d2 = static_cast<uint8_t>(a[i + 3].toInt() & 0x7F);
        const uint8_t type = e.status & 0xF0;
        if (type != 0x80 && type != 0x90 && type != 0xB0 && type != 0xE0) continue;   // only what the looper records
        ev.push_back(e);
    }
    std::stable_sort(ev.begin(), ev.end(), [](const LoopEvent& x, const LoopEvent& y) { return x.frame < y.frame; });
    return ev;
}

// Take events: nine numbers each (frame, kind, status, d1, d2, bank, program, sfont, gain x 1000).
QJsonArray perfJson(const std::vector<PerfEvent>& ev) {
    QJsonArray a;
    for (const PerfEvent& e : ev) {
        a.append(static_cast<qint64>(e.frame));
        a.append(static_cast<int>(e.kind));
        a.append(e.status);
        a.append(e.d1);
        a.append(e.d2);
        a.append(e.bank);
        a.append(e.program);
        a.append(e.sfont);
        a.append(static_cast<int>(e.gain * 1000.0f + 0.5f));
    }
    return a;
}

std::vector<PerfEvent> perfFrom(const QJsonArray& a) {
    std::vector<PerfEvent> ev;
    for (qsizetype i = 0; i + 8 < a.size(); i += 9) {
        PerfEvent e;
        e.frame = static_cast<uint64_t>(std::max<qint64>(0, a[i].toInteger()));
        const int kind = a[i + 1].toInt();
        if (kind < PerfEvent::Midi || kind > PerfEvent::AllSoundsOff) continue;
        e.kind = static_cast<PerfEvent::Kind>(kind);
        e.status = static_cast<uint8_t>(a[i + 2].toInt());
        e.d1 = static_cast<uint8_t>(a[i + 3].toInt());
        e.d2 = static_cast<uint8_t>(a[i + 4].toInt());
        e.bank = a[i + 5].toInt();
        e.program = a[i + 6].toInt();
        e.sfont = a[i + 7].toInt();
        e.gain = static_cast<float>(a[i + 8].toInt()) / 1000.0f;
        ev.push_back(e);
    }
    return ev;
}

} // namespace

QJsonObject Engine::projectData() const {
    QJsonObject o;
    o.insert(QStringLiteral("app"), QStringLiteral("Ritournelle"));
    o.insert(QStringLiteral("format"), kFormat);
    if (m_synth && m_sound >= 0 && m_sound < static_cast<int>(m_synth->sounds().size()))
        o.insert(QStringLiteral("sound"), soundJson(m_synth->sounds()[m_sound]));
    if (m_synth && m_kit >= 0 && m_kit < static_cast<int>(m_synth->drumKits().size()))
        o.insert(QStringLiteral("kit"), soundJson(m_synth->drumKits()[m_kit]));
    o.insert(QStringLiteral("levels"), intsJson(std::vector<int>(std::begin(m_levels), std::end(m_levels))));
    o.insert(QStringLiteral("controls"), intsJson(std::vector<int>(std::begin(m_controls), std::end(m_controls))));

    const LoopState st = m_looper.saved();
    QJsonObject loop;
    loop.insert(QStringLiteral("rate"), static_cast<int>(st.rate));
    loop.insert(QStringLiteral("unit"), st.unit);
    loop.insert(QStringLiteral("hasGrid"), st.hasGrid);
    loop.insert(QStringLiteral("grid"), gridJson(st.grid));
    loop.insert(QStringLiteral("nextGrid"), gridJson(m_looper.grid()));
    loop.insert(QStringLiteral("metronome"), m_looper.metronome());
    QJsonArray layers;
    for (const LoopLayer& l : st.layers) {
        QJsonObject j;
        j.insert(QStringLiteral("channel"), l.channel);
        j.insert(QStringLiteral("sound"), soundJson(l.sound));
        j.insert(QStringLiteral("volume"), l.volume);
        j.insert(QStringLiteral("pan"), l.pan);
        j.insert(QStringLiteral("muted"), l.muted);
        j.insert(QStringLiteral("hasKeys"), l.hasKeys);
        j.insert(QStringLiteral("hasDrums"), l.hasDrums);
        j.insert(QStringLiteral("units"), l.units);
        j.insert(QStringLiteral("clips"), intsJson(l.clips));
        j.insert(QStringLiteral("trimStart"), static_cast<qint64>(l.trimStart));
        j.insert(QStringLiteral("trimEnd"), static_cast<qint64>(l.trimEnd));
        j.insert(QStringLiteral("events"), loopEventsJson(l.events));
        layers.append(j);
    }
    loop.insert(QStringLiteral("layers"), layers);
    o.insert(QStringLiteral("loop"), loop);

    if (!m_lastTake.empty()) {
        QJsonObject t;
        t.insert(QStringLiteral("rate"), m_lastTake.rate);
        t.insert(QStringLiteral("length"), static_cast<qint64>(m_lastTake.length));
        t.insert(QStringLiteral("setup"), perfJson(m_lastTake.setup));
        t.insert(QStringLiteral("events"), perfJson(m_lastTake.events));
        o.insert(QStringLiteral("take"), t);
    }
    return o;
}

bool Engine::loadProject(const QJsonObject& data, QString& error) {
    if (data.value(QStringLiteral("app")).toString() != QStringLiteral("Ritournelle")) {
        error = QStringLiteral("not a Ritournelle project");
        return false;
    }
    if (data.value(QStringLiteral("format")).toInt() > kFormat) {
        error = QStringLiteral("made by a newer version of Ritournelle");
        return false;
    }
    if (m_recorder.recording()) stopTake();
    if (!m_synth) {   // the sounds are not loaded yet: as soon as they are
        m_pendingProject = data;
        return true;
    }
    applyProject(data);
    applyAll();
    return true;
}

void Engine::applyProject(const QJsonObject& o) {
    // Sound and kit, found again by bank and program.
    const auto find = [](const std::vector<Sound>& list, const Sound& s) {
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i] == s) return static_cast<int>(i);
        return -1;
    };
    if (o.contains(QStringLiteral("sound"))) {
        const int i = find(sounds(), soundFrom(o.value(QStringLiteral("sound")).toObject()));
        if (i >= 0) selectSound(i);
    }
    if (o.contains(QStringLiteral("kit"))) {
        const int i = find(drumKits(), soundFrom(o.value(QStringLiteral("kit")).toObject()));
        if (i >= 0) selectKit(i);
    }
    const QJsonArray levels = o.value(QStringLiteral("levels")).toArray();
    for (int i = 0; i < LevelCount && i < levels.size(); ++i) setLevel(static_cast<Level>(i), levels[i].toInt(m_levels[i]));
    const QJsonArray controls = o.value(QStringLiteral("controls")).toArray();
    for (int c = 0; c < Synth::ControlCount; ++c)
        setSoundControl(c, c < controls.size() ? controls[c].toInt() : Synth::controlDefault(static_cast<Synth::Control>(c)));

    const QJsonObject loop = o.value(QStringLiteral("loop")).toObject();
    if (loop.contains(QStringLiteral("nextGrid"))) setLoopGrid(gridFrom(loop.value(QStringLiteral("nextGrid")).toObject(), m_looper.grid()));
    if (loop.contains(QStringLiteral("metronome"))) setMetronome(loop.value(QStringLiteral("metronome")).toBool(true));
    LoopState st;
    st.rate = static_cast<unsigned>(std::max(1, loop.value(QStringLiteral("rate")).toInt(48000)));
    st.unit = loop.value(QStringLiteral("unit")).toDouble();
    st.hasGrid = loop.value(QStringLiteral("hasGrid")).toBool();
    st.grid = gridFrom(loop.value(QStringLiteral("grid")).toObject(), LoopGrid());
    for (const QJsonValue& v : loop.value(QStringLiteral("layers")).toArray()) {
        const QJsonObject j = v.toObject();
        LoopLayer l;
        l.channel = j.value(QStringLiteral("channel")).toInt();
        l.sound = soundFrom(j.value(QStringLiteral("sound")).toObject());
        l.volume = std::clamp(j.value(QStringLiteral("volume")).toInt(100), 0, 127);
        l.pan = std::clamp(j.value(QStringLiteral("pan")).toInt(64), 0, 127);
        l.muted = j.value(QStringLiteral("muted")).toBool();
        l.hasKeys = j.value(QStringLiteral("hasKeys")).toBool();
        l.hasDrums = j.value(QStringLiteral("hasDrums")).toBool();
        l.units = j.value(QStringLiteral("units")).toInt(1);
        l.clips.clear();
        for (const QJsonValue& c : j.value(QStringLiteral("clips")).toArray()) l.clips.push_back(c.toInt());
        l.events = loopEventsFrom(j.value(QStringLiteral("events")).toArray());
        l.trimStart = static_cast<uint32_t>(std::max<qint64>(0, j.value(QStringLiteral("trimStart")).toInteger()));
        l.trimEnd = static_cast<uint32_t>(std::max<qint64>(0, j.value(QStringLiteral("trimEnd")).toInteger()));
        // Events on the channels the layer plays, whatever the file says.
        for (LoopEvent& e : l.events)
            if ((e.status & 0x0F) != Looper::kDrumChannel) e.status = static_cast<uint8_t>((e.status & 0xF0) | (l.channel & 0x0F));
        st.layers.push_back(l);
    }
    if (!m_looper.restore(st)) m_looper.clear();
    applyLayers();
    emit loopChanged();

    m_lastTake = Performance();
    const QJsonObject t = o.value(QStringLiteral("take")).toObject();
    if (!t.isEmpty()) {
        m_lastTake.rate = t.value(QStringLiteral("rate")).toDouble(48000);
        m_lastTake.length = static_cast<uint64_t>(std::max<qint64>(0, t.value(QStringLiteral("length")).toInteger()));
        m_lastTake.setup = perfFrom(t.value(QStringLiteral("setup")).toArray());
        m_lastTake.events = perfFrom(t.value(QStringLiteral("events")).toArray());
        if (m_lastTake.rate <= 0) m_lastTake = Performance();
    }
    emit takeChanged();
}

void Engine::newProject() {
    if (m_recorder.recording()) stopTake();
    m_looper.clear();
    m_lastTake = Performance();
    resetSoundControls();
    emit loopChanged();
    emit takeChanged();
}

} // namespace rt::audio
