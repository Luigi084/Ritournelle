// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QWidget>

#include "audio/Looper.h"

// The layers of the loop as tracks: one lane per layer, the instrument's name in it, its blocks (the same
// recording placed along the loop) with their notes, the beats and bars, and the play head.
// Click: selects a block; drag it to move it (it snaps to a bar, or to the length of the first recording of a
// free loop); double click: mutes or unmutes the layer; right click: duplicate, copy, paste, volume, remove.
class TrackView : public QWidget {
    Q_OBJECT
public:
    explicit TrackView(const rt::audio::Looper& looper, QWidget* parent = nullptr);

    static QColor layerColor(int channel);              // stable for a layer: chosen by its channel
    QString layerName(int index) const;                 // instrument, "+ drums", or "Drums"
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    // The selected block (layer and block indexes), false when there is none.
    bool selection(int& layer, int& clip) const;
    void select(int layer, int clip);
    // Set by the panel: whether a block was copied (for the right-click menu).
    void setCanPaste(bool can) { m_canPaste = can; }

signals:
    void muteToggled(int layer);
    void removeRequested(int layer);
    void clipMoved(int layer, int clip, int toUnit);
    void duplicateRequested(int layer, int clip);
    void copyRequested(int layer, int clip);
    void pasteRequested();
    void removeClipRequested(int layer, int clip);
    void mixRequested(int layer);
    void trimRequested(int layer, uint32_t start, uint32_t end);   // see Looper::setTrim

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    bool event(QEvent* e) override;   // tooltips

private:
    QRect rowRect(int index) const;
    int rowAt(const QPoint& p) const;
    double frames() const;                              // the length drawn
    QRectF clipRect(int layer, int unit) const;         // a block of the layer starting at unit
    bool clipAt(const QPoint& p, int& layer, int& clip) const;
    void contextMenu(const QPoint& global, int layer, int clip);
    // The cut of a layer drawn in a block: x of its start and end.
    double cutX(int layer, int unit, uint32_t frame) const;
    uint32_t frameAt(int layer, int unit, double x) const;
    int cutHandleAt(const QPoint& p) const;   // 1: the start of the selected block's cut, 2: its end, 0: none

    const rt::audio::Looper& m_looper;
    // Selection and drag: by channel and starting unit (indexes change when blocks move).
    int m_selChannel = -1;
    int m_selUnit = -1;
    bool m_pressed = false;
    bool m_dragging = false;
    int m_dragTo = -1;
    QPoint m_pressPos;
    bool m_canPaste = false;
    int m_cutDrag = 0;                  // 1: moving the start of the cut, 2: its end
    uint32_t m_cutPreview = 0;
};
