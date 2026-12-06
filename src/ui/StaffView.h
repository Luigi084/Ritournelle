// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>

#include "score/Score.h"

// A piece written on a grand staff (treble and bass), all on one line that scrolls: clefs, key and time
// signatures, notes with their stems, flags, dots, signs, ties and ledger lines, rests, bar lines, and the
// play head that the line follows. A click puts the play head there; the wheel or a drag moves along.
class StaffView : public QWidget {
    Q_OBJECT
public:
    explicit StaffView(QWidget* parent = nullptr);
    void setScore(const rt::score::Score* score);   // nullptr: nothing
    void setBeat(double beat, bool follow);         // follow: keep the play head in sight
    QSize sizeHint() const override { return {700, 230}; }
    QSize minimumSizeHint() const override { return {300, 200}; }

signals:
    void seekRequested(double beat);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    double xOf(double beat) const;
    double beatAt(double x) const;
    double yOf(int staff, int step) const;
    void layoutGeometry();
    void clampScroll();

    const rt::score::Score* m_score = nullptr;
    rt::score::Notation m_notation;
    double m_beat = 0;
    double m_scroll = 0;          // pixels
    double m_pxPerBeat = 70;
    double m_header = 90;         // clefs, key and time
    double m_space = 9;           // between two lines of a staff
    double m_trebleTop = 40, m_bassTop = 140;
    bool m_dragging = false;
    int m_pressX = 0;
    double m_pressScroll = 0;
};
