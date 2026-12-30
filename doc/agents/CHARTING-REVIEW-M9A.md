# Review of M9a, Interaction

30 December 2026. Three reviewers who did not write the code read what M9a changed: the engine, the charts with their host and tests, and shared components only. Tracked by issue #4984. The procedure is in `CHARTING.md` 11.2.

**Status:** *Open* is found and not changed yet. "Looked up" means that the code did what the finding says. It had not been made to happen then, except S1.

Mark asked for all of them to be fixed. A status names the check that covers it: `testEdges()` is in `unittests/Charts/engine/tests.h`, and `linked.h` in `unittests/Charts/baseline`. The checks were run with fixes taken out one at a time, and those that did not fail then were changed until they did.

## Behavior

| Key | Finding | Where | Looked up | Status |
|---|---|---|---|---|
| B1 | A row at its least height (170) has no room for the bar, as a bar needs 140 left under it, so *Keep as interval* is only on the K key. Most lanes are lower still. The checks use rows of 250 | `ChartScene::layout()`, `leastRow` in `ChartWidget.cpp` | Yes, by arithmetic | Fixed. A row has room for its bar and strip on top of what a plot needs (`ChartScene::needs()`), and a lane that is low gives the bar a lower limit. `testEdges()` |
| B2 | With the first lane hidden no lane has the bar, and with the last hidden none has the strip | `ChartGroup::arrange()` | Yes | Fixed. The first and last lane *that are shown* have them (`arrange()`). `testEdges()` |
| B3 | When the curve in front changes while the pointer is on an axis, the time above a value is worked out from the new curve on the old one's axis | `setFront()`, `setHidden()`, `beyond()` | Yes | Fixed. The pointer is let off an axis that is no longer the one seen (`settleAlong()`). `testEdges()` |
| B4 | A trend from `annotate(lr)` is another regression in each row, with its text in each | `ChartScene::setSpec()`, `inRows()` | Yes | Fixed. It is worked out from all samples, and written in the first row (`ChartSpec::row`). `linked.h`, against the slope of the whole ride |
| B5 | Rows ignore a time axis whose range the user fixed | `GenericChart::inRows()` | Yes | Fixed. Rows go from and to what the axis is fixed at. `linked.h` |
| B6 | Lanes go out of line when the window is resized or the theme changes | `ChartGroup::share(area)`, `setTheme()` | Yes | Fixed. They are put in line again when the size or the theme changes. `testEdges()` |
| B7 | Hiding the lane that was dragged in drops the stretch for linked charts, though it is still selected in the others | `ChartGroup::share()` | Yes | Fixed. The selection is taken from a lane that is seen. `testEdges()` |
| B8 | In a chart with no room for every name, a curve that is hidden loses its name, and can't be brought back by itself | `placeNames()` | Yes | Fixed. Hidden names no longer go last, and there is always room for one. `testEdges()` |
| B9 | In rows, Shift and an arrow after Esc go on from the old start | `ChartGroup::keyRow()`, `stopRun()` | Yes | Fixed. Esc ends the stretch being picked. `testEdges()` |
| B10 | Esc does nothing while the mouse button is down | `ChartGroup::key()` | Yes | Fixed. Esc puts back what was selected before the drag (`drop(true)`). `testEdges()` |
| B11 | A selection can be dragged out of the chart, and is then hard to clear. Older than M9a, but a click used to clear it | `ChartScene::move()` | Yes | Fixed. It stops at the ends of what there is. `testEdges()` |
| B12 | On a scatter, left and right stop at two points in the same place | `ChartScene::key()`, `hover()` | In part | Fixed. The arrows go from point to point, not from place to place. `testEdges()` |
| B13 | Up and down don't get past a curve whose y axis is not shown | `nextFront()`, `inFront()` | In part | Fixed. A series with no y axis to show is passed over. `testEdges()` |
| B14 | Charts that watch for a selected interval are not told when one is kept. AllPlot has the same gap | `ChartHost::keep()` | Yes | Fixed. Others are told, and a User Chart that is told twice of the same intervals is worked out once. `linked.h`. AllPlot is left as it is, as its drag changes in M10 |
| B15 | What a formula gets for a selected stretch can be from before the activity was edited | `UserChart::refresh()` | Yes, `selection` is not cleared | Fixed. It is cleared at each refresh. `linked.h` |
| B16 | Each step of a drag may work out every metric, when a formula asks for one. Not timed | `DataFilter.cpp`, `IntervalItem::refresh()` | Yes | Fixed. A stretch works out a metric when it is asked for (`IntervalItem::stretchMetric()`). On the ride of the checks, one metric takes 0.01 ms, and all of them 4.7. `linked.h` |
| B17 | A drag that is interrupted goes on with no button down. Older than M9a | `ChartGroup::forget()` | Yes | Fixed. An interrupted drag ends with what it had (`drop(false)`). `testEdges()` |
| B18 | Enter does nothing in rows while something is selected | `ChartScene::key()` | Yes | Fixed. Enter pins where there is no zoom. `testEdges()` |
| B19 | Names along the top are not cut short, so their value may not be seen | `layoutNames()` | Yes | Fixed. The name is cut short and the value is not. `testEdges()` |

## Shared components

| Key | Finding | Where | Status |
|---|---|---|---|
| S1 | 9 strings can't be translated: `lupdate` files them under `ChartEngine::ChartScene`, and a `tr` of our own looks under `ChartScene`. Qt has `Q_DECLARE_TR_FUNCTIONS`. Tried with `lupdate` | `sentence()`, `beyond()` | Done, with `Q_DECLARE_TR_FUNCTIONS` |
| S2 | A round width for bins, which `niceStep()` gives | `spread()` | Done, `niceStep()` |
| S3 | A name that nobody has, which `Utils::nameApart()` gives | `ChartHost::keep()` | Done, `Utils::nameApart()`. `linked.h` has the case where "Interval 1" is taken |
| S4 | A frame of four lines, which `Shape::Card` draws | `drawFocus()` in `ChartView.cpp` | Done, one `Shape::Card` with a ring |
| S5 | `follow()` works out again what `pointerX()` and `xAt()` give | `ChartScene.cpp` | Done |
| S6 | Blocks that are nearly the same: the index of the chart with the keys, leaving the one before, the part of a range, a value on a box, the dot on a sample, the height of an x axis, the size of an eye, "not the last lane", `stats()`, the texts of `beyond()`, and the keys in `ChartPage` | `ChartScene.cpp`, `ChartGroup.cpp`, `ChartPage.cpp` | Done, each in one place. All 283 charts were recorded before and after S1 to S7, and none differs |
| S7 | Added and never used: `Spread::made`, and the default of `lane` in `setEdges()` | `ChartScene.h` | Done, both are gone |
| S8 | Left or right for a y axis has no effect now, and nothing says so where Python passes it | `GenericChart::configureAxis()` | Done, a comment says so. `AllPlotWindow` still gives room for axes on the right in the widths of its stack, which M10 removes with it |

## Tests

| Key | Finding | Status |
|---|---|---|
| T1 | The engine's checks of rows use `rowsOf()`, a second version of `inRows()`, so they pass whatever `inRows()` does to bands and markers | Done. Rows are also checked through `UserChart`, with a line at a time, bands, a trend and a fixed axis. `linked.h` |
| T2 | Nothing checks a ride that does not start at 0 or has a long stop, lanes along distance, `rows` out of range in the JSON, or the name when "Interval 1" is taken | Done. `linked.h` |
| T3 | The check of time at a value fails on histograms, which have none on purpose. It is the check that is wrong | Done, histograms are left out |
| T4 | Lambdas that are the same in several checks | Done, `writes()` and `laneOf()` in `engine/tests.h` |

**Not read:** the renderers in `src/ChartEngine/rhi`, `Canvas` and `PainterRenderer`, and right-to-left text.

## The review of the fixes

30 December 2026. A reviewer who did not write them read the fixes, and found one fault that B16 brought, and three rows that were fixed only in part. Each check was run without its fix, and fails.

| Key | Finding | Status |
|---|---|---|
| N1 | A user metric of a selected stretch was that of the whole activity or nothing, as it uses other metrics and does not say which. From B16 | Fixed. All are worked out when one is asked for. `linked.h` |
| N2 | A drag that is interrupted ends on pages (B17), but not in the window of a chart | Fixed. It ends when the chart is hidden, or the mouse moves with no button down. `testWidget()` |
| N3 | A hidden curve could still lose its name (B8), when there was room for one, or two were hidden | Fixed. The one in front has its name first, as decided (`CHARTING.md`, 7.5), then those that are hidden. Shift and H brings back all of them, whether or not there is room for their names. `testEdges()` |
| N4 | The last of the rows goes on to its end, past the end that the axis is fixed at (B5) | Left. Rows are of equal time, and the last would have another scale. For Mark to confirm |
| N5 | With a fixed axis, the trend in rows was of all samples, and in the chart without rows of those on the axis | Fixed, `ChartSpec::rowsFrom` and `rowsTo`. `linked.h` |
| N6 | A drag in a low lane made the first lane's plot smaller while the button was down | Fixed. `testEdges()` |
| N7 | What is said with values was split for each layout, and not once for each chart | Fixed. Not timed |
| N8 | After a resize a hidden lane could have the wrong height until the mouse moved | Fixed. `testEdges()` |

The same reviewer then read the fixes of N1 to N8, and found that a first fix of N3 put hidden names before the one in front, against what was decided, that it took a subject for hidden when only its first series was, and that a page did not end a drag when the mouse moved with no button down. All three are fixed.
