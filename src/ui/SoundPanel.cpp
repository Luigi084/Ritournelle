// SPDX-License-Identifier: GPL-3.0-or-later
#include "SoundPanel.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QDial>
#include <QEvent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <cmath>

#include "device/OledText.h"

using rt::audio::Engine;

namespace {

// The 16 General MIDI families and the 80s synths (same order and English text as rt::audio::categoryName).
const char* const kFamilies[] = {
    QT_TR_NOOP("Pianos"), QT_TR_NOOP("Chromatic percussion"), QT_TR_NOOP("Organs"), QT_TR_NOOP("Guitars"),
    QT_TR_NOOP("Basses"), QT_TR_NOOP("Strings"), QT_TR_NOOP("Ensembles"), QT_TR_NOOP("Brass"),
    QT_TR_NOOP("Reeds"), QT_TR_NOOP("Pipes and flutes"), QT_TR_NOOP("Synth leads"), QT_TR_NOOP("Synth pads"),
    QT_TR_NOOP("Synth effects"), QT_TR_NOOP("World"), QT_TR_NOOP("Percussion"), QT_TR_NOOP("Sound effects"),
    QT_TR_NOOP("80s synths"), QT_TR_NOOP("Drum kits on the keys")};
static_assert(sizeof kFamilies / sizeof kFamilies[0] == rt::audio::kCategoryCount, "one name per family");

// General MIDI drum notes 35 to 81 (same English text as rt::audio::drumNoteName).
const char* const kDrums[] = {
    QT_TR_NOOP("Kick 2"), QT_TR_NOOP("Kick"), QT_TR_NOOP("Side stick"), QT_TR_NOOP("Snare"),
    QT_TR_NOOP("Hand clap"), QT_TR_NOOP("Snare 2"), QT_TR_NOOP("Low floor tom"), QT_TR_NOOP("Closed hi-hat"),
    QT_TR_NOOP("High floor tom"), QT_TR_NOOP("Pedal hi-hat"), QT_TR_NOOP("Low tom"), QT_TR_NOOP("Open hi-hat"),
    QT_TR_NOOP("Low-mid tom"), QT_TR_NOOP("High-mid tom"), QT_TR_NOOP("Crash cymbal"), QT_TR_NOOP("High tom"),
    QT_TR_NOOP("Ride cymbal"), QT_TR_NOOP("Chinese cymbal"), QT_TR_NOOP("Ride bell"), QT_TR_NOOP("Tambourine"),
    QT_TR_NOOP("Splash cymbal"), QT_TR_NOOP("Cowbell"), QT_TR_NOOP("Crash cymbal 2"),
    QT_TR_NOOP("Vibraslap"), QT_TR_NOOP("Ride cymbal 2"), QT_TR_NOOP("High bongo"), QT_TR_NOOP("Low bongo"), QT_TR_NOOP("Mute high conga"), QT_TR_NOOP("Open high conga"), QT_TR_NOOP("Low conga"), QT_TR_NOOP("High timbale"), QT_TR_NOOP("Low timbale"), QT_TR_NOOP("High agogo"), QT_TR_NOOP("Low agogo"), QT_TR_NOOP("Cabasa"), QT_TR_NOOP("Maracas"), QT_TR_NOOP("Short whistle"), QT_TR_NOOP("Long whistle"), QT_TR_NOOP("Short guiro"), QT_TR_NOOP("Long guiro"), QT_TR_NOOP("Claves"), QT_TR_NOOP("High wood block"), QT_TR_NOOP("Low wood block"), QT_TR_NOOP("Mute cuica"), QT_TR_NOOP("Open cuica"), QT_TR_NOOP("Mute triangle"), QT_TR_NOOP("Open triangle")};
constexpr int kFirstDrum = 35;
constexpr int kDrumCount = static_cast<int>(sizeof kDrums / sizeof kDrums[0]);

const char* const kLevels[Engine::LevelCount] = {QT_TR_NOOP("Volume"), QT_TR_NOOP("Reverb"), QT_TR_NOOP("Chorus"),
                                                QT_TR_NOOP("Drums"), QT_TR_NOOP("Keys volume"), QT_TR_NOOP("Keys pan")};

// The sound controls, knobs 3 to 8 (same order as rt::audio::Synth::Control).
const char* const kControls[] = {QT_TR_NOOP("Brightness"), QT_TR_NOOP("Resonance"), QT_TR_NOOP("Attack"),
                                 QT_TR_NOOP("Release"),    QT_TR_NOOP("Wah speed"), QT_TR_NOOP("Wah depth")};
static_assert(sizeof kControls / sizeof kControls[0] == rt::audio::Synth::ControlCount, "one name per control");

// The four faders of the MiniLab, in order.
const Engine::Level kFaderLevels[4] = {Engine::Master, Engine::Reverb, Engine::Chorus, Engine::Drums};

QString pick(const char* source, bool forDisplay) {
    const QString t = SoundPanel::tr(source);
    if (!forDisplay || rt::device::readsOnOled(t.toStdString())) return t;
    return QString::fromUtf8(source);
}

} // namespace

QString SoundPanel::familyName(int category, bool forDisplay) {
    if (category < 0 || category >= rt::audio::kCategoryCount) return QString();
    return pick(kFamilies[category], forDisplay);
}

QString SoundPanel::drumName(int note, bool forDisplay) {
    const int i = note - kFirstDrum;
    if (i < 0 || i >= kDrumCount) return QString::number(note);
    return pick(kDrums[i], forDisplay);
}

QString SoundPanel::controlName(int control, bool forDisplay) {
    if (control < 0 || control >= rt::audio::Synth::ControlCount) return QString();
    return pick(kControls[control], forDisplay);
}

QString SoundPanel::levelName(Engine::Level level, bool forDisplay) {
    if (level < 0 || level >= Engine::LevelCount) return QString();
    return pick(kLevels[level], forDisplay);
}

SoundPanel::SoundPanel(Engine* engine, QWidget* parent) : QWidget(parent), m_engine(engine) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    auto* row = new QHBoxLayout;
    lay->addLayout(row, 1);

    // The sound of the keys
    m_soundBox = new QGroupBox;
    auto* sl = new QGridLayout(m_soundBox);
    m_name = new QLabel;
    QFont nf = m_name->font();
    if (nf.pointSizeF() > 0) nf.setPointSizeF(nf.pointSizeF() * 1.6);
    nf.setBold(true);
    m_name->setFont(nf);
    m_name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_family = new QLabel;
    m_prev = new QPushButton;
    m_next = new QPushButton;
    m_nextFamily = new QPushButton;
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_prev);
    buttons->addWidget(m_next);
    buttons->addWidget(m_nextFamily);
    buttons->addStretch(1);
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setUniformRowHeights(true);
    m_tree->setMinimumHeight(150);
    sl->addWidget(m_name, 0, 0);
    sl->addWidget(m_family, 1, 0);
    sl->addLayout(buttons, 2, 0);
    sl->addWidget(m_tree, 0, 1, 4, 1);
    sl->setRowStretch(3, 1);
    sl->setColumnStretch(0, 2);
    sl->setColumnStretch(1, 3);
    row->addWidget(m_soundBox, 3);

    // Drum kit and levels (the faders of the MiniLab)
    m_mixBox = new QGroupBox;
    auto* ml = new QGridLayout(m_mixBox);
    m_kitLabel = new QLabel;
    m_kits = new QComboBox;
    m_kitLabel->setBuddy(m_kits);
    ml->addWidget(m_kitLabel, 0, 0, 1, 4);
    ml->addWidget(m_kits, 1, 0, 1, 4);
    for (int i = 0; i < 4; ++i) {
        m_sliders[i] = new QSlider(Qt::Vertical);
        m_sliders[i]->setRange(0, 127);
        m_sliders[i]->setMinimumHeight(90);
        m_sliders[i]->setValue(m_engine->level(kFaderLevels[i]));
        m_sliderLabels[i] = new QLabel;
        m_sliderLabels[i]->setAlignment(Qt::AlignHCenter);
        m_sliderLabels[i]->setBuddy(m_sliders[i]);
        ml->addWidget(m_sliders[i], 2, i, Qt::AlignHCenter);
        ml->addWidget(m_sliderLabels[i], 3, i);
        connect(m_sliders[i], &QSlider::valueChanged, this, [this, i](int v) {
            if (!m_updating) m_engine->setLevel(kFaderLevels[i], v);
        });
    }
    ml->setRowStretch(2, 1);

    // Sound controls (knobs 3 to 8 of the MiniLab)
    m_controlBox = new QGroupBox;
    auto* cl = new QGridLayout(m_controlBox);
    for (int c = 0; c < rt::audio::Synth::ControlCount; ++c) {
        m_dials[c] = new QDial;
        m_dials[c]->setRange(0, 127);
        m_dials[c]->setNotchesVisible(true);
        m_dials[c]->setNotchTarget(16);
        m_dials[c]->setFixedSize(46, 46);
        m_dials[c]->setValue(m_engine->soundControl(c));
        m_dialLabels[c] = new QLabel;
        m_dialLabels[c]->setAlignment(Qt::AlignHCenter);
        m_dialLabels[c]->setBuddy(m_dials[c]);
        cl->addWidget(m_dials[c], 2 * (c / 3), c % 3, Qt::AlignHCenter);
        cl->addWidget(m_dialLabels[c], 2 * (c / 3) + 1, c % 3);
        connect(m_dials[c], &QDial::valueChanged, this, [this, c](int v) {
            if (!m_updating) m_engine->setSoundControl(c, v);
        });
    }
    m_resetControls = new QPushButton;
    cl->addWidget(m_resetControls, 4, 0, 1, 3);
    connect(m_resetControls, &QPushButton::clicked, m_engine, &Engine::resetSoundControls);
    connect(m_engine, &Engine::soundControlChanged, this, [this](int c, int v) {
        if (c < 0 || c >= rt::audio::Synth::ControlCount) return;
        m_updating = true;
        m_dials[c]->setValue(v);
        m_updating = false;
    });
    row->addWidget(m_controlBox, 1);
    row->addWidget(m_mixBox, 1);

    m_state = new QLabel;
    m_state->setWordWrap(true);
    m_state->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(m_state);

    connect(m_prev, &QPushButton::clicked, m_engine, [this] { m_engine->step(-1); });
    connect(m_next, &QPushButton::clicked, m_engine, [this] { m_engine->step(1); });
    connect(m_nextFamily, &QPushButton::clicked, m_engine, &Engine::nextCategory);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item, QTreeWidgetItem*) {
        if (m_updating || !item) return;
        const QVariant v = item->data(0, Qt::UserRole);
        if (v.isValid()) m_engine->selectSound(v.toInt());
    });
    connect(m_kits, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!m_updating && i >= 0) m_engine->selectKit(i);
    });
    connect(m_engine, &Engine::soundsLoaded, this, [this] {
        rebuildList();
        showKits();
    });
    connect(m_engine, &Engine::soundChanged, this, &SoundPanel::showSound);
    connect(m_engine, &Engine::keysSfzStatusChanged, this, [this] { showSound(m_engine->currentSound()); });
    connect(m_engine, &Engine::kitChanged, this, [this](int i) {
        m_updating = true;
        m_kits->setCurrentIndex(i);
        m_updating = false;
    });
    connect(m_engine, &Engine::levelChanged, this, [this](Engine::Level l, int v) {
        for (int i = 0; i < 4; ++i) {
            if (kFaderLevels[i] != l) continue;
            m_updating = true;
            m_sliders[i]->setValue(v);
            m_updating = false;
        }
    });
    connect(m_engine, &Engine::stateChanged, this, &SoundPanel::refreshState);

    retranslate();
}

void SoundPanel::changeEvent(QEvent* e) {
    if (e->type() == QEvent::LanguageChange) retranslate();
    QWidget::changeEvent(e);
}

void SoundPanel::retranslate() {
    m_soundBox->setTitle(tr("Sound of the keys"));
    m_mixBox->setTitle(tr("Drums and mix"));
    m_prev->setText(tr("Previous"));
    m_next->setText(tr("Next"));
    m_nextFamily->setText(tr("Next family"));
    m_prev->setToolTip(tr("Previous sound (main encoder of the MiniLab turned left)"));
    m_next->setToolTip(tr("Next sound (main encoder of the MiniLab turned right)"));
    m_nextFamily->setToolTip(tr("First sound of the next family (main encoder of the MiniLab pressed)"));
    m_tree->setAccessibleName(tr("Sounds"));
    m_kitLabel->setText(tr("Drum kit of the &pads:"));
    for (int i = 0; i < 4; ++i) {
        m_sliderLabels[i]->setText(levelName(kFaderLevels[i]));
        m_sliders[i]->setAccessibleName(levelName(kFaderLevels[i]));
        m_sliders[i]->setToolTip(tr("Fader %1 of the MiniLab").arg(i + 1));
    }
    m_controlBox->setTitle(tr("Sound controls"));
    for (int c = 0; c < rt::audio::Synth::ControlCount; ++c) {
        m_dialLabels[c]->setText(controlName(c));
        m_dials[c]->setAccessibleName(controlName(c));
        m_dials[c]->setToolTip(tr("Knob %1 of the MiniLab").arg(c + 3));
    }
    m_resetControls->setText(tr("Reset"));
    m_resetControls->setToolTip(tr("Every sound control back to the sound as it is"));
    rebuildList();
    refreshState();
}

void SoundPanel::rebuildList() {
    m_updating = true;
    m_tree->clear();
    const auto& sounds = m_engine->sounds();
    QTreeWidgetItem* families[rt::audio::kCategoryCount] = {};
    for (int i = 0; i < static_cast<int>(sounds.size()); ++i) {
        const int c = sounds[i].category();
        if (c < 0 || c >= rt::audio::kCategoryCount) continue;
        if (!families[c]) {
            families[c] = new QTreeWidgetItem(m_tree, QStringList(familyName(c)));
            families[c]->setFlags(Qt::ItemIsEnabled);
        }
        QString text = QStringLiteral("%1  %2").arg(i + 1, 3, 10, QLatin1Char('0')).arg(QString::fromStdString(sounds[i].name));
        if (sounds[i].isSfz()) text += QStringLiteral("  (SFZ)");
        auto* item = new QTreeWidgetItem(families[c], QStringList(text));
        item->setData(0, Qt::UserRole, i);
        if (sounds[i].isSfz()) item->setToolTip(0, QDir::toNativeSeparators(QFile::decodeName(sounds[i].sfz.c_str())));
    }
    m_updating = false;
    showSound(m_engine->currentSound());
}

void SoundPanel::showSound(int index) {
    const auto& sounds = m_engine->sounds();
    const bool ok = index >= 0 && index < static_cast<int>(sounds.size());
    m_name->setText(ok ? QString::fromStdString(sounds[index].name) : tr("No sound"));
    QString family = ok ? tr("%1 - sound %2 of %3").arg(familyName(sounds[index].category())).arg(index + 1).arg(static_cast<int>(sounds.size()))
                        : QString();
    // An SFZ instrument: loading, or not readable (its file moved?).
    if (ok && sounds[index].isSfz()) {
        const int st = m_engine->keysSfzStatus();
        if (st == static_cast<int>(rt::audio::SfzSynth::Status::Loading)) family += QStringLiteral(" - ") + tr("loading...");
        else if (st == static_cast<int>(rt::audio::SfzSynth::Status::Failed)) family += QStringLiteral(" - ") + tr("could not be read");
    }
    m_family->setText(family);
    m_family->setToolTip(ok && sounds[index].isSfz() ? QDir::toNativeSeparators(QFile::decodeName(sounds[index].sfz.c_str())) : QString());
    m_prev->setEnabled(ok);
    m_next->setEnabled(ok);
    m_nextFamily->setEnabled(ok);
    if (!ok) return;
    // The sound shown in the list, its family opened.
    m_updating = true;
    for (int f = 0; f < m_tree->topLevelItemCount(); ++f) {
        QTreeWidgetItem* family = m_tree->topLevelItem(f);
        for (int k = 0; k < family->childCount(); ++k) {
            QTreeWidgetItem* item = family->child(k);
            if (item->data(0, Qt::UserRole).toInt() != index) continue;
            family->setExpanded(true);
            m_tree->setCurrentItem(item);
            m_tree->scrollToItem(item);
        }
    }
    m_updating = false;
}

void SoundPanel::showKits() {
    m_updating = true;
    m_kits->clear();
    for (const auto& kit : m_engine->drumKits()) m_kits->addItem(QString::fromStdString(kit.name));
    m_kits->setCurrentIndex(m_engine->currentKit());
    m_kits->setEnabled(m_kits->count() > 0);
    m_updating = false;
}

void SoundPanel::refreshState() {
    QString text;
    switch (m_engine->state()) {
    case Engine::State::Off:
        text = tr("Sound: starting...");
        break;
    case Engine::State::NoBank:
        text = tr("No sound bank found: reinstall Ritournelle (or set the RITOURNELLE_SOUNDS variable to a folder "
                  "of .sf2 files).");
        break;
    case Engine::State::BankError:
        text = tr("The sound bank %1 cannot be read: %2").arg(m_engine->bankPath(), m_engine->detail());
        break;
    case Engine::State::NoDevice:
        text = tr("No sound output found: plug in headphones or speakers. Ritournelle tries again every few seconds.");
        break;
    case Engine::State::DeviceError:
        text = tr("The sound output cannot be used (%1). Close the programs that may hold it; Ritournelle tries "
                  "again every few seconds.").arg(m_engine->detail());
        break;
    case Engine::State::Ready:
        text = tr("Sound: %1 (%2), %3 kHz, latency about %4 ms.")
                   .arg(m_engine->deviceName(), m_engine->apiName())
                   .arg(m_engine->sampleRate() / 1000.0, 0, 'g', 3)
                   .arg(qRound(m_engine->latencyMs()));
        break;
    }
    m_state->setText(text);
    m_state->setAccessibleName(text);
}
