# Review of M10, AllPlot and small charts (#4984), 1 January 2027

The first of the three steps in 11.2 of `CHARTING.md`, *Review, fix, review*. Three reviewers that did not write the code read the work on top of `a3979f43e`: one the activity chart against the old AllPlot, one the map, the wizards, the engine and what was removed,
and one only for shared components. They ran neither the program nor the tests. Mark said on 1 January 2027 to fix all of it as proposed, which settled those that were his. Findings from the first build, its checks and its recordings are here too.

**Status:** *Open* is to be done, and says what is proposed. *Fixed* is done, and says which check covers it. *Mark* is for Mark to decide. **Looked up:** whether it was looked up again in the code by someone other than its reviewer.
An item that was not is looked up before it is fixed. Do not delete anything. M10 is not squashed while anything is open.

## 1. What is shown

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| V1 | With imperial units, temperature, torque and headwind are converted and their axes still say °C, N and kph. In metric torque says N, not Nm. `RideFile::unitName()` has never had them | High | New | Yes | Fixed: `RideFile::converted()`, `unconverted()` and `convertedUnit()`, used by `unitName()`, `DataFilter` and the table. Core temperature stays in °C, as it always was. **Check:** `activity`, described |
| V2 | Alt/Slope: the last section, which isn't finished, is a solid black block. An activity shorter than one section is all black | High | New | Yes, in the picture | Fixed: nothing is under the last section. **Check:** `activity`, described |
| V3 | Compared by series: an interval with nothing for a series of the user is drawn with the values of the first interval. If the first has none, the series is missing for all | High | New | Yes | Fixed: the series come from all of them, and each has its own or none. **Check:** `activity`, described |
| V4 | Compared by series: a sensor that one interval lacks is a line at 0 for it | Medium | New | Yes | Fixed: left out for that interval. **Check:** `activity`, described |
| V5 | Compared, one plot for each: the x axes differ, so 5 and 20 minutes are as wide | Medium | New | Yes | Fixed: all end where the longest does. **Check:** `activity`, described |
| V6 | By distance without distance, or by time without times, all is one vertical line at 0 | Medium | New | In part | Fixed: nothing is described, so the chart is blank. **Check:** `activity`, described |
| V7 | The zoom is kept for another activity of the same length | Medium | New | Yes | Fixed: the zoom is kept only for the same activity. **Check:** `activity` |
| V8 | What is filled is filled to the bottom of its axis and not to 0, so W'bal below 0, slopes and accelerations look wrong | High | New | Yes, in the picture | Fixed: `whole` in the table, for altitude only. **Check:** `activity`, described |
| V9 | Lanes always start from 0, or -10, where they fitted the data: heart rate, speed and haemoglobin are flat | High | New | Yes, in the picture | Fixed: a lane fits its data, with the limits of the table. **Check:** `activity`, described |
| V10 | Altitude is drawn over the other curves and not behind them | High | New | Seen in the picture | Fixed: `SeriesSpec::behind`. **Check:** `lines` of the engine, and `activity` |
| V11 | Altitude isn't filled with its own colour, `CALTITUDEBRUSH` | Low | New | No | Fixed: `under` in the table. **Check:** `activity`, described |
| V12 | Compared, the line of Alt/Slope loses the colour of its interval, and the areas cover each other | Medium | New | Yes | Fixed: a line in the color of the interval, and no area. **Check:** `activity`, described |
| V13 | Slopes of 4 to 5% are green, and were blue | Low | New | Yes | Fixed: as before. **Check:** `activity`, described |
| V14 | The plots of all of an activity (100 pixels) and of the map and the Split wizard are laid out 225 high, so they scroll and their lower part is out of view. They also have a grid | High | New | Yes, in the picture | Fixed: `ChartWidget::setFits()`, and no grid. **Check:** `activity` |
| V15 | With time of day along x, lengths of time are written as times of day: 10 minutes selected of an activity from 09:00 says 09:10:00 | High | New | Yes | Fixed: `ChartScene::length()`. **Check:** `lines` of the engine |
| V16 | With time of day, ticks aren't at round times | Medium | New | No | Fixed: rounded with the start added. **Check:** `lines` of the engine |
| V17 | The map never draws the stretch that is selected, on OSM or Google. The scripts were always wrong, which the temporary interval hid | High | Old, seen only now | Yes | Fixed: both scripts, and what is drawn does not take the mouse. **Check:** none for the scripts, as the page is from the web. To be looked at on both maps |
| V18 | Pointing at any interval clears what is selected on the map | High | New | Yes | Fixed: drawn in front, and the selection stays. **Check:** `activity` |
| V19 | The map and its host disagree about what is selected, in three ways: the same activity drawn again, another chart that selects, and another activity while the map is hidden | High | New | In part | Fixed: `RideMapWindow::forget()` is the only way, and tells the host. **Check:** `activity` |
| V20 | A stretch selected elsewhere is lost if the map's page is still loading, and comparing leaves the bar there | Medium | New | In part | Fixed: `pageReady()` draws it. Comparing forgets it. **Check:** `activity`, but for the page |
| V21 | A button let go of outside the map leaves the drag going, into the next activity | Medium | Old | In part | Fixed: `reset()` with the activity, and the scripts give the buttons. **Check:** `activity`, but for the scripts |
| V22 | The Split wizard shows no marks for an activity without power, heart rate or altitude, as a pool swim | Medium | New | Yes | Fixed: there is always a time axis. **Check:** `activity` |
| V23 | After any setting is changed, or the slider moved, what is selected or pointed at on other charts no longer agrees | Medium | New | Yes | Fixed: `forget()` in the window, each time it is drawn. **Check:** `activity` |
| V24 | A line dragged from the x axis is placed wherever the button is let go of, even over the legend or outside | Low | New | In part | Fixed: only over a plot. **Check:** `lines` of the engine |
| V25 | The stack width is 15 and was 20, and a width that isn't in the list becomes 15 and not the next one up. By distance a third of it is no longer a whole number | Medium | New | Yes | Fixed: all three as before. **Check:** `activity`, described (distance). None for the width |
| V26 | A zone of a series of the user that is written with a name before it is lost. Calibrations aren't drawn when power is hidden | Low | New | No | Fixed: both as before. **Check:** `activity`, described (zones). None for calibrations |
| V27 | An interval that is renamed keeps its old name on charts, as `ChartHost` isn't told | Medium | New here, old in `ChartHost` | Yes | Fixed: `ChartHost` listens to it, and waits until all that changes at once has. **Check:** `activity` |
| V28 | In the Merge and Split wizards the plots can be zoomed and selected in, which their sliders don't know of | Low | New | No | Fixed: `ChartGroup::setStill()`. **Check:** `lines` of the engine |
| V29 | After a change of language the names of the series stay in the one before | Low | New | No | Fixed: `title()` translates it. **Check:** none, as the tests have one language |
| V30 | A new AllPlot has no power until its setting is changed. The new one has | Low | Old | Yes | No change: the new one is right |
| V31 | Compared, with a plot for each interval, nothing says which interval a plot is of. The old one did not either | Low | Old | Yes, in the picture | Fixed: its name is the title of its plot. **Check:** `activity`, described |
| V32 | With many lanes, a y axis can have 0 as its only number, so power and W'bal have no scale. Seen in the recordings of the second build, which has it | Medium | New | Yes, in the picture | Fixed after the second build: closer together when there are fewer than two and they don't touch. **Check:** `lanes` of the engine |
| V33 | In the settings, the list for Alt/Slope has no label, so *Slope*, which is a series of its own, looks like what turns it off. Found by Mark in the second build | Low | New | Yes | Fixed after the second build: labelled, as before. **Check:** none |
| V34 | A lane that is hidden in the legend comes back when a series above it is turned on or off, as what is hidden was kept by the place of the lane. In User Charts with lanes too. Looked for after Mark saw altitude come and go in the second build | Medium | Old, in the engine | Yes, with a check | Fixed after the second build: kept by series, `ChartGroup::toggled()`. **Check:** `lanes` of the engine |

## 2. What the old one had

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| L1 | Intervals that are selected in the sidebar aren't shaded | High | New | In part | Fixed: shaded, with the lines of intervals on or off. **Check:** `activity`, described |
| L2 | The line with Tau, CP, W', the matches and the lowest CP | Medium | New | Yes, in the picture | Kept (Mark, 1 January 2027): `note` in the table, as text with the legend. **Check:** `activity`, described |
| L3 | Pace beside speed for runs, swims and rowing | High | New | Yes | Kept (Mark, 1 January 2027): `also` in the table, said beside the speed. **Check:** `activity`, described |
| L4 | Pointing at the plot points at the shortest interval there, in the sidebar and on the map. Only the setting that turns it off was dropped | Medium | New | Yes | Kept (Mark, 1 January 2027): `pointAt()`. Not when comparing, or when intervals are selected. **Check:** `activity` |
| L5 | The figures written on the sections of Alt/Slope | Low | New | No | Dropped (Mark, 1 January 2027). **Check:** none |
| L6 | Nothing is drawn across a pause of more than 3 minutes, for power and the series of the user | Medium | New | In part | Kept (Mark, 1 January 2027): `pauses` in the table, and `ActivityData::drawn()`. **Check:** `activity`, described |
| L7 | The first seconds of what is smoothed. The large plot and the stacks always drew them, as the mean of the samples there were so far. Only the small plot of all of it, and comparing, left them out | Medium | New | Yes | Drawn (Mark, 1 January 2027), as the mean of the samples so far. **Check:** `activity`, described, and old against new |

## 3. Shared components

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| S1 | `present` of each entry repeats `RideFile::isDataPresent()` | Medium | New | Yes | Fixed: `present` only where it is not that of the type. **Check:** `activity`, described |
| S2 | `converted()` repeats a conversion in `DataFilter`, and km to miles is written by hand in five places | Medium | New | Yes | Fixed: see V1. **Check:** `activity`, described |
| S3 | Linking and *Keep as interval* are wired as in User Chart, and the words are in three places | High | New | In part | Fixed: `ChartHost::actions()` and `act()`. **Check:** `linked`, `activity` |
| S4 | Power zones as bands are made in User Chart too | High | New | No | Fixed: `Zones::getZoneBands()`. **Check:** `zones` |
| S5 | The widths of rows are in User Chart too | Medium | New | No | Fixed: `ChartWidget::rowWidths()` and `addRowWidths()`. **Check:** `activity` |
| S6 | The slider that picks a part of the x axis is in the Merge wizard too | High | New | In part | Fixed: `RangeSlider`. **Check:** `activity`. None in the wizard |
| S7 | Chart code names series outside the table: which have zones, which lines can be dragged, the limits of body temperature, and 50 for balance | Medium | New | Yes | Fixed: `zoned`, `lines`, `from`, `to` and `fits` in the table. `SmallPlot` chooses three. **Check:** `activity`, described |
| S8 | `ReferenceLineDialog` and `ExhaustionDialog` are nearly the same, and the same change was made in both | Medium | Old | In part | Fixed: `ReferenceLineDialog` is for both. Each lists its own kind only, where deleting the first of one could delete one of the other. **Check:** `activity` |
| S9 | Smaller repeats: the seconds in a week, the name of W'bal, the unit of distance, the type along x, a copy of `UserData`, and the value on an axis at a point | Low | New | In part | Fixed: one each. What `ActivityChart` has of a subject stays apart from `ChartSubject`, as it has the data and the series of the user. **Check:** `activity`, described |

## 4. Speed

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| P1 | When comparing, every change of a setting reads and smooths every interval again | Medium | New | Yes | Fixed: kept by the id of each. **Check:** none |
| P2 | The map makes its highlight again at each mouse move on another chart | Medium | New | Yes | Fixed: `light()` does nothing when it is the same. **Check:** `activity` |
| P3 | A series of the user with zones, on noisy data, can be drawn in tens of thousands of pieces | Low | New | No | Fixed: what is drawn in one color is a pixel wide at least. The worst case took 35 ms a frame, and takes 5.5. **Check:** `lines` of the engine |

## 5. Tests, documents and what goes

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| D1 | No check has the map, its bridge, `SmallPlot` or a wizard. Comparing, imperial units, time of day, no distance, one sample and a renamed interval aren't checked | High | New | Yes | Fixed: 83 checks in `activity`, and 11 more in the engine. The Merge wizard has none, as it needs files to merge |
| D2 | Old against new covers the 21 series that the test activity has. The other 16, and the power phases, aren't compared | High | New | Yes | Fixed: filled in, in memory. **Check:** `activity` |
| D3 | The check of a layout with a TreeMap would pass without the code | Medium | New | In part | Fixed: a layout that is loaded has one before others. **Check:** `trends host` |
| D4 | Six checks in `saved` expect the three settings that M10 drops | Low | New | Yes | Fixed: in the list. **Check:** `saved` |
| D5 | Dead: `LTMPopup::setData()` of TreeMap, `Options::scale`, unused includes. Out of date: `ARCHITECTURE.md` and three places in `CHARTING.md` with TreeMap, a comment in `ChartHost` | Low | New | Yes | Fixed: removed or corrected. **Check:** none |
| D6 | To go with `AllPlot`: its include in `DataProcessor.cpp`, the gapped curve in `contrib`, `GC_SHADEZONES`, two help texts, and "Selection #" in `Route.cpp`, which needs what `keep()` calls them | Medium | Old | In part | Fixed: gone with the old files. The two help texts are on the two tabs they were written for. `Route.cpp` goes by both names |

## 6. Review of the fixes

Two reviewers that did not write them, one only for shared components. They read the code, and ran nothing. Before the second build.

| | Finding | How bad | Status |
|---|---|---|---|
| F1 | With the pointer in an interval, other charts showed that and not the stretch that is selected. Caused by L4 | Medium | Fixed: nothing is pointed at while there is a selection. **Check:** `activity` |
| F2 | Map: a drag that goes back to where it began selected no length of time, which could be kept | Low | Fixed in `finishSelecting()`. **Check:** `activity` |
| F3 | Map: what was drawn before the page had its map was lost until it was loaded again | Low | Fixed: nothing is drawn until `pageReady()`. **Check:** `activity`, but for the page, which is from the web |
| F4 | By series, calibrations were on lanes that never had them, and not on those of TISS | Low | Fixed: `calibrated` in the table. **Check:** none |
| F5 | The dialog for lines added an empty one for a value of 0 | Low | Fixed: nothing is added. **Check:** none |
| F6 | Five of the new checks were wrong, and six could not fail or proved little | Medium | Fixed |
| A1 | `WPrime` has its distances in the unit there was when it was worked out. After a change of units W'bal was along another distance than the rest | Medium | Fixed: it has km, and who draws it converts. **Check:** `activity`, described |
| A2 | Pace was worked out a second time beside `PaceZones` | Medium | Fixed: it is used, with `rowingPace()` shared with Critical Power. **Check:** `activity`, described |
| A3 | `ReferenceLineDialog` named series | Medium | Fixed: it goes by the table. **Check:** `activity` |
| A4 | The part of the x axis that a slider picks, and a plot that is only to be looked at, were written two and three times | Low | Fixed: `ActivityChart::part()` and `ChartWidget::setStill()`. **Check:** `activity` |
| A5 | The least that counts as a match was in three places | Low | Fixed: `WPrime::leastMatch`. **Check:** `activity`, described |
| A6 | The formulas of the user were read again at each redraw | Low | Fixed: kept with the samples. **Check:** `activity` |
| A7 | The colors under slopes and zones are worked out at each description | Low | No change: it is one pass over the samples. What took the time was P3 |
| A8 | The map had the id of *Keep as interval* by hand | Low | Fixed. **Check:** none |
| A9 | `valueAt()` was repeated three times | Low | Fixed. **Check:** the engine |
| A10 | `RideFile::removeExhaustion()` is no longer used | Low | Fixed: gone |

## 7. Review after Mark's testing

One reviewer that did not write it, of V32 to V34, what was deleted and the smoothing. Before the third build.

| | Finding | How bad | Status |
|---|---|---|---|
| G1 | With smoothing corrected, a gap between samples of a second more than it is smoothed over was drawn as 0, where it was not before | Medium | Fixed: it has the value before. **Check:** `activity` |
| G2 | Four strings, the line with Tau, CP and W', were only found by `lupdate` in the old files, and would have lost their translation | Medium | Fixed. **Check:** none |
| G3 | V34 was not fixed when comparing with a plot for each: what is hidden went by the place of the plot, and went from one interval to another when the first was taken out | Medium | Fixed: by plot. **Check:** the engine, `lanes` |
| G4 | What is kept in front in a legend went by lane too | Low | Fixed. **Check:** the engine, `lanes` |
| G5 | What is hidden in the legend is shown again after an activity that does not have it | Low | Known, and always so: a chart does not know whether a series is missing or was turned off. For M13 |
| G6 | `mphToPace()` is no longer used. Nor is `LTMCanvasPicker::pointClicked` | Low | The first is gone. The second goes with M10a, as Critical Power has the rest of it |
| G7 | One new check could not fail | Low | Fixed |
| G8 | The checks against the old chart are gone with it. Five series are worked out a second time in `activity`, and the others only have to be there. Their values were last compared on the second build, and the recordings have only those that ChartTest has | Medium | Mark: proposed to keep the values of all of them in a file, as `was.json` is for M7, with the first build of M10a |
