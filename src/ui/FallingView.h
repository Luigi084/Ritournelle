// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>

#include "score/Score.h"

// A piece as notes falling onto a keyboard: each note a bar that reaches its key when it is time to play it,
// right hand in blue, left hand in green; the keys being played light up. No music reading needed.
class FallingView : public QWidget {
    Q_OBJECT
public:
    explicit FallingView(QWidget* parent = nullptr);
    void setScore(const rt::score::Score* score);
    void setBeat(double beat);
    void setShowNames(bool on);
    QSize sizeHint() const override { return {700, 260}; }
    QSize minimumSizeHint() const override { return {300, 180}; }

signals:
    void seekRequested(double beat);

protected:
    void paintEvent(QPaintEvent*) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    const rt::score::Score* m_score = nullptr;
    double m_beat = 0;
    int m_low = 48, m_high = 84;   // the keys drawn (from a C to a B or C)
    bool m_showNames = false;
};
