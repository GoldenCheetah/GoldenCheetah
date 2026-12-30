# Review of M9, Power Duration charts and linking (#4984), 29 December 2026

The first of the three steps in 11.2 of `CHARTING.md`, *Review, fix, review*. Four reviewers that did not write the code read `ada986d58..d37ffe1af` (57 files): one only for shared components, and one each for values,
for linking, lifetimes, threads and speed, and for tests and documents. They ran neither the program nor the tests.

**Status:** *Open* is to be done, and says what is proposed. *Fixed* is done, and says which check covers it. *Mark* is for Mark to decide. **Looked up:** whether it was looked up again in the code by someone other than its reviewer.
An item that was not is looked up before it is fixed. Do not delete anything. M9 is not squashed while anything is open.

## 1. Values and what is shown

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| N1 | Extended with *Least squares* saved is fitted by the wrong limits, and a second out. The control is off but keeps its value, and `pdfit()` goes by it. The four charts in our Activities layouts have it saved. CP, W' and Pmax look right and are not | High | Yes | Fixed: `pdfit()`. Check in `durations`: "Extended is the same whatever fit was chosen" |
| N2 | *Data* offers every series, and one that has no bests (Altitude, Slope, Temperature ...) is drawn as watts under its own name: `meanMaxArray()` gives power for what it does not know | High | Yes | Fixed: `RideFileCache::hasMeanMax()`, and `series("Data", POWER, bests)`. Checks in `durations`: "there are no bests of a series that has none" and "and they are not offered" |
| N3 | The curve of an interval goes straight across a pause in the recording, where the old window and the curve of the activity count it as 0. An interval can be above the activity it is part of | High | Yes | Fixed: `meanmax(SERIES, interval)`, by `RideFileCache::meanMaxOf()`, which the old window uses too. Check in `durations`: "a pause counts as nothing in the bests of an interval" |
| N4 | The curve of an interval for Iso Power is made from the Iso Power of the ride so far. The old window worked it out for the interval alone | Medium | Yes | Fixed: with N3, as the derived series are worked out for the interval alone. Not checked with Iso Power |
| N5 | Pace and D' go by the general units. The old window went by the settings for run and swim pace, and `zones()` still does | Medium | Yes | Fixed: `pacestring()`, `config(runpace)` and `config(swimpace)`. Checks in `durations`: "a pace is by its setting, per km" and those after it. D' in yards is not checked |
| N6 | CP2 by least squares gives a CP when every effort is shorter than 2 minutes | Medium | Yes | Fixed: `pdfit()`. Also for CP3 when no effort is of 2 minutes. The first fix asked for three efforts of 2 to 20 minutes, which a test of 20 minutes is a second over. Now two of 2 minutes or more. Checks in `durations`: "there is no CP in sprints", "nor with three parameters" and "tests of 3, 12 and 20 minutes are enough" |
| N7 | A pace under a minute is "58.0645 /100m" | Low | Yes | Fixed: with N5 |
| N8 | `annotate(points)` puts a label by the wrong point if zeros are skipped or samples are left out. None of our charts do that | Low | In part | Fixed: the labels go with the samples. Not checked |
| N9 | A series with a curve for each interval keeps the last it had when none is selected: the table, the export and `curve()` have an interval of the activity before. With several selected, the table has only the last. Found by two reviewers | Medium | Yes | Fixed: `UserChart::drawn_`. Checks in `durations`: "and a column of numbers for each" and "nor any numbers" |
| N10 | The date of a best, and the pace of a point, were in the old tooltip and are not in the new readout. 11.4 does not say so | Medium | Yes | Done in M9a: both are under the value, by `texts { }` in the program (`CHARTING.md`, 11.4). Min/500m for rowing stays dropped |

## 2. Linking

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| N11 | An interval pointed at in the sidebar stays pointed at when the mouse has left the list, as nothing says that it has. That is old, but now a selection made in a chart is not shown until something else is pointed at. The same from an Overview and from the map | High | Yes | Fixed: Checks in `linked`: "nothing is pointed at when the mouse has left the list", and in the engine: "but not before one that is made since". The tile and the map were not tried |
| N12 | Plots in one chart that don't have the same x axis (stacked scatters) lose what they were told by each other at once, as the chart is told by its own host and that takes its place | High | Yes | Fixed: `ChartGroup::share()`. Checks in the engine: "what one points at in the others stays when they are told of a stretch from elsewhere" and those after it |
| N13 | After another activity is selected a chart can stay grey by the selection made on the one before, as the host forgets it after the charts are drawn, and tells nobody | Medium | Yes | Fixed: `ChartHost`. Check in `linked`: "nothing of the activity before is on the one after" |
| N14 | Removing a tile that has a selection leaves the others grey | Medium | Yes | Fixed: `~UserChart()`. Check in `linked`: "a chart that is removed takes its selection with it" |
| N15 | Two plots with one x axis whose data does not end at the same place never agree on a zoom, so each move of the mouse draws them in full, and the zoom jumps when the pointer goes from one to the other | Medium | Yes | Fixed: `ChartScene::within()` and `settle()`. Checks in the engine: "one with less shows as much of what it has" and those after it |
| N16 | The curve kept for an interval is found by the interval and not by its start and stop, so it is the old one after the interval is changed | Medium | Yes | Fixed: Check in `linked`: "an interval that was changed has another curve" |
| N17 | A chart without any times is drawn again for each moment that is pointed at. A scatter picks out its samples on every step of a drag | Low | Yes | The first is fixed: `setLinked()` draws nothing for it. Check in the engine: "one without any times has nothing to draw". The second is left as it is: a step takes 2.3 ms on the activity of 5 hours. Check in `linked`: "a step of a drag on the longest activity takes less than a frame" |
| N18 | When a selection is cleared, one made earlier in another chart is not shown again in a third. 10.6 does not say it | Low | Yes | Fixed: written down in 10.6. Check in `linked`: "and not another that has nothing any more" |
| N19 | Series on a chart of bars can be paired with the names of another when one has a curve for each interval | Medium | Yes | Fixed: each curve keeps what its names come from. Checks in `linked`: "bars with a line for each interval have their own values" and "and can be compared" |

## 3. Shared components

Nothing here may be left without a reason and Mark's agreement (11.2).

| | Finding | Looked up | Status |
|---|---|---|---|
| N20 | The programs of the two kinds, for Activities and Trends, are nearly the same: about 150 lines. With it, the date some months ago is worked out three times, and the tests of an activity are those of a period again | Yes | Left (Mark, 30 December 2026): charts that look alike are expected to have the same formulas. Only the code of the application must not be duplicated |
| N21 | Pace is worked out in the program, and `PaceZones` has it. With N5 and N7 | Yes | Fixed: with N5 |
| N22 | Which models there are is in four places in `DataFilter.cpp`, and a model with given parameters is made in two ways | Yes | Fixed: `gl_models` in `DataFilter.cpp`, and `prepared()`. How long after 0 a model begins is `PDModel::begins()` |
| N23 | The steps of a curve are made in `setTraces()` and in `useSteps()` | In part | Fixed: `stepped()` |
| N24 | The first and last sample in a range are found by three loops in `ChartScene` | Yes | Fixed: `samplesWithin()`. `measure()` keeps its own, as it looks at y too |
| N25 | Whether a program is of the selected intervals is found by searching its text, comments too. `Leaf::choosesPlanned()` asks the parsed program. Found by two reviewers | Yes | Fixed: `Leaf::choosesIntervals()` |
| N26 | Text beside a point has its own placement, and `labelAt()` is there | In part | Fixed: `labelAt()` has a side |
| N27 | `ChartMade` is copied into a chart field by field in two places. `GenericChart::setTraces()` does what the group should. The sums in `references()`, `pdfit()` and `pdmodel()` are made by hand, and `Result` does it. `round(x, 1)` is there for `round(x*10)/10` | In part | Fixed: `UserChart::take()`, `ChartGroup::setTraces()`, `Result(QVector)` and `round(x, 1)` |
| N28 | `gsl_fit_linear()` is called in three places with results nobody reads. The marks of the axis of durations, and the color of an interval, are also in the old window | No | Left: the old window goes in M10a, and the engine has nothing of the program in it |
| N29 | In the tests: three loops for how far apart two curves are, and two ways to make a window | Yes | Fixed: in part: `off()`, `missing()` and `apart()` stay, as they go with the old window in M10a |

## 4. Tests

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| N30 | The model is compared with the old one as it is, a second later and a second earlier, and the best of them counts. It leaves out the first minute, and says nothing about four cases it does not compare | Medium | Yes | Fixed: by the second that is known, from the first second. Where the old model was no fit, that is what is checked |
| N31 | The check of our layouts passes if a chart that only names a kind is left empty | Medium | Yes | Fixed: Check in `saved`, which also looks at the names of the values |
| N32 | `checks.tsv` does not have the new checks, and `linked` can be asked for in a way that runs none of them | Medium | Yes | Fixed: written again, with 2,269 checks. A part that needs an athlete of its own is refused without `--part` |
| N33 | Not checked: a selection of one's own against one from elsewhere, the last of two to change, another activity, comparing, Trends, a tile, and what is drawn after another activity is selected | Medium | Yes | Fixed: in `linked` and the engine, but for a tile and Trends |
| N34 | `pdfit()`, `pdmodel()`, `references()`, `comparing()`, `activities(sport, ...)` and `string()` have no check of their own, and nor has `bestEfforts()`: the old window uses it too now, so comparing with it proves nothing | Medium | Yes | Fixed: in `durations`, but for `activities(sport, ...)` |
| N35 | Checks that say more than they look at: the curve of an interval by its highest value only, two periods compared in either order, the name of the first interval only, and a limit in ms that a busy computer can miss | Low | In part | Fixed: all values are compared, both names, and the best of three runs is timed. Which of two periods is which is still not told apart |

## 5. Documents

| | Finding | Looked up | Status |
|---|---|---|---|
| N36 | 11.4 leaves out what else is gone (the summary of the fit, the endurance index, pace of Vmax, min/500m for rowing, linear regression, the models and series that no chart had), what linking changes for charts that people have, the symbols 3 to 5 that are now drawn as they are called, and `meanmax(efforts)` | Yes | Fixed: 11.4 |
| N37 | `ARCHITECTURE.md` still has qwt in `PDModel`, no tests for Metrics, and Power Duration as qwt only. `CHARTING.md` has the handover before steps 4 and 5, and says that `CPPlot` uses `LTMTrend`, as R32 in the review of M8 does. `PDModel` and `GenericChart` do | Yes | Fixed: `ARCHITECTURE.md`, `CHARTING.md` and the review of M8 |

## 6. Review of the fixes

Two of the reviewers read `39822c826` and `1cdfefbc1`, and one of them then `c3fc036c5`. Neither wrote any of it. What they found in N6 and N19 is there. All were looked up again, and all are in what those commits changed or beside it.

| | Finding | How bad | Status |
|---|---|---|---|
| N38 | A selection was not linked again when its perspective is shown again, as every chart is told of the same activity | Medium | Fixed: `ChartHost::unlink()`. Check in `linked`: "a selection is linked again when its perspective is" |
| N39 | With a selection in two plots of one chart, where the pointer was decided which one the others had | Low | Fixed: `ChartGroup::chosen_`. Check in the engine: "of two selections the last counts, wherever the pointer goes" |
| N40 | The fix of N39 took a selection away when a box was made on a scatter beside it | Low | Fixed: `ChartGroup::link()`. Check in the engine: "and a box on a scatter does not take it away" |
| N41 | Selecting in the shorter of two plots changed the zoom of the longer | Low | Fixed: `ChartScene::follow()`. Check in the engine: "nor when something is selected in it". That zooming does not change a selection has no check |
| N42 | Labels beside points were at the wrong ones when both axes are smoothed | Low | Fixed: `UserChart::compute()`. Not checked |
| N43 | `meanmax(secs, interval)` with a variable called `interval` was taken for the bests of an interval | Medium | Fixed: `Leaf::wantsInterval()`. Check in `durations`: "a variable may be called interval" |
| N44 | The curve of an interval in the old window ended a second early | Low | Fixed: `CriticalPowerWindow`. Not checked |
| N45 | Two efforts of the same length, with a sprint, were enough for a model | Low | Fixed: `pdfit()`. Check in `durations`: "two of the same length are one, and a sprint does not help" |
| N46 | When comparing, a series with a curve for each interval was in what is exported, and left its values for the series after it | Low | Fixed: `UserChart::rows()` and `forget()`. Checks in `linked`: "nor is it exported" and "and nothing is left of an interval that was selected" |
| N47 | Checks that could not fail: that nothing is linked when comparing, that a shorter plot follows a zoom, and a pause in an interval, which did not go through the chart | Low | Fixed: "nor with one", "one with less shows as much of what it has", and "a pause counts as nothing on the chart too" |
| N48 | `meanmax()` of a series that has no bests is an error for the whole formula, also where it is not reached | Low | As meant. Listed in 11.4 |

For N38 to N41 and the values left behind in N46 the fix was taken out, and the check fails without it.

## 7. The last look, after Part 20

Asked for by Mark on 30 December 2026, before M9a. Two more reviewers, which use another model than the one that wrote M9, read `ada986d58..cb6cd2b47` by the guides in 11.2 of `CHARTING.md`: one only for shared components, and one for the rest. They ran nothing.
Neither found anything that is High. All of these were looked up again. Mark agreed to the fixes, with N51 and N68 for M9a. They are in a commit of their own after Part 20.

| | Finding | How bad | Status |
|---|---|---|---|
| N49 | `small` is the name of a variable in `ChartScene.cpp`, which Windows takes (rule 10). Whether it breaks the build there is not known yet | Medium | Fixed: it is `metrics`. Windows is not built yet, see 11.2 of `CHARTING.md` |
| N50 | The curve of every selected interval is worked out again each time the chart is drawn, so selecting 10 one after another works out 55. The old window kept them | Medium | Fixed: `RideItem::bestsOf()` keeps them until the activity is edited or its weight is another, also for the old window. With 50 selected the first draw is 23 ms and the next 5. "the bests of an interval are kept", "until the activity is edited", "another weight is another curve" |
| N51 | A stretch from another chart does nothing on a histogram or on durations: both only know intervals (`UserChart::traces()`, `DataFilterRuntime::pointed`, `ofInterval()`). They would stop following a drag when it no longer adds an interval | Medium | Fixed in M9a: a stretch is an interval that only the chart has. In `linked`, "a stretch that is selected has a curve" and those after it. Without it 10 checks fail |
| N52 | The 3 parameter model with an envelope looks for it between other times than the chart we shipped: 120 to 200 and 720 to 1200 seconds, and not 180 to 240 and 600 to 1200. In one example CP is 260.5 and not 262.7 watts. Ours has least squares, so it needs someone to change *Fit*. No check compares it | Low | Fixed: 180, 240, 600 and 1200, as the old window has them. "a year, CP3 envelope", compared with it |
| N53 | `estimate()` and `estimates()` for a duration are a second late with the models of 2 and 3 parameters, where `pdmodel()` is right. Older than M9 | Low | Fixed: `PDModel::at()`, in a commit of its own, and listed in 11.4. "estimate() is of the second it is asked for" |
| N54 | `references()` has nothing when the activity has not been opened, and says nothing. In our chart another curve opens it first. `UserChart::isTime()` opens it for every chart of an activity, also when it has no time in it | Low | Fixed: A chart of an activity opens it before the program does anything, and not after `init` and `relevant`. "and a chart of it does", and "a filter does not open it". `isTime()` looks at the axis first, which has no check |
| N55 | `POWER = $series` is always true, where `$series = POWER` asks which it is | Low | Fixed: "a series that is chosen is compared by which it is", both ways round |
| N56 | With more than 255 intervals in an activity, the curves of all that are selected are red | Low | Fixed: "with 300 intervals two have a color each". Up to 255 they are as they were |
| N57 | 11.4 says that the bests of a compared range cost nothing when they are there. They are copied | Low | Fixed: the text |
| N58 | `UserChart::setHost()` connects to a host that may be NULL | Low | Fixed: it tests it. No check |
| N59 | The loop that makes a name no other has is there three times: twice in `UserChart.cpp`, and in `LTMConvert.cpp` | Shared | Fixed: `Utils::nameApart()`, also in `ChartHost`, which was a fourth. `nameApartTest` in `testUtils` |
| N60 | A series is cleared in two ways, and `forget()` clears less | Shared | Fixed: `forget()` clears it all, for both. No check |
| N61 | The nearest sample is looked for in two places in `ChartScene`, `sampleAt()` and `hover()` | Shared | Fixed: `nearestSample()` in `Dataset`. The checks of the engine for hover and linking |
| N62 | `PaceZones::metricPace()` was added, and what it does is still written out in six places. `PaceZones::summarize()` has the setting for runs also for swims, but nothing calls it | Shared | Fixed: they use it, and so does the tooltip of the old CP window, which was a seventh. No check of its own |
| N63 | The table of models can only be used in `DataFilter.cpp`. The unit test and `Estimator` have lists of their own, and `pdmodel()` makes a model each time where `estimate()` keeps one | Shared | Fixed: `PDModel::kinds()`, for formulas, `Estimator` and the unit test. A program has a model of each kind, made when it is first asked for (`DataFilterRuntime::model()`). The lists of the old CP window go with it in M10a |
| N64 | N27 was not finished: `pdmodel()` still adds up its results by hand, in two places | Shared | Fixed: `Result` does it |
| N65 | `activities(sport, ...)` goes through all activities each time, 8 times for each draw of the chart of an activity | Speed | Fixed: kept while a program runs, as a filter that is shared and not copied. With ten years of activities 8 of them take the 0.12 ms that one does |
| N66 | The chart for Trends asks whether all are runs, or swims, with a filter for each. `RideCache::getRideTypeCounts()` knows | Speed | Fixed: `sport(run)`, by `RideCache::getRideTypeCounts()`. "for dates it is of all the activities". With ten years of activities it is 0.03 ms, and was 0.6 |
| N67 | Four words for translation that no chart has | Low | Fixed: deleted |
| N68 | The curve of an interval that is pointed at has a way of its own through the engine, and not that of a series | Shared | Fixed in M9a: it is a `SeriesSpec`, drawn by `drawSeries()`. Engine check "a curve can be drawn over one, in steps" |
| N69 | The samples of a linked stretch on a scatter are copied, and that is not in the table of copies in 4.3 | Low | Fixed: it is in the table |

**N28 was looked up**, and stays as it is: GSL has no shorter call, and the rest goes with the old window.

**The mouse over a scatter does not need a quadtree** (asked by Mark). The old User Chart had one, which went with QtCharts. Finding the point under the mouse by looking at all of them, against the quadtree of `master`, in ms:

| Points | All of them, for each move | Quadtree, for each move | To make the quadtree |
|---|---|---|---|
| 7,200, 2 hours | 0.004 | 0.0002 | 0.6 |
| 18,000, 5 hours | 0.009 | 0.0002 | 1.5 |
| 100,000 | 0.05 | 0.0003 | 8.4 |
| 1,000,000 | 0.54 | 0.0006 | 86 |

**The fixes were reviewed** by one that did not write them, who read them and ran nothing. The first four are of the fixes themselves. All were looked up again.

| | Finding | How bad | Status |
|---|---|---|---|
| N70 | With N63 `pdmodel()` used models that the copies of a user metric share, one for each thread, so an activity could be saved with the numbers of another. `estimate()` always did | Medium | Fixed: a copy of a program has models of its own. "a copy of a program has models of its own" |
| N71 | What N50 keeps did not know of a weight that is changed in the measures or the settings | Medium | Fixed: the weight is part of what it is kept by, for the two series that use it |
| N72 | With N53 `estimate(cp2, 0)` was infinite, and *Duration* may be 0 | Low | Fixed: less than a second is as one. "no time is as a second" |
| N73 | N65 kept the names, and still made two sets of them each time | Speed | Fixed: see N65 |
| N74 | `vo2max` of `estimates()` is of the power of 301 seconds, with the models of 2 and 3 parameters. Older than M9 | Low | Fixed: `PDModel::at()`, with N53. Listed in 11.4 |
| N75 | "a model may be asked for by another" could not fail | Low | Fixed: it has two that differ |

Another then read what was written in answer to that:

| | Finding | How bad | Status |
|---|---|---|---|
| N76 | *Fix Running Cadence* halves the samples without a command, so what N50 keeps was not told. It could not be undone either, nor did it mark the activity as changed | Medium | Fixed: it uses `setPointValue()`, as the other tools do, in a commit of its own. "nor when a tool halves the cadence", "which can be undone" |
| N77 | Nor did it know of a change to the recording interval | Low | Fixed: that is part of what it is kept by. "another recording interval is another curve" |
| N78 | The first fix of N54 made a filter with `references()` open every activity | Medium | Fixed, see N54 |

What N50 kept was also only forgotten when a chart had drawn, and not for an undo, where there is no Editor chart to tell the activity. A check found that, and it is forgotten at `RideFileCommand::endCommand` now.

For N50 (an edit, N71, N76 and N77), N52, N53, N54, N55, N56, N63 (a model in a model), N66 and N72 the fix was taken out, and the check fails without it.
