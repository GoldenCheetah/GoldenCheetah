// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartView_h
#define GC_ChartEngine_ChartView_h

#include "ChartScene.h"

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>
#include <functional>

// A widget showing one chart, or a page of them on one surface. It passes the
// mouse to the chart under it, and draws only when there is something new to draw.
namespace ChartEngine {

class ChartView : public QWidget
{
    Q_OBJECT

public:
    enum Renderer { Gpu, Image, Painter }; // Image is the GPU too, for a widget in a QGraphicsScene

    explicit ChartView(QWidget *parent = nullptr, Renderer renderer = Gpu);

    // The first fills the widget. When there are more, or this is told that they are placed,
    // whoever adds them says where they go
    ChartScene *add();
    void setCount(int count);   // adds or removes the last ones
    void setPlaced(bool on) { placed_ = on; }
    ChartScene *scene(int i = 0) const { return scenes_[size_t(i)].get(); }
    int count() const { return int(scenes_.size()); }

    void setBackground(const QColor &c) { background_ = c; }
    void redraw(ChartScene::Redraw what);
    Renderer renderer() const { return renderer_; }

    // called before each frame with the time since the last, to move things. True if it has more to do
    std::function<bool(double)> beforeFrame;

    void saveSvg(const QString &file);
    void paintTo(QPainter &p);          // every sample, as lines and text
    void showCanvas(bool on);           // off while a window that has this in it is painted that way

    // how many of our pixels there are to one on the screen, when a scene shows this smaller than it is
    void setGrain(double grain);

    int frames() const { return frames_; }

    // for the canvas
    struct Frame { const DrawList &base; quint64 revision; const DrawList &overlay; QColor background; };
    bool waiting() const { return dirty_ || more_; } // for a new frame
    Frame frame();      // moves everything on, and says what to draw
    void drawn();       // and asks for the next, if there is one

signals:
    void clicked(ChartEngine::ChartScene *scene, QString series, int sample); // on a point
    void rendererFailed(); // the GPU could not be used, so QPainter is used and nothing is animated

protected:
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    void use(Renderer renderer);
    ChartScene *under(QPointF at) const;

    Renderer renderer_ = Gpu;
    QWidget *canvas_ = nullptr;
    std::vector<std::unique_ptr<ChartScene>> scenes_;
    ChartScene *over_ = nullptr, *pressed_ = nullptr;
    DrawList base_, overlay_;
    quint64 revision_ = 0;
    int dirty_ = ChartScene::Everything, frames_ = 0;
    double grain_ = 1;
    bool more_ = false, placed_ = false;
    QColor background_ = Qt::white;
    QElapsedTimer clock_;
    QTimer hold_;
};

}
#endif
