# Review of the charting change (#4984), 26 December 2026

What the reviews of `dafab4c21..29ce941fb` found (207 files), what was done about each, and what nobody has read yet.
**Closed on 28 December 2026.** Two more reviews looked at what was done (section 9), and what they recommended before M8 is done. T33 and T34 were done in M8. What is left has its place in the plan: V79 and S34 in M9, S13, S33, D3, D5, D6, D10, V72 and A2 in M11, A15 in M9a (it was M11 until 29 December), and D9 in M13. V16 is #4998.
The change is not finished while anything here is **Open**. Do not delete anything. An item is only closed when section 7 says what was
done, in which commit, and which check covers it, or that none does (asked for by Mark, 26 December 2026).
Every item was to be resolved before the rest of M8 (decided by Mark, 26 December 2026). The next reviews have an inventory like this one, see 11.2 of the plan. Sections 1 to 5 are what was found, 6 what has not been read, 7 what was done, 8 where each commit went, and 9 the last look before M8.

Sixteen reviews in all, by reading (6 and 9 have the later ones). The first eight: four for values that are worked out again when they are cached or there already (formulas, tiles, engine, converted
charts), one of the architecture, one of the tests, and two for code that the code base or a linked library already has.

**Status:** *Fixed* is done and committed, and section 7 says how. *Open* is to be done. *With LTM* is part of the rest of M8. *Leave* has its reason. *Moved* and *With* say where to.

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
| V14 | A measure is in the units of the user in LTM, and metric in `measures()` | Fixed: `measures(group, field, units)` |
| V15 | `RideMetric::aggregateWith()` is overridden by some metrics, and nothing calls it | Leave: it is #4575, which was closed as not planned |
| V16 | `UserChart::groupBy()` has rules of its own | Fixed: it is `Trend::byDate()`, after #5040. The weights of an average are left, #4998 |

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
| V43 | Three things in the renderers are only right because of what calls them: the lengths of columns, curves in an overlay, and finding a GPU buffer by the address of its column | Fixed in `37881943a`. The one of the address was a fault: a point of the overlay could have the values of a column that was gone |
| V44 | The tiles of an Overview are not deleted with it, since they are no longer in a `QGraphicsScene`, and stay connected. After a page or perspective is removed, a changed setting or an edited activity reads what is gone, and may crash. This change caused it | Fixed |
| V45 | The animation that moves tiles may be deleted by what its end calls | Fixed |
| V46 | The Metric and Meta tiles, Bests and the bubbles keep a pointer to an activity that may be deleted. A tile is no longer told when there is none selected | Fixed |
| V47 | How far a compared value is from the first is worked out from what is written, so its last digit may be out by one | Leave: it is the difference of the two numbers that are shown, which is what one would check it with |
| V48 | Moving tiles: two without a place in one column; the gap left by one dropped in a new column; buttons of the wrong size after a zoom | Fixed in `8ae0f0892` |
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
| V63 | A new curve was saved with an *Aggregate* that was never set, a number such as -1431655766, and the settings then read it. Older than this change. Found while fixing A3 | Fixed |
| V64 | Comparing a histogram in zones with their limits, each subject with other zones has places of its own, as bars go by the text of their name | Fixed |
| V65 | Comparing intervals in a histogram, the legend has a column for the selected intervals, which none of them has | Fixed |
| V66 | The fix of V36 made the vertical axis of bars a plain number, so bars of a duration were in seconds, and a pace in decimals | Fixed |
| V67 | The fix of V12 gave every zone another color when there were more zones earlier in the range | Not a fault, and the fix of it did nothing: `zoneColor()` does not look at how many zones there are |
| V68 | The axes of the Activities tile end at the last bubble that is shown, and not at the last activity | Fixed |
| V69 | The kinds of chart keep the language they were first read in when the program restarts itself | Fixed |
| V70 | A Table tile with one row reads past the end of its column widths when a fourth value has a heat, and one with one column divides by zero. Older than this change | Fixed |
| V71 | An activity that is planned counts as one that is done, and one that was planned and done counts twice, in charts, tiles and summaries. Older than this change | Fixed, in a commit of its own: none that are planned count, unless a filter says `isPlanned` (Mark, 28 December 2026). `^planned$` and `^mixed$` |
| V72 | The edges of the bubbles of the Activities tile are 3 wide and as transparent as the bubble, where they were 1 wide and solid | Moved to M11 with D10 (Mark, 27 December 2026) |
| V73 | Bests tile: a negative value has no bar, since the engine draws them (S29). When every value is 0 the width of a bar is not a number, which is older than this change | Fixed |
| V74 | Comparing zones with their limits, when only one subject is left ticked its labels are those of the one that was first before, as the fix of V64 is only cleared for more than one | Fixed |
| V75 | The fix of S30 left out two of the places that run a program: `parseFilter()` and `dynamicParse()`. A filter in the search box can have the time in zones of the last time | Fixed |
| V76 | `pmc()` of an expression with a parameter that is a number, or a variable, leaves it out without a word: `pmc(BikeStress * $scale, lts)` is that of `BikeStress`, and with `$scale` first it is 0. The PMC works the expression out without the values of the program, and is kept by a name that does not have them. A variable is so on `master` too, a parameter is new with M7. One that is the name of a metric is right | Fixed |
| V77 | Comparing zones with their limits, all have the limits of the first in their labels, as the fix of V64 shares them. With other limits, or another sport, they are wrong for the rest | Fixed: only the name when the limits differ |
| V78 | A weight is carried forward to the days without one, in LTM and in `measures()`, so leaving out empty days changes HRV and other measures but not weight, and nothing says which days have a reading | Fixed: `measures(group, field, readings)` has only the days with one |
| V79 | The bests that a compared range keeps are only read again when they are incomplete, so not when an activity is edited. Only `CPPlot` uses them. Older than this change | Moved to M9 |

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
| S8 | `ChartPage` draws every tile again while one of them moves | Leave: 35 charts on one page, all of them zooming, take 1.6 ms of the CPU and 5.6 ms in all, of the 16.7 there are |
| S9 | Samples are copied to columns each time a chart is drawn, and compared with the last ones. 4.3 does not list it | Leave: 0.5 ms for the typical ride, and now listed in 4.3 |
| S10 | For each frame: the statistics of a selection, the labels above bars. For each move of the mouse: all the points of a scatter | Leave: dragging a selection over seven lines of 15,661 points takes 0.24 ms, 520 bars with their values 3 ms, and moving over a scatter 0.13 ms |
| S11 | HrPw smooths the same samples for each of its curves | Leave: measured, all of the chart takes 3.9 ms for 7,201 samples. `^hrpw$` has the time |
| S12 | `zones()` goes through all activities for each zone | Fixed |
| S13 | Formula curves take about three times what LTM does, 2 us for each activity | Leave for now (Mark, 28 December 2026): curves of a formula alone may be up to 5 times what LTM takes, and 16 ms for a chart with a long history. Making them quicker is moved to M11 |
| S14 | The points of a dashed line are measured from the first sample each time that it is drawn | Leave: seven dashed lines of 15,661 points take 1.9 ms of the CPU, and 0.4 when not dashed |
| S15 | `ComparePane::clear()` never deletes the activity made for an interval, and now its bests are left with it | Fixed |
| S16 | A range with a planned activity in it, or one with no `.cpx` file, was never kept in `cpxCache`, so each curve worked it out again | Fixed |
| S17 | `Athlete::bests` has no limit to how many durations it keeps | Fixed |
| S18 | The filter of a page is evaluated for all activities each time a chart is drawn, where it was for those in the range | Leave: 1.4 ms for 3,002 activities |
| S19 | Two sets of the same filters in another order are kept apart in `cpxCache` | Leave: they are made in one order, and it only takes time |
| S20 | When one y of a chart changes, its x is a new column, and is sent to the GPU again | Fixed |
| S21 | The numbers beside a line are measured for every sample in view, each frame, also those that have no room | Fixed |
| S22 | Each four lines that overlap take a texture as large as the chart: about 320 MB for 10 things compared with 7 series each. Never let go | Fixed |
| S23 | A move of the mouse draws all of the symbols and bars again, and not only what is on top | Leave: 0.3 ms of the CPU and 1.6 ms in all at most, for the longest ride |
| S24 | The key and size of each text are worked out for each frame | Leave: it is in the times of S8 |
| S25 | The ends of stacked bars, and the slices of a pie, are added up again for each of them | Leave: 10 stacked for each of 520 weeks take 1.2 ms. A pie of 10 slices takes 1.6 ms in all, but one of 200 takes 24, as each slice is drawn over all of the pie |
| S26 | The names of all activities are listed for a filter of the page or a tile, even when there is none | Fixed |
| S27 | Bubbles match every new one with every old one: 9 million pairs for 3,000 activities. Older than this change | Fixed |
| S28 | A tile is worked out two or three times when it is added, and for all dates first when a page is opened | Fixed in `645d99ae2`: tiles wait for the dates of the page |
| S29 | The progress bar and the Bests tile are painted and sent to the GPU whole for each frame that they move | Fixed for the Bests. Leave the progress bar: 0.3 ms for each frame, and the percentage under it changes with it, so its tile is painted anyway |
| S30 | `zones()` for dates goes through every activity for each of its fields, only to know how many zones there are | Fixed |
| S31 | The x values of a series are copied to look for those that are not a number | Fixed |
| S32 | `measures()` goes through the list of readings from the start for each day. LTM does too, but nothing times it for a long history, nor estimates, Banister and performances | Fixed: the day is looked up, and all four are timed in `^history$` |
| S33 | The parser is locked for as long as a filter goes through every activity, and not only while it is parsed | Moved to M11 |
| S34 | `Athlete::bests` is emptied at 100 of them, so a program with more durations reads every file again each time | Moved to M9 |

## 3. Written again, or more than once

| | Finding | Status |
|---|---|---|
| D1 | Two linear fits | Fixed: `gsl_fit_linear()` |
| D2 | Week, month and year of a date; the names of metrics in formulas; what is filtered now; the pixels of an R image; an easing curve; finding a series | Fixed: `Periods`, `DataFilter::formulaNames()`, `DataFilter::filtersOf()`, `QImage`, `QEasingCurve`, `ChartSpec::find()` |
| D3 | `ChartSubject`, `TileSubject` and `UserChart::Subject` are all what is compared, and are made again for each tile. Some of their fields are never read | Moved to M11 (Mark, 26 December 2026) |
| D4 | Placing series by name, and the colours of a pie, are each written twice in `UserChart.cpp` | Fixed: the parts that are the same |
| D5 | `ChartView` and `ChartPage` both have the loop that draws frames and the fallback to QPainter. Only the page asks everywhere whether to animate | Partly fixed in `37881943a`: the canvas and its fallback are one class. The loop of frames is moved to M11 (Mark, 26 December 2026) |
| D6 | Waiting until a chart is seen is in `ChartHost`, `UserChart` and `ChartSpace` | Moved to M11 (Mark, 26 December 2026) |
| D7 | Four lists of the periods, matched by position | Fixed in `281b13895`: one table. The list saved in charts, `GenericAxisInfo`, stays, as its order can't change |
| D8 | `performances()` goes through the tests as `tests()` does | Leave: `tests()` lists every test, and `performances()` has the best of each day and fills in from the weekly bests |
| D9 | `DataPicker` next to `MetricSelect`, which other tiles still use | Moved to M13 (Mark, 27 December 2026) |
| D10 | `BubbleViz` draws its own scatter | Moved to M11 (Mark, 27 December 2026) |
| D11 | Whether a metric is a time is told by its unit, next to `RideMetric::isTime()` | Fixed |
| D12 | Small: `ChartKindPicker` and `FlowLayout`, `acos(0-1)` and `const(pi)`, `barred()` twice, dashes in two shaders | Fixed: `barred()`. Leave: the picker has cells of one size, which `FlowLayout` does not, and the two shaders get their dashes from different places |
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
| A2 | A User Chart on an Overview is a widget that is never shown, with its settings and a canvas. Names, units and axes are worked out in the settings widget | Moved to M11 (Mark, 26 December 2026) |
| A3 | A kind of chart is in five functions of `ChartKinds.cpp`, and its programs are text in the code. We ship other charts as files | Fixed |
| A4 | Converting an old Scatter of pedal force depends on text that has to be the same in `RetiredCharts.h` and `ChartKinds.cpp` | Leave: `^scatter$` checks the values of force and velocity, so it fails if the two texts differ |
| A5 | What a series is called is also what identifies it, against 4.2 | Leave: the name is what scripts identify a curve by, and User Charts keep names apart. 4.2 says so now |
| A6 | `ChartHost::compares()` is a list of window types, next to `GcWindow::isCompare()` | Leave: the list says what a type of chart can do. `isCompare()` says whether LTM, All Plot or CP is comparing now, and goes when they do |
| A7 | `Periods` keeps a setting and writes it. It is the third first day of the week, after the Calendar's and that of a season | Fixed. The Calendar and seasons keep theirs, as each is saved with its own |
| A8 | `RetiredCharts.h` has all its code in a header, and converts once for each property that is read | Leave: the code is in `RetiredCharts.cpp`, and converting takes 2 ms more than opening an empty User Chart |
| A9 | `ChartHost::theme()` belongs with the colours. The Train wizards include `ChartHost.h` for it | Fixed |
| A10 | An axis can't be told how to write its values, as 4.2 asks, so pace and local formats can't be shown | Fixed for a pace and minutes. Numbers have a point everywhere in the program, so also here |
| A11 | The dialog that adds a chart knows about User Charts | Fixed |
| A12 | `ARCHITECTURE.md` still says that saving properties is written four times | Fixed |
| A13 | There are fixes in the PR that are not about charts | Decided by Mark, 26 December 2026: they stay in this PR, each as a commit of its own. They are not squashed with a milestone |
| A14 | Nothing tells the user that the GPU failed, and there is no switch for QPainter, against 6.3 | Fixed in `37881943a` |
| A15 | No keyboard or accessibility in charts, against 7.4 | Moved to M11 (Mark, 26 December 2026) |
| A16 | The right edge of a tile no longer changes the width of its column, only the divider does. The comment in `ChartSpace.h` says that a tile of the athletes page can't be moved, and it can | Fixed: the plan had it already, and the comment is corrected |
| A17 | `.gitignore` has `resources/`, which on a Mac is also `src/Resources/`, so a new file there is left out of a commit without a word. The 11 files of the kinds were, and it was seen before they were pushed | Fixed |
| A18 | `GcChartWindow::shippedChart()` and `chartPropertiesFromFile()` both read a `.gchart` | Leave: the first is the code that was in `Overview`, now shared, and the second only knows properties that are text |
| A19 | The table in 11.4 of the plan that M8 is to be built from names `chartFilter()`, which is gone | Fixed |
| A20 | *Bests tile: form is that of all training* is a commit of the PR that a later one undoes, see V2 | Fixed |
| A21 | `ltmProgram()`, which the converter is to start from, has names in it that the user's formula may use too (`n`, `v`), has nothing for a curve with a `search:`, and divides seconds by 3600 where an axis of times would do | Fixed: `LTMConvert`. A curve has a filter of its own, which may be a search |
| A22 | V71 has to be the first commit of M8, for formulas and LTM alike, while there is an LTM to compare with | Fixed, first in M8 |
| A23 | The commits in section 7 are only in the repository of the author, so others can read what was done but not each change by itself | Leave: tags of working commits are not pushed (11.2 of the plan). A copy is kept with the notes |
| A24 | It did not build on Windows, where `near` is a macro of the system's headers, nor on Linux, where `MainWindow` still set `gl_major`, which had gone with the old page. Found by AppVeyor, 28 December 2026, and not by any review | Fixed |

## 5. Tests

| | Finding | Status |
|---|---|---|
| T1 | The filter in the LTM checks was one that every activity passed. It hid V4 | Fixed |
| T2 | A type of curve passed when one of its curves did, whichever way it was filtered | Fixed |
| T3 | Times were of a chart that had been drawn already, and of half a year | Fixed: `^history$`, for an athlete with thousands of activities |
| T4 | No range started in the middle of a week | Fixed |
| T5 | `ltmProgram()` is only in the test | Fixed: the test uses `LTMConvert` |
| T6 | The filter of the sidebar is set by the test, and not through a chart | Fixed for `pmc()` |
| T7 | Nothing checks `trend()` with a filter on the page | Fixed |
| T8 | ChartTest has one activity a day, all rides at 09:00, one year, no plan, no seasons, metric units and a sample each second | Fixed |
| T9 | `--only '^ltm$'` without `--part` passes and checks nothing. Nothing runs all of them | Fixed |
| T10 | A quarter of the zone checks compare zeros, and the check of distributions allows a difference that counts never reach | Fixed |
| T11 | `was.json` can't be made again, has nothing for Force/Velocity or Scatter, and only warns when something is missing | Fixed for Scatter and HrPw. Leave Force/Velocity: nothing was recorded, as the one we ship had its points hidden, and the old chart is gone |
| T12 | Compared bars and pies are checked as sorted values, so one in the wrong place passes | Fixed |
| T13 | Slope, r² and standard error are only checked for a few cases | Fixed |
| T14 | Limits on times are far looser than the times in 11.4 | Fixed |
| T15 | `Periods`, `Trend` and `DateSetting` have no unit test | Fixed |
| T16 | Helpers are copied between the headers of the baseline tests | Fixed |
| T18 | The time of selecting a ride on an Overview leaves out tiles that are not in view, which work nothing out until they are, so old and new are not alike | Leave: what is not in view waits until it is, which is the gain. The times are of what the user waits for |
| T19 | The check that nothing is copied starts after a chart is made, so it can't see S9 | Leave: what it can't see is the copy of S9, which is listed in 4.3 |
| T20 | A check that has nothing to compare is not counted as a failure | Fixed where one was found. Leave: nothing in the test program finds one by itself |
| T21 | The check of one value for all of the activities compares `aggregate()` with `trend()`, which are the same code. No tile, summary or `zones()` is in it, as its comment says | Fixed |
| T22 | Checks that can't fail: `pmc()` follows the sidebar only where the chart says so; the bests of a filter are not worked out again, when none were kept; the page can be zoomed; outlives that window; there is a run and a swim | Fixed |
| T23 | Old and new periods of `trend()` are cut to the shorter, so missing ones at the end pass. The same for zones | Fixed for `trend()`. Not so for zones: one that is missing counts as 0, so it fails if it had any |
| T24 | Compared tiles are checked as sorted values for all of their types, from the same code, and a tile that is not there compares nothing with nothing. No filter on the page. Goes further than T12 | Fixed, but for the order of what is in a tile, a filter on the page, and what T8 says |
| T25 | Most checks of a page are skipped when a tile or a file is not there | Fixed |
| T26 | `agrees()` checks values only when the counts are the same. The checks to the byte and the pixel are skipped for charts with interval averages. That of distributions gives way when the old one has few bins. The time over each in a histogram only looks at a flag | Fixed |
| T27 | r² and the standard error are never checked on data with noise. Goes further than T13 | Fixed |
| T28 | Nothing checks that bests and a PMC of a filter are thrown away when an activity changes, or the form of the Bests tile | Fixed for bests and a PMC. The form of the Bests tile is gone, see V2 |
| T29 | The checks of HrPw, Scatter and PfPv work out what is wanted by the new rules, so V49, V56 and V59 could not be seen | Fixed for HrPw and Scatter. Leave PfPv: its points were not recorded before the old chart was removed, so it is worked out from the ride |
| T30 | The check of the bars of the Bests only times them, and passes when none is drawn, which is how V73 was missed | Fixed |
| T31 | The check of shared labels sets them itself, and not through `UserChart`, which is how V74 was missed | Fixed |
| T32 | No check asks `zones()` for two fields in one program, or has more zones earlier in a range than at the end | Fixed, in `^mixed$` |
| T33 | The check of V17 may pass without its fix, as what was deleted often still has its values, and V18, V24, V25 and V32 have none, as they are races | With M8: once with the address and thread sanitizers, by hand, before LTM is deleted. Done on 29 December 2026, at `e67be70e7`: all 16 parts with each, and neither found a fault in what the charting change added. The thread sanitizer can't see the locks and waits inside Qt, so what it reports has to be read. Only limits of time failed. Again after the fixes of `CHARTING-REVIEW-M8.md` |
| T34 | V8 and V22 with a filter on the page when comparing, V13 with an edited activity, V26 with one that is moved, T23 for zones and T24 for order had no check | **Done in M8.** Each has one now, and those of V8, V13 and V26 fail without their fix |
| T17 | The prototype of the layout copies code that is gone, for a choice that is made | Fixed |

## 6. What nobody has read

All four of the further reviews are in. That of the arithmetic compared each program with the chart it replaced, and read all of `UserChart`, `ChartOptions`, `ChartProperties` and
`FormulaParameters`. It did not compare `SmallPlot`, what PfPv did when comparing, and some of what a histogram did. That of the Overview read all of its code, but not how each tile was painted before. It found V44 to V48, S26 to S29, D19, D20, A16, and that V2 was wrong. That of the engine, `GenericChart`, `ChartWidget`, and the changes to R, Python and Train read all of those, but not Qt itself, so what
happens when a GPU is lost or a window moves to another is not known. It found V33 to V43, S20 to S25, A14 and A15. The other was that of the fixes in `29ce941fb..a3f172a84`, the changes to Core, FileIO and Metrics, and the tests. It found V24 to V32, S16 to S19 and
T21 to T28, and V17 again. It read these only by the names of their checks: `settings.h`, `host.h`, `interaction.h`, and parts of `definitions.h`, `parameters.h`, `pfpv.h`, `scatter.h`,
`engine.h`, `tiles.h` and the engine tests.

The first eight reviews did not cover everything, and none was a general search for bugs or compared arithmetic with the old charts. The next four were for both.

**Two more on 27 December 2026** read what was left. One read all that was changed because of this review, and found V66, V67, V69, S30, S31, A17 and A18. The other compared what PfPv and the histogram did when comparing, how each tile was
painted, and `SmallPlot`, which has not changed and is still used by two others. It found V64, V65, V68, V70, V72 and the differences that are now in 11.4 of the plan.

**Still not read by anyone but the author:** Qt itself, so what happens when a GPU is lost or a window moves to another is only known from trying it; the second part of `ChartSpace.cpp`, `TileGrid::follow()` and `resized()`, which have tests; and what was changed
on 27 December because of these two.

## 7. What was done

In the order that it was done. The commits are those of the time, before they were squashed: section 8 has where each is now. `^name$` is a part of the baseline tests (`baseline.py --part --only`), and *engine* the tests of the engine.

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
| V13 | The zeros of power and heart rate are taken from the same file cache that the metric is worked out from, and not counted from samples | `cd7809d0c` | `^zones$`: old and new, of an activity, and *an edited activity has the zones that it had* |
| S15 | The activity made for an interval is deleted, with its bests, once the charts have been told | `714367e9f` | No check of its own: the compared pages clear the pane many times |
| V2 | The form is no longer worked out, and `topnentry` has none | `f1a0580f6` | It was never shown |
| V24 | `Athlete::bestsLock` is held wherever `cpxCache` is read, added to or cleared, by `forgetBests()`, which replaces both copies of the loop that did | `2fd6cf480` | `^filter$`: bests are forgotten when an activity changes. The race itself has none |
| V25 | `bestsChanges` counts the changes, and what was read before one is not kept | `2fd6cf480` | None: it is a race |
| V26 | Moving an activity forgets the bests of the old date and file, and of the new | `2fd6cf480` | `^filter$`: bests are forgotten when an activity changes, *and those of both dates when it is moved* |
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
| T6 | A User Chart with a PMC is drawn with the sidebar filtered, once following it and once not | `97ee6b879` | `^ltm$`: a chart that says it follows the sidebar does |
| T9, T25 | `checks.tsv` has how many different checks there are of each chart, 1,815 in all. `baseline.py --missing <results>` says which had fewer, and `--write` makes the list again after some are added | `97ee6b879` | Tried without the zones, and without one check: both were reported |
| T22 | The run has time in a zone. Some bests are kept first. Each step of a zoom changes it. The window is deleted, and the chart then draws on the GPU in its own. For `pmc()` see T6. None of them hid a fault | `97ee6b879` | `^zones$`, `^ltm$`, the full suite, and engine: outlives that window |
| T12 | Bars and slices are compared by the name at their place and the value together. None was in the wrong place | `2dda8afc4` | The compared pages: each subject has the values it has when selected |
| T23 | A period that only LTM has a value for is a difference. There were none | `2dda8afc4` | `^trend$`: every metric is as in LTM |
| T24 | A tile with nothing to compare is a failure, but for RPE and Notes | `2dda8afc4` | *compared tiles* |
| T13, T27 | The engine and `lr()` give the slope, intercept, r² and standard error that are published for the first set of Anscombe's quartet, to six decimals | `49daf76ad` | engine: statistics with noise. `^parameters$`: `lr()` of points that are not on a line |
| S8, S10, S14, S23, S24, S25 | Timed, and nothing changed. Off screen on the GPU at 3060 x 1726, each the median of 21 frames | `b145558dc` | `chart-engine <rides> --times`: *what a frame has to work out*. They are printed, and there is no limit on them |
| S13 | Timed, and nothing changed | | `^history$`, of 3,002 activities |
| S18 | Timed, and nothing changed | `645d99ae2` | `^history$`: *the filter of a page takes less than a frame* |
| S28 | `ChartSpace::addItem()` no longer works a tile out before the page has its dates. A page of 12 tiles with 3,002 activities took 125 + 29 ms to make and be given its dates, and 149 + 36 ms before, each timed once | `645d99ae2` | `^history$`: *tiles are worked out when the page has its dates, and not before*. It fails without the change |
| D7 | The kind of a period, its name in formulas and its name on screen are one table in `FormulaParameters.cpp` | `281b13895` | `^parameters$`, `^trend$`, `^settings$`. None was added |
| D8, A4 | Read again, and nothing changed | | A4: `^scatter$` |
| A8 | The code moved to `RetiredCharts.cpp` as it was | `281b13895` | `^pfpv$`, `^scatter$`, `^hrpw$`, `^histogram$`, `^distribution$` |
| A14, D5 | `ChartEngine::Canvas` has the widget that is drawn on and the change to QPainter, for `ChartView` and `ChartPage`. A message says once that the GPU can't be used, and `--no-gpu` turns it off | `37881943a` | engine: three checks of a machine without a GPU. **Not checked:** the message itself, as this Mac has a GPU |
| V43 | A buffer whose column is gone is not used again. A curve in the overlay is refused with a warning. As many samples as the shortest column | `37881943a` | engine: *a column made where one was before it*, which fails 5 of 5 without the change, and two of lengths. None for the warning |
| V48 | New tiles are placed in their order. One given a new column closes the gap it leaves. The edit button follows the zoom | `8ae0f0892` | `testTileGrid`: `insertsSeveral`. Each Overview: *a tile dragged beyond the last column*, and undo. None for the button |
| A8 | Timed, 3.0 ms and 1.1, and nothing changed | | `^scatter$`: *converting one takes a few times what opening one does* |
| (tests) | Two checks failed when the computer was busy. They wait until nothing moves, and use the median of seven | `8ae0f0892` | |
| S9, T19 | Timed in a program of its own, the median of 51, and listed in 4.3 of the plan: 0.5 ms for 7 series of 7,200 samples, 1.0 ms for 10 of 18,000 | | None: the program was not kept |
| D3, D5, D6, A2, A15 | Written into M11 of the plan, and its exit test asks for them | | None |
| A3 | The kinds are 11 `.gchart` files in `Resources/charts`, read once in 1.3 ms. `UserChart::read()` reads the settings for them and for a chart, and `GcChartWindow::shippedChart()` the file for them and for `Overview`, which had its own. What was decided by the id of a kind is in its file. `make()`, 500 lines, is gone. The parts of a program that several shared are now in each: a file can't include another | `8462742bb` | All 13 were compared with what the code made, and are the same to the byte but for V63. `^settings$`, and three new checks of translation and of files that are no kind |
| V63 | It begins as Average | `8462742bb` | None of its own |
| A10 | `AxisSpec::Minutes` writes 05:30, and marks whole seconds and minutes. The axis of a metric that is a pace, or in minutes, has it, as in LTM, and *Type* offers it | `8462742bb` | engine: two of a pace. `^settings$`: *a pace is in minutes and seconds* |
| A11 | A chart and a tile say with `isChoosing()` and `choosing()` that their settings still ask what they are to be. The two dialogs look at that, and at the title of the chart, and know nothing of User Charts | `8462742bb` | `^settings$`: both dialogs are gone through |
| D4 | `sliceColor()` and `place()`, for one subject and for several. What decides the places stays apart: those of one are the values along x, and those of several count from the start of each | `8462742bb` | `^bars$`, and the bars, stacks and pies of both compared pages |
| D12 | `barred()` and `apart()` are of `GenericChart`, for the three that had their own | `8462742bb` | As D4 |
| A16 | The comment in `ChartSpace.h` | `8462742bb` | |
| A5 | Nothing changed but 4.2 of the plan | | `^settings$`: *two of the same have two names* |
| A17 | The 11 files are in the commit, and `.gitignore` no longer means `src/Resources` | `8462742bb`, `9e87ed758` | Every file that `application.qrc` names was looked for in the commit. None of its own |
| V64 | `zones(..., label)` gives those that are compared the names of the first, `DataFilterRuntime::zoneLabels` | `9e87ed758` | `^mixed$`: zones that are compared are beside each other |
| V65 | A series that has nothing for any subject is left out | `9e87ed758` | Each compared page: *each subject has the values it has when selected* counts them |
| V66 | A vertical axis of times or minutes stays one, unless the bars are percentages | `9e87ed758` | `^mixed$`: bars of a time have an axis of times |
| V67 | Nothing, as it turned out: `zoneColor()` does not look at the number that was changed | `9e87ed758` | None |
| V68 | The scale is of all the activities, as it was | `9e87ed758` | None of its own |
| V69 | `ChartKind::initialize()`, called with those of metrics and windows once there is a translator | `9e87ed758` | `^settings$` reads them with one. None that restarts |
| V70 | In a commit of its own. In a table with one row, the color behind a value is now as wide as that value, for all of them and not only the fourth | `e1732497c` | None, and nobody has looked at one |
| S30 | The time in each zone is kept while a program runs, `DataFilterRuntime::zoneTimes`, and forgotten when it is run again. At first a user metric and the filter of a perspective kept it for good | `9e87ed758`, `744ea630d` | `^mixed$`: zones() of power, hr and pace, and a formula that is kept sees that an activity has changed |
| S31 | Copied only if there is one | `9e87ed758` | The engine and compared pages |
| S29 | The engine draws the bars, `BestsBars`, as it does the line of a route. A frame was 1.4 ms more than one where nothing moves, and is now the same, also at twice the size | `744ea630d` | `^mixed$`: a frame of the bars, and of a progress bar |
| T8 | `mixed.py` makes a second ChartTest, with three sports, two activities on some days, samples 1, 2 and 5 s apart, New Year, a CP that changes, measures, ratings, and activities that are planned | `9e87ed758` | `^mixed$`, 28 checks. It found V71. Seasons are for M8, as nothing draws them yet |
| T4 T21 | About 370 metrics by day, week, month, year and all, over New Year, against sums made in the check without `Trend` or `Periods`. Also what tiles and summaries have, and months in miles | `9e87ed758` | `^mixed$`: every metric by ... over New Year |
| T7 | Three metrics by month, on a page with a filter | `9e87ed758` | `^mixed$`: is of the activities that the page is filtered to |
| T2 | There must be at least 1,050 curves the same, and four times as many of a type as have nothing in them | `9e87ed758` | `^ltm$` |
| T10 | Two in three of the comparisons must have something in them. A distribution may be out by one second for a bin, and by 0.05 in zones, as it is rounded | `9e87ed758` | `^zones$`, `^distribution$` |
| T11 T29 | The points that the old Scatter and HrPw drew, from the recording made before they were removed. One that is missing from `was.json` is a failure | `9e87ed758` | `^scatter$`, `^hrpw$`: old and new |
| T14 | From 50, 100 and 10 ms to 5, 20 and 3, and for a long history from 5 ms more than LTM to 1.5 times LTM and 1 ms, or 5 times for formulas | `9e87ed758` | |
| T15 | `Periods` and `Trend` by themselves. `DateSetting` had 16 already, in `^dates$` | `9e87ed758` | `^trend$` |
| T16 | `openSaved()`, which was in five of them | `9e87ed758` | |
| T20 T26 | Statistics must be near when the counts are one apart. A chart with averages of intervals is compared but for those. A distribution with few bins is a failure. The text over each bar is checked by the engine tests | `9e87ed758` | Each compared page, `^distribution$` |
| T20 | The two rides of the compared tiles are rated and have notes, so no tile is excused for having nothing | `6efbdc500` | `activities compared tiles`: each tile has for each subject what it has when selected |
| V30 | The numbers that change are listed in 11.4 of the plan, and those that later reviews found were added | `fa926595b`, `d9eb68cdf` | None: it is a list |
| T28 | Bests and the PMC of a filter are asked for before and after an activity changes. The form of the Bests tile has no check, as V2 took it out | `2fd6cf480` | `^filter$`: bests are forgotten when an activity changes |
| D9 D10 V71 V72 | Decided by Mark on 27 December 2026: D9 goes to M13, D10 and V72 to M11, and V71 to M8. 11.3 and 11.4 of the plan have them | `1fad70347` | |
| (tests) | The Donut checks failed with a newly made athlete, as they compared with recorded values to more decimals than those have. Now to 0.001 | `1d5af7357` | `^zones$`: old and new |
| (squash) | `14a191105` had lost `chartFilter()`, so it did not link by itself. Found by building each commit after the squash, and put back in that commit. The review, 2 of 2, takes it out for good, so it is not in the result | See 8 | All nine commits after Part 17 build and start |
| V73 T30 | `BestsBars::draw()` turns a bar of a negative value round, and when all are 0 each has the least width | Review, 2 of 2 | `^mixed$`: *a negative one of the bests has a bar, to the other side*, and *there is one for each when all are 0*. They look for the color of each in the picture |
| V74 T31 | `UserChart::refresh()` clears the labels, whatever it is to draw | Review, 2 of 2 | `^mixed$`: *one that is compared by itself has limits of its own*, through a chart and the compare pane's list |
| V75 | `DataFilterRuntime::begin()` forgets what the last run kept. All that run a program call it: `evaluate()`, `parseFilter()`, `dynamicParse()`, user metrics and the curves of a chart. The indexes of XDATA are not in it, as they are kept from one sample to the next | Review, 2 of 2 | `^mixed$`: *a search that is kept sees that an activity has changed*, by both ways in |
| V76 | `DataFilterRuntime::parametersOf()` gives the values of the parameters in an expression. The PMC keeps them, and `signature()` has them in the name it is kept by, to all their digits. A variable or function of the program is refused with a message, where before it was left out without one. The one walk through an expression is `Leaf::visit()`, which was in `FormulaParameters.cpp` | Review, 2 of 2 | `^mixed$`: *a parameter counts in*, for `pmc()`, `lts()` and inside `activities()`, and *one can't use what belongs to its program* |
| (28 December) | The eight checks of V73 to V76 were run without the fixes too, and all eight failed | | |
| A19 | 11.4 of the plan says how what is filtered gets to a formula now | Review, 2 of 2 | |
| A20 | *Bests tile: form is that of all training* is folded into the review, 1 of 2. The second takes the form out | Review, 1 of 2 | The files are the same |
| A24 | `near` is `hover`, and `far` and `small`, which Windows takes too, have other names. `gl_major` is gone, with `Utils::number()`, as only it used them | Review, 2 of 2 | Only the build of AppVeyor, as this is a Mac |

## 8. Where each commit went

The 44 commits after Part 17 were squashed on 27 December 2026, before the rest of M8 (Mark, 27 December 2026). Fixes to what `master` did already stay by themselves, with plain titles. The review is two commits, *Unify Charts: Review of
parts 1 to 17*, as the PMC and the locks build on the first of them and the second builds on those. The commits of the time are kept under the local tag `charting-review-work`.

| Commit then | What it was, without "Unify Charts" | Where it is now |
|---|---|---|
| `1d5af7357` | the Donut checks pass with a newly made athlete | Review, 1 of 2 |
| `29ce941fb` | formulas can give every curve of LTM | By itself, with the same title |
| `e2ca578ea` | list what the reviews found, and what is still to do | Review, 1 of 2 |
| `2a32c2b3e` | One rule to combine a metric for many activities | By itself, with the same title |
| `779ffd306` | Bests tile: form is that of all training | Review, 1 of 2. The second takes the form out again (A20). By itself until 28 December 2026 |
| `a3f172a84` | use what is cached or there already | Review, 1 of 2 |
| `48d97518a` | the rest of what the reviews found | Review, 1 of 2 |
| `714367e9f` | Compare pane: delete what was made for the intervals when it is cleared | By itself, with the same title |
| `14a191105` | PMC of an expression: keep a copy of it, by a name of its own | By itself, with the same title. It had lost `chartFilter()`, which the commit after it put back, so it did not link. It is in there now |
| `cd7809d0c` | zones have all of the time, and W' is that of the activity | Review, 2 of 2 |
| `c286433b0` | what a chart or tile is limited to is worked out once, by it | Review, 2 of 2 |
| `117814bd6` | what was done about each item of the review, and what three more found | Review, 2 of 2 |
| `2fd6cf480` | bests are forgotten in one place, and locks for them and the parser | By itself: *Bests are forgotten in one place, with locks for them and the formula parser* |
| `040736cca` | narrow bars, names all along an axis, and less sent to the GPU | Review, 2 of 2 |
| `f1a0580f6` | tiles go with their page, and hold on to no activity | Review, 2 of 2 |
| `a4ffaef97` | converted charts have what the old ones did, as a second look at each found | Review, 2 of 2 |
| `fa926595b` | what was done about more of the review | Review, 2 of 2 |
| `9ada71119` | one loop for sparklines, times told by the metric, and the prototype of the layout is gone | Review, 2 of 2 |
| `f19cae4eb` | what was done about seven more of the review | Review, 2 of 2 |
| `935f5b7db` | the first day of the week and the look of a chart are kept with their like, and a check of store() | Review, 2 of 2 |
| `64e7a5daa` | what was done about four more of the review | Review, 2 of 2 |
| `97ee6b879` | a check that is not run is missed, and those that could not fail can | Review, 2 of 2 |
| `77a841288` | what was done about four more of the tests | Review, 2 of 2 |
| `2dda8afc4` | compared bars are checked where they stand, and nothing is left out of a comparison | Review, 2 of 2 |
| `49daf76ad` | a fit is checked with points that are not on a line | Review, 2 of 2 |
| `234f2ef21` | what was done about five more of the tests | Review, 2 of 2 |
| `b145558dc` | time what each frame of a chart has to work out | Review, 2 of 2 |
| `f22398b42` | what frames take, for seven more of the review | Review, 2 of 2 |
| `645d99ae2` | tiles are worked out when a page has its dates, and not before | Review, 2 of 2 |
| `281b13895` | one table of the periods, and the code of the retired charts out of their header | Review, 2 of 2 |
| `7303aa13e` | what was done about six more of the review, and the design system as the last milestone | Review, 2 of 2 |
| `37881943a` | say so when the GPU can't be used, --no-gpu, and what the renderers take for granted | Review, 2 of 2 |
| `8ae0f0892` | tiles go up when one above is given a column of its own, and several new ones all get a place | Review, 2 of 2 |
| `dec784bca` | what was done about five more of the review | Review, 2 of 2 |
| `72e33cb84` | the copy of a program's results is listed, with what it takes | Review, 2 of 2 |
| `ab77bcfab` | five of the review go to M11, and the design system comes before translation | Review, 2 of 2 |
| `8462742bb` | kinds of chart are files, a pace has an axis of its own, and the dialogs know nothing of User Charts | Review, 2 of 2 |
| `9e87ed758` | what was found in the fixes of the review, and an athlete with more than rides | Review, 2 of 2 |
| `e1732497c` | Keep a Table tile inside its column widths | By itself, with the same title |
| `6efbdc500` | the tiles of ratings and notes have something to compare | Review, 2 of 2 |
| `d9eb68cdf` | what was done about the rest of the review | Review, 2 of 2 |
| `744ea630d` | the engine draws the bars of the Bests, and the time in zones is not kept between runs | Review, 2 of 2 |
| `88fa7c83f` | what was done about the bars and the zones | Review, 2 of 2 |
| `1fad70347` | what was decided about the last of the review, and for the rest of M8 | Review, 2 of 2 |

## 9. The last look before M8, 28 December 2026

Two more reviews, asked for by Mark. One judged this report and what was done about each item against the code. The other read the last fixes, which nobody but their author had read. What they found was looked up in the code again before it was written here.

**Their verdict:** M8 can start. Nothing that was postponed is under what M8 builds. But the last fixes had three faults of their own (V73, V74, V75), and one of them was for something that was not a fault (V67).

**Recommended before M8, and done on 28 December 2026** (Mark, 28 December 2026: finish the fixes, and leave making formulas quicker for later in the plan). Section 7 says how:

| | What to do | How it is known to be right |
|---|---|---|
| V73, T30 | The bar goes from the lower to the higher of its two ends, and one that is not a number is as wide as one of 0 | The color of a bar is looked for in the picture, for a value above and below 0 and when all are 0 |
| V74, T31 | The labels are cleared each time that a chart is worked out | Through a chart: compare two ranges with other limits, untick the first, and the labels are those of the second |
| V75 | Every place that runs a program begins with one function that forgets what the last run kept, so that the next thing to be kept can't miss one | A filter that is kept, run again after an activity has changed, for each way in |
| V76 | The values of the parameters are in the expression that a PMC keeps, so also in its name. A variable in one is refused with a message, as it can't be right | The PMC of an expression with a parameter of 2 is twice that of 1. One with a variable says why it can't |
| S13 | Agreed by Mark: M8 may be slower for curves of a formula alone, up to 5 times LTM and 16 ms for a chart with a long history. Making the wrapper of a formula cheaper is moved to M11 | `^history$` |
| A19, V67, T14 | The documents say what is there | |
| A20 | The commit that is undone is folded into the review, with these fixes, in one squash | The files are the same |

**During M8:** A22 first (planned activities), then V77, V78, S32, A21, T32, T33 and T34, all of them done. **Later:** V79 and S34 with M9, S13 and S33 with M11.

**Not found by any review:** the Windows and Linux builds did not work (A24). No review builds anything, and nobody had looked at AppVeyor. That is now part of closing a milestone (11.2 of the plan).

**Checked after these fixes:** the full suite, 1,903 checks of 157 charts, the 294 of the engine and the 17 of the page. **Not checked:** the times with a history of 3,002 activities, which were last taken on 27 December. `^history$` was run with ChartTest only.

**What they checked:** 170 findings, the 119 that are fixed all have a row in section 7, and every commit there is in section 8. About 45 of the fixes were compared with the code, and are there. **Not checked** beyond their rows: V2, V4, V6, V10, V12, V13, V33 to V37, V40 to V42, V48 to V55, V57, V60, V62, S4, S6, S20 to S22, S28, most of A and D, and most of T. No review builds or runs anything.
