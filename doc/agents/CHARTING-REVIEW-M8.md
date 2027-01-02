# Review of M8, LTM (#4984), 28 December 2026

The first of the three steps in 11.2 of `CHARTING.md`, *Review, fix, review*. Four reviewers that did not write the code read `2e9135392..e67be70e7` (69 files): one only for shared components, and one each for values,
for lifetimes, threads and speed, and for tests and documents. They read and ran nothing.

**Status:** *Open* is to be done. *Fixed* is done, and says which check covers it. **Looked up:** whether it was looked up again in the code by someone other than its reviewer. An item that was not is looked up before it is fixed.
Do not delete anything. M8 is not squashed while anything is open.

## 1. Values and what is shown

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| R1 | A chart in Trends is not drawn again when metrics or estimates have been worked out, an activity is saved, or seasons and events change. LTM was. An Overview is, for the first two. Found by two reviewers | High | Yes | Fixed. `ChartHost::Values`, told at most every 5 s while metrics are worked out, and always at the end. Checks in `ltm` ("a chart has the new values when metrics have been worked out" and those after it) and in `host`. An Overview keeps its own two connections: its host is not told of dates, so it would be worked out twice when shown |
| R2 | A curve of a number field with a space in its name is left out: LTM saved its symbol with `_`, and `called()` compares that with the name. The conversion can't be undone once the chart is saved | High | Yes | Fixed. A field is found by its name, as LTM did. Check in `ltm`: "a field with a space in its name is converted" |
| R3 | A ramp is averaged and not summed if the chart was saved in another language, as the unit "Ramp" was translated | High | Yes | Fixed. `means()` in `LTMConvert.cpp`: English, or the language of now. One saved in a third language is still not known, nor was it by LTM. Check in `ltm`: "a ramp is a sum in another language" |
| R4 | A formula in "seconds" of another language is 3,600 times too large | High | Yes | Fixed, as R3. Check in `ltm`: "and a formula in seconds is in hours" |
| R5 | The lowest of a formula that is not bars counts activities that have 0, which LTM left out. The same for the highest if all are negative | High | Yes | Fixed. Those days are left out. `ltm` compares the lowest and highest of a formula with LTM, with bars and without |
| R6 | All Dates is drawn from 1976 to 2075. LTM cropped it to the activities | Medium | Yes | Fixed. `UserChart::cropped()`, by the rule of LTM, for charts that are grouped by an option. One that ended in the past, more than a year after the last activity, went on to today in LTM. Here it ends with the last activity Check in `ltm`: "all dates are those there is something for" |
| R7 | An estimate of a model there is no more is that of CP2 under the old name, without a word. The same for any saved value that can't be chosen | Medium | Yes | Fixed. It is left out, and the notes of the chart say so. Check in `ltm`: "a model there is no more is said to be left out, and is not another" |
| R8 | A window without any curves left opens with Distance and Average Power, and loses its other settings | Medium | Yes | Fixed. Check in `ltm`: "a window without curves has none, and keeps its settings" |
| R9 | *Stack* on what is not bars was ignored by LTM. Converted, a line loses what is drawn on top of it, and sticks make the chart stacked | Medium | Yes | Fixed. `isStacked()`. Check in `ltm`: "only bars were stacked" |
| R10 | A formula in paces or minutes shows 4.75 and not 4:45 | Medium | Yes | Fixed. The axis is of minutes and seconds. Check in `ltm`: "a formula of a pace has minutes and seconds" |
| R11 | By time of day, all but a metric is at 00:00. The average of a metric is right where LTM's was not, which 11.4 does not list | Medium | In part | Fixed: what has a day and no time is not shown by time of day, as in LTM. The average of a metric is listed in 11.4. Check in `ltm`: "what has a day and no time is not all at midnight" |
| R12 | A best of speed is in mph for those who use imperial units, where LTM had kph, and keeps the old units as its name | Medium | In part | Fixed: the axis has the units of the values, which are those of the user. Listed in 11.4. Checked in metric units only |
| R13 | The units are written into the program of a curve. After a change of units or language the axis is wrong, and the curve is not known for what it is | Medium | Yes | Fixed. `ChartCurve::find()` leaves out the labels, and `relabel()` gives a chart those of now when it is opened and when settings change. What that takes is timed with R42. Check in `ltm`: "a curve is known for what it is when the language has changed" |
| R14 | Exporting while comparing saves the numbers from before, or an empty file | Medium | Yes | Fixed. It saves a column for each curve and subject. Check in `ltm`: "what is exported while comparing is all that is compared, by date" |
| R15 | A curve that is hidden in one chart of the sidebar is hidden in the next, if that has one of the same name | Medium | Yes | Fixed. `ChartSpec::chart` says that it is another chart. Check in `ltm`: "a curve that is hidden in one chart is not in the next" |
| R16 | BikeScore: its table has a decimal too many, a click on it has no column, and its title has no ™ | Medium | Yes | Fixed with R27. Check in `ltm`: "BikeScore is called as it is anywhere else" |
| R17 | A name the parser can't read gives a blank curve, and no message | Medium | No | Fixed. The name has to be read as one symbol, or the curve is said to be left out. Check in `ltm`: "one with a name that a formula can't have is said to be left out" |
| R18 | Curves without units each have an axis of their own. LTM had one for all | Low | No | Fixed. Check in `ltm`: "curves without units have the same axis" |
| R19 | A metric without units is converted to a formula, and has no control for the metric | Low | No | Fixed. Check in `ltm`: "a metric without units can be chosen" |
| R20 | The third and fourth axes start at 0 if their units are called something else than in LTM | Low | No | Fixed. Check in `ltm`: "the third and fourth axes fit what they show" |
| R21 | A formula that ends in a comment with `;` or `}` can't be read | Low | No | Fixed. Check in `ltm`: "and one that ends in a comment is read" |
| R22 | Zeros of a line of stress are left out. Likely | Low | No | Not a fault. LTM leaves them out too, unless it is bars (`createPMCData()`), and `ltm` compares all curves of stress with it |

## 2. Speed

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| R23 | Each click on a chart with a best opens the file of bests of every activity in its dates, and not only of the period | Medium | Yes | Fixed. `RideFileCache::bestOf()` keeps them, and a click asks only for those of its own period. Check in `ltm`: "the bests of a list are those of one" |
| R24 | Where the names of seasons and events go is worked out for each line in every frame | Low | No | Fixed. `ChartScene::levelLabels()`, once for each frame |
| R25 | A line that is smoothed is drawn a piece at a time, from samples in the spec, which 4.3 rules out | Low | No | Fixed. `SeriesSpec::drawn` is a `Dataset`, with gaps, and is drawn as any other line. Check in `ltm`: "a smooth curve goes through the points" |
| R26 | A chart that is shown is likely worked out three times when settings change. Older than M8 | Low | No | Not a fault. Counted, a chart is worked out once for a change of units and once for one of colors. Check in `ltm`: "a chart is worked out once when settings change" |

## 3. Shared components

Nothing here may be left without a reason and Mark's agreement (11.2).

| | Finding | Looked up | Status |
|---|---|---|---|
| R27 | What a formula calls a metric is in five places. With R16 | Yes | Fixed. `DataFilter::nameOf()`, `metricNamed()` and `parsedName()` |
| R28 | The places along the x axis are worked out five times, by rules that differ | Yes | Fixed. `UserChart::places()`. `lineUp()` makes them, and keeps its own as names can be there twice |
| R29 | What groups the curves is found in two ways, `UserChart::grouping()` and `periodOf()`, which differ if there are two | Yes | Fixed. `FormulaParameters::grouping()` |
| R30 | `chartHasUserMetrics()` reads a saved chart by itself, and not the filter of the chart | No | Fixed. It uses `UserChart::read()`, and looks at the filter and values too. Check in `parameters`: "a chart with a metric of the user's is known, from its formulas, filters and settings" |
| R31 | `LTMTrend2` is kept for one use, where GSL has `gsl_multifit_linear` | No | Fixed. `gsl_multifit_linear()`. `LTMTrend2` is only left for `LTMPlot`, and goes with it |
| R32 | `LTMTrend` is `gsl_fit_linear`. It is shared with the CP chart, `PDModel` and `DataFilter` | No | Stays until M10a (M9 when agreed, 29 December 2026): `CPPlot` is replaced there, and it is its largest user. `gsl_fit_linear()` for all of them then. Since M9 `CPPlot` does not use it, and `PDModel` and `GenericChart` do |
| R33 | In the engine, where a bar is among those beside it (three times) and where a label by a point goes (twice) | No | Fixed. `ChartScene::beside()`, `among()` and `labelAt()` |
| R34 | Five loops ask a filter of every activity | No | Fixed. `DataFilter::matches()`. `Perspective::filterlist()` keeps its own, as it is for the activities of some dates |
| R35 | `meanmax` and `dist` don't use `DataFilterRuntime::activities()`, which 11.4 says all do. `UserChartData` and `TreeMapWindow` have their own too | No | Fixed. They use `activities()`, and the two others `DataFilter::filtersOf()` |
| R36 | The models, and the series that have bests, are each listed twice | Models | Fixed. `DataFilter::models()` and `RideFileCache::meanMaxList()` |
| R37 | The popup with the activities is made in two places | No | Fixed. `LTMPopupWindow`. Check in `ltm`: "a cell of a TreeMap has its activities, again after they were closed" |
| R38 | Bounds of points by hand, for `QPolygonF::boundingRect()`, and `mix` for `std::lerp` | `mix` | Fixed. `QPolygonF::boundingRect()` and `std::lerp()` |
| R39 | Names of the periods, and how a date of one is written, are each in two places | No | Fixed for the names of periods: `FormulaParameter::periodName()`. How a date is written stays in two places, as an axis and a table do not write it alike |
| R40 | "These could not be converted" and the frame of a program are put together more than once | Yes | Fixed. `LTMConvert::chart()` and `ChartCurve::program()` |
| R41 | In the tests: `equal`, `total`, the checks of a converted window, the filter of the sidebar, and the making of a curve | No | Fixed. `common.h` has what more than one part needs, and `testRetiredLTM()` uses `becameTrend()` |

## 4. Tests

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| R42 | The time to select a chart in the sidebar has ten years for LTM and the current dates for a User Chart, and its limit is far above what was measured. The figures in 11.4 don't count until it is timed again | Medium | In part | Fixed. Both have the ten years, and are timed until they are drawn. *KPI Tracker* took 54 ms, as each date of an axis was looked up in the local time zone. It takes 22 now, and the check fails if any is slower than LTM. The figures in 11.4 are the new ones |
| R43 | No window that is converted has zones, a table, stacked bars or dates of its own | Medium | No | Fixed. Check in `ltm`: "a window with zones shaded has them" and the four after it |
| R44 | What is on top of a curve is only checked to be there. Kind, color, width and number of curves are not | Medium | No | Fixed. `drawnOtherwise()` compares color, width and number of trend lines, and color and number of marks. The kind was not, see F7. It showed that LTM did not draw the lowest where it had both, which is in 11.4 |
| R45 | `checks.tsv` was not written again after six commits, so new checks could stop running unseen | Medium | No | Fixed. Written again after a full run, and `--missing` also says when more were run than are listed |
| R46 | Year, all and time of day are compared with LTM for metrics only | Medium | No | Fixed for year and all. By time of day only metrics can be compared, as LTM had nothing real for the others |
| R47 | Not checked at all: user metrics when a chart is exported, names in old layouts, a click in the TreeMap, writing the CSV file, the popup with a best or several curves | Low | No | Fixed. In `ltm`: "a cell of a TreeMap has its activities", "the activities of a point have their bests", "a chart of a layout has the names of the user's language" and "the numbers of a chart are written to a file". User metrics are with R30 |
| R48 | All tests are of an athlete in English, with charts that have no field with a space. R2 to R4 could not show | Medium | Yes | Fixed for the conversion: `testAsSaved()` in `ltm`, with a translator of its own and a field with a space. All other parts are in English |

## 5. Documents

| | Finding | Status |
|---|---|---|
| R49 | `CHARTING.md`: T33 and T34, bands, saving the kind of a curve, what is checked, the limits of time | Fixed |
| R50 | `ARCHITECTURE.md` still has LTM for Trends, and none of the new files | Fixed. LTM is described as retired, with what replaces it |

## 6. The review of the fixes, 29 December 2026

The third step in 11.2. Two reviewers that did not write the fixes read `e67be70e7..2914c4050`: one for values and lifetimes, one for shared components, tests and documents. They ran nothing.

| | Finding | How bad | Status |
|---|---|---|---|
| F1 | From R13: `unlabelled()` leaves out all text in `parameters`, and so also the codes of the fields of a measure. If a field is replaced by another in the settings, a curve of it becomes one of another field without a word | High | Fixed. What is declared is compared by all but its labels, as `FormulaParameters::in()` reads it. Checks in `ltm`: "a measure is known in other units, and not when it had other fields", "so it is not made one of another field" |
| F2 | From R13: when the units change, the name of the y axis does, and its settings are lost (zero, plain, log, range, hidden) | Medium | Fixed. `UserChartSettings::relabel()` gives the axis its new name first. A range that was typed stays the same number, as it always has. Curves that shared an axis and don't any more each have its settings. When two axes become one, it has those of one of them. Checks in `ltm`: "an axis keeps its settings when the units change", "and so do two that were one" |
| F3 | From R28: the table and the export only have the places of the x axis of the first curve, so values of a curve with another x axis are lost. Found by both | Medium | Fixed. Each x axis has rows of its own, and those of dates share theirs. Checks in `ltm`: "a table has the values of curves with another x axis", "and those of the same day in one row", "nor are they hours, or left out, beside one that is grouped" |
| F4 | R14: with comparing on and nothing ticked, the export has the numbers from before | Low | Fixed. Check in `ltm`: "and nothing when none of it is ticked" |
| F5 | From R13: a label that the user wrote in a program of ours is replaced | Low | Kept, and in 4.5 of `CHARTING.md`: nothing tells such a label from a translation |
| F6 | From R14: the series of a comparison are kept twice, for an export only | Low | Fixed. They are worked out when they are exported, by `UserChart::subjects()`, and not kept |
| F7 | R44: which kind of trend line a curve is converted to is not checked, and the row says it is | Medium | Fixed. `drawnOtherwise()` compares the shape of each trend line with that of LTM, and a chart with one of each kind is among those compared |
| F8 | R41: `ltm.h` still makes curves by hand that `common.h` can, and the name of a metric is made by hand in four places, which leaves BikeScore out of the checks | Medium | Fixed. `ltmBest()`, `ltmSettings()`, `convertedWhole()` and `inFormula()` in `common.h`. BikeScore is in the checks now |
| F9 | R33: `drawValues()` still has the rule of `labelAt()` | Low | Fixed |
| F10 | R23: its check passes without the fix, as no reads are counted | Low | Fixed. What is kept is changed for the check: "and are not read from the files again" |
| F11 | R42: a time may be 1.5 times that of LTM and 1 ms, and the names of the checks say no longer. Bests with a filter are at that limit | Low | Fixed. The names say what is allowed: half as long again, and 1 ms |
| F12 | From R34: a filter with a range of its own is worked out again for each activity | Low | Fixed. `DataFilter::matches()` forgets what was kept once, before the first. No check, as only the time differs |
| F13 | R27: the sign in the name of BikeScore is still taken off by hand in five other places | Low | Fixed for three of the six, with `DataFilter::nameOf()` and the same sign. `SearchBox`, `FilterSimilarDialog` and the reading of old formulas in `DataFilter` have a name and no metric, or one with the sign as it is shown, and stay |
| F14 | English, or as it was translated, is decided in both `ChartNames::isMinutes()` and `means()` | Low | Fixed. `ChartNames::isUnit()` |
| F15 | A check in `host` depends on how busy the computer is, and one in `ltm` can pass on a curve that has no values at all | Low | Fixed. The pause is a second, and the curve has to have values by day |
| F16 | `CHARTING.md` 11.4 on smooth lines, `LTMTrend2`, the names of metrics, what is compared and what is not. `ARCHITECTURE.md` line 65 | Low | Fixed |

A third reviewer read these fixes on 29 December 2026. Nothing was serious, and all four findings are fixed: on a chart by time of day the rows of another x axis were called hours (from F3), the settings of an axis were lost when two curves shared it in one system of units and not in the other (F2),
places with a zero on another x axis were left out of a chart by day (F3), and nothing checked a comparison with one thing ticked.

## 7. The review of Part 19, 29 December 2026

Two reviewers read the removal of LTM: one the source, one the tests. That it can be left out at all was shown before, by comparing what was recorded with LTM itself.

| | Finding | How bad | Status |
|---|---|---|---|
| P1 | What LTM called its units is dropped from the translations by the `lupdate` that AppVeyor runs. In such a build R3 and R4 were back, for charts saved in another language | High | Fixed. They are named in `ChartNames::isUnit()`. Shown with `lupdate` on the German translation, as the tests build none |
| P2 | A chart on a page can't be added to the list in the sidebar any more | Medium | Fixed. *Add to Sidebar*. Check in `ltm`: "a chart on a page can be added to the list in the sidebar" |
| P3 | The values were recorded with metrics just worked out. Those of an athlete that was opened before are rounded, and five checks of `trend` failed | High | Fixed. `trend` and `ltm` start without saved metrics. Both pass on an athlete that was opened before |
| P4 | `checks.tsv` still had the number of checks from before | High | Fixed |
| P5 | Times are compared with recorded ones, so a busy computer makes only ours slower | Medium | Fixed in part. The fastest of a few runs counts. A slower computer still needs its own times |
| P6 | With another number of activities, 55 checks fail for want of a time, and nothing made the athlete with 3,002 | Medium | Fixed. One check says so, and `long.py` makes it |
| P7 | A metric that is added later fails for good | Medium | Fixed. It is named and left out, and the 379 there were have to be there. A chart of ours that is changed still fails, and needs a reason |
| P8 | "a filter of its own changes what LTM has" compared two recorded values, so it could not fail | Low | Removed, with the 42 values that only it read |
| P9 | A curve with nothing recorded was passed over, as only 100 of the 261 had to be compared | Low | Fixed. All of them |
| P10 | `ltm` after `zones` in one run compares other activities than were recorded | Low | Fixed. `baseline.py` refuses it |
| P11 | Leftovers: help texts of the old settings, includes, variables in the tests | Low | Fixed. `RideMetricFactory::metricType()` and `LTMOutliers::getXForRank()` have no user now, and stay, as they belong with those beside them |
| P12 | Documents that speak of LTM as if it was there | Low | Fixed. `CHARTING.md` says, at the start of section 2, of when it is |

A third read these fixes, and found nothing serious. Fixed: *Add to Sidebar* on a chart that shows what is selected there made it show the first of the list, and gave the copy the name of the page's chart. Checks in `ltm`: "and the page still shows it"
and "one that is a chart of its own is called what it is on the page". The saved metrics were only left out with `--part`. As with LTM, the action is also there in a dialog, where Cancel does not take back what it added.

From P3: the efforts of an activity that is open change when it is refreshed again. This is older than the charts, and is #5051.
