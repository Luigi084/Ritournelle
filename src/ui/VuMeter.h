// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>

// A stereo level meter: two vertical bars in dB (-48 to 0), green, then yellow from -12 dB, red from -3 dB,
// with the peak of the last moments held as a line. setPeaks() a few dozen times a second.
class VuMeter : public QWidget {
    Q_OBJECT
public:
    explicit VuMeter(QWidget* parent = nullptr);
    void setPeaks(float left, float right);   // linear, 0..1 (1 = full scale)
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    static double toDb(float v);
    double m_level[2] = {-90, -90};   // what is shown, falling smoothly
    double m_hold[2] = {-90, -90};
    int m_holdTicks[2] = {0, 0};
};
