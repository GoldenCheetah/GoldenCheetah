// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartView_h
#define GC_ChartEngine_ChartView_h

#include "ChartGroup.h"
#include "Canvas.h"

#include <QElapsedTimer>
#include <QWidget>
#include <functional>

// A widget showing one chart, or a page of them on one surface. It passes the
// mouse to the chart under it, and draws only when there is something new to draw.
namespace ChartEngine {

class ChartView : public QWidget, public Surface
{
    Q_OBJECT

public:
    enum Renderer { Gpu, Painter };

    explicit ChartView(QWidget *parent = nullptr, Renderer renderer = Gpu);

    // The first fills the widget. When there are more, or this is told that they are placed,
    // whoever adds them says where they go
    ChartScene *add();
    void setCount(int count) { charts_.setCount(count); } // adds or removes the last ones
    void setPlaced(bool on) { placed_ = on; }
    ChartGroup &charts() { return charts_; }
    ChartScene *scene(int i = 0) const { return charts_.scene(i); }
    int count() const { return charts_.count(); }

    void setBackground(const QColor &c) { background_ = c; }
    void redraw(int what);              // a ChartScene::Redraw
    Renderer renderer() const { return canvas_.usesGpu() ? Gpu : Painter; }

    // called before each frame with the time since the last, to move things. True if it has more to do
    std::function<bool(double)> beforeFrame;

    void saveSvg(const QString &file);
    void paintTo(QPainter &p) override;
    void showCanvas(bool on) override;

    int frames() const { return frames_; }

    // for the canvas
    Frame frame() override;
    void drawn() override;

signals:
    void clicked(ChartEngine::ChartScene *scene, QString series, int sample); // on a point

protected:
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void leaveEvent(QEvent *) override;
    void hideEvent(QHideEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void focusInEvent(QFocusEvent *) override;
    void focusOutEvent(QFocusEvent *) override;

private:
    void canvasChanged();

    Canvas canvas_;
    ChartGroup charts_;
    DrawList base_, overlay_;
    quint64 revision_ = 0;
    int dirty_ = ChartScene::Everything, frames_ = 0;
    bool more_ = false, placed_ = false, ringed_ = false;
    QColor background_ = Qt::white;
    QElapsedTimer clock_;
};

// tells accessibility tools what is seen now, when it is not what they were last told
void say(QWidget *who, const QString &what);
bool key(ChartGroup &charts, const QKeyEvent *e); // false if it was not wanted, as one with command down is not
void drawFocus(DrawList &list, const QRectF &around);

}
#endif
