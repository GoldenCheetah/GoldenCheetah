// SPDX-License-Identifier: GPL-2.0-or-later
//
// A prototype of the Overview, to choose how tiles are placed and how they look.
// What is in the tiles is made up. Nothing is saved.
//
//    overview-prototype [layout.gchart]     a window to try it in. --no-gpu draws with QPainter
//    overview-prototype --test              checks how tiles are placed. Nothing appears on screen
//    overview-prototype --measure           how much else moves when a tile is dragged
//    overview-prototype --images <dir>      pictures of it
//
// "As now" is copied from src/Gui/ChartSpace.cpp. See M6a in doc/agents/CHARTING.md.

#include "checks.h"

#include <QtWidgets>

class Window : public QMainWindow
{
public:
    Window(bool gpu, const Arrangement &own) : own(own), page(new Page(gpu))
    {
        setWindowTitle("Overview prototype");
        setCentralWidget(page);
        page->say = [this](const QString &s) { statusBar()->showMessage(s); };
        page->menu = [this](QPoint at, int tile) {
            QMenu menu;
            menu.addAction("Fill the page", [=, this]() { page->fill(tile); });
            menu.addAction("(Settings would be here)")->setEnabled(false);
            menu.exec(at);
        };

        QToolBar *bar = addToolBar("Layout");
        bar->setMovable(false);
        auto pick = [&](const QString &label, const QStringList &names, const QString &tip, std::function<void(int)> chosen) {
            bar->addWidget(new QLabel("  " + label + " "));
            QComboBox *box = new QComboBox;
            box->addItems(names);
            box->setToolTip(tip);
            box->setFocusPolicy(Qt::NoFocus);
            connect(box, &QComboBox::activated, this, chosen);
            bar->addWidget(box);
            return box;
        };
        pick("Tiles", { "As now", "Stay where they are put", "Close up" },
             "As now: packed upwards, and empty columns go.\nStay where they are put: there may be gaps. What is in the way goes down.\nClose up: the same, but then tiles go up to fill gaps.",
             [this](int i) { page->setPlace(Place(i)); })->setCurrentIndex(1);
        pick("Others move", { "During the drag", "When you pause", "When you let go" }, "When tiles that are in the way move", [this](int i) { page->cancel(); page->when = When(i); })->setCurrentIndex(1);
        page->when = When::Pause;
        pick("Look", { "New", "New, dark", "As now", "As now, dark" }, "Only the frame, buttons and movement", [this](int i) { page->setLook(i < 2); page->setColors(i % 2 ? Colors::dark() : Colors::light()); });
        pick("Compare", { "Off", "2 rides", "5 rides" }, "", [this](int i) { page->setSubjects(i == 0 ? 1 : i == 1 ? 2 : 5); });
        QCheckBox *grow = new QCheckBox("Tiles grow to fit");
        grow->setToolTip("While comparing, a tile that is too small for everyone gets taller, and those below move down");
        grow->setFocusPolicy(Qt::NoFocus);
        connect(grow, &QCheckBox::toggled, this, [this](bool on) { page->setGrow(on); });
        bar->addWidget(grow);

        QToolBar *acts = addToolBar("Do");
        acts->setMovable(false);
        QStringList layouts { "Activities", "Trends" };
        if (!own.tiles.isEmpty()) layouts << "Yours";
        QComboBox *which = new QComboBox;
        which->addItems(layouts);
        which->setFocusPolicy(Qt::NoFocus);
        connect(which, &QComboBox::activated, this, [this](int i) { layout = i; reset(); });
        acts->addWidget(which);
        acts->addAction("Change activity", this, [this]() { page->changeActivity(); })->setShortcut(QKeySequence("N"));
        acts->addAction("Tidy", this, [this]() { page->tidy(); })->setToolTip("Closes the gaps, once");
        acts->addAction("Undo", this, [this]() { page->undo(); })->setShortcut(QKeySequence::Undo);
        acts->addAction("Start again", this, [this]() { reset(); });
        QAction *esc = new QAction(this);
        esc->setShortcut(QKeySequence(Qt::Key_Escape));
        connect(esc, &QAction::triggered, this, [this]() { page->cancel(); });
        addAction(esc);

        if (!own.tiles.isEmpty()) { layout = 2; which->setCurrentIndex(2); }
        reset();
        statusBar()->showMessage("Drag a tile, or its right or bottom edge, or its corner. Drag between columns to change their widths. Double click a title to fill the page.");
    }

    // everything there is to choose, with a frame drawn after each
    void check()
    {
        auto drawn = [this](const QString &what) { QCoreApplication::processEvents(); page->settle(); ::check(!page->frame().base.empty(), "window: " + what); };
        drawn("it opens");
        for (QComboBox *box : findChildren<QComboBox*>()) for (int i = box->count() - 1; i >= -1; i--) {
            const int at = i < 0 ? 0 : i; // and the first once more
            box->setCurrentIndex(at);
            emit box->activated(at);
            drawn(box->itemText(at));
        }
        for (int subjects : { 2, 5, 1 }) for (Place p : { Place::Now, Place::Stay, Place::CloseUp }) {
            page->setPlace(p);
            page->setSubjects(subjects);
            for (QCheckBox *box : findChildren<QCheckBox*>()) { box->toggle(); drawn(QString("%1 compared, grown, %2").arg(subjects).arg(gl_places[int(p)])); box->toggle(); }
        }
        for (QToolBar *bar : findChildren<QToolBar*>()) for (QAction *a : bar->actions()) if (!a->text().isEmpty()) { a->trigger(); drawn(a->text()); }
    }

private:
    void reset() { page->setArrangement(layout == 0 ? activities() : layout == 1 ? trends() : own); }

    Arrangement own;
    int layout = 0;
    Page *page;
};

int main(int argc, char **argv)
{
    QStringList args;
    for (int i = 1; i < argc; i++) args << QString::fromLocal8Bit(argv[i]);
    const bool quiet = args.contains("--test") || args.contains("--measure") || args.contains("--images");
    if (quiet) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    if (args.contains("--test")) {
        runChecks();
        Window w(false, trends());
        w.resize(1530, 930);
        w.show();
        w.check();
        printf("%d of %d checks failed\n", gl_failed, gl_checked);
        return gl_failed ? 1 : 0;
    }
    if (args.contains("--measure")) return runMeasure();
    if (args.contains("--images")) return saveImages(args.value(args.indexOf("--images") + 1, "."));

    Arrangement own;
    for (const QString &a : args) if (!a.startsWith("--")) {
        own = readLayout(a);
        if (own.tiles.isEmpty()) { fprintf(stderr, "no Overview in %s\n", qPrintable(a)); return 2; }
    }
    Window w(!args.contains("--no-gpu"), own);
    w.resize(1530, 930);
    w.show();
    return app.exec();
}
