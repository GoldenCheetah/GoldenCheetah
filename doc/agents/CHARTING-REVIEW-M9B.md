# Review of M9b, The legend

31 December 2026. Three reviewers who did not write the code read what M9b changed: the legend and the scene, the group with the charts and tiles that hold it, and shared components only. Tracked by issue #4984. The procedure is in `CHARTING.md` 11.2.

**Status:** what was done, and in quotes the check that covers it. "Looked up" means that the code did what the finding says. Build 1 showed L22, T2 and T3.

## Behavior

| Key | Finding | Where | Looked up | Status |
|---|---|---|---|---|
| L1 | A series with nothing in what is selected has its average of the whole chart, under "Average of" the selection | `ChartScene::now()` | Yes | Fixed: with a selection only its own values count. "nothing in what is selected" |
| L2 | So it is with a pin where a series is missing: its value at rest under "At", or its value and not a difference under "From" | `ChartScene::now()` | Yes | Fixed: no number where there is nothing at the pin. "nor where it has nothing at the pin", "no difference from it" |
| L3 | Bars by date have 0 at rest when the dates go on past today, as a period with nothing in it is 0 and not missing | `ChartScene::rest()`, `UserChart` | Yes | Fixed: a series says until when there can be something in it (`SeriesSpec::until`), and a zero after the last activity is not its last, also when the period is over. "a zero that is still to come", and *bars*: "the last week is that with the last activity in it" |
| L4 | "On" a date is that of the latest series, also for a number that is from an earlier day | `ChartScene::legendEnd()` | Yes | Fixed: such a number says its own day after the name, and where there is no room to say so it has no number. "a number from an earlier day", "never under the day of another" |
| L5 | A chart saved as SVG has names and gauges, and no numbers | `ChartView::paintTo()`, `ChartPage::paintTo()` | Yes | Fixed: `drawWords()` of the legend, the scene and the group. "the numbers of the legend are in it" |
| L6 | A legend with words waiting that is not drawn again keeps its timer going, and redraws at 60 Hz | `Legend::pass()`, `ChartGroup::tell()` | Yes | Fixed: it says so once. "words that wait say so once" |
| L7 | With room for one entry, "N more" never shows another, and one that is hidden can't be brought back with the mouse | `Legend::choose()` | Yes | Fixed: one after the other when there is no room for two, also on a category axis and with names of any length. "with room for 1 a click still goes through all", "names of any length" |
| L8 | A chart that gets wider keeps the entries it had room for before | `Legend::choose()` | Yes | Fixed: they only stay while there is as much room as there was. "one that gets wider is as one that was so from the start", "stay when one is kept and a part is selected" |
| L9 | Lanes and rows: the scroll range is from before the legend changed its height, so the bottom can be out of reach | `ChartWidget::place()` | Yes | Fixed: it is worked out again when the legend is not as high as it was. No check of its own |
| L10 | Lanes and rows: the legend is not laid out again when the plots move for it, so their left edges can differ | `ChartGroup::arrange()` | Yes | Laid out until neither changes, in `ChartGroup::arrange()`. The room for labels goes by the longest value and not by the height, so it could not be made to happen, and the check for it passes without the fix |
| L11 | Selecting or zooming takes height for the bar or the strip, which can change the legend to its low form | `ChartScene::layout()` | Yes | Fixed: the height is that without them. "the same form selected and zoomed in", at 29 heights |
| L12 | The arrow keys are dead when the lane they were in is hidden. In part older | `ChartGroup::key()` | Yes | Fixed: they go to the nearest lane that is seen. "with the lane that the keyboard was in hidden" |
| L13 | The second of two quick clicks on the legend is lost, as it is a double click | `doubleClick()` of the scene and the group | Yes | Fixed: it is a click like any other. "the second of two quick clicks counts" |
| L14 | In compare, "On 37", which is a count of days and not a date. Months and years are not days either | `ChartScene::legendEnd()` | Yes | Fixed: "On" a day, and "At" for months and years, however they were grouped, for weeks of an axis, and for counts. Weeks that a program made can't be told from days. "it is only on a day", and *bars* |
| L15 | Units are not found for an axis with an English name in another language, or in another case, and are found for "Interval" and "lat", which are none | `ChartNames::isUnits()` | Yes | Fixed: one set of names, in English and translated, in any case when it is longer than two letters, without those that are not units. *bars*: "what is a unit" |
| L16 | On a log axis an average of 0 or less has a full gauge, and the pointer on one has no tick | `ChartScene::level()` | Yes | Fixed: it is empty. There is still no value at the pointer, as such a sample has no place on the axis. "a gauge that is log is empty for 0" |
| L17 | The keys of compare can go past the right edge, by up to half the gap between entries | `Legend::layout()` | Yes | Fixed. "the keys are inside it at any width" |
| L18 | A difference can be longer than the room for it, and a value of 1e300 is written out in full | `ChartScene::widestNumber()` | Yes | Fixed: room for the largest difference, and an exponent from 1e15. "there is room for the largest difference", "written with an exponent" |
| L19 | Letting go of a key leaves its series in front | `ChartScene::setKind()` | Yes | Fixed: the first series of its subject is in front again. "letting go of a key brings back what was in front" |
| L20 | Going from an entry straight to the y axis leaves the others grey until the next move, with no clock | `ChartScene::move()` | Yes | Fixed: the legend comes before the axis. "what was pointed at in it is let go of over an axis" |
| L21 | Leaving the legend from "N more" makes the next entry answer after 60 ms and not 250 | `ChartGroup::move()` | Yes | Fixed: `Legend::within()`. No check of its own |
| L22 | A curve of bests along plain seconds has an average, "Average of 1199", as only a log axis is taken for durations. Found in the recordings (*Bests*, compared) | `ChartScene::resting()` | Yes, in the picture | Fixed: only along time or distance (`SeriesSpec::passes`), and never in Trends, where nothing goes by. A script with plain numbers along x has a number once it is pointed at. "along plain numbers there is no average", and four in *bars* |

## Speed

| Key | Finding | Where | Looked up | Status |
|---|---|---|---|---|
| S1 | A selection in which a series has no values is measured again on each call | `ChartScene::stats()` | Yes | Fixed: it is kept, also when there is nothing |
| S2 | Moving a zoomed chart measures every series for each frame, and fits a line that is not used. To be timed on the longest ride | `ChartScene::rest()` | Yes | Fixed: no line is fitted for it. Seven series of the longest ride take 1.3 ms of CPU for a frame, all in |
| S3 | Each axis is looked for in all metrics each time a chart is described | `ChartNames::isUnits()` | Yes | Fixed with L15 |
| S4 | The entries are made again for each layout, and depend only on the spec | `ChartScene::describe()` | Yes | Fixed: the widest texts are found once for each spec |
| S5 | Values are worked out for the base and for the overlay. To be timed | `ChartScene::values()` | Yes | Timed, and left: a move of the pointer over seven series takes 0.3 ms of CPU, all in |

## Written twice

| Key | Finding | Where | Looked up | Status |
|---|---|---|---|---|
| R1 | The rules of the legend are in the scene and in the group, and differ: which series a number is of, ranks, what a click does, what is greyed | `ChartScene::values()`, `ChartGroup::values()`, `press()`, `pressLegend()` | Yes | Fixed: one version in `ChartScene`, for one chart or for lanes: `off`, `keeps`, `kind`, `best`, `ranks`, `values`, `act`, `entries`. Escape lets go in all lanes |
| R2 | The places and widths in the legend are worked out in layout and again in each draw | `Legend::nameWide()`, `flow()`, `choose()` | Yes | Fixed: `Box` has them, set once in layout |
| R3 | `unit` and `units` of an axis are joined in the same way in two places | `ChartScene::describe()`, `now()` | Yes | Fixed: `AxisSpec::in()` |
| R4 | Small pairs: fewer decimals, how long a stretch is, what is selected along x, where the pointer is in words, the widest text of a value | `ChartScene.cpp` | Yes | Fixed: `rounded()`, `longer()`, `withMore()`, `across()`, `placed()`, `selected()`, `where()`, `dated()` |
| R5 | Small pairs: how many are in a row, the place of the legend, whether there is one for all | `ChartGroup.cpp`, `ChartWidget::place()` | Yes | Fixed: `each()`, `legendRect()`, `joined()` |
| R6 | A second clock beside the one of animations | `ChartGroup::pass()` | Yes | To stay. The other redraws everything while it goes, and words only need the overlay |
| R7 | Sizes and strengths are constants of the legend | `Legend.cpp` | Yes | For M13, which puts them in the theme |

## Checks

| Key | Finding | Where | Looked up | Status |
|---|---|---|---|---|
| T1 | Checks that pass without what they check: where the ticks are with a pin, the average of a selection and of what is seen, whether there are any dots, whether a script has a legend at all | `legendtests.h` | Yes | Fixed: each compares with what is worked out from the ride |
| T2 | "Click an eye" hides without a click for lanes and rows | `baseline/engine.h` | Yes | Fixed: it clicks the eye of whichever legend there is |
| T3 | Whether lanes fit leaves out the height of the legend | `baseline/engine.h` | Yes | Fixed |
| T4 | Not covered: narrow to wide, room for one, keys at the edge, a log y axis, series with other last days, the height at which the form changes | `legendtests.h` | Yes | Added |

## Found when the fixes were read again

By two reviewers who did not write them. Each was looked up in the code before it was changed. The new checks of the engine fail without the fixes.

| | Finding | Where | What was done |
|---|---|---|---|
| F1 | "N more" can make all of the legend go, for good, when the next name is longer than the first (from L7) | `Legend::choose()` | Fixed: one alone is made as narrow as it has to be. "names of any length" |
| F2 | The entries that are there change when a part is selected, and in lanes at once (from L8) | `Legend::layout()` | Fixed. "stay when one is kept and a part is selected", "and in lanes" |
| F3 | From an entry straight to the axis, how much there was of each value is that of one series on the axis of another (from L20) | `ChartScene::move()` | Fixed. "let go of over an axis" |
| F4 | Zoomed in on where a series has nothing at the end, its number can be under a later day (L4, in part) | `Legend::write()` | Fixed: it has no number there. "it has both or neither" |
| F5 | In lanes that are compared, a key that is kept does not say what the numbers are of once a subject is. Older | `ChartScene::keptKind()` | Fixed. "of the key that is kept" |
| F6 | The check for the largest difference passes without its fix (L18) | `legendtests.h` | Fixed, with a longer number. It fails without it |
| F7 | A bar chart that groups months in its program says "On", as *Trend* does (L14, in part) | `UserChart` | Fixed: how the dates are grouped is found in one place, for that and for the labels. *bars*: "month of the program" |
| F8 | In Trends a curve along durations has an average when its axis is not log (L22, in part) | `UserChart` | Fixed. And one curve that says it is along durations says it for all that are along them with it |
| F9 | The last date that is not after another was worked out in two ways | `lastUntil()` | Fixed: `UserChart::before()` |
| F10 | On a page of tiles the check of the words in an SVG would nearly always pass (L5) | `baseline/engine.h` | Fixed: it looks for each as a text, on the tiles that can be seen |
| F11 | Compared rides along a distance of another name have no average, and one ride has | `GenericChart` | Fixed: also when there are moments |
| F12 | Nothing checks until when there can be something, of what is compared | `baseline/compare.h` | Added |
| F13 | The check of the last week goes by planned activities too, and the one that clicks an eye does not say when there is none | `baseline` | Fixed |
| F14 | On a scatter, away from any point, a screen reader is no longer told where the pointer is | `ChartScene::sentence()` | Fixed |
| F15 | What the entries are, and what is around the legend when it is drawn, were in two places. `near` is a name that Windows takes | `ChartScene`, `ChartGroup` | Fixed |
| F16 | An average of less than 1 has up to 3 decimals, and had 2 | `rounded()` | Kept, as markers have, and listed in CHARTING.md |

**Read a third time**, only what was changed for these, by the same two:

| | Finding | Where | What was done |
|---|---|---|---|
| G1 | A curve with nothing in it, as one of intervals when none is selected, takes the average away from all others along the same axis (from F8) | `UserChart` | Fixed: it only says that it is along durations when there is something along them. *bars*: "one with nothing in it does not take that from the others" |
| G2 | The entries change when it is zoomed in, as the plot is a little wider with other labels under it (F2, in part) | `Legend::layout()` | Fixed: they stay while there is no room for another. "and when it is zoomed in" |
| G3 | They change on a click where there is no room for the right end (F2, in part) | `Legend::choose()` | Fixed. "and with no right end" |
| G4 | Up and down do nothing in a lane that has none of the key that is kept (from F5) | `ChartScene::nextFront()` | Fixed. "still go from one to the next in a lane without it" |
| G5 | What is under the legend of lanes is not drawn (from F15) | `ChartGroup::draw()` | Fixed. Nothing showed because of it |
| G6 | The check of F12 passes when nothing says until when | `baseline/compare.h` | Fixed |

## Seen in the pictures of build 2

No reviewer and no check had found these.

| | Finding | Where | What was done |
|---|---|---|---|
| H1 | With 24 curves each had a number and no name, as the number had room for decimals that it can't have | `Legend::flow()`, `ChartScene::widestNumber()` | Fixed: whole numbers have no room for decimals, and an entry has room for some of its name, or it is under "N more". "each of many has a name" |
| H2 | "Dec ..." at the right of bars by month, as its room was that of the name with the most letters and not of the widest | `ChartScene::findWidestEnd()` | Fixed. "there is room for what is at the right" |
| H3 | The check that lanes which fit don't scroll took them to start at the top, and they start under the legend | `baseline/engine.h` | Fixed |
