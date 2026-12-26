# Review of the charting change (#4984), 26 December 2026

What the reviews of `dafab4c21..29ce941fb` found (207 files), what was done about each, and what nobody has read yet.
The change is not finished while anything here is **Open**. Do not delete anything. An item is only closed when section 7 says what was
done, in which commit, and which check covers it, or that none does (asked for by Mark, 26 December 2026).
Every item is to be resolved, and M8 waits until they are (decided by Mark, 26 December 2026).

Eight reviews, all by reading: four for values that are worked out again when they are cached or there already (formulas, tiles, engine, converted
charts), one of the architecture, one of the tests, and two for code that the code base or a linked library already has.

**Status:** *Fixed* is done and committed, and section 7 says how. *Open* is to be done. *With LTM* is part of the rest of M8. *Leave* has its reason.

## 1. Values

| | Finding | Status |
|---|---|---|
| V1 | The rules to combine a metric for many activities were in six places, which disagreed: lowest value, standard deviation, mean square root, missing values | Fixed. Its check compares the rule with itself, see T21 |
| V2 | The Bests tile had the form from only the activities that are shown | Fixed |
| V3 | `best()` and `tiz()` for a compared interval were those of the whole activity | Fixed |
| V4 | `bests()`, and `meanmax()` and `dist()` for dates, ignored `activities()` | Fixed |
| V5 | A compared date range kept the bests of whatever was filtered when it was first asked for | Fixed |
| V6 | `zones()` read its numbers from text of six digits | Fixed |
| V7 | Weeks were marked on Mondays, whatever day they start on | Fixed |
| V8 | When comparing, the KPI, Metric and Bests tiles leave out the filter of the page | Fixed |
| V9 | Whether a function follows the filter of the page depends on which it is, in a chart saved without `pagefilter`: `trend()`, `breakdown()` and `activity {}` always do, `pmc()`, `metrics()`, `bests()` and `dist()` don't | Fixed |
| V10 | `dist(WBAL, values)` takes W' from the zones, and not the one set for the activity. The old chart did too | Fixed |
| V11 | `store()` and `fetch()` are kept by name only, so what is compared may read each other's. Suspected | Not a bug |
| V12 | Zones for dates take the number of zones and the sport from the end of the range. The old tile used those of each activity | Fixed |
| V13 | Zones without zeros, for an activity, takes a count of samples from a stored metric, so an edited activity can be out | Fixed |
| V14 | A measure is in the units of the user in LTM, and metric in `measures()` | With LTM: the converter has to convert |
| V15 | `RideMetric::aggregateWith()` is overridden by some metrics, and nothing calls it | Open: use it or remove it, in an issue of its own |
| V16 | `UserChart::groupBy()` has rules of its own | #4998 |

| V17 | The PMC of an expression, and not of a plain metric, keeps a pointer to the expression in the program that asked for it. That program is deleted when the chart is drawn again, so a later refresh of the PMC may read what is gone, and crash. Suspected, and older than this change (`Athlete::getPMCFor(Leaf*)`, `PMCData`) | Fixed |
| V18 | `performances()` and `tests()` read the list of the estimator while its thread may replace it | Fixed |
| V19 | The converted charts were never compared with the originals by their arithmetic, only by where their values come from | Done, by reading. It found V49 to V62 |
| V20 | Metrics by time of day, those with a weight that is not a whole number, and zeros of metrics that count them in a line, differ from LTM. On purpose, see 11.4 of the plan | Leave: LTM is wrong for the first two |
| V21 | `pmc()` in a KPI or a Table left out what the tile did, once it followed `activities()` (`a3f172a84`). On master it is of all training. Found while fixing V8 | Fixed |
| V22 | `metrics()`, `bests()` and others in a KPI or a Table took no notice of the filter of the tile or its page, while `activities()` and `aggmetrics()` in the same formula did. Older than this change. Found while fixing V8 | Fixed |
| V23 | The PMC of `(a+b)*2` was that of `a+b*2` when both were asked for, as brackets were not in the name that it is kept by. Older than this change. Found while fixing V17 | Fixed |
| V24 | `Athlete::cpxCache` is changed by the threads that refresh metrics while a chart may be reading it, which can crash. Older than this change, but charts for dates now use it far more | Fixed |
| V25 | A best may be read, then replaced by a refresh, and then the old one kept | Fixed |
| V26 | When an activity is moved to another date, ranges with the old date keep its bests, and `Athlete::bests` those of the old file | Fixed |
| V27 | Values from -256 to -255 count as missing, not only -255 | Fixed |
| V28 | `trend()` of values and days, with a range that has no end, makes as many periods as the days ask for, however wrong they are | Fixed |
| V29 | `RideCache::aggregate()` doesn't check that there is a metric. `zones()` could ask for an eleventh zone | Fixed |
| V30 | Not all of the numbers that change in summaries and charts were listed in 11.4 of the plan | Fixed: they are listed |
| V31 | The standard deviation of many activities is divided by n, where n-1 would be exact | Leave: LTM does the same, and it is one part in the number of samples |
| V32 | `FormulaParameters::in()` and `DataFilter` share a parser that has no lock, and `activities()` in a metric of the user's parses in a thread. Older than this change | Fixed |
| V33 | Bars less than two pixels wide are not drawn on the GPU, and under three are faint: one series by day for a year, or three by week for two years. An export has them | Fixed |
| V34 | An axis of names stops at the 1000th, so what is after that has none, and bars can't be zoomed | Fixed |
| V35 | An x that is not a number is only seen as missing by symbols. A line to it may be a streak | Fixed |
| V36 | An R or Python script can give a bar chart an axis that is not of names, and then only the first two bars are in view. Older than this change | Fixed |
| V37 | Limits of an axis from a script may be NaN, and then nothing is drawn | Fixed |
| V38 | Zoomed far into a million samples, the GPU places them up to a few pixels out | Leave: a million samples is eleven days at one each second |
| V39 | When the theme changes, the legend and labels of a tile get the plain fonts until it is drawn again | **Wrong**: `GenericChart` is told of the theme before `UserChart`, which then draws the chart again |
| V40 | After an error in an R script, changing the size of the chart draws the part of the plot there was over the message | Fixed |
| V41 | The plot of the workout wizard lost its title | Fixed |
| V42 | Small, in the engine: a layer that ran out of room for text is used half made; the closed hand on a legend; `std::clamp` with its ends the wrong way round while axes move; the width of a scatter's axis after a zoom | Fixed |
| V43 | Three things in the renderers are only right because of what calls them: the lengths of columns, curves in an overlay, and finding a GPU buffer by the address of its column | Open |
| V44 | The tiles of an Overview are not deleted with it, since they are no longer in a `QGraphicsScene`, and stay connected. After a page or perspective is removed, a changed setting or an edited activity reads what is gone, and may crash. This change caused it | Fixed |
| V45 | The animation that moves tiles may be deleted by what its end calls | Fixed |
| V46 | The Metric and Meta tiles, Bests and the bubbles keep a pointer to an activity that may be deleted. A tile is no longer told when there is none selected | Fixed |
| V47 | How far a compared value is from the first is worked out from what is written, so its last digit may be out by one | Leave: it is the difference of the two numbers that are shown, which is what one would check it with |
| V48 | Moving tiles: two without a place in one column; the gap left by one dropped in a new column; buttons of the wrong size after a zoom | Open |
| V49 | HrPw keeps points under 50 W, which the old chart left out, so its line, delay, means and histogram differ. The check has the new rule, and not the old one, so it passes | Fixed |
| V50 | HrPw takes the delay with the best r², also when heart rate falls as power rises, and writes R without its sign. Under two minutes it draws no line, where the old one did | Fixed |
| V51 | HrPw smooths over samples and not seconds, so after a gap it mixes what was before it with what is after. That it also leaves out the start is as it was: the old one had zeros there, which it then left out | Fixed |
| V52 | The type and legend that a chart is converted with are lost when anything on its Layout tab is changed: a Zones tile becomes a pie with a legend | Fixed |
| V53 | A histogram of speed in zones is empty for a ride. The old one ignored the zones unless it was a run or a swim | Fixed |
| V54 | A selected interval with no point to draw adds a point that is not there, to Scatter and PfPv | Fixed |
| V55 | A histogram in zones that had a log axis for when it is not in zones gets it for the zones too | Fixed |
| V56 | With zeros left out, Scatter drops the points of a selected interval when one value is 0. The old one did when both were | Leave: the old one ignored zeros everywhere but there. Listed in 11.4 |
| V57 | Zones in three, over dates, have the zeros even when they are to be left out | Fixed |
| V58 | Scatter has a balance of 100% with zeros left out. The old one didn't | Leave, listed in 11.4: 100% is a value like others, and only 0 is ignored |
| V59 | The average cadence of PfPv is of the values, where the old one cut each to a whole number | Leave: the old one was wrong. Listed in 11.4 |
| V60 | The minutes of a histogram go by the first two samples when they are closer than the recording interval | Fixed |
| V61 | PfPv leaves points over 2500 N out of the quadrants, and uses a CP set for the activity | Leave, listed in 11.4: those points are left out of the chart as they can't be right, and now of the percentages too |
| V62 | Small, older: a removed series leaves its program behind, `UserChartData` keeps the last `f` and never sets its owner | Fixed |

## 2. Speed

| | Finding | Status |
|---|---|---|
| S1 | The bests and distributions of a range were not taken from `cpxCache` by any new chart for dates. This change caused it | Fixed, but not for a range with a planned activity, see S16 |
| S2 | `bests()` opened the file of every activity, twice for each curve | Fixed |
| S3 | The PMC of a filter was made again for each curve each time, and that of a metric was kept twice | Fixed |
| S4 | The bests of a compared interval were worked out twice | Fixed |
| S5 | The filter of a page was evaluated on each call of `trend()` and `breakdown()` | Fixed |
| S6 | The x values were copied for each plot of a stacked chart, and sent to the GPU again when one y changed | Fixed for the plots of one drawing. When one y changes, the x of that series is still sent again, see S20 |
| S7 | A program is parsed again for each curve and each of what is compared, each time a chart is drawn. `FormulaParameters::in()` as well | Leave: measured, 0.03 ms for a program. A chart of five is a sixth of a millisecond. Keeping them would need a program to be put back as it was before each run. `^filter$` has the time |
| S8 | `ChartPage` draws every tile again while one of them moves | Open |
| S9 | Samples are copied to columns each time a chart is drawn, and compared with the last ones. 4.3 does not list it | Open: time it with a long history, then avoid it or list it |
| S10 | For each frame: the statistics of a selection, the labels above bars. For each move of the mouse: all the points of a scatter | Open: time it |
| S11 | HrPw smooths the same samples for each of its curves | Leave: measured, all of the chart takes 3.9 ms for 7,201 samples. `^hrpw$` has the time |
| S12 | `zones()` goes through all activities for each zone | Fixed |
| S13 | Formula curves take about three times what LTM does, 2 us for each activity | Open: measure again after S7 |
| S14 | The points of a dashed line are measured from the first sample each time that it is drawn | Open: time it, with S10 |
| S15 | `ComparePane::clear()` never deletes the activity made for an interval, and now its bests are left with it | Fixed |
| S16 | A range with a planned activity in it, or one with no `.cpx` file, was never kept in `cpxCache`, so each curve worked it out again | Fixed |
| S17 | `Athlete::bests` has no limit to how many durations it keeps | Fixed |
| S18 | The filter of a page is evaluated for all activities each time a chart is drawn, where it was for those in the range | Open: time it |
| S19 | Two sets of the same filters in another order are kept apart in `cpxCache` | Leave: they are made in one order, and it only takes time |
| S20 | When one y of a chart changes, its x is a new column, and is sent to the GPU again | Fixed |
| S21 | The numbers beside a line are measured for every sample in view, each frame, also those that have no room | Fixed |
| S22 | Each four lines that overlap take a texture as large as the chart: about 320 MB for 10 things compared with 7 series each. Never let go | Fixed |
| S23 | A move of the mouse draws all of the symbols and bars again, and not only what is on top | Open, with S10 |
| S24 | The key and size of each text are worked out for each frame | Open, with S8 |
| S25 | The ends of stacked bars, and the slices of a pie, are added up again for each of them | Open |
| S26 | The names of all activities are listed for a filter of the page or a tile, even when there is none | Fixed |
| S27 | Bubbles match every new one with every old one: 9 million pairs for 3,000 activities. Older than this change | Fixed |
| S28 | A tile is worked out two or three times when it is added, and for all dates first when a page is opened | Open |
| S29 | The progress bar and the Bests tile are painted and sent to the GPU whole for each frame that they move | Open |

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
| D11 | Whether a metric is a time is told by its unit, next to `RideMetric::isTime()` | Fixed |
| D12 | Small: `ChartKindPicker` and `FlowLayout`, `acos(0-1)` and `const(pi)`, `barred()` twice, dashes in two shaders | Open: `const(pi)` is used now. The others are not looked at yet |
| D13 | `number()` in the engine and `Utils::removeDP()` | Leave: they differ for -0, and the engine is built on its own for its tests |
| D14 | Moving averages by `cumsum()` and `smooth()` | Leave, or make `Utils::smooth_sma()` quicker: it averages the whole window for each point |
| D16 | `trend()` with values, dates and a rule, next to `aggregate()` with `week()` and `month()` | Leave: `aggregate()` has no empty periods, weights or first day of the week |
| D17 | Building the small charts of the two Train wizards | Leave: there are two, and they have little in common |
| D18 | Undo on an Overview is a list of layouts, and not `QUndoStack` | Leave: a layout is small, and it is less code |
| D19 | The loop over the last 30 days for a sparkline is in the RPE, Metric and Meta tiles. Older than this change | Fixed |
| D20 | Both `ChartHost` and AthleteView connect by name, so AthleteView never takes its connection away. Older than this change | Fixed |
| D15 | Ticks, thinning and hovering that qwt has | Leave: qwt goes at the end |

## 4. How it fits together

| | Finding | Status |
|---|---|---|
| A1 | `Core/DataFilter.cpp` reads the page of a chart, which is GUI. What a chart is limited to should be worked out once, by its host | Fixed |
| A2 | A User Chart on an Overview is a widget that is never shown, with its settings and a canvas. Names, units and axes are worked out in the settings widget | Open |
| A3 | A kind of chart is in five functions of `ChartKinds.cpp`, and its programs are text in the code. We ship other charts as files | Open |
| A4 | Converting an old Scatter of pedal force depends on text that has to be the same in `RetiredCharts.h` and `ChartKinds.cpp` | Open, with A3 |
| A5 | What a series is called is also what identifies it, against 4.2 | Open |
| A6 | `ChartHost::compares()` is a list of window types, next to `GcWindow::isCompare()` | Leave: the list says what a type of chart can do. `isCompare()` says whether LTM, All Plot or CP is comparing now, and goes when they do |
| A7 | `Periods` keeps a setting and writes it. It is the third first day of the week, after the Calendar's and that of a season | Fixed. The Calendar and seasons keep theirs, as each is saved with its own |
| A8 | `RetiredCharts.h` has all its code in a header, and converts once for each property that is read | Open |
| A9 | `ChartHost::theme()` belongs with the colours. The Train wizards include `ChartHost.h` for it | Fixed |
| A10 | An axis can't be told how to write its values, as 4.2 asks, so pace and local formats can't be shown | Open |
| A11 | The dialog that adds a chart knows about User Charts | Open |
| A12 | `ARCHITECTURE.md` still says that saving properties is written four times | Fixed |
| A13 | There are fixes in the PR that are not about charts | Decided by Mark, 26 December 2026: they stay in this PR, each as a commit of its own. They are not squashed with a milestone |
| A14 | Nothing tells the user that the GPU failed, and there is no switch for QPainter, against 6.3 | Open |
| A15 | No keyboard or accessibility in charts, against 7.4 | Open: say when in the plan |
| A16 | The right edge of a tile no longer changes the width of its column, only the divider does. The comment in `ChartSpace.h` says that a tile of the athletes page can't be moved, and it can | Open: say so in the plan, and correct the comment |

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
| T9 | `--only '^ltm$'` without `--part` passes and checks nothing. Nothing runs all of them | Fixed: it is refused. Nothing runs all of them is Open |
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
| T21 | The check of one value for all of the activities compares `aggregate()` with `trend()`, which are the same code. No tile, summary or `zones()` is in it, as its comment says | Open |
| T22 | Checks that can't fail: `pmc()` follows the sidebar only where the chart says so; the bests of a filter are not worked out again, when none were kept; the page can be zoomed; outlives that window; there is a run and a swim | Open |
| T23 | Old and new periods of `trend()` are cut to the shorter, so missing ones at the end pass. The same for zones | Open |
| T24 | Compared tiles are checked as sorted values for all of their types, from the same code, and a tile that is not there compares nothing with nothing. No filter on the page. Goes further than T12 | Open |
| T25 | Most checks of a page are skipped when a tile or a file is not there | Open, with T20 |
| T26 | `agrees()` checks values only when the counts are the same. The checks to the byte and the pixel are skipped for charts with interval averages. That of distributions gives way when the old one has few bins. The time over each in a histogram only looks at a flag | Open |
| T27 | r² and the standard error are never checked on data with noise. Goes further than T13 | Open |
| T28 | Nothing checks that bests and a PMC of a filter are thrown away when an activity changes, or the form of the Bests tile | Fixed for bests and a PMC. The form of the Bests tile is gone, see V2 |
| T29 | The checks of HrPw, Scatter and PfPv work out what is wanted by the new rules, so V49, V56 and V59 could not be seen | Open |
| T17 | The prototype of the layout copies code that is gone, for a choice that is made | Fixed |

## 6. What nobody has read

All four of the further reviews are in. That of the arithmetic compared each program with the chart it replaced, and read all of `UserChart`, `ChartOptions`, `ChartProperties` and
`FormulaParameters`. It did not compare `SmallPlot`, what PfPv did when comparing, and some of what a histogram did. That of the Overview read all of its code, but not how each tile was painted before. It found V44 to V48, S26 to S29, D19, D20, A16, and that V2 was wrong. That of the engine, `GenericChart`, `ChartWidget`, and the changes to R, Python and Train read all of those, but not Qt itself, so what
happens when a GPU is lost or a window moves to another is not known. It found V33 to V43, S20 to S25, A14 and A15. The other was that of the fixes in `29ce941fb..a3f172a84`, the changes to Core, FileIO and Metrics, and the tests. It found V24 to V32, S16 to S19 and
T21 to T28, and V17 again. It read these only by the names of their checks: `settings.h`, `host.h`, `interaction.h`, and parts of `definitions.h`, `parameters.h`, `pfpv.h`, `scatter.h`,
`engine.h`, `tiles.h` and the engine tests.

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

## 7. What was done

In the order that it was done. `^name$` is a part of the baseline tests (`baseline.py --part --only`), and *engine* the tests of the engine.

| | What was done | Commit | Checked by |
|---|---|---|---|
| V1 | `Trend` has the only rules. `RideCache::aggregate()` is the value for many activities, and `getAggregate()` is that as text. `metricFor()` of the Metric tile is gone. Numbers that change are in 11.4 of the plan | `2a32c2b3e` | `^ltm$`: one value for all of the activities is the same wherever it is asked for |
| V2 | The tile asks for the PMC that the athlete keeps, which is of all training | `779ffd306` | No check of its own |
| V2 | A later review found that the form is worked out, but never shown. It is to be removed, and `779ffd306` changed nothing | | |
| V3 | `RideItem::isPart()` says that it was made of an interval, and `best()` and `tiz()` then use the file cache of that | `a3f172a84` | Baseline: `best()` and `tiz()` are of the interval |
| V4 | They pass the filters they are given on to `RideFileCache`, or to each activity | `a3f172a84` | `^ltm$`: is of the activities that `activities()` leaves |
| V5 | `CompareDateRange::rideFileCache()` uses the filter that the range was chosen with | `a3f172a84` | No check of its own |
| V6 | `zones()` takes numbers from `RideCache::aggregate()`, and not from text | `a3f172a84` | `^zones$` |
| V7 | `AxisSpec::weekstart` has the first day of the week, and the ticks go by it | `a3f172a84` | engine: weeks start on day n |
| V18 | `Estimator::allPerformances()` gives a copy, made while the list is locked | `a3f172a84` | None: it is a race |
| S1 | `Athlete::cpxCache` is kept by dates and filter, and the constructor of `RideFileCache` for a range looks there first | `a3f172a84` | `^ltm$`: the bests of a filter are not worked out again; `^history$` |
| S2 | `Athlete::bests` keeps what the file of each activity has, until that activity changes | `a3f172a84` | `^history$`: 111 ms the first time and then 1.4 ms, for 3,002 activities |
| S3 | `Athlete::getPMCFor()` has one for a metric however it is asked for, and keeps the last 20 of a filter | `a3f172a84` | `^history$` |
| S4 | `CompareInterval::rideFileCache()` is that of its activity, which formulas use | `a3f172a84` | No check of its own |
| S6 | Plots that share x share the column, and the GPU keeps it while y changes | `a3f172a84` | No check of its own |
| D1 | `ChartEngine/LinearFit.h` is gone. `ChartScene::measure` and `lr()` use `gsl_fit_linear()` | `a3f172a84` | engine: statistics, what is missing is left out, and no line when every x is the same |
| D2 | Each uses what is named in 3. An image of R is a `QImage` of `Format_RGBA8888` | `a3f172a84` | The parts that use them |
| T1 | The filter is `Distance > 40`, and the test fails if it doesn't change what LTM has | `a3f172a84` | `^ltm$`: a filter of its own changes what LTM has |
| T2 | Each way of filtering is counted for itself | `a3f172a84` | `^ltm$`: there are curves of every type |
| T3 | `^history$` times a chart that has not been drawn, for whichever athlete it is given | `a3f172a84` | `^history$` |
| T4 | One of the ranges starts in the middle of a week | `a3f172a84` | `^ltm$` |
| V17 | `PMCData` has a copy of the expression, made by `Leaf::copy()`, and deletes it. Those of an expression and a filter are now kept by the athlete as those of a metric are, so the program has none | `14a191105` | `^filter$`: is worked out again when its program is gone |
| V23 | `Leaf::toString()` has the brackets, and what is chosen by `[ ]` | `14a191105` | `^filter$`: a PMC of an expression is of that one |
| V8, V22 | `ChartSpace::filters()` says which activities a tile is limited to: those that pass already, then the filters of the page and of the tile. It is used whether or not something is compared, and for all that a formula asks for. The page is asked once for all of its tiles | `c286433b0` | `^zones$`: the filter of a tile is for `metrics()` and `trend()`. Comparing on a page with a filter has no check yet |
| V21 | `pmc()` follows `activities()`, and what a chart says that it is limited to, but not a tile | `c286433b0` | `^zones$`: but not for form, unless the formula asks |
| V9, A1, S5 | `UserChart` works out what it is limited to, and formulas only see that. In a chart saved without `pagefilter`, `activity {}` still follows the page, as it did before this change, and nothing else does. `DataFilter.cpp` no longer includes `Perspective.h` | `c286433b0` | `^filter$`: where only `activity {}` does, as it always did |
| V10 | W' is that which the balance was worked out with, which may be set for the activity | `cd7809d0c` | `^zones$`: none of W' is used at the start |
| V12, S12 | `RideCache::aggregate()` takes many metrics, and goes through the activities once. For dates `zones()` has as many zones as any activity has time in. Those that the end of the range doesn't have are called by their number | `cd7809d0c` | `^zones$`: no time is lost when there are fewer zones at the end |
| V13 | The zeros of power and heart rate are taken from the same file cache that the metric is worked out from, and not counted from samples | `cd7809d0c` | `^zones$`: old and new, of an activity. An edited activity has no check |
| S15 | The activity made for an interval is deleted, with its bests, once the charts have been told | `714367e9f` | No check of its own: the compared pages clear the pane many times |
| V2 | The form is no longer worked out, and `topnentry` has none | `f1a0580f6` | It was never shown |
| V24 | `Athlete::bestsLock` is held wherever `cpxCache` is read, added to or cleared, by `forgetBests()`, which replaces both copies of the loop that did | `2fd6cf480` | `^filter$`: bests are forgotten when an activity changes. The race itself has none |
| V25 | `bestsChanges` counts the changes, and what was read before one is not kept | `2fd6cf480` | None: it is a race |
| V26 | Moving an activity forgets the bests of the old date and file, and of the new | `2fd6cf480` | `^filter$`: bests are forgotten when an activity changes. Moving one has none |
| V27 | The value is compared with -255 as it is, and not cut to a whole number | `2fd6cf480` | No check of its own |
| V28 | Days before 1900 or after the year 2447 are left out | `2fd6cf480` | No check of its own |
| V29 | `getAggregate()` without a metric is 0 | `2fd6cf480` | No check of its own |
| V32 | `DataFilterlock` is held while a program is parsed, until its tree and its errors have been taken | `2fd6cf480` | None: it is a race |
| V33 | The gap is no more than half of the bar, and a bar is never less than a pixel wide | `040736cca` | engine: 400 bars and 3000 bars are all drawn |
| V34 | There is one name for every so many places, all along the axis | `040736cca` | engine: the last name of 3000 bars. Bars still can't be zoomed, as in the old charts |
| V35 | A sample with no x has no y either, and takes the x of the one before it | `a4ffaef97` | No check of its own |
| V36 | The bottom axis of bars is always of names, whatever a script says | `a4ffaef97` | No check of its own |
| V37 | A limit that is not a number is not used | `a4ffaef97` | No check of its own |
| V40 | The plot is only kept when the script worked | `a4ffaef97` | No check of its own |
| V41 | The title is back | `a4ffaef97` | No check of its own |
| V42 | Such a layer draws nothing; the closed hand is only for moving the chart; the ends are the right way round. The width of the axis of a scatter after a zoom was looked for and not found | `040736cca` | No check of its own |
| V44 | `~ChartSpace()` stops the animation and deletes the tiles | `f1a0580f6` | `^zones$`: tiles go with their page |
| D20 | `ChartSpace` connects by function, so what AthleteView takes away is what was made | `f1a0580f6` | None |
| V45 | It is disconnected, and deleted later | `f1a0580f6` | No check of its own: the checks of tiles run many |
| V46 | Those are `QPointer`, and a tile is told when none is selected | `f1a0580f6` | No check of its own |
| V49 | Points under 50 W are left out again. The check has the rule of the old chart now | `a4ffaef97` | `^hrpw$`: nothing under 50 watts, and nothing from before a gap |
| V50 | The best is of those where heart rate rises with power, and 0 if there is none. R has its sign. Under two minutes there is a line again | `a4ffaef97` | `^hrpw$`: a line that goes down |
| V51 | Each average is of the samples in the seconds before it | `a4ffaef97` | `^hrpw$`: nothing under 50 watts, and nothing from before a gap |
| V52 | The Layout tab is told of them. A scale that is between two steps of its slider stays when something else is changed | `a4ffaef97` | `^histogram$`: a change of its layout leaves the type as it is |
| V53 | When an activity has no pace, the zones of it are the time at each speed, by 5 | `a4ffaef97` | `^histogram$`: speed in zones, of a ride, is the time at each speed |
| V54 | Nothing is added for it | `a4ffaef97` | `^scatter$`: one that has no points adds none |
| V55 | Zones never have a log axis | `a4ffaef97` | `^histogram$`: in zones, with a log scale for when it is not |
| V57 | Zones over dates have a tick for zeros too, when they are in three | `a4ffaef97` | `^distribution$`: polarized, without zeros |
| V60 | It is the middle of all the gaps. W'bal has a value for each second, so it can't be the recording interval alone | `a4ffaef97` | `^histogram$`: each compares minutes with the old chart |
| V62 | The program is deleted, `f` is cleared, and the owner that nothing used is gone | `a4ffaef97` | No check of its own |
| S16 | Planned activities are passed over, and a range is kept although a file is missing: when that is made, the range is forgotten | `2fd6cf480` | `^history$` |
| S17 | It is emptied when it has a hundred | `2fd6cf480` | No check of its own |
| S20 | Columns that have not changed are kept, each by itself | `040736cca` | No check of its own |
| S21 | A number is only measured when the place it would start from is free | `040736cca` | engine: the values beside a line |
| S22 | Those that nothing uses are let go. Ten things with seven series each still need as many while they are shown | `040736cca` | engine: 10 textures for 40 lines, and then 1 for 2 |
| S26 | They are only listed when there is a filter | `f1a0580f6` | No check of its own |
| S27 | Those with the same name and colour are found by them. The others are compared, unless there are more than 100,000 pairs | `f1a0580f6` | No check of its own |
| D11 | Both places ask `RideMetric::isTime()`. The two only differed for Elapsed Time, whose unit is "secs", so a chart had it as a number | `9ada71119` | `^settings$`: takes the metrics that are times as times |
| D12 | The programs of charts have `const(pi)` in place of `acos(0-1)` | `9ada71119` | `^pfpv$`, `^scatter$` |
| D19 | `recent()` in `OverviewItems.cpp` is the loop for all three. What is in the sparkline has not changed | `9ada71119` | The Overview and Every tile pages of the full suite load. The points are not compared |
| A6 | Nothing changed, for the reason above | | |
| A12 | It says that `ChartProperty` does it, and not to write another | `9ada71119` | None |
| T9 | `baseline.py` stops with an error when `zones`, `ltm` or `history` is asked for without `--part` | `9ada71119` | None |
| T17 | Deleted. It can be had from `32798a55c`, as the plan says | `9ada71119` | None |
| A13 | Nothing to change: they are commits of their own already, with plain titles | | |
| V11 | Nothing to change: a chart works out one subject at a time, in the order of its series, so what each stores is there for its own `fetch()` | `935f5b7db` | *Two kept* in the compared pages: what is fetched is as when alone, and differs between them |
| A7 | It is in `GlobalContext`, next to the units, and read when settings change. `Periods` only asks for it | `935f5b7db` | `^trend$`: weeks from Sunday |
| A9 | `GCColor::chartTheme()`. The Train wizards no longer include `ChartHost.h` | `935f5b7db` | The full suite draws with it. None of its own |
