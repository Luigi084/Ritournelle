// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
#include <QWidget>

#include "audio/Engine.h"

class QCheckBox;
class QGroupBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

// The loop: Rec, Play / Stop, Undo and Clear (also on the MiniLab: Shift + Pads 4 to 7), where the loop
// is, and its layers, each one heard or not.
class LoopPanel : public QWidget {
    Q_OBJECT
public:
    explicit LoopPanel(rt::audio::Engine* engine, QWidget* parent = nullptr);

    // A short line for the MiniLab's display on the state of the loop (forDisplay: English when the
    // translation cannot be shown there).
    static QString stateLine(const rt::audio::Looper& looper, bool forDisplay);
    // Asks, then clears the loop (also from the menu).
    void askClear();

protected:
    void changeEvent(QEvent* e) override;

private:
    void retranslate();
    void refresh();
    void tick();
    QString layerName(int index) const;

    rt::audio::Engine* m_engine;
    QGroupBox* m_box = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_play = nullptr;
    QPushButton* m_undo = nullptr;
    QPushButton* m_clear = nullptr;
    QLabel* m_state = nullptr;
    QProgressBar* m_position = nullptr;
    QLabel* m_layersLabel = nullptr;
    QCheckBox* m_layers[rt::audio::Looper::kMaxLayers] = {};
    QTimer* m_timer = nullptr;
    bool m_updating = false;
};
