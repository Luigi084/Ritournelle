// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QWidget>

#include "audio/Looper.h"

// The layers of the loop as tracks: one coloured band per layer, the instrument's name in it, the notes drawn
// along the loop, the beats and bars of a loop in bars, and the play head. A click mutes or unmutes a layer,
// a right click offers to remove it.
class TrackView : public QWidget {
    Q_OBJECT
public:
    explicit TrackView(const rt::audio::Looper& looper, QWidget* parent = nullptr);

    static QColor layerColor(int channel);              // stable for a layer: chosen by its channel
    QString layerName(int index) const;                 // instrument, "+ drums", or "Drums"
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void muteToggled(int layer);
    void removeRequested(int layer);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    bool event(QEvent* e) override;   // tooltips

private:
    QRect rowRect(int index) const;
    int rowAt(const QPoint& p) const;

    const rt::audio::Looper& m_looper;
};
