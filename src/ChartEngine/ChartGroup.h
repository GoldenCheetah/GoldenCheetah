// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartGroup_h
#define GC_ChartEngine_ChartGroup_h

#include "ChartScene.h"

#include <QObject>
#include <QTimer>

// Charts that share the mouse and are moved on together: those of a window, or of one tile
// on a page. It is no widget, so whoever has it passes on the mouse and draws it. Positions
// are its own, which on a page are not those of the screen.
namespace ChartEngine {

class ChartGroup : public QObject
{
    Q_OBJECT

public:
    explicit ChartGroup(QObject *parent = nullptr);

    ChartScene *add();
    void setCount(int count);   // adds or removes the last ones
    ChartScene *scene(int i = 0) const { return scenes_[size_t(i)].get(); }
    int count() const { return int(scenes_.size()); }

    // gives each an equal part of this, one above the other or side by side
    void share(const QRectF &area, bool sideways);
    // Lanes have one x axis and are one above the other in line. With rows, there are as many charts in each, and each row goes on
    // where the last ended, as lines of text do. So does what is selected, and what is hidden, in front or pinned is so in all
    void setShape(int rows, bool lanes);
    int rows() const { return rows_; }
    bool lanes() const { return lanes_; }
    void spread(const QRectF &area);    // or in rows, so that each is as nearly square as it can be

    void setAnimated(bool on);
    // What can be done with a stretch, see ChartScene, and who has the bar and the strip. To be told again when there are
    // other charts in here
    void setActions(const QVector<ChartScene::Action> &actions);
    void arrange();
    void deselect();

    void setGrain(double grain); // how many of our pixels there are to one that the mouse moves by

    // moves everything on by this long. True if there is more to come
    bool moving() const;
    bool advance(double ms);

    // those that are at least partly in here
    void draw(DrawList &list, const QRectF &seen) const;
    void drawOverlay(DrawList &list, const QRectF &seen) const;

    // The mouse. Those that return a bool say whether it was wanted
    bool move(QPointF at);
    bool press(QPointF at);
    bool release(QPointF at);           // whoever hears clicked() may delete this
    void doubleClick(QPointF at);
    bool wheel(QPointF at, double steps, bool zoom);
    void leave();
    bool key(int key, bool shift);      // for the last that the mouse was in, or the first
    QString sentence() const;           // of that

    // Those with the same x axis have the pointer, the selection and what is shown of it in common. Charts that are
    // elsewhere are linked by when each sample was, through whoever has them
    void setLinked(const ChartScene::Linked &from);
    void setOver(const QVector<SeriesSpec> &series);
    bool pressed() const { return pressed_; }
    void forget();                      // whatever the mouse was doing, as it has gone elsewhere

signals:
    void changed(int what);             // a ChartScene::Redraw
    void holding(bool on);              // the button was kept down, to move what is shown
    void linked(ChartEngine::ChartScene::Linked what); // something else is pointed at or selected in here
    void clicked(ChartEngine::ChartScene *scene, QString series, int sample); // on a point
    void acted(QString action);         // with the stretch that is linked. Whoever hears it may delete this
    void reached(QRectF where);         // by the keyboard, which may not be where it can be seen

private:
    ChartScene *under(QPointF at) const;
    void link(const ChartScene *from);
    void share();
    void act(ChartScene *scene);
    void place();
    void line();
    void run(double from, double to);
    void stopRun();
    std::optional<bool> keyRow(int key, bool shift);
    bool keyOn(int by);
    void enter(ChartScene *scene);
    bool sideways_ = false, lanes_ = false, picking_ = false;
    int rows_ = 1;
    QRectF area_;
    std::optional<Range> run_, runWas_; // what is selected of all the rows, and was when the mouse was pressed
    double runStart_ = 0;
    QVector<double> needs() const;
    QVector<double> needs_;             // as they were when each was given its place
    void drop(bool undo);               // what the mouse is doing with the button down
    QVector<ChartScene::Action> actions_;
    void tell(int what) { if (what != ChartScene::Nothing) emit changed(what); }

    std::vector<std::unique_ptr<ChartScene>> scenes_;
    ChartScene *over_ = nullptr, *pressed_ = nullptr, *keyed_ = nullptr;
    bool animated_ = true;
    double grain_ = 1;
    ChartScene::Linked linked_, outside_; // what is linked in here, as it was last said, and by others
    const ChartScene *from_ = nullptr, *chosen_ = nullptr; // the last that the mouse did something to, and in which something else was selected
    QTimer hold_;
};

}
#endif
