// SPDX-License-Identifier: GPL-2.0-or-later
//
// The chart engine, apart from GoldenCheetah.
//
//    chart-engine <activities>                 a window to try it in. --no-gpu draws with QPainter
//    chart-engine <activities> --test [name]   checks what it draws and how it answers the mouse. Nothing appears on screen
//    chart-engine <activities> --times         how long it takes, off screen
//    chart-engine <activities> --screen [part]  what needs a real screen: frame rates, web views, video, moving between windows.
//                                              Windows open and close for about half a minute.
//                                              A part is chart, page or many. Memory is only right for many on its own
//    chart-engine <activities> --images <dir>  a picture of each chart, by the GPU and by QPainter
//
// <activities> is the activities folder of the ChartTest athlete, which
// util/make_charttest_athlete.py makes.

#include "specs.h"
#include "offscreen.h"
#include "tests.h"
#include "times.h"
#include "window.h"

int main(int argc, char **argv)
{
    QStringList args;
    for (int i = 1; i < argc; i++) args << QString::fromLocal8Bit(argv[i]);
    // no windows, but still Metal: an off screen frame does not need a screen
    const bool quiet = args.contains("--test") || args.contains("--times") || args.contains("--images");
    if (quiet) qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    if (args.isEmpty() || args[0].startsWith("--")) { fprintf(stderr, "say where ChartTest's activities are\n"); return 2; }

    Rides rides { readRide(args[0] + "/2026_12_20_09_00_00.json"), readRide(args[0] + "/2026_12_21_09_00_00.json") };
    const int at = int(args.indexOf("--test"));
    if (at > 0) return runTests(rides, args.value(at + 1));
    if (args.contains("--times")) return runTimes(rides);
    if (args.contains("--images")) return saveImages(rides, args.value(args.indexOf("--images") + 1));
    if (args.contains("--screen")) return runScreen(rides, args.value(args.indexOf("--screen") + 1));
    Window w(rides, args.contains("--no-gpu") ? ChartView::Painter : ChartView::Gpu);
    w.resize(1400, 850);
    w.show();
    return app.exec();
}
