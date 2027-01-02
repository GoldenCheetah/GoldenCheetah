# Review of M12, Python and R charts on the Overview (#4984), 31 December 2026

The first of the three steps in 11.2 of `CHARTING.md`, *Review, fix, review*. Three reviewers that did not write the code read the work on top of `2fd0b9f1d`: one for what users get, what is saved, values, tests and documents, one only for shared components,
and one for threads, locks, lifetimes and speed. They ran neither the program nor the tests.

**Status:** *Open* is to be done, and says what is proposed. *Fixed* is done, and says which check covers it. *Mark* is for Mark to decide. **Looked up:** whether it was looked up again in the code by someone other than its reviewer.
An item that was not is looked up before it is fixed. Do not delete anything. M12 is not squashed while anything is open.

## 1. What is shown and saved

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| V1 | An R tile whose script draws nothing keeps the plot of the activity before, and records whatever R's one device holds, which may be of another tile. Found by two reviewers | High | New on tiles, old in a window | Yes | Fixed: `RPage::begin()` empties the page before each run, and `isDrawn()` says whether it was used. Check: *a tile draws for one activity* and the two after it |
| V2 | A script tile gives its chart the number of a colour and not the colour, so the chart has a wrong background and the wrong text colour. No check has a tile with the colour that a new one gets | High | New | In part | Fixed: `RGBColor()`. Check: *a chart has the colour of its tile*, in the light theme only |
| V3 | R's own graphics have the colours of the theme only if there is an R window, as its console is what tells R. With tiles alone they have those R started with | High | New | In part | Fixed: `RScript::setTool()` tells R before each run, which acts only when a colour is another. No check, only read |
| V4 | A `"` in the name of any tile makes the saved Overview unreadable, and all its tiles are lost at the next save | High, rare | Old, and in the new tiles | Yes | Fixed: `Utils::jsontext()`, also for the units of a KPI. Check: *and quotes in the name of a tile* |
| V5 | A tile in Activities isn't told of a selected interval, edited samples or a changed filter, and a window is | Medium | New | In part | Fixed: it asks again on the four changes of `Context` that a window follows. No check, only read |
| V6 | HRV Trends over *All Dates* has a place for every day of 100 years | Medium | New | In part | Fixed: only days with activities have a place. Check: *and so is the load of each day* |
| V7 | Tri Mix and HRV Trends leave out the filter of the perspective, which the scripts applied | Medium | New | When fixed | Fixed: `pagefilter` in both. No check with a filter on the page |
| V8 | A chart imported into a build without Python or R loses its script. A layout doesn't | Medium | Old, but M12 says it is kept | Yes | Fixed: `ChartProperty` keeps a blank type, and all three that write a chart protect its value. Check: *a layout is read and written the same*. None for a `.gchart` |
| V9 | SS-SR when comparing: the lines of the zones are drawn again for each interval, in its colour | Medium | New | No | Mark: left to M13, with the band |
| V10 | SS-SR rounds the length of the pool to a metre, so 25 yards is 0.6% out | Low | New | When fixed | Fixed: rounded to 2 decimals. Check: that of 25 m, none in yards |
| V11 | An unknown tile with a typed `\n` in it is changed when it is saved | Low | New | When fixed | Fixed: `Utils::jsonescape()`. Check: *a tile that isn't known is kept as it was* |
| V12 | A build without Python still offers a Python chart, which a build with Python takes for a web chart | Low | New | When fixed | Fixed: neither is in the list of a build without it. Compiled only |
| V13 | The settings of a tile closed by Esc or the title bar don't run the changed script | Low | Old | When fixed | Fixed: `OverviewConfigDialog::done()`. No check, only read |
| V14 | A script for R's own graphics pasted in a new tile draws nothing and doesn't say that *Use GC charts* is on | Low | New | When fixed | Fixed: it says to turn it off. No check, only read |
| V15 | The filter of a tile is saved and never used | Low | New | Yes | Fixed: with S3 and S4. Check: *and the script the filter of its tile* |
| V16 | A Python window in Trends doesn't follow the filter of its perspective, and an R window does | Low | Old | When fixed | Fixed. No check, only read |
| V17 | A chart window of a type that a build doesn't know is lost from a layout. Only tiles are kept | Low | Old | When fixed | Mark: kept too. Fixed: `newGcWindow()` gives a layout an empty window that holds what was saved, but for a setting that has the name of a property of every `QWidget`, as `size`. Check: *with a chart that isn't known, and its settings* |

## 2. Shared components

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| S1 | HRV Trends has the same block of formula in four series, and SS-SR in two | High | New | When fixed | Fixed: `curve()`. *Reading* is now the second series, as the others use what it worked out. Checks: those of each line in `shipped.h` |
| S2 | R and Python hand a curve over as 17 to 19 values, where `addCurve(GenericSeriesInfo)` is there | High | Both | Yes | Fixed: both hand over a `GenericSeriesInfo`, and the two long versions are gone |
| S3 | Script tiles have a settings widget of their own, beside the one that is for all tiles. Their colour and filter can't be set | High | New | In part | Fixed: `OverviewItemConfig` |
| S4 | The filter of the page is worked out on the GUI thread for each run of each script, and not taken from `ChartSpace::filters()`. Found by two reviewers | High | New | Yes | Fixed: a tile takes `ChartSpace::filters()`, and a script gets a `FilterSet` and no perspective. This changes numbers, see below |
| S5 | The Python and R consoles are copies of each other, and M12 added the same to both | High | Both | When fixed | Mark: one console now, and the windows in M13. Fixed: `ScriptConsole` |
| S6 | The wait before R's graphics are laid out again is written twice | Medium | Both | When fixed | Fixed: in `RScript` |
| S7 | Whether a tile can be seen is worked out in three places | Medium | New copy | When fixed | Fixed: `ChartSpaceItem::inSight()` |
| S8 | The filters of a script are put together by the same three lines in five places | Medium | Both | When fixed | Fixed: `filtersOf()`, one in each language |
| S9 | The dates for "all" have day and year the wrong way round, and only work as they are invalid | Medium | Old, copied | Yes | Fixed: that code is gone, with S4 |
| S10 | Esc is handled by the perspective, both charts and both consoles, and a filter in both charts is on the wrong object | Medium | Both | When fixed | Fixed: only the perspective and the console handle it |
| S11 | `PythonEmbed::cancelled` is written and never read | Medium | New | Yes | Fixed: it is gone |
| S12 | An include and a declaration that nothing uses | Low | New | When fixed | Fixed |
| S13 | What a script said is taken apart and joined again by each caller, in two ways | Medium | New | When fixed | Fixed: one text |
| S14 | Which tiles are a chart is a list of three types, though a tile knows | Low | New | When fixed | Fixed: `item->charts` |
| S15 | The tile asks five times whether its script is one of R | Medium | New | When fixed | Fixed: `ChartScript` has virtual functions for it |
| S16 | The steps to evaluate R and catch its errors are written twice | Medium | Both | When fixed | Fixed: `RScript::evaluate()` |
| S17 | The result of a formula is kept and put back by hand, under a lock that is public for that | Low | New | Yes | Fixed: each run has its own result |
| S18 | A fourth way to catch up when seen | Low | New | No | M11, with the other three |
| S19 | Tri Mix isn't the kind `breakdown` that the plan says, which can't do it | Low | New | No | The plan is corrected |
| S20 | Percent encoding is a third way to protect text | Low | New | No | Mark: kept, as the two others change a typed `\n` |
| S21 | `.then()` could replace a `QFutureWatcher` | Low | New | No | No change: nothing else here uses it |
| S22 | The unknown tile is in the file for scripts | Low | New | When fixed | Fixed: in `OverviewItems.cpp` |
| S23 | Both ways of closing ask the queue in the same two steps | Low | New | Yes | No change: the common part comes too late |
| S24 | `annotate` does nothing in either language, and R reads its arguments | Low | Old | No | M13, with annotations |
| S25 | Two headers include `RCanvas.h` and don't use it | Low | Old | When fixed | Fixed |

## 3. Threads, lifetimes and speed

T6 and T7 are S4 and V1. One more finding is old, and is #5057.

| | Finding | How bad | New or old | Looked up | Status |
|---|---|---|---|---|---|
| T1 | The lock that formulas and chart scripts share is held for the whole of a script. A `python()` formula on the GUI thread waits for all of it, and so does stopping a refresh of the metrics. With a script that never ends, the program hangs. Before, they took turns | High | New | Yes | Mark: no shared lock. Fixed, with one correction: formulas still have a lock among themselves, as two that take turns inside one `$$` or global would mix their values. It is never waited for with the GIL held, and scripts never take it. Check: *a formula doesn't wait for the script that runs* |
| T2 | A search filter holds the lock of the parser while everything that follows it is told. A script that asks for a filter then waits for that lock with the GIL, and the GUI for the GIL | High | Old, now wider | Yes | Fixed. No check, as it takes two threads at the right moment |
| T3 | Esc doesn't stop a line typed in the R console, and nor does closing the athlete. Found by two reviewers | High | New | Yes | Fixed: `ScriptConsole::stop()`, and the queue knows which athlete a line is of. No check, only read |
| T4 | A script that can't be stopped (a long `sleep`, a read without a timeout) blocks closing and all other scripts, and nothing says so | High | New | Yes | Mark: as proposed. Fixed: `MainWindow::wontStop()`, and `patience` in the tile. *Quit Anyway* is only offered for the last window. No check, only read: it needs to be tried by hand |
| T5 | A stop that lands in a `python()` formula run by the script stops that formula and not the script | Medium | In part old | Yes | Fixed: a stop inside a formula is raised again in the script. No check, only read |
| T8 | The page of a web chart that is dropped stays in the temporary folder | Low | New | When fixed | Fixed: it is removed with the output. No check, only read |
| T9 | A window closed just after one of its tabs stays open | Low | New | Yes | Fixed: `release()` has a key. Check: `releasesAllThatAsked` in `testScriptQueue` |
| T10 | Quit from the Dock with two windows and a script running may close only one | Low | New | When fixed | Fixed: the retry quits again if it was a quit. No check, only read |
| T11 | Esc stops the script that runs, whoever it belongs to | Low | Both | When fixed | Fixed: only one of the same athlete. Check: `stopsOnlyWhatUsesIt`, for the queue |
| T12 | A thread that a script starts itself can't draw any more, and isn't told | Low | New | When fixed | Fixed: it draws on the chart of the script that runs, see F11. No check, only read |

## 4. Tests that are missing

- A script that draws for one activity and not for the next, with a second R tile (V1).
- Layouts and `.gchart` files through the XML itself, and not only through the properties (V8, V11).
- A tile with the colour that a new one gets, in a light and a dark theme, and after a change of theme or units (V2, V3).
- Script tiles in Trends, with a filter on the page, and when comparing (V5, V7, S4).
- A job in the queue that can't be stopped, and a second release (T3, T4, T9).
- An athlete closed while its script runs. The check is written, and has not run yet.

## 5. After the fixes

The fixes were made in one batch, before the second build. The checks named above ran with that build, and pass. Two of them were wrong themselves and were corrected.

**Numbers that change.** The season's mean maximals (`GC.seasonMeanmax()`, and `GC.season.meanmax()` in R) now apply the filter of the page and the one in the script. Python left out that of the page when the script had one, and R took what passed either.
`GC.activities()` in R now has the filter of the page as well. This is so in windows too.

## 6. Review of the fixes

By someone who did not write them, by reading only. It found the rows above fixed in the code but for T4, T10, T11 and T12, and these. Each was looked up in the code again before it was fixed.

| | Finding | How bad | New or old | Status |
|---|---|---|---|---|
| F1 | *Quit Anyway* loses every change to layouts, and the preset charts, as those are saved when a view and an athlete are deleted. It also saves the metrics while a refresh may be changing them | High | New | Fixed: `quitAnyway()` saves both, and leaves out the metrics, which are worked out again. To be tried by hand |
| F2 | The check of V2 compared with the number of the colour, so it would have failed on the fixed code | Medium | New | Fixed |
| F3 | `ARCHITECTURE.md` described the lock that T1 removed | Medium | New | Fixed |
| F4 | The box of T4 could come for a healthy script, or again after *Don't Close* | Medium | New | Fixed: `ScriptQueue::isReleasing()`. Check: in `releasesAllThatAsked` |
| F5 | A script on a tile that fails shows its source, with the reason out of sight below | Medium | New | Fixed: the end is shown of a text that doesn't fit. The first repair didn't work, see 7. Check: *a message that doesn't fit shows its end* |
| F6 | A tile whose script is emptied keeps the old picture, or gets it back | Medium | New | Fixed: `ChartScript::drop()`. No check |
| F7 | T10 didn't hold if a dialog opened on the way | Low | New | Fixed: the event is handled inside the filter. To be tried by hand |
| F8 | T11: Esc in one window also stopped a script of an athlete in another | Low | Old | Fixed: only in the active window. No check |
| F9 | `parseFilter()` returned no errors for a filter that can be read but isn't valid. Nothing uses them today | Low | New | Fixed. No check |
| F10 | A stop while R lays a page out again stayed pending, so the next script could keep the old colours | Low | New | Fixed: `resume()` first. No check |
| F11 | T12: a thread that goes on after its script has ended draws on the chart of the next | Low | Old | Left as it is, a limit |
| F12 | Two chart types that were given up long ago came back as blank windows, and an unknown one didn't say why it is empty | Low | New | Fixed: those two are dropped as before, and the other says so |
| F13 | The checks of V6, V10 and V15 would have passed with the fault | Medium | New | Fixed: the number of days, a pool in yards, and a filter that some activities pass |

Two more: one was fixed, and one is old and not confirmed, and is #5058.

## 7. Review of the repairs in section 6

By another reader, of the closing, the queue, Esc and R only. It found no fault of memory, nothing that waits for ever, and these:

| | Finding | How bad | Status |
|---|---|---|---|
| G1 | The repair of F5 didn't work, as Qt leaves out the lines that don't fit before it aligns the rest | Medium | Fixed, with a check |
| G2 | *Quit Anyway* didn't look whether activities are being imported | Low | Fixed, not checked |
| G3 | *Quit Anyway* could cut `rideDB.json` short if it is being saved in the background | Low, suspected | Left. It is a cache |
| G4 | A page of R that is stopped while it is laid out again can stay half drawn until something else is selected | Low, suspected | Left |
| G5 | Quitting with two windows and then closing the one that waits left the other open | Low | Fixed, not checked |
| G6 | The box of T4 can come early when a close is given up and asked again within 3 seconds | Low | Left |
| G7 | A chart window in Python or R had no message in a build without it | Low | Fixed, compiled only |

**After the second build** the checks pass (`CHARTING.md`, 11.4, *M12 results*). Those that say *no check* or *by hand* are only read.
