// SPDX-License-Identifier: GPL-3.0-or-later
#include "LoopPanel.h"

#include <QCheckBox>
#include <QEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "Dialogs.h"
#include "device/OledText.h"

using rt::audio::Engine;
using rt::audio::Looper;

namespace {

QString pick(const char* source, bool forDisplay) {
    const QString t = LoopPanel::tr(source);
    if (!forDisplay || rt::device::readsOnOled(t.toStdString())) return t;
    return QString::fromUtf8(source);
}

QString seconds(double s) { return QString::number(s, 'f', 1); }

} // namespace

LoopPanel::LoopPanel(Engine* engine, QWidget* parent) : QWidget(parent), m_engine(engine) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    m_box = new QGroupBox;
    outer->addWidget(m_box);
    auto* lay = new QVBoxLayout(m_box);

    auto* row = new QHBoxLayout;
    m_record = new QPushButton;
    m_play = new QPushButton;
    m_undo = new QPushButton;
    m_clear = new QPushButton;
    QFont bold = m_record->font();
    bold.setBold(true);
    m_record->setFont(bold);
    m_play->setFont(bold);
    m_state = new QLabel;
    m_state->setWordWrap(true);
    m_state->setMinimumWidth(260);
    row->addWidget(m_record);
    row->addWidget(m_play);
    row->addWidget(m_undo);
    row->addWidget(m_clear);
    row->addSpacing(12);
    row->addWidget(m_state, 1);
    lay->addLayout(row);

    m_position = new QProgressBar;
    m_position->setRange(0, 1000);
    m_position->setTextVisible(false);
    m_position->setMaximumHeight(10);
    lay->addWidget(m_position);

    auto* layers = new QHBoxLayout;
    m_layersLabel = new QLabel;
    layers->addWidget(m_layersLabel);
    for (int i = 0; i < Looper::kMaxLayers; ++i) {
        m_layers[i] = new QCheckBox;
        m_layers[i]->setVisible(false);
        layers->addWidget(m_layers[i]);
        connect(m_layers[i], &QCheckBox::toggled, this, [this, i](bool heard) {
            if (!m_updating) m_engine->loopMute(i, !heard);
        });
    }
    layers->addStretch(1);
    lay->addLayout(layers);

    connect(m_record, &QPushButton::clicked, m_engine, &Engine::loopRecord);
    connect(m_play, &QPushButton::clicked, m_engine, &Engine::loopTogglePlay);
    connect(m_undo, &QPushButton::clicked, m_engine, &Engine::loopUndo);
    connect(m_clear, &QPushButton::clicked, this, &LoopPanel::askClear);
    connect(m_engine, &Engine::loopChanged, this, &LoopPanel::refresh);

    // The place in the loop and the recording time, a few times a second.
    m_timer = new QTimer(this);
    m_timer->setInterval(40);
    connect(m_timer, &QTimer::timeout, this, &LoopPanel::tick);
    m_timer->start();

    retranslate();
}

void LoopPanel::changeEvent(QEvent* e) {
    if (e->type() == QEvent::LanguageChange) retranslate();
    QWidget::changeEvent(e);
}

void LoopPanel::retranslate() {
    m_box->setTitle(tr("Loop"));
    m_record->setText(tr("Rec"));
    m_record->setToolTip(tr("Record a loop, then a new layer over it (R; on the MiniLab: Shift + Pad 7)"));
    m_play->setToolTip(tr("Play or stop the loop (Space; on the MiniLab: Shift + Pad 6)"));
    m_undo->setText(tr("Undo"));
    m_undo->setToolTip(tr("Remove the layer being recorded, or the last one (Ctrl+Z; on the MiniLab: Shift + Pad 4)"));
    m_clear->setText(tr("Clear..."));
    m_clear->setToolTip(tr("Remove the whole loop"));
    m_layersLabel->setText(tr("Layers heard:"));
    m_position->setAccessibleName(tr("Place in the loop"));
    refresh();
}

QString LoopPanel::layerName(int index) const {
    const auto& layers = m_engine->looper().layers();
    if (index < 0 || index >= static_cast<int>(layers.size())) return QString();
    const auto& l = layers[index];
    QString name;
    if (l.hasKeys) name = QString::fromStdString(l.sound.name).trimmed();
    if (l.hasDrums) name = name.isEmpty() ? tr("Drums") : tr("%1 + drums").arg(name);
    if (name.isEmpty()) name = tr("(empty)");
    return name;
}

QString LoopPanel::stateLine(const Looper& looper, bool forDisplay) {
    const int layers = static_cast<int>(looper.layers().size());
    switch (looper.state()) {
    case Looper::State::Empty:
        return pick(QT_TR_NOOP("No loop"), forDisplay);
    case Looper::State::Armed:
        return pick(QT_TR_NOOP("Play to record"), forDisplay);
    case Looper::State::RecordingFirst:
        return pick(QT_TR_NOOP("Recording"), forDisplay);
    case Looper::State::Playing:
        if (looper.overdubbing()) return pick(QT_TR_NOOP("Recording layer %1"), forDisplay).arg(looper.recordingLayer() + 1);
        return pick(QT_TR_NOOP("Playing, layers: %1"), forDisplay).arg(layers);
    case Looper::State::Stopped:
        return pick(QT_TR_NOOP("Stopped, layers: %1"), forDisplay).arg(layers);
    }
    return QString();
}

void LoopPanel::askClear() {
    if (m_engine->looper().state() == Looper::State::Empty) return;
    if (Dialogs::confirm(this, tr("Loop"), tr("Remove the whole loop and all its layers?"), tr("Remove")))
        m_engine->loopClear();
}

void LoopPanel::refresh() {
    const Looper& lp = m_engine->looper();
    const auto& layers = lp.layers();
    const bool playing = lp.state() == Looper::State::Playing;
    m_play->setText(playing ? tr("Stop") : tr("Play"));
    m_play->setEnabled(playing || lp.state() == Looper::State::Stopped || lp.state() == Looper::State::RecordingFirst);
    m_undo->setEnabled(lp.state() != Looper::State::Empty);
    m_clear->setEnabled(lp.state() != Looper::State::Empty);
    m_record->setEnabled(!(lp.full() && !lp.overdubbing() && (playing || lp.state() == Looper::State::Stopped)));
    // Red while recording.
    const bool recording = lp.state() == Looper::State::Armed || lp.state() == Looper::State::RecordingFirst || lp.overdubbing();
    m_record->setStyleSheet(recording ? QStringLiteral("QPushButton { color: #d02020; }") : QString());

    m_updating = true;
    for (int i = 0; i < Looper::kMaxLayers; ++i) {
        const bool shown = i < static_cast<int>(layers.size());
        m_layers[i]->setVisible(shown);
        if (!shown) continue;
        QString name = layerName(i);
        const QString shortName = name.size() > 18 ? name.left(17) + QChar(0x2026) : name;
        m_layers[i]->setText(QStringLiteral("%1 %2").arg(i + 1).arg(shortName));
        m_layers[i]->setToolTip(name);
        m_layers[i]->setChecked(!layers[i].muted);
        m_layers[i]->setEnabled(i != lp.recordingLayer());
    }
    m_layersLabel->setVisible(!layers.empty());
    m_updating = false;
    tick();
}

void LoopPanel::tick() {
    const Looper& lp = m_engine->looper();
    QString text;
    switch (lp.state()) {
    case Looper::State::Empty:
        text = tr("Press Rec (Shift + Pad 7 on the MiniLab) to record a loop.");
        break;
    case Looper::State::Armed:
        text = tr("Ready: the recording starts with the first note you play.");
        break;
    case Looper::State::RecordingFirst:
        text = tr("Recording the loop: %1 s. Press Rec or Play at the end of the phrase to close the loop.")
                   .arg(seconds(lp.recordedSeconds()));
        break;
    case Looper::State::Playing:
        text = lp.overdubbing()
                   ? tr("Recording layer %1 over the loop (%2 s). Press Rec to keep it, Undo to drop it.")
                         .arg(lp.recordingLayer() + 1)
                         .arg(seconds(lp.lengthSeconds()))
                   : tr("Playing: loop of %1 s, layers: %2. Press Rec to add a layer.")
                         .arg(seconds(lp.lengthSeconds()))
                         .arg(static_cast<int>(lp.layers().size()));
        break;
    case Looper::State::Stopped:
        text = tr("Stopped: loop of %1 s, layers: %2. Press Play to hear it again.")
                   .arg(seconds(lp.lengthSeconds()))
                   .arg(static_cast<int>(lp.layers().size()));
        break;
    }
    if (m_state->text() != text) m_state->setText(text);
    m_position->setValue(static_cast<int>(lp.position() * 1000.0));
}
