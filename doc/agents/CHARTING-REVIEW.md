# Review of the charting change (#4984), 26 December 2026

What the reviews of `dafab4c21..29ce941fb` found (207 files), what was done about each, and what nobody has read yet.
The change is not finished while anything here is **Open**. When one is done, put the commit next to it. Do not delete it.
Every item is to be resolved, and M8 waits until they are (decided by Mark, 26 December 2026).

Eight reviews, all by reading: four for values that are worked out again when they are cached or there already (formulas, tiles, engine, converted
charts), one of the architecture, one of the tests, and two for code that the code base or a linked library already has.

**Status:** *Fixed* is done and has to be committed with its tests. *Open* is to be done. *With LTM* is part of the rest of M8. *Leave* has its reason.

## 1. Values

| | Finding | Status |
|---|---|---|
| V1 | The rules to combine a metric for many activities were in six places, which disagreed: lowest value, standard deviation, mean square root, missing values | Fixed: `Trend`, `RideCache::aggregate()` |
| V2 | The Bests tile had the form from only the activities that are shown | Fixed |
| V3 | `best()` and `tiz()` for a compared interval were those of the whole activity | Fixed |
| V4 | `bests()`, and `meanmax()` and `dist()` for dates, ignored `activities()` | Fixed |
| V5 | A compared date range kept the bests of whatever was filtered when it was first asked for | Fixed |
| V6 | `zones()` read its numbers from text of six digits | Fixed |
| V7 | Weeks were marked on Mondays, whatever day they start on | Fixed |
| V8 | When comparing, the KPI, Metric and Bests tiles leave out the filter of the page | Open |
| V9 | Whether a function follows the filter of the page depends on which it is, in a chart saved without `pagefilter`: `trend()`, `breakdown()` and `activity {}` always do, `pmc()`, `metrics()`, `bests()` and `dist()` don't | Open |
| V10 | `dist(WBAL, values)` takes W' from the zones, and not the one set for the activity. The old chart did too | Open |
| V11 | `store()` and `fetch()` are kept by name only, so what is compared may read each other's. Suspected | Open: check, then fix |
| V12 | Zones for dates take the number of zones and the sport from the end of the range. The old tile used those of each activity | Open |
| V13 | Zones without zeros, for an activity, takes a count of samples from a stored metric, so an edited activity can be out | Open |
| V14 | A measure is in the units of the user in LTM, and metric in `measures()` | With LTM: the converter has to convert |
| V15 | `RideMetric::aggregateWith()` is overridden by some metrics, and nothing calls it | Open: use it or remove it, in an issue of its own |
| V16 | `UserChart::groupBy()` has rules of its own | #4998 |

| V17 | The PMC of an expression, and not of a plain metric, keeps a pointer to the expression in the program that asked for it. That program is deleted when the chart is drawn again, so a later refresh of the PMC may read what is gone, and crash. Suspected, and older than this change (`Athlete::getPMCFor(Leaf*)`, `PMCData`) | Open: the PMC should have an expression of its own |
| V18 | `performances()` and `tests()` read the list of the estimator while its thread may replace it | Fixed |
| V19 | The converted charts were never compared with the originals by their arithmetic, only by where their values come from | Open: being reviewed, see 6 |
| V20 | Metrics by time of day, those with a weight that is not a whole number, and zeros of metrics that count them in a line, differ from LTM. On purpose, see 11.4 of the plan | Leave: LTM is wrong for the first two |

## 2. Speed

| | Finding | Status |
|---|---|---|
| S1 | The bests and distributions of a range were not taken from `cpxCache` by any new chart for dates. This change caused it | Fixed |
| S2 | `bests()` opened the file of every activity, twice for each curve | Fixed |
| S3 | The PMC of a filter was made again for each curve each time, and that of a metric was kept twice | Fixed |
| S4 | The bests of a compared interval were worked out twice | Fixed |
| S5 | The filter of a page was evaluated on each call of `trend()` and `breakdown()` | Fixed for charts that follow the page. Open for older ones, see V9 |
| S6 | The x values were copied for each plot of a stacked chart, and sent to the GPU again when one y changed | Fixed |
| S7 | A program is parsed again for each curve and each of what is compared, each time a chart is drawn. `FormulaParameters::in()` as well | Open |
| S8 | `ChartPage` draws every tile again while one of them moves | Open |
| S9 | Samples are copied to columns each time a chart is drawn, and compared with the last ones. 4.3 does not list it | Open: time it with a long history, then avoid it or list it |
| S10 | For each frame: the statistics of a selection, the labels above bars. For each move of the mouse: all the points of a scatter | Open: time it |
| S11 | HrPw smooths the same samples for each of its curves | Open |
| S12 | `zones()` goes through all activities for each zone | Open |
| S13 | Formula curves take about three times what LTM does, 2 us for each activity | Open: measure again after S7 |

| S14 | The points of a dashed line are measured from the first sample each time that it is drawn | Open: time it, with S10 |
| S15 | `ComparePane::clear()` never deletes the activity made for an interval, and now its bests are left with it | Open |

## 3. Written again, or more than once

| | Finding | Status |
|---|---|---|
| D1 | Two linear fits | Fixed: `gsl_fit_linear()` |
| D2 | Week, month and year of a date; the names of metrics in formulas; what is filtered now; the pixels of an R image; an easing curve; finding a series | Fixed: `Periods`, `DataFilter::formulaNames()`, `DataFilter::filtersOf()`, `QImage`, `QEasingCurve`, `ChartSpec::find()` |
| D3 | `ChartSubject`, `TileSubject` and `UserChart::Subject` are all what is compared, and are made again for each tile. Some of their fields are never read | Open |
| D4 | Placing series by name, and the colours of a pie, are each written twice in `UserChart.cpp` | Open, with D3 |
| D5 | `ChartView` and `ChartPage` both have the loop that draws frames and the fallback to QPainter. Only the page asks everywhere whether to animate | Open |
| D6 | Waiting until a chart is seen is in `ChartHost`, `UserChart` and `ChartSpace` | Open |
| D7 | Four lists of the periods, matched by position | Open |
| D8 | `performances()` goes through the tests as `tests()` does | Open |
| D9 | `DataPicker` next to `MetricSelect`, which other tiles still use | Open |
| D10 | `BubbleViz` draws its own scatter | Open: needs symbols sized by a value in the engine |
| D11 | Whether a metric is a time is told by its unit, next to `RideMetric::isTime()` | Open: compare the two for every metric first |
| D12 | Small: `ChartKindPicker` and `FlowLayout`, `acos(0-1)` and `const(pi)`, `barred()` twice, dashes in two shaders | Open |
| D13 | `number()` in the engine and `Utils::removeDP()` | Leave: they differ for -0, and the engine is built on its own for its tests |
| D14 | Moving averages by `cumsum()` and `smooth()` | Leave, or make `Utils::smooth_sma()` quicker: it averages the whole window for each point |
| D16 | `trend()` with values, dates and a rule, next to `aggregate()` with `week()` and `month()` | Leave: `aggregate()` has no empty periods, weights or first day of the week |
| D17 | Building the small charts of the two Train wizards | Leave: there are two, and they have little in common |
| D18 | Undo on an Overview is a list of layouts, and not `QUndoStack` | Leave: a layout is small, and it is less code |
| D15 | Ticks, thinning and hovering that qwt has | Leave: qwt goes at the end |

## 4. How it fits together

| | Finding | Status |
|---|---|---|
| A1 | `Core/DataFilter.cpp` reads the page of a chart, which is GUI. What a chart is limited to should be worked out once, by its host | Open, with V8 and V9 |
| A2 | A User Chart on an Overview is a widget that is never shown, with its settings and a canvas. Names, units and axes are worked out in the settings widget | Open |
| A3 | A kind of chart is in five functions of `ChartKinds.cpp`, and its programs are text in the code. We ship other charts as files | Open |
| A4 | Converting an old Scatter of pedal force depends on text that has to be the same in `RetiredCharts.h` and `ChartKinds.cpp` | Open, with A3 |
| A5 | What a series is called is also what identifies it, against 4.2 | Open |
| A6 | `ChartHost::compares()` is a list of window types, next to `GcWindow::isCompare()` | Open |
| A7 | `Periods` keeps a setting and writes it. It is the third first day of the week, after the Calendar's and that of a season | Open |
| A8 | `RetiredCharts.h` has all its code in a header, and converts once for each property that is read | Open |
| A9 | `ChartHost::theme()` belongs with the colours. The Train wizards include `ChartHost.h` for it | Open |
| A10 | An axis can't be told how to write its values, as 4.2 asks, so pace and local formats can't be shown | Open |
| A11 | The dialog that adds a chart knows about User Charts | Open |
| A12 | `ARCHITECTURE.md` still says that saving properties is written four times | Open |
| A13 | There are fixes in the PR that are not about charts | Mark: they are commits of their own. Leave, or move to PRs of their own |

## 5. Tests

| | Finding | Status |
|---|---|---|
| T1 | The filter in the LTM checks was one that every activity passed. It hid V4 | Fixed |
| T2 | A type of curve passed when one of its curves did, whichever way it was filtered | Fixed: counted apart. How many there must be is Open |
| T3 | Times were of a chart that had been drawn already, and of half a year | Fixed: `^history$`, for an athlete with thousands of activities |
| T4 | No range started in the middle of a week | Fixed. One over New Year is Open |
| T5 | `ltmProgram()` is only in the test | With LTM: the test has to use the converter |
| T6 | The filter of the sidebar is set by the test, and not through a chart | Open |
| T7 | Nothing checks `trend()` with a filter on the page | Open |
| T8 | ChartTest has one activity a day, all rides at 09:00, one year, no plan, no seasons, metric units and a sample each second | Open: a second athlete, as the first is what all else is compared with |
| T9 | `--only '^ltm$'` without `--part` passes and checks nothing. Nothing runs all of them | Open |
| T10 | A quarter of the zone checks compare zeros, and the check of distributions allows a difference that counts never reach | Open |
| T11 | `was.json` can't be made again, has nothing for Force/Velocity or Scatter, and only warns when something is missing | Open |
| T12 | Compared bars and pies are checked as sorted values, so one in the wrong place passes | Open |
| T13 | Slope, r² and standard error are only checked for a few cases | Open |
| T14 | Limits on times are far looser than the times in 11.4 | Open |
| T15 | `Periods`, `Trend` and `DateSetting` have no unit test | Open |
| T16 | Helpers are copied between the headers of the baseline tests | Open |
| T18 | The time of selecting a ride on an Overview leaves out tiles that are not in view, which work nothing out until they are, so old and new are not alike | Open |
| T19 | The check that nothing is copied starts after a chart is made, so it can't see S9 | Open, with S9 |
| T20 | A check that has nothing to compare is not counted as a failure | Open, with T2 |
| T17 | The prototype of the layout copies code that is gone, for a choice that is made | Open: delete it |

## 6. What nobody has read

The first eight reviews did not cover everything, and none was a general search for bugs or compared arithmetic with the old charts. These are being
reviewed for both, and what is found is added above. Open:

- `Gui/ChartSpace.cpp` from line 780: dragging, resizing and dropping tiles
- `Gui/ChartPage.cpp`, 284 to 600: drawing, hovering and the mouse. The structure of `frame()` was read
- `Gui/TileGrid.cpp`, apart from what it is for
- `Charts/OverviewItems.cpp`, 4189 to 4520, and how the tiles draw
- `Charts/UserChart.cpp`, 2100 to 2630: the dialogs, and most of the settings
- `ChartEngine`: layout, legend, bars, `PainterRenderer`, `RhiRenderer` apart from its caches, and the shaders were only searched for what exists already
- `R/RGraphicsDevice.cpp`, `RCanvas` and the Python bindings: the same
- The arithmetic in the programs of `ChartKinds.cpp`
- Most of the test code by body, about 5,000 lines, and the prototype of the layout
- What was changed on 26 December because of this review
