# Charting strategy: one chart layer for GoldenCheetah

Status: **M0 to M10 and M12 signed off. Test builds on Windows and Linux are next, and then M10a.** The plan from M9 on was changed on 29 December 2026, and what is left was made smaller on 1 January 2027 (11.3). See section 11.1 for milestones and 11.4 for results. Tracked by issue #4984. Written against `master` at `a3f35397d` (December 2026).
Paths are relative to the repository root. References name a file and a symbol, as in `ARCHITECTURE.md`.

How far to trust each statement:

- **[V]** read in the source while writing this document.
- **[R]** reported by a source review of that subsystem and not independently re-read. Check it before relying on it.
- **[M]** measured with the spike described in Appendix A.
- Untagged text is design, judgement or recommendation.

---

## 1. Summary

GoldenCheetah draws charts with qwt, QtCharts, `QGraphicsView`, hand-written `QPainter` code and web pages. We
replace the first four with one chart subsystem that we own, that draws on the GPU, and that renders the same chart in
a window, a tile or an exported file.

The approach in six points:

1. **A chart becomes a description, not a widget.** A chart turns its data and settings into a `ChartSpec`: axes, series,
   bands, markers and labels, with no Qt chart or qwt types in it.
2. **The shim is that description plus adapters.** The adapters draw a `ChartSpec` with today's qwt and QtCharts. Charts move
   to the shim first and to the new engine second, one chart per step, and the branch builds and
   runs after every step.
3. **The engine draws on the GPU, always.** It uses Qt's graphics abstraction (QRhi): Metal, Direct3D,
   Vulkan or OpenGL. Long series are thinned in one place, inside the engine, by a method that keeps peaks. A `QPainter` back-end exists for SVG export, tests and machines
   where no GPU can be used. It is not an alternative way to run the app.
4. **Compare is delivered to every chart by its host.** A chart always receives a list of *subjects*. Normal mode is a list of
   one. Every chart must declare what it does with more than one.
5. **Tabs, tiles and the Overview become one page system**, using the Overview's layout algorithm, which is the better of the
   two we have.
6. **Adding a data series to a chart becomes one table entry.** Today it means copying code into dozens of places in AllPlot, which
   puts people off working on it. The new code does not repeat that (4.4).
7. **Built-in charts become pre-built User Charts where they can**, and their own code is retired instead of ported (4.5).

### Where each requirement is covered

| Requirement | Section |
|---|---|
| A common approach we can amend and support | 4, 5 |
| GPU acceleration and data thinning | 2, 6 |
| Interactivity | 7 |
| Animation | 8 |
| Renders in widgets and directly in the Overview | 6.4, 10 |
| Shim over today's mechanisms, then migrate | 5, 11 |
| Milestones, delivery plan, evidence and results | 11 |
| Compare mode on all charts | 9 |
| Clean up the Overview, tabs and widgets | 10 |
| An end to copy and paste for each data series | 4.4 |
| Built-in charts as User Charts | 4.5 |
| Settings and their controls | 4.6 |
| What must not break | 12 |
| Analytics, left for later | 15 |

---

## 2. Three things to settle first

These are places where the evidence points somewhere other than the obvious plan.

What the sections from here to 9 say of the charts we have is as it was when this was written, in December 2026. QtCharts, LTM and the charts of M7 are gone since, see 11.1.

**The shim should not look like qwt.** A wrapper that imitates `QwtPlot` would be quick to write and would preserve the mess.
The problem is not the calls into qwt. It is that data preparation, settings, compare logic and drawing are all mixed inside
`QwtPlot` subclasses. `LTMPlot` holds ten `create…Data` functions [V] (about 1,300 lines) that filter, convert and aggregate.
The data table and CSV export have to call them through the plot [R]. The shim therefore goes *between data and drawing*.
Splitting those two is most of the work in this plan, and most of its value.

**The GPU is required, and so is moving calculation off the GUI thread.** Today's charts filter points in several places to
keep drawing affordable. Some of it only skips work, and some loses information:

| Where | What happens | Loses information? |
|---|---|---|
| Every qwt curve | `FilterPoints` is on by default. It skips a point that maps to the same position as the one before [V] | No |
| `CpPlotCurve` | The same, in our own curve class [V] | No |
| `PfPvPlot` | Repeated points are removed [V] | Yes, how often each point occurs |
| Route tile | Cut to about 250 points (`ROUTEPOINTS`) [V] | Yes |
| Elevation meter | Only the first point in each pixel column is drawn [V] | Yes |
| `AllPlot` with smoothing on | One value per second, whatever the recording rate [V] | Only above 1 Hz |

This list came from searching the source and may be incomplete.

Thinning is still needed, but it should be one tested method in the engine, not a different one in each chart. It is also not enough
by itself once we animate. A transition must redraw within 16.7 ms, every frame, for every chart that is moving. On the
same chart of synthetic noisy data, qwt took 39 ms *with* filtering and the GPU took 1.2 ms without it [M]. qwt's filter saves
nothing there, because few noisy points coincide. On smooth data it halves qwt's time, from 9.1 to 4.3 ms, but several such charts
on one page would still use up the frame. Twenty small GPU charts, 1.15 million points in all, were redrawn every frame at close to
60 frames per second [M]. We do not believe CPU drawing can be tuned to reach that.

The GPU fixes drawing, not calculation. `LTMWindow` recalculates everything when a legend entry is clicked, and `AllPlot`
resamples every series whether shown or not [R]. Left on the GUI thread, that work would stall an animation however fast the
drawing is. So the plan needs both, and M0 profiles the real charts to find the worst cases.

**Moving the charts does not remove qwt.** 19 files outside `src/Charts` include it [V]. Three uses are in calculations:

- `PDModel` inherited `QwtSyntheticPointData` [V]. Since M9 it does not.
- `WPrime` smooths W'bal with `QwtSplineCubic` [V].
- `RideFile::resample` uses `QwtSplineBasis` [V] when libsamplerate is not configured [R].

Replacing the splines can change stored metric values, so it is a separate track with its own numerical tests (track N).

---

## 3. What we have today

### 3.1 Technologies

| Technology | Used by | Notes |
|---|---|---|
| qwt 6.8 multiaxes, vendored and patched | AllPlot, LTM, CP, histogram, scatter, PfPv, HrPw, Aerolab, SmallPlot, most Train plots, three wizards | 64 files include it [V]. Our patch adds zone colouring to curves [V] |
| QtCharts | User Chart, Python and R charts, the Zone and Donut tiles, `AddDeviceWizard` | Deprecated by Qt since 6.10. Slowest of everything measured [M]. **Gone since M6** |
| `QGraphicsView` | Overview, athlete view, R canvas | Overview tiles are mostly custom `QPainter` items |
| `QPainter` on widgets | Workout editor, elevation, meters | |
| QtWebEngine | Maps, LTM data table, web, HTML and Python web charts | **Stays**, except that the LTM table does not need it, and Python web charts are deprecated (M12) |

**No chart is GPU accelerated today.** `setUseOpenGL` is not called anywhere [V]. It was disabled in `dbf8877c5` because it did
not work and created "ghost" windows [V]. The User Chart's "Fast Graphics" option therefore does nothing [R].

### 3.2 Structural problems

| Problem | Evidence |
|---|---|
| **Every data series is copied and pasted** | SmO2 alone is on about 139 lines in 6 files [M]. The main reason people avoid AllPlot. See 4.4 |
| Drawing classes are also the data engine | `LTMPlot`, `CPPlot`, `PowerHist`, `AllPlot`. CP export reads samples back out of the curves [R] |
| Compare is a second copy of each chart | `LTMPlot::setCompareData` is about 1,100 lines beside a similar `setData` [V]. Around 80% of its lines also appear there [R] |
| One plot object per lane | A 5-hour ride stacked at 5 minutes creates 61 extra `AllPlot`s, each with about 45 curves [R, formula V] |
| Settings live in the control widgets | Property getters read check boxes directly, so a chart has no settings without its UI [R] |
| Every chart wires itself to `Context` | 66 `SIGNAL(configChanged…)` connections [V]. Hosts cannot batch, defer or skip work |
| Visibility is wrong | `GcWindow::amVisible()` is only `!isHidden()` [V], so charts in a hidden perspective count as visible and do work |
| Everything is built up front | All charts in all perspectives of a view are constructed when the view opens: 28 for Trends, 35 for Analysis by default. Each LTM chart also creates a web view [R] |
| Hover passes `QwtPlotCurve*` around | `LTMCanvasPicker` and `LTMToolTip` are the hover layer for six chart families [R] |
| User preferences apply to some charts only | Line width and antialiasing reach qwt charts, not QtCharts or Overview [R] |

### 3.3 Things worth keeping

- **The Generic chart structs** (`GenericSeriesInfo`, `GenericAxisInfo` in `Charts/GenericChart.h`). They already describe a
  chart and then draw it, for three producers: User Chart, Python and R. They are the seed of `ChartSpec`.
- **User Chart interaction** (`GenericSelectTool`, `GenericLegend`). It is the model for every chart, see section 7.
- **`ChartSpace::layoutItems()`**, a good layout algorithm already separated from drawing.
- **`ScatterSettings`**, a plain settings struct passed to a plot. This is the shape every chart should have.
- **The "4.0 Future Chart" design** (`doc/design/uml`). It split a chart into settings, controls, data provider and scene. This
  plan is the same division, with a compare set and a GPU back-end added.

---

## 4. Target architecture

```
 Context / Athlete ──► ChartHost ──► ChartState { SubjectSet, theme, filters, visible }
                                           │
                       ┌───────────────────▼────────────────────┐
  one per chart type   │ Data provider   compute(subject) ─► Dataset  (worker thread, cached)
                       │ Spec builder    build(datasets, settings) ─► ChartSpec
                       └───────────────────┬────────────────────┘
                                           │  ChartSpec: the shim boundary
        ┌──────────────────────────────────┼─────────────────────────────┐
        ▼                                  ▼                             ▼
   qwt adapter                      QtCharts adapter              Chart engine
   (temporary)                      (temporary)                   layout, scales, text, hit test, view state
                                                                         │ DrawList
                                                                ┌────────┴────────┐
                                                                ▼                 ▼
                                                          RHI back-end     QPainter back-end
                                                          (screen)         (no GPU, SVG, tests)
```

New code goes in `src/ChartEngine/`, with no dependency on `Context`, `Athlete`, `GcWindow` or any `Q_OBJECT` widget
below the host layer. That makes it the first chart code we can unit test.

### 4.1 The parts

| Part | Responsibility | Must not |
|---|---|---|
| **Data provider** | Produce an immutable `Dataset` (columns of x, y and optional z, plus origin of each sample) for one subject | Know about colours, axes or widgets, or write to the ride |
| **Spec builder** | Turn datasets and settings into a `ChartSpec` | Compute metrics |
| **`ChartSpec`** | A plain value describing the chart. Refers to datasets, never holds samples (4.3) | Contain Qt chart types, qwt types or pointers to widgets |
| **View state** | Visible range, hidden and isolated series, hover, selection | Be stored in the spec. Changing it never recomputes data |
| **Engine** | Layout, ticks, label placement, hit testing, draw list | Know what a ride is |
| **Back-end** | Draw primitives | Know what a chart is |
| **Settings** | A plain struct per chart, with `controls` as an editor for it | Live inside widgets |

### 4.2 What `ChartSpec` must express

This list is the union of what the current charts draw. It is the acceptance list for the shim.

- **Panels.** One or more plot areas in one chart, with linked x axes. These replace today's stacks of separate plots.
- **Series.** Line, step, area to a baseline, band (low and high), bar (grouped, stacked, percent), stick, scatter,
  bubble, pie, and function series. Types can be mixed in one panel.
- **Series detail.** Stable id, subject id, gaps, inverted fill, per-point or per-segment colour and width, symbols, dash style.
- **Axes.** Any number of y axes (AllPlot uses eight plus one per user series [R]). Linear, log, date, elapsed time, distance and
  category. Explicit ticks and label formatting. Linking between panels.
- **Decorations.** Zone bands (including ones that change over time), filled regions such as CP hyperbolas, vertical and
  horizontal lines, points, and text that can be rotated, multi-line or offset in pixels.
- **Labels** with collision avoidance, legend and title.
- **Identity.** Every sample can be traced back to its ride, interval or date bucket, for click-through.
- **Transition information** (section 8). The spec describes one still state and contains no animation. It carries what the engine needs
  to animate from one spec to the next:
  - a stable **id on every element**: panels, axes, series, bands, markers and labels
  - an optional **key per sample**, such as zone, date bucket or duration. Points are matched by key, never by position in the list
  - a **hint per series**: `morph`, `crossfade` or `none`. The default is `crossfade`

Three rules avoid known traps:

- **Series are identified by id, never by name or colour.** The Generic model uses names, and `CurveColors` matches by colour [R]. *As built:* the engine only looks at ids. `GenericChart` gives a series its name for one, as the name is
  what R and Python scripts identify a curve by: the last with a name takes the place of the one before. A User Chart keeps the names of its series apart.
- **Missing data is explicit.** Today zero means "no value" in several places [R].
- **x values are stored as an offset from a double-precision origin.** GPU vertex data is 32-bit, which cannot hold a
  millisecond timestamp.

### 4.3 Series data is created once and never copied

Once a data provider has created a series, no part of the chart layer copies it. This is a rule, not an optimisation to add later.

**Ownership.** A `Dataset` is immutable and held by `std::shared_ptr<const Dataset>`. Specs, view state, hover, selection, export and
animation all hold that handle, or a read-only view (`std::span<const double>`) while it is in scope. Copying a `ChartSpec` therefore
copies handles, not samples. A bare reference or pointer is not enough: a transition or a background calculation can outlive the ride,
and closing or editing the ride would leave it dangling.

- **Columns, not points.** Data is stored as columns of `double`. All series of a ride share one x column.
- **Derived data is a new column.** Smoothing or W'bal adds its own column and shares the others. Edits to a ride produce a new
  `Dataset` for the columns that changed.
- **No `QVector` or `QList` of samples in the interface.** Passing one by value is cheap, but any accidental non-const access while it is
  shared makes a full copy without warning.
- **No conversion between types on the way**, such as columns to `QPointF` lists.

**The copies that remain:**

| Copy | Why | Limit |
|---|---|---|
| Ride to columns | `RideFile` stores a list of pointers to points [V], so there is no column to refer to | Once per ride version, shared by every chart showing that ride |
| Results of a program to columns | A formula, Python or R gives a `QVector`, and `samples()` in `GenericChart.cpp` makes columns of it | Once each time the chart is worked out, not for each frame. 0.5 ms for the typical ride with 7 series, and 1.0 ms for the stress ride with 10 (measured alone, 26 December) |
| Columns to GPU memory, as 32-bit offsets | The GPU needs its own copy | Once per dataset and graphics device, not per chart or frame. The staging buffer is filled in place, handed to QRhi as a `QByteArray` and then released |
| The samples of a stretch that is linked, on a scatter | They are not next to each other in any column (`ChartScene::choose()`) | Once for each change of the stretch, only what is in it |
| Thinned levels | They are new, smaller data. Each series keeps different samples, so it needs its own times too | Built once per dataset, when first needed. Keeping two points from every two saves nothing, so levels start at buckets of 4 |

The qwt adapter needs no copy: a small `QwtSeriesData<QPointF>` subclass reads the columns through the handle [V, interface].

**Today** the same samples are copied several times. `AllPlotObject` declares about 90 vectors, stacked mode
makes one plot object per lane, compare makes more, and `GenericPlot` appends each point to a QtCharts series one at a time [V].

**Checked by tests.** `Dataset` cannot be copied (its copy constructor is deleted), so an accidental copy does not compile. A test
counts datasets created and bytes uploaded while a chart is opened, zoomed, hovered, resized and shown in a second tile. After the
first drawing, both counts must not change.

### 4.4 One table of series, not a copy of the code for each

> **This is a well-known obstacle.** Adding or changing a data series in AllPlot means repeating the same edit dozens of times, with
> nothing to say when one was missed. It stops people from working on these charts. The new chart code must not carry it forward.

**How bad it is.** Lines that name a specific series, by pattern matching, so approximate [M]:

| Chart | Lines | Naming a series | |
|---|---|---|---|
| **AllPlot** | 8,534 | 2,790 (32%) | Severe |
| **AllPlotWindow**, gone in M10 | 4,368 | 520 (11%) | Severe. 41 `setShow…` functions and 48 saved properties |
| **PowerHist** | 3,261 | 410 (12%) | Bad. Separate arrays per series, and again for selections and zones |
| RealtimePlot | 862 | 120 (14%) | Same pattern, small |
| ErgFilePlot, HrPwPlot | 1,461, 855 | 5 to 6% | Mild |
| LTMPlot, CPPlot, ScatterPlot, PfPvPlot, Aerolab | 1,055 to 4,678 | 0 to 3% | Not affected. LTM and CP have other problems: very long functions, and a second copy for compare |

In AllPlot, each series has its own curve, raw array, smoothed array, running total, pen, brush, visibility flag and setter, and its own
lines in every function that attaches, detaches, smooths, colours or compares [V].

**What replaces it.** One table with an entry per series, and code that loops over it:

- **Already in `RideFile`** [V]: name, unit, colour, decimals, minimum and maximum (`seriesName`, `unitName`, `colorFor`, `decimalsFor`,
  `minimumFor`, `maximumFor`). The table refers to these and does not repeat them.
- **Added by the table:** how to read the value, how to smooth it, which axis it shares, its drawing style and default visibility.
- **Special cases are entries too**, with a different style or builder: W'bal, left/right balance, pedal smoothness and the altitude and
  slope combination. User-defined series are entries created at run time.

**Rules:**

1. Chart code in the new layer never names a series outside the table. No `if (series == smo2)`, and no member variable per series.
2. The old code is not tidied. It is deleted when its chart moves.
3. **The test is adding a series.** A unit test adds a made-up series to the table and checks that it is read, smoothed, described, shown
   in the legend and compared, with no other change.

**In this plan:** the data and drawing side of AllPlot, which is kept as a chart of its own (M10), and of the Train plots (M11). Histogram becomes a
User Chart (4.5), whose series are named only in its program.

**Not in this plan:** the settings side, which is the checkboxes, the setters and the 48 saved properties of AllPlotWindow [V]. Their names are
stored in users' layouts, so replacing them needs its own migration. Until then, **one** adapter maps those properties to table entries.
It is the natural next job once the charting layer is done. Until it is, a new series in AllPlot still needs a checkbox and a property.

### 4.5 Built-in charts as pre-built User Charts

Decided by Mark, 23 December 2026: a built-in chart that can be expressed as a User Chart is shipped as one, and its own code is retired. We then maintain
one chart, and compare, Overview tiles and mouse handling come with it.

**It was tried first.** Six built-in charts were written as User Charts with today's formula language, on the ChartTest athlete, and looked at beside the
originals. Values were not compared point by point, and nothing was timed.

| Chart | Result | Missing |
|---|---|---|
| PMC (LTM) | Same shape and end values, by eye | Labels on only the highest few points |
| HrPw | Slope 0.287 against 0.295, smoothed differently | Colour by time, histograms at the sides |
| Histogram | Right shape | Zone shading, bins and axis limits |
| Power Duration | The ride's curve works | Results panel, time labels on a log axis. `lm()` can fit the model |
| AllPlot, stacked | The traces work | Intervals, linked zoom, W'bal. The distance axis came out wrong, not explained |
| PfPv | Only the CP curve was drawn | Not shown to work: the samples were missing, probably a mistake in the formula |

**Parameters.** A program declares what a user may change. Each becomes a control in the chart's settings, with a label, a default and limits, so nobody has to
see a formula to use the chart. **Built in M7**, in `src/Core/FormulaParameters`. The parser took it all as it was. The `$` keeps a parameter from clashing with
a metric, a data series or a variable.

```
parameters {
    $metric <- metric("Metric", BikeStress);
    $group  <- period("Group by", week);
}
x { trend(date, $group); }
y { trend($metric, $group); }
```

- There are eight kinds: `metric("Label", Name)`, `series("Label", POWER)`, or `series("Label", POWER, bests)` for only those that `meanmax()` has, `period("Label", week)`, `number("Label", 5, 1, 100)` with its limits, `tick("Label", 0)` and
  `choice("Label", 0, "First", "Second")`, which counts from 0, and `field("Label", "Sport")`, one of the
  fields of an activity, which is text. The first three are names, and can be used wherever the name could. The others are numbers.
  The eighth is `pick("Label", sts, lts, "Long Term Stress", sts, "Short Term Stress")`: what it is to begin with, and then each it can be, with a label. They are all names, all text or all numbers, so what a function
  takes as a name can be chosen without a formula for each. What is in brackets at the end of a label is its units, which are `$name.unit`.
- **For charts of durations, in any formula**, since M9: `meanmax(SERIES, efforts)` and `meanmax(SERIES, interval)`, which are the best efforts and the bests of the interval that a curve is for, `pdfit()` and `pdmodel()`, `pacestring(kph, run)` or `swim`,
  `config(runpace)` and `config(swimpace)`, which are 1 when that pace is metric, `sport(run)`, `swim` or `ride`, which is 1 when the activity is one, or all the activities of the dates are, and `monthsbefore(date, n)`.
- They are resolved in the parsed program, before it is validated: a name takes the place of the parameter, and a number becomes a variable that can't be assigned to.
  So no function has to know of them, and a default is a double, though a decimal elsewhere in a formula is a float.
- A parameter belongs to the **chart**, shared by every series (`$group`), or to **one series** (`$metric`). Those of the chart are declared apart from the series,
  as `{ parameters { ... } }`, with *Shared Options* on the Series tab. If both declare a name, the series uses its own.
- They are on an *Options* tab, which comes first and is only there when something is declared. This was the first attempt, and is to be replaced by the design below.
- Values are saved apart from the program, so a shipped program can be corrected without losing a user's settings, unless they have edited the program. One that is
  the same as the default is not saved. A curve is known for what it is by its program, less the labels in it, which are in
  the language and units there were (`ChartCurve::find()`). When a chart is opened it has the labels of now, and an axis that is called something else by them keeps its settings.
  So a label that a user wrote in a program that is otherwise ours is replaced, as nothing tells it from a translation. **Not built:** an id that is saved with a series, so that a shipped program
  that is corrected takes the place of a saved one. Nothing needs it until a program is corrected after a release, and it can be added then.
- **A setting is a parameter only if we would change it in a chart we ship.** Power Duration has 39 saved settings. In the 7 CP and CV charts we ship, heat,
  effort, delta and percent are never on. Off in ours does not prove unused, so what is dropped goes in the release notes.
- A `setup` program that runs once before the series can wait. `curve()` already lets one series use another's results.

**The settings of a chart.** Agreed with Mark on a clickable mock-up, 25 December 2026. Built. Trying the first version showed that a curve was in four places: its metric on *Options*,
its name on *Series* beside the formula, its colour behind *Edit* and its units on *Axes*. What is plotted was made a setting of the chart, when it is the chart. One rule now makes the pages of every chart:

- **Data comes first, and is made from what the programs declare.** The options of the chart are controls. If a series declares options of its own there is a list of curves above them, as there is
  when a chart has no series yet. Otherwise the series are parts of one picture, as in a histogram, and only the options are shown.
- **A curve is named for what it shows.** Choosing a metric or a data series sets the name, units, colour and style, as LTM does, until the user types their own. A curve is edited in one place: what it
  shows, then its style, with the formula behind a button. Curves with the same units share an axis. A series keeps how its name and units are made (`nameis`, `xis` and `yis`, such as `$metric` and
  `$metric.unit`, or `$metric.axis` for both, as in "Speed (kph)"), which typing one clears. `ChartNames`, in `src/Charts/ChartOptions`, turns them into words. Metrics in seconds have an axis of times.
- **Metrics are chosen from a list that can be searched**, never from a combo box.
- **The kind of chart is chosen first, and is the first tab, *Chart Type*:** trend, histogram, scatter, heart rate v power, zones, or a formula of your own. Each is a chart we ship, so a new kind needs no new settings. They
  go in the menu that adds a chart, which offers those that suit the view. Choosing another gives a chart another kind, keeps the data that fits, says what it kept and can be undone. It warns before replacing a formula
  that was edited. *Built*, in `src/Charts/ChartKinds`, for charts and tiles. A new User Chart or tile shows only the pictures, and then the chart and its settings (Mark, 25 December).
  Afterwards they are always on the first tab, with the one it is marked, as behind a *Change* button they were not found. It is *Chart...* that adds one, first in the menu. The kinds can go in the menu when the built-in charts of the same names go. Only data the user chose is kept: what a kind begins with is not.
- **Each kind is a file**, a User Chart exported from the program, in `src/Resources/charts`, as the default Overviews are. To make another: make it in the program, export it, add it to `application.qrc`, and give it a `KIND`:
  its `order`, its `picture`, and where data that the user chose goes, which is `data` (parameters, in order), `curves` (one for each, grouped by this parameter) or `choice` with `of` (a choice that says which data series). Its id, name and
  what it is about are the kind, title and description of the chart. `ChartKind::read()` reads one, and its words are in a list in `ChartKinds.cpp` for `lupdate`, see M14. Code that several of them share is in each of them.
- **How it is drawn is something else:** line, bars or points belongs to each curve, and saved as `draw` of a series. *Built.* On a chart with bars, a line
  goes by the same places along the x axis as they do: those of all the series there, in order. Side by side, stacked or percent belongs to the chart.
- **A fixed axis that ends where it starts, or before, fits the data at that end.** So 0 to 0 is from 0 to as far as there is something.
- `curve()` takes the place of a series, from 1, as well as its name: a series of a chart we ship may be renamed, and its name is translated.
- The other pages are *Dates* (Trends), *Axes & Layout*, with what belongs to the whole chart, as the look of a curve is with its data, and *Formula*, with the shared options and every series, whether or not it declares anything.
- *Group By* of an axis and *Aggregate* of a series are only shown on a chart that uses them, as `trend()` does both.
- **Points can each have a colour:** `z { }` gives a number for each, which `color("red", ...)` makes from names, so `color("red","blue")[bool(x>1)]` colours by value. They are one more column of
  samples, sent to the GPU once. A point without one has the colour of the series, as in the legend. When comparing, all have that of whose they are.
- **Samples are always metric**, so `conversion(SPEED)` gives what to multiply them by for the units of the user: 1 but for speed, distance and altitude. The histogram kind uses it too.
- A line can leave out zeros (`skipzeros`), as LTM does, because `trend()` gives 0 for a period without activities. New curves in Trends do.
- **A program says when its samples were** with `moments { }`, in seconds from the start of the activity, one for each point. That is what links a scatter to the other charts of the activity (10.6). Where x is a time axis and has the times of the samples
  themselves it need not. One whose x is a duration, as in a curve of bests, has `moments { c(); }`, or it could be taken for such.
- **A program gives what else is said with a value** with `texts { }`, one text for each point, or several lists of them one after the other. They are under the value of a name at the end of a curve, and after it in brackets elsewhere. Smoothing and grouping by date clear them.
- An option may do nothing with some values of another. `needs($shade, $series, POWER, HEARTRATE)` in `parameters { }` turns it off with any other series, and says "Not for Cadence". *Built.* It goes by the value of another
  option and not by a formula, as that is all the charts so far need, and a formula would be run each time the settings are shown. One that is off keeps its value, and turns off nothing else. The program still has to do without it.

**Grouping by date: `trend()`.** Built in M7, in `src/Core/Trend`. `trend(date, period)` gives the first day of each period, and
`trend(values, dates, period, rule [, weights])` does the same for values of your own. A period without values is 0. Before it, the period is set on the axis and the sum or average on the series, though the metric knows its own rule.
`trend(metric, period)` returns one value for each period, by the metric's own rule, with averages weighted by duration as LTM does. Periods are day,
week, month, year, all and time of day. Empty periods are included, so that series line up to be stacked or compared. For a formula of your own you name the rule
and, if you want, the weights. LTM counts weeks from the start of the range and User Chart from Monday. Both are to use one first day
of the week, a new setting in Preferences that is Monday to begin with. The Calendar keeps its own, and `firstDayOfWeek` of a season is not used by anything today. The grouping of an
axis gave wrong values for several rules. #5040 fixed that on `master`, and here it is `Trend::byDate()`, with the same rules as the rest and the first day of the week of the user. Its cases are in `grouping.h`. #4998 is still open for an
average weighted by time, as a series does not say how long each of its values stands for.

**Dates are a setting of every User Chart** in Trends, on a *Dates* tab, not a parameter for each author to write: follow the sidebar, or the last so many days, this month
or the one before, or fixed dates. Built in M7 as `DateSetting`, with the control that LTM and Histogram have. A season by name can wait until a chart needs it. The
program is given that range (9.4) and does not change.

**So is a filter**, on the same tab, now *Dates & Filter*. It is kept as the charts that have one keep it, `search:text` or `filter:formula`. With those of the window it becomes
`DataFilterRuntime::only`, once each time the chart is drawn, so every function of a formula has it, and it is worked out for the athlete of each range that is compared. Python and R
in a formula do not see it, as they do not see what is compared. What a page leaves out was followed by `activity {}` and `trend()` and nothing else. A chart that is new, or converted, saves
`pagefilter` and follows it in everything. One saved without it is as it was, or its numbers would change without a word.

**Drawing to add, once for every chart:** zone bands, colour and size by value, labels on the highest few points, results panels, linked zoom, time labels on a log
axis. A User Chart in Trends can have power zones as bands (`zones`), and marks on its highest and lowest points. Bands of anything else, and colours for each point, `ChartSpec` can describe and User Chart does not offer.

**Retiring a chart.** Its window id stays reserved, and a saved chart is converted when its layout loads. Only the new settings are saved. An older release
need not be able to show the chart (Mark, 24 December 2026). The old code goes only when the values match M0, the chart is no slower than its baseline, and Mark has signed off. Formulas are interpreted, so
speed has to be shown, not assumed.

**The Zone and Donut tiles of the Overview are on the list too** (Mark, 23 December 2026). Each is a bar or pie chart with a few settings, which is a pre-built
User Chart now that there are parameters (M7). *Built*, as the kinds `zones` and `breakdown`. A tile in a saved layout is converted when it loads, and saved as a User Chart. 103 and 109 stay reserved.

**Not candidates:** Map, Calendar and the Train charts. AllPlot stays a chart of its own (M10), and Critical Power and Aerolab keep their windows, with the plot on the engine (M10a). TreeMap is dropped in M10.

### 4.6 Settings, and the controls they are made from

**Agreed by Mark, 29 December 2026, and moved to a later plan on 1 January 2027** (15.5). Until then settings stay in the dialogs we have. The three layers hold for when it is done. The design for charts replaces the settings dialog with a panel beside the chart. A design system for the rest of the application comes
later, with the Calendar first, and will want the same controls. So the controls must not belong to charts, and it must be possible to replace them without a change to a chart or to what is saved.

**Three layers, and each knows only the one above it in this table:**

| Layer | What it is | What it knows | Today [V] |
|---|---|---|---|
| **Options** | What can be set: name, label, kind, limits, choices, default, and what it needs | No widgets, colors or layout | `FormulaParameter`, which only programs declare |
| **Controls** | One widget for each kind of option, in `src/Gui` | An option and its value. Nothing of charts | `ChartOptions::control()` makes them for parameters, and `DataPicker` is in `src/Charts` |
| **Panel** | Which options are together, in what order, with search, *Undo* and *Done* | Options and controls. Not what a chart does with a value | Dialogs with tabs |

- **What is not declared today:** the axes, layout, dates and curves of a User Chart, and all the settings of Critical Power and Aerolab, are widgets made by hand. They become lists of options in C++, of the same kinds. Those of AllPlot are not in this plan (4.4).
- **A kind says what is meant and not which widget:** a number with limits, on or off, one of a few, one of many. Whether a number is a slider or a box is for the control to decide.
- **Every control has the same interface:** its value, *changing* while it is dragged and *changed* when it is let go. A chart that is slow can wait for the second, and *Undo* has one step for each.
- **How it looks is in one place.** Colors, type, spacing and sizes come from one set of values, filled from `GCColor` and the settings of the user, as `ChartEngine::Theme` is. The engine gets its part of them. No style sheet, color or size in a panel, a chart or a tool.
- **Qt widgets, not QML.** A second toolkit in the application would be a decision for the design system of all of it, and not for charts.
- **What is saved does not change:** a value is kept by the name of its option (`UserChart::write()` and `read()`), so saved charts don't depend on any control.
- **On the chart itself**, a pinned option is words that the engine draws, and a real control over it when the pointer is there. This is the one part that has to be tried first: `ChartPage` draws tiles itself, and holds no widgets.

**When:** not in this plan (Mark, 1 January 2027). A setting that is new gets a plain control in the dialog, is saved with the chart, and nothing that draws knows of the dialog, so that the panel can come later without a change to what is saved.

**What a later design system can and can't change cheaply.** Another look, or another widget for a kind, is a change to the controls only. Another way of arranging them is a change to the panel. A new kind of option, or
changes that wait for *Apply*, reach further. The options and what is saved stay as they are in all of these.

*Test:* a control is replaced by another for the same kind, and no file in `src/Charts` changes.

---

## 5. The shim

The shim is `ChartSpec`, view state, neutral input events and two adapters.

- **QtCharts adapter**, gone since M6. `GenericPlot`, changed to read a `ChartSpec`. This moves User Chart, Python and R together.
- **qwt adapter.** A new class that draws a `ChartSpec` with `QwtPlot`, using our existing patches and gapped curve. **Not needed for a chart that becomes a
  User Chart (4.5)**, which is on the engine already. Write it only if M10 finds a chart that needs it.
- **Events.** Hover, pick, select and range changes are reported as *series id, sample index and data coordinates*. This replaces
  `pointHover(QwtPlotCurve*, int)`.

Rules that keep the shim temporary:

1. An adapter supports only what the charts routed through it already do. New features go to the engine only.
2. An adapter is deleted as soon as its last chart has moved.
3. Small charts with no compare path skip the adapter and go straight to the engine: the wizard plots and SpinScan.
4. While both paths exist, a hidden setting picks the renderer per chart. It lets us compare old and new side by side, and it
   goes when the old code does.

### Each chart that is ported moves in four steps

Charts that become User Charts follow 4.5 instead.

| Step | Change | Proof |
|---|---|---|
| 1. Separate | Data provider and settings struct extracted. The old drawing code calls them | Data snapshots identical |
| 2. Describe | Spec builder plus adapter replaces the old drawing code. Compare uses the same path | Images reviewed against the baseline |
| 3. Switch | The engine draws the same spec | Images reviewed, interaction checklist, no slower than the baseline |
| 4. Delete | Old plot class and compare copy removed | Builds, no references |

Steps 1 and 2 do not depend on the engine, so they can proceed in parallel with it.

---

## 6. The engine

### 6.1 Recommendation: QRhi

Draw with QRhi, hosted by `QRhiWidget` (Qt 6.7 and later, and our minimum is 6.8.3).

| Option | Decision | Why |
|---|---|---|
| **QRhi with `QRhiWidget`** | **Chosen** | Native API on each platform, normal widget composition, full control over what we draw |
| Qt Quick scene graph in `QQuickWidget` | Fallback | Also GPU drawn. A public API with text and animation built in. It brings a second item and event system, and still needs a separate path for SVG |
| Qt Graphs | Rejected | Another third-party chart library. Its widget classes are 3D only. It would repeat the dependency problem we have with qwt and QtCharts |
| qwt or QtCharts on OpenGL | Rejected | Already tried and disabled for QtCharts. An OpenGL widget would clash with the web views on macOS and Windows |

The constraint behind the last row: **one top-level window can use only one graphics API.** Our main window already hosts
`QWebEngineView`, which draws through Qt Quick. So the engine must use Qt's default API for the platform and never force one.
Twenty `QRhiWidget`s beside a web view worked on macOS [M].

The cost of QRhi is that Qt gives it no source or binary compatibility guarantee. Three things contain that risk:

- Only `src/ChartEngine/rhi/` may include QRhi headers.
- CI already builds against both 6.8.x (AppVeyor) and Homebrew's current Qt (GitHub Actions), so a break shows up early.
- The draw list boundary means the back-end can be replaced, including by Qt Quick, without touching a chart.

### 6.2 Build

- Add `gui-private` to `QT` in `src/src.pro`.
- Shaders are compiled to `.qsb` files with Qt's `qsb` tool. Qt documents this for CMake, not qmake. Commit the `.qsb` files next
  to their sources, with a script in `util/` to regenerate them, so ordinary builds need no extra Qt module.

### 6.3 What the back-ends do

- **Lines** are instanced segments with antialiased edges, uploaded once. Pan and zoom change only a transform. Segments are drawn into a
  coverage texture that keeps the greatest value, and the result is then painted in the line's colour. One texture holds four lines.
- **Fills, bars, bands and symbols** are triangles or instanced shapes.
- **Text** is the main gap, because QRhi has none. Each piece of text is drawn once by `QPainter` into an atlas
  texture, at the screen's pixel ratio, and placed on whole pixels. Proven in M1: it matches `QPainter`.
- **Layers.** Background, data, and an overlay for hover, cursor and selection. Moving the mouse redraws only the overlay data.
- **Thinning is built in, and used only when it helps.** The typical ride, 2 hours at 1 s, has 7,200 samples per series. On a large
  chart 2,800 pixels wide that is under 3 per pixel, so every point is drawn. Thinning starts at 16 samples per pixel, which
  keeps 4 buckets or more in each pixel (measured in M1, see 11.4). That means small tiles and long rides. The engine:
  - builds reduced copies of each series, keeping the **minimum and maximum of every bucket** so spikes survive. For the rides below,
    building one level for all series took 0.3 ms or less [M]
  - picks the level from samples per pixel, and returns to every point when zoomed in
  - aligns buckets to the data, not the screen, so lines do not shimmer while panning
  - breaks buckets at gaps, and keeps points that carry their own colour or marker
  - always uses the **full data** for hover, selection, statistics and export

- **Scatter density is shown, not hidden.** Repeated points build up through transparency instead of being removed.

**The `QPainter` back-end is used only** for SVG, for tests, and when `QRhiWidget` reports `renderFailed`. SVG export exists today
(`GcChartWindow::saveImage` [V]) and cannot come from the GPU. On a machine with no usable GPU, animation is switched off and the
app says why. There is no user preference to turn the GPU off, only a command line switch for diagnosing driver problems. (The
per-chart setting in section 5 is different. It selects the old chart during migration and is deleted with it.)

**Frame budget: no worse than today.** A new chart passes when it redraws no slower than the chart it replaces, on the same Mac, ride
and settings, for smooth data as well as noisy. How much better it should be will become clearer as the work progresses, so every
milestone records its times next to the baseline.

- There are **two baselines**, both recorded in M0:
   - **qwt**, for AllPlot, LTM, Power Duration and the other built-in charts
   - **QtCharts**, for User Chart, Python and R charts, and the Zone and Donut tiles
- **Animation has a target, not a pass mark:** all charts visible on a page animate together within 16.7 ms per frame (60 frames per
  second). Today's charts do not animate, so there is nothing to be no worse than. It is measured and reported at every milestone.
- **Every milestone is built, tested and signed off on macOS** (decided by Mark, 22 December 2026). Windows and Linux are not part of any
  exit test before M15. The code stays portable, through QRhi, and they have milestones of their own at the end, M15 and M16 (Mark, 31 December 2026).

**Design for the typical ride: 2 hours, 7 series, 1 s sampling, 50,400 points.** The 5-hour, 10-series ride (180,000 points) is the
stress case. It must also pass, but choices are made for the typical ride.

| Median redraw [M] | Large chart, noisy | Large chart, smooth | Small tile, noisy | Small tile, smooth |
|---|---|---|---|---|
| **Typical:** qwt as today | 26.5 ms | 4.0 ms | 12.1 ms | 1.5 ms |
| **Typical:** QtCharts as today | 34.3 ms | 21.5 ms | 23.7 ms | 20.6 ms |
| **Typical:** GPU, every point | 0.9 ms | 0.7 ms | 0.9 ms | 0.8 ms |
| **Typical:** GPU, thinned | not needed | not needed | 0.4 ms | 0.4 ms |
| **Stress:** qwt as today | 76.6 ms | 7.1 ms | 41.3 ms | 2.8 ms |
| **Stress:** QtCharts as today | 123 ms | 79 ms | 86 ms | 78 ms |
| **Stress:** GPU, every point | 2.0 ms | 1.6 ms | 1.9 ms | 1.6 ms |
| **Stress:** GPU, thinned | 1.3 ms | 1.0 ms | 0.5 ms | 0.4 ms |

QtCharts misses the 16.7 ms frame in every case, including the typical ride in a small tile, so today's User Chart cannot animate
smoothly. It is also an easy baseline to beat. Since one engine draws everything, **it is held to the faster of the two baselines**,
and a User Chart may not be slower than a built-in chart showing the same data.

The small, smooth tile is the hardest baseline to match. qwt draws it in 1.5 ms, so the GPU is only twice as fast with every point,
and about four times with thinning. There is little room there for overhead such as copying the image back through the CPU.

**Thinning changed the weight of lines in this spike, and M1 fixed it.** 1 to 3% of drawn pixels differed visibly on noisy data, and up to
30% on smooth data [M]. The cause was overlapping antialiased segments adding up, so the line with more segments looked heavier. The engine
keeps the greatest coverage of each pixel and does not add it up. See 11.4.

### 6.4 Hosts

The engine draws into *a rectangle of a surface*, not into a widget. Three hosts use that:

| Host | When | How |
|---|---|---|
| `ChartWidget` | From M3 | One surface per chart window, however many panels it has, no larger than what can be seen |
| `ChartWidget` on a tile | M4 and M5 only, now deleted | In the old Overview, through a proxy. Draws on the GPU offscreen and paints the resulting image |
| `ChartPage` | Overview since M6, tabs and tiles in M11 | One surface for a whole page of charts (section 10) |

What a host does for a canvas is `Surface`, and the scenes in it with their mouse are a `ChartGroup`. `ChartWidget` has one group, and `ChartPage` one for each tile.

The tile bridge is a stepping stone for the pilot, not a destination. One tile is affordable: rendering offscreen and copying back took 2 to 3 ms for a large chart of normal ride length [M].
Placing a `QRhiWidget` in a `QGraphicsProxyWidget`
also worked on macOS [M], but Qt does not document it, so we should not depend on it. Either way, the current arrangement
(a `QChartView` in a proxy in another `QGraphicsView`, with mouse events remapped by hand [V]) goes away. See 10.5 for the mouse handling.

The tile bridge gets its input from its own widget's events, never from a filter on the whole scene.

A page of tiles is not affordable that way. Ten large tiles animating at 2 to 3 ms each would miss the frame budget, because every
frame goes back through the CPU. That is why the Overview moves to `ChartPage` in M6, before its other tiles are converted.

---

## 7. Interaction

**The User Chart is the interaction model for every chart.** Interaction belongs to the engine, so every chart gets the same behaviour,
and that behaviour is what `GenericSelectTool` and `GenericLegend` do today. Charts that now use qwt change to match it. They do not
bring their own hover, tooltip or picker code with them.

### 7.1 The model, as it works today [V]

| Action | What happens |
|---|---|
| **Hover over an axis** | The axis is highlighted. Every series not on that axis is hidden until the pointer leaves. A line crosses the plot at the pointer's height |
| **Move over the plot** | The pointer's position is shown as a value on *every* y axis, in that axis's scale and colour, and as an x value along the bottom |
| **Hover on a line chart** | Moves along x. A marker appears on every visible series at that x, and the legend shows each series' value |
| **Hover on a scatter chart** | Finds the nearest point within 10 pixels, over all series. It is marked, and its values go to the legend |
| **Hover on a bar or pie chart** | The legend shows the value of every bar in that category, or of the slice |
| **Legend** | Doubles as the readout, so there is **no tooltip**. Each series has an entry with its name, colour and value at the pointer, and x has its own entry. Values fill in on hover and clear when the pointer moves off. Click a series entry to hide or show it |
| **Drag on a line chart** | Selects a range of x |
| **Drag on a scatter chart** | Selects a rectangle. The wheel makes an active one larger or smaller |
| **Drag a selection** | Moves it, and everything below updates as it moves |
| **While selected** | Points outside turn grey and points inside keep their colour. Minimum, maximum, and mean or duration are drawn on the chart, with a trend line. Scatter adds the equation, r² and standard error |
| **Click without dragging** | Clears the selection |
| **Click a scatter point** | Selects the ride it came from, when the chart supplies one |

### 7.2 Keep the behaviour, not the implementation

| Today [V] | In the engine |
|---|---|
| Selecting adds a second series and copies the selected points into it. It checks each point against all those already copied, so the cost grows with the square of the selection | Selection is view state: a range or rectangle that the GPU uses to colour points. Nothing is copied (4.3) |
| Statistics are recalculated over the whole series on every mouse move | The x range is found by binary search. Running totals can make this independent of its length |
| Line hover takes the next sample to the right, not the nearest | The nearest |
| Line hover marks only series with a sample at exactly the same x, and skips values of zero | Each series' own nearest sample within a tolerance. Zero is a value, and missing data is explicit |
| Isolating an axis switches series off and on | A short fade, with no recalculation. It must feel immediate |
| Holding the button still for 400 ms starts a drag mode that does nothing | Pans the chart, which is what it was meant for |
| Lasso and circle selection are declared but empty | Lasso later, circle dropped |

### 7.3 What the model has to gain from the qwt charts

These exist in qwt charts and not in User Chart, so they are added to the shared model and every chart gains them.

| Addition | How it fits the model | Replaces |
|---|---|---|
| Zoom and pan | Zoom to the selection, range slider, reset. Hold and drag to pan. Wheel zoom needs a modifier key (decided), because the plain wheel resizes a selection or scrolls the Overview | Zoomers, panners, span sliders |
| Create an interval | An action on an x selection in ride charts, so the selection itself behaves the same everywhere | AllPlot drag select |
| Highlight an interval from elsewhere | The same grey-out as a selection, driven by the host | `intervalHover` in each chart |
| Shared pointer position | Across linked panels, and optionally across charts on the page and the map | New |
| Details that do not fit the legend | Extra legend fields, such as the date and activity of a point. If the legend is set to "None", a small readout appears on hover instead | `LTMToolTip`, `penTooltip`, `LTMCanvasPicker` |
| Click-through on every chart | From a point or bar to its ride, interval or bucket | LTM popup, tile clicks |
| Draggable points and lines | Reported in data coordinates. Takes priority over starting a selection | Reference lines, exhaustion points, workout editor |

AllPlot and LTM already isolate an axis on hover, through `CurveColors` [V], so that part is familiar to users of both.

### 7.4 Rules

- **The legend is the readout on every chart** (7.6). Values appear in a fixed place and never cover the data. Space for a value is reserved,
  so the legend does not shift as the pointer moves.
- In compare, the legend has one entry per subject, with a value for each. With several series as well, it becomes a small table of
  subjects by series.
- Input handling uses event positions. Some tiles read `QCursor::pos()` and do hit testing inside `paint()` [R], which cannot be
  tested.
- Tools that only make sense for one subject, such as creating an interval by dragging, are disabled in compare and say so.
- Each chart declares which interactions it wants. The engine owns the behaviour, the chart owns the meaning.
- Interaction must also be reachable from the keyboard, and values exposed to accessibility tools. qwt gives us neither.

### 7.5 What M9a changes

Decided by Mark, 28 and 29 December 2026, from the design for charts, `doc/design/Charting UI and Design System.pdf` (pages 3 to 11). 7.1 is what there is until then.
**The names beside the curves are not accepted** (Mark, 30 December 2026, after using them). They look strange, waste space and are too radical. **7.6 takes their place, in M9b.** Everything else in 7.5 works as wanted, and stays.
**Where the design and this plan differ, the plan is right.** The design was written first. It has AllPlot, Critical Power and Aerolab as analytic apps on one frame, and this plan does not (M10, M10a and 15). It also has the settings panel, which is for later (15.5).

*Point to ask, click to keep, drag to pick, Esc to let go.*

| Now (7.1) | From M9a |
|---|---|
| A legend, which is also the readout | Names at the ends of curves. **Since M9b a legend above the plot** (7.6) |
| Pointing at an axis isolates its series, and hides the others | Pointing at a **name** isolates it, and the others turn grey. Pointing at an **axis** shows the time spent at each value |
| The pointer is read on every y axis | Curves that are drawn together show one y axis, of the curve in front. Each lane has its own |
| A click clears the selection | A click keeps what is pointed at. If it is a ride or an interval it opens, and if it is a moment it is pinned. Esc lets go |
| A drag on AllPlot or the map makes an interval | A drag selects, and *Keep as interval* on a bar makes one. **On AllPlot and the map from M10**, see below |
| Zoom has no overview of the ride | A strip of the whole ride, only while zoomed in |
| Stacks of AllPlot | Together, in lanes, in rows of equal time, or lanes in rows. The same for any chart of an activity: lanes along time or distance, rows along time |

**What has to be right for this to work:**

- **A selection that is not kept has to be linked first.** Today a drag adds a "Selection #" interval and marks the ride as changed (`AllPlotWindow::setEndSelection()`, `MapWebBridge::hoverPath()`) [V]. Critical Power, Interval Summary, the
  ride editor, and the Scatter, Pedal force v velocity and Histogram charts all follow intervals, and would stop following a drag. So M9 has the linking and M9a the change.
  **The drag on AllPlot and the map changes in M10** (Mark, 30 December 2026), both at once. AllPlot is qwt until then, so the bar would be written in code that M10 deletes. Interval Summary, the ride editor and the old Critical Power window know only intervals, and M10 has to say what each does with a stretch. **Decided: nothing, until it is kept as an interval** (Mark, 1 January 2027). On the map, *Keep as interval* is on a small bar above it, and calls `ChartHost::keep()`.
- **Each curve keeps its own scale when drawn together**, so gridlines are only right for the curve in front, and have to change with it.
- **Python and R** give a place for the legend, and say whether a curve is in it (`setChart`, `setCurve`). Both stay in the API (12). *Nowhere* and `legend=False` mean no name.
- **Notes and names of reference lines have no place to be kept.** `REFERENCES` in the ride file takes one value for each, and `CPSolver` counts any with `secs` above 0 as exhaustion [V]. Where they go is open.
- **Where there is little room:** see 7.6.
- **In compare with several series:** a gauge for each subject. The series are told apart by the style of their lines, as now, and a small key for each says which is which (7.6).
- Donuts keep the names of their slices (Mark, 30 December 2026).
- **The text of trend lines, and notes from `annotate()`**, which are in the legend now, are on one line above the plot (Mark, 30 December 2026), under the legend.
- **Top, bottom, left and right from Python and R** all mean the legend in its usual place (Mark, 30 December 2026).
- **In front at first** is the first series in the settings of the chart, so its y axis is what is seen when it opens (Mark, 30 December 2026).
- **The one y axis comes before the names,** as the 26 recorded charts with several y axes all have one on the right, where names go. Record again between the two.
- **The order of M9a:** linking a stretch (N51, N68), pictures of the plot without its legend to compare with, one y axis, names with their values and the eye, click and pin and Esc, time at each value on an axis, the bar and the strip, lanes and rows. The keyboard and accessibility (A15) come with each and not after.
- **Chosen while building.** Mark was given these to judge, and signed off with no objection:
  - no bar on a scatter, as its points would move under the box
  - no level or range kept by a click on an axis
  - *Keep as interval* only on User Charts of an activity
  - rows only along time, with no zoom, and not on tiles
  - neither lanes nor rows when comparing
  - rows are whole (`CHARTING-REVIEW-M9A.md`, N4), so with an end fixed on the axis the last goes on past it
- From here on a converted chart is compared by its data, and by pictures of the plot without its names. There is one place for the legend, as others would be more layouts to look after.

### 7.6 The legend, from M9b

Asked for by Mark, 30 and 31 December 2026. All of it, with sizes, checks and what Mark is to test, is in `LEGEND.md` of Mark's pack, which is not in the repository (`legend-pack` in the private folder, with pictures and `legend.html`, which works). **Read it all before writing any code.**

**A row above the plot, with an entry for each series: its name, a number, and a gauge in the color of the curve.** The gauge is the key, and it stands still. The first design had gauges that followed the pointer, which was too noisy (Mark, 31 December 2026).

| Part | What it does |
|---|---|
| **Number** | The value where the pointer is, changing at most 12 times a second. At rest, the average along time or distance, and the last value along dates. The average of what is selected. The difference from a pin |
| **Gauge** | As full as the number at rest is high on its own y axis. Pointing, selecting, pinning and zooming never change it. Full, where there is no number at rest |
| **Tick on the gauge** | Where the number is now, and a paler one at a pin. The only part that moves. None at rest |
| **Its look** | Thin for a line, dashed for a dashed one, thick for bars and areas, dots for points |
| **At the right end** | What the numbers are of: *At* 0:52:30, *Average of* 1:45, *From* 0:43:45. It takes the place of the entry for the x axis |
| **Pointing, and clicks** | As the names in 7.5, but the others go grey only once the pointer has rested on an entry for 0.25 s. An eye hides |
| **Lanes and rows** | One legend over all of them, that does not scroll |
| **Small** | A lower form on tiles and low plots |
| **Python and R** | The same, with no change to a script |

**Found when the brief was read against the code**, 31 December 2026:

- **An average is of what is plotted, zeros and all, for every series and with no exceptions** (Mark, 31 December 2026), not even for heart rate. `ChartScene::measure()` does that today, for a selection and for rows [V], so nothing changes there. Only values that are missing are left out. It can differ from a metric on the same page: `Average_Heart_Rate` and `Average_Cadence` leave zeros out, and `Average_Speed` is distance over the time moving [V]. That is meant, as the legend is about the chart, and the engine knows nothing of metrics.
- `measure()` fits a line as well as taking the mean, which a legend has no use for. **Changed**: it fits one only when that is asked for.

**Chosen while building it**, where the brief left it open:

| | What it does | Why |
|---|---|---|
| Less room | The right end goes once the entries are as narrow as they may be, and before the low form. In the low form each entry is as wide as it needs. Where not all fit, a click on *N more* shows the next | The numbers matter more than what they are of |
| No legend | When the plot would lose more than two thirds of its height | The plot comes first |
| Average | Only along time or distance, or where the program gives `moments`. None along durations, plain numbers, or anything in Trends | "Average of 1199" was of a curve of bests |
| Last value | A period after the last activity that has 0 is passed over, also when it is over. The right end says which it is of | The week that is still to come would always be 0 |
| Another day | A series whose last value is from an earlier day says so after its name. Where there is no room for that, as in the low form, it has no number | It would seem to be of the day at the right |
| Nothing there | A series with nothing in what is selected, or at the pin, has no number | As above |
| *On* or *At* | *On* a day, and *At* a month, a year, a count or a time. Weeks that a program made can't be told from days | |
| Compared seasons | Each has its last value, and its own day | They end at different places |
| Lanes that are compared | The numbers are of the key that is kept, whoever else is | |
| Escape | Lets go of what is kept in all lanes | |
| Units | As the app names them on an axis. A name that is no unit is not put after a number | |
| Small averages | Up to 3 decimals below 1, as markers have. It was 2 | |
| Waiting | The words change at most 12 times a second. In an export they are those of that moment | |

---

## 8. Animation

Animation explains a change. It is not decoration, and it must never delay a user.

| Change | Animation |
|---|---|
| Zoom to a range, reset | Range interpolates |
| Show or hide a series | Fade, axis rescales |
| New ride or date range, same series. **Only if the chart's Animate setting is on** | Values morph when points correspond (bars, zones, buckets), otherwise cross-fade |
| Compare on or off, subject added | Subjects enter from the baseline |
| Tile move or resize | Position interpolates while the chart keeps drawing |

- The engine compares the new spec with the one on screen and animates the difference. Charts contain no animation code, and the
  adapters ignore the transition information.
- **`morph` is only for values that mean the same thing before and after**, such as time in zone 4 or weekly load. One ride's power
  trace must not morph into another's, because the frames between would show values that never existed. Only the chart knows which
  applies, so it says so in the spec. `morph` without sample keys is treated as `crossfade`.
- A transition holds the old and new dataset handles until it ends, then releases them. Nothing is copied to animate. Morphing is
  done on the GPU from the two uploaded buffers.
- Transitions run between two view states or two datasets, matched by id. Range, fade and position animations change only
  a transform, so they need no new geometry.
- One clock per page. **No frames are drawn when nothing is changing**, which matters for laptop battery life.
- Durations are 150 to 300 ms. A new change starts from what is on screen and does not queue.
- **Decided by Mark, 22 December 2026:** new data is animated only when the chart's own Animate setting is on. What the animation should be is open, and
  is to be looked at again with him.
- **Changed by Mark, 28 December 2026, for M13:** it is called *Motion* and is on by default. The charts we ship are saved with it off, so what that means for a saved chart has to be decided then.
- **A tile is not a chart in this.** Its numbers, and what is painted by hand, fade from old to new in 300 ms, as Mark chose on 24 December 2026 (M6a). The
  charts on it still follow the line above.
- One setting turns animation off: *Animate charts and tiles*, in Appearance (`GC_ANIMATE`). Qt 6.11 does not expose the system's reduced-motion setting.
  Tests of tiles run with it on, as what moves is part of what they check, and once with it off.
- Live Train charts stream; they do not animate between samples in version 1.

---

## 9. Compare mode

### 9.1 Today

Compare has two separate models (`compareIntervals` and `compareDateRanges` on `Context`), and about 3,800 lines of chart-specific
code [R].

| Chart | Intervals (Activities) | Date ranges (Trends) |
|---|---|---|
| Performance (AllPlot) | Yes, several features switched off | n/a |
| Trends (LTM) | n/a | Yes. Not the data table, zones, zoom or click-through |
| Power Duration | Curves and deltas, no models | Curves, deltas, models and efforts |
| Histogram / Distribution | Yes | Yes. Metric mode uses the local athlete's rides [V] |
| Scatter | Yes, but needs a selected ride | n/a |
| Pedal Force vs Velocity | Partly. The force axis is limited to 255, against 2500 normally [V] | n/a |
| Map | Coloured routes only | n/a |
| R and Python charts | Only if the script asks | Only if the script asks |
| **User Chart** | Yes, since M5, and as a tile since M6 | Yes, since M5, and as a tile since M6. Not in Plan |
| **Overview, every tile** | Yes, since M6 | Yes, since M6. Not in Plan |
| HR vs Power, Aerolab | Ignored [V] | n/a |
| TreeMap | n/a | Ignored [V]. Dropped in M10 |
| Plan Adherence | n/a | Ignored |
| Metadata, Navigator, Calendar, Agenda | Ignored | Ignored |
| Web page, Train charts | n/a | n/a |

Rows are [R] except where marked. "Ignored" is worse than it sounds: the chart keeps showing the selected ride or range with
no sign that compare is on.

**The same comparison can also cover different rides in different charts.** The compare pane stores the filters active when a
range was added [V], power duration uses the source athlete's current filters, and the metric histogram uses the local athlete's
current filters [V]. A universal compare mode has to fix this first, or it will spread the inconsistency.

### 9.2 Design: normal mode is a comparison of one

```
ChartSubject { id, label, colour, kind: activity | interval | dateRange,
               athlete (checked handle), specification, samples (shared, read-only) }
SubjectSet   { subjects (one or more), baseline id, generation }
```

- The host gives every chart a `SubjectSet`. Charts never read `Context::isCompare…` again.
- The provider runs once per subject. The spec builder combines the results. There is no second code path.
- The baseline is an explicit choice. Today it is whichever row is first, so sorting the table changes it [R].
- The set belongs to a view. Today Trends compare also affects Plan, which has no compare pane [R].
- **One filter rule:** the subject's own filters, then the chart's and perspective's, all evaluated for the subject's athlete.
- Legend readout and difference values come from the engine. Today only LTM has a legend, and only Power Duration has differences [R].

"One path" holds for data. It does not hold everywhere, so these cases need explicit rules:

| Case | Rule |
|---|---|
| x axis | Dates for one subject. Offsets from the start for several, with the real date in the legend |
| Colour | Series colour for one subject. Subject colour for several, with series separated by panel or line style |
| Many series and many subjects | Series on one y axis share a panel, with a line style each and a legend table. Others get a panel each, as do bars. The number of subjects is not limited |
| Stacked bars | A chart for each subject, one above the other on the same scale (9.3) |
| Zones | Compared by zone number, each subject on its own zones. Shade the baseline's only |
| PMC | Computed on full history, then cut to the range |
| Histograms | Bin width is a chart setting, shared by all subjects |
| Planned against actual | A second dimension inside a subject, not another subject |

### 9.3 Every chart declares a behaviour

"Supported on all charts" should mean that every chart declares one of four behaviours. A chart that declares *not applicable*
**says so on screen** while compare is active.

| Behaviour | Charts and tiles |
|---|---|
| **Overlay** | AllPlot, LTM, Power Duration, Histogram, Scatter, PfPv, HrPw, Aerolab, Map, User Chart (line, scatter, bar), Route, Intervals, Activities and Zone tiles. Bests, and tables with several rows: one list, with the color of whose each row is |
| **Small multiples** | Donut, User Chart (pie and stacked) |
| **Values with difference** | Metric, KPI, RPE, Metadata and PMC tiles, tables with one row, Metadata chart, Plan Adherence statistics |
| **Not applicable** | Navigator, Calendar, Agenda, web pages, all Train charts |
| **Script decides** | R and Python. They receive the same `SubjectSet` data through the existing API |

### 9.4 DataFilter is the prerequisite

User Charts, KPI and Table tiles run DataFilter programs, and those cannot yet be evaluated per subject:

**Done in M5**, and these are no longer so. What it changed is listed in 11.4.

- Evaluation over a range returns nothing unless a ride is selected (`DataFilter::evaluate` [V]).
- `daterange(start)` and `daterange(stop)` return the current selection, not the range being evaluated [V].
- Many functions use the live filters instead of the ones passed to them [R].

The fix is an explicit evaluation context: athlete, specification, range and representative ride. **It can change results for
existing user charts**, so it gets its own tests, release note and section in the commit message. It blocks compare in User Chart and the Overview
(issues #4042 and #4420).

---

## 10. Overview, tabs and tiles

### 10.1 Two systems for one idea

| Concept | Perspective | Overview (`ChartSpace`) |
|---|---|---|
| Item | `GcChartWindow` widget | `ChartSpaceItem` graphics item |
| Placement | Order and fraction of the viewport | Column, order, span, depth |
| Drag and resize | In each chart, no live reflow | In the container, live and animated |
| Settings | One shared dialog | A dialog per tile |
| Registry | `GcWindowRegistry` | `ChartSpaceItemRegistry` |
| Saved as | XML properties | JSON inside one of those properties |

Only the User Chart exists in both [R]. The aim is one page system in which **any chart can be a tab, a tile or an Overview tile.**

### 10.2 `ChartPage`

- A `QWidget` that places items with the `ChartSpace` layout algorithm. A tab is an item that fills the page.
- One GPU surface draws all native charts, tiles, titles and frames.
- Maps, web, video, calendar and metadata stay **real widgets**, placed by the same layout. `ChartPage` can't hold one yet, which is for M11 [V]. Web pages, of Python or of the Web page chart, are on a tab only and don't get a place on an Overview (M12, Mark, 31 December 2026). A page must hold
  both, which is why the container is a widget and not a `QGraphicsScene`.
- Widgets always sit above the surface. While being dragged, a widget is replaced by a snapshot.
- The page owns drag, resize, title, menu, selection and visibility. Charts lose that code.
- `AthleteView` is also a `ChartSpace` [R] and moves with it.
- Tiles today are painted in large scene units and the whole view is scaled to fit [R], so text shrinks with the window. `ChartPage`
  uses logical pixels. Every tile's sizes must be converted, and this is the largest part of M6.

**Decided by Mark, 23 December 2026:** text and rows keep their size, and columns stretch to fill the width. When that would make columns too narrow to be
useful, the page zooms out, as it does now. Saved layouts keep today's units (`widths`, `deep`), which are converted when laid out and never written back.

The case for one surface is animation and composition, not speed. Twenty charts on one surface used about 2.1 ms of CPU per
frame, against about 3.0 ms for twenty separate widgets [M]. If the shared surface proves difficult, a page of separate
`QRhiWidget`s is still fully GPU drawn and within budget.

### 10.3 Host services, available before the new page

`GcChartWindow` gains these in M2, and charts drop their own versions as they migrate:

- **One state change notification** with flags: subjects, filters, theme, units, intervals. It replaces per-chart connections.
- **Correct visibility.** Hidden charts are marked stale and refresh when shown.
- **A theme object**, built once per configuration change: colours, fonts, line width, antialiasing. Charts stop calling `GColor()`
  and `appsettings`. It applies `dpiXFactor` once. Only the renderer applies the device pixel ratio.
- **Lazy construction.** A chart's saved properties are held until it is first shown. This waits for M11 (Mark, 24 December 2026).
- **One serialiser** for `USER` properties, replacing the four copies.

### 10.4 Clean-up

| Item | Action |
|---|---|
| Reveal controls | Disabled since 3.6 (`#if 0` in `Perspective.cpp` [V]), still built by nine charts [R]. Remove chart by chart, because some of the widgets hold settings |
| Perspective style 1 (list) | Not selectable in the UI [R]. Load it as tiles, then delete |
| Chart drag and drop into a perspective, `rightClick`, `setNoEvents`, `wantOverlay`, `setBlankLayout` | Unused [R]. Delete |
| `MUPlot`, `MUWidget`, `MUPool` | Behind a flag nothing defines [R]. Delete, if agreed |
| `ExtendedCriticalPower` plotting | Same [R]. Delete, if agreed |
| `GcPane` | Replace with a normal popup |
| "Nasty hack" that places the helper overlay | Six copies [R]. Becomes a host service |
| LTM data table in a web view | A normal table widget fed by the LTM data provider |
| Application-wide event filter per perspective [V] | Removed with `ChartPage` |

### 10.5 Mouse tracking for User Charts on the Overview

**Decided: no separate fix now.** The new charting layer replaces this code: tiles do not use it (M4), and it is deleted with
QtCharts in M6. Issue #4983 holds a small standalone fix in case it is needed sooner. This section records what must not be
carried over.

**Before M4.** Each plot on an Overview installed an event filter on the *whole Overview scene*, so every plot saw every mouse event for every tile, and one
flag was shared by all of them. The code went with QtCharts.

**Why it exists.** Issue #3992: a chart in a `QGraphicsProxyWidget` lost its mouse release. The likely cause is that nothing in the chart
accepts the *press*. Qt then gives the proxy no mouse grab, so the drag and release never arrive.

| Stand-in for the Overview nesting [M] | Hover | Drag events | Release |
|---|---|---|---|
| Press ignored, as now | 10 of 10 | 0 of 6 | lost |
| Press accepted in a filter on the chart's scene | 10 of 10 | 0 of 6 | lost |
| Press accepted in the chart view, after QtCharts has handled it | 10 of 10 | 6 of 6 | received |

In the last case the drag also stayed with its own chart when the pointer crossed into another, and QtCharts' own `clicked` signal still
fired. This was macOS with Qt 6.11.3 and synthetic events, not GoldenCheetah itself.

**Rules for the new layer:**

- A chart gets input from its own widget or tile item, never from a filter on a whole scene or the application.
- Whatever handles a press accepts it, so that it also receives the drag and release.
- No state shared between charts, and no chart reaches up to its tile to ask what the Overview is doing.
- A click can select a ride, which can rebuild or delete the chart. Handlers must not touch the chart after sending such a signal.
- The wheel scrolls the Overview unless the chart has asked for it.

**Checks for M4 and M6**, on an Overview with several User Charts: rectangle and range selection, moving a selection, click-through from a
scatter point, legend clicks, hover, wheel scrolling, and tile drag and resize.

**Also gone, in M6:** Overview tiles and `ChartSpace` read the global cursor position (`QCursor::pos()`) in 15 places, some while painting. They now use
`ChartSpace::pointer()`, which follows the events that the page gets, and nothing is decided while painting.

### 10.6 Charts that are linked

Built in M9. Charts of one activity show what is pointed at and selected in each other, by when it was. Nothing else about a chart has to be known.

| | What it is | On a line over time | On a scatter | On a histogram, or durations |
|---|---|---|---|---|
| **Moment** | A point under the pointer | The pointer, and the values then | A dot | Nothing |
| **Stretch** | What is selected on a line over time | The rest is grey | The other dots are grey | Its curve, as an interval of that time would have (M9a) |
| **Interval** | One that is pointed at in a list, on the map or on AllPlot | As a stretch, for as long as it lasts, in front of what is selected | The same | Its curve, as when it is selected |

- **In the engine**, `ChartScene::linked()` is what a chart has and `setLinked()` what another has. A series has a `moment`, the column with the time of each sample. A moment only draws what is over the chart. A stretch draws it all, and which dots are in it is worked out once.
- **Plots of one chart with the same x axis** follow each other in full: pointer, selection and zoom (`ChartScene::follow()`, `ChartGroup::link()`).
- **Between charts**, `ChartHost::link()` and `linked()`, over two signals of `Context` that only it uses. It leaves out other activities, forgets all when another is selected, and withdraws what a chart had when its window is hidden.
- **The curve of an interval** is made by the series of the selected intervals, run as if that was the only one (`DataFilterRuntime::pointed`), and kept until the chart is drawn again. The engine draws it as it does any series, over the others (`ChartScene::setOver()`).
- **The curve of a stretch** is the same, of an interval that only the chart has (`UserChart::asInterval()`): the activity does not get one, nor is it changed. Its metrics are worked out if a formula asks for one. `RideItem::bestsOf()` does not keep its bests, as it is another at each step of a drag.
- What is selected in a chart itself comes before a stretch from another. Of two others, the last to change counts, and only that: when it has nothing any more, what the first has selected is not shown again.
  A selection made while an interval is pointed at comes before that interval, until another is pointed at.
- **Within one chart**, `ChartGroup` keeps what its plots have for each other apart from what comes from outside, and each gets both, its own first. Zoom and selection only go to the others when they were changed, as two plots with one x axis need not have the same data.
- **Whoever points at an interval says when it is over**, with `notifyIntervalHover(NULL)`: the list in the sidebar, tiles and the map did not.
- **Not linked:** charts when comparing, and Trends. A box on a scatter does nothing elsewhere, which is open (7.5). AllPlot, the map and the old CP window send an interval, but no moment or stretch, until they are converted.
- **Not given back:** pointing at the average of an interval on Scatter or Pedal force v velocity pointed at that interval everywhere. Now it doesn't.

---

## 11. Delivery plan

**One issue (#4984), one branch, one PR.** Documents, baselines, tests, the engine, chart moves and removal of the old code all go in it.
The branch is pushed as commits are added, to a draft PR marked WIP, which is also its backup. Milestones are checkpoints on the branch, not releases, and users see nothing until the merge.

This section is a **live record**. It is updated in the same commit as the work, with evidence and results at every milestone.

### 11.1 Status

| | Milestone | Delivers | Size | Status | Signed off |
|---|---|---|---|---|---|
| **M0** | Baselines | Images, data and timings of today's charts. Unit tests running | M | Signed off | 22 December 2026 |
| **M1** | Engine demo | A standalone window drawing the 2 h and 5 h rides on the GPU. **Go or no-go** | L | Signed off: go | 22 December 2026 |
| **M2** | Shim | User Chart, Python and R through `ChartSpec`, still drawn by QtCharts | L | Signed off | 22 December 2026 |
| **M3** | User Chart in a window | Drawn by the engine | L | Signed off | 22 December 2026 |
| **M4** | User Chart on the Overview | Drawn by the engine, with proper mouse handling | M | Signed off | 22 December 2026 |
| **M5** | Compare in User Chart | Subjects, legend table, DataFilter context | L | Signed off | 23 December 2026 |
| **M6** | Overview on `ChartPage` | QtCharts removed. **Earliest point to merge** | L | Signed off | 24 December 2026 |
| **M6a** | Overview layout, handling and style | Tiles that are easy to place and resize, and look their best. **A prototype to play with comes first** | L | Signed off | 24 December 2026 |
| **M7** | Parameters and `trend()`. Scatter, HrPw, PfPv, Histogram | First built-in charts retired for User Charts (4.5) | XL | Signed off | 25 December 2026 |
| **M8** | LTM | Trends as User Charts, saved charts converted | XL | Signed off | 29 December 2026 |
| **M9** | Power Duration charts, and linking | The charts that our layouts need, as User Charts. Linked pointer, selection and x axis in the engine. Looks as it did | L | Signed off | 30 December 2026 |
| **M9a** | Interaction | Names in place of the legend, pins, the selection bar, lanes and rows (7.5) | XL | Signed off | 30 December 2026 |
| **M9b** | The legend | Gauges above the plot, in place of names at the curves (7.6) | M | Signed off | 31 December 2026 |
| **M12** | Python and R charts on the Overview | **Done before M10.** A script as an Overview tile. Python web charts deprecated | L | Signed off | 31 December 2026 |
| **M10** | AllPlot, small charts | AllPlot as a chart on the series table. TreeMap dropped | XL | Accepted on the second build | 2 January 2027 |
| **M10a** | Critical Power and Aerolab | Their plots on the engine. The windows, controls and results stay as they are | M | Not started | |
| **M11** | Tabs, tiles, Train | The plots of Train on the engine, and qwt removed | L | Not started | |
| **M13** | The look of charts | A modern look for all charts and tiles, from one set of type, spacing, strengths and motion | L | Not started | |
| **M14** | Translation | Every word of a chart we ship in the language of the user, those in formulas too | M | Not started | |
| **M15** | Windows port | Built, tested and tuned on Windows, on Direct3D | L | Not started | |
| **M16** | Linux port | The same on Linux, on Vulkan or OpenGL | L | Not started | |

Status is one of: not started, in progress, ready for user testing, signed off. Sizes are relative. There are no dates.

### 11.2 How each milestone runs

1. **Build** in small working commits. The branch has to build, run and pass its tests at the milestone, not at every commit.
   **Few builds**, see the budget below.
2. **Check.** Automated tests, and comparison with the M0 baselines, including redraw times (6.3).
3. **User testing.** Mark gets a build, a checklist that uses the ChartTest athlete, and a list of what could not be checked.
4. **Fix** what testing finds, within the same milestone.
5. **Review, fix, review**, as below, until a review of the fixes finds nothing that matters.
6. **Sign off.** Only Mark signs off. The status table and results (11.4) are updated.
7. **Squash.** The working commits become **one commit**. Its files are those that were signed off, so **nothing is built or tested again**. CI builds it after the push. A milestone that deletes a
   chart gets one for each chart, after any for what they share, and a last one that only removes the old. The result is tagged locally as `charting-m0`,
   `charting-m1` and so on. The next milestone does not start before that, except that M0 and M1 run together and are separated here.

#### Few builds

**A milestone has 2 or 3 full builds** (Mark, 30 December 2026). M9a had about 100 and took all day, on the Mac that Mark works on. A full build is one that links the app, or `chart-baseline`, which has all of the app in it.

| Build | When | What is run on it |
|---|---|---|
| 1 | All of the milestone is written | The whole suite and the recordings, once. Then the review |
| 2 | All that the review found is fixed, in one batch | The checks of what changed, then the suite and the recordings, once. **Mark tests this one** |
| 3 | Only if Mark's testing changes code, with all of it in one batch | The checks of what changed |

- **Write first, then build.** Do not build after each edit, each feature or each finding. Finish the batch, and read it through.
- **In between, compile only the files that changed**, to find what does not compile, and link nothing. What is only in `src/ChartEngine` can be tried in the small program of `unittests/Charts/engine`, which does not have the app in it. That is for a batch too, and not for each edit.
- **Do not take fixes out one at a time to see their checks fail.** Do it only for a fault that could lose data or crash, and all of those in one build.
- **Changes to documents, or a list of checks, need no build**, and neither does a squash. `git diff` against what was signed off has to be empty but for documents.
- **Rebase on `master` when the next milestone starts,** and not when one ends, so that its first build covers what came in.
- **More than 3 needs a reason, told to Mark before it is done.** The results of each milestone (11.4) say how many there were.

#### Review, fix, review

Asked for by Mark, 28 December 2026, after the reviews of parts 1 to 17 found about 190 things, some of them in the fixes. From M8, every milestone has it, before it is squashed.

1. **Review all of it.** Reviewers that did not write the code read every file that the milestone changed, and list those they did not read. Between them they look at values, speed, what was written again, how it fits together,
   lifetimes and threads, and tests. A milestone with a commit for each chart can have a review for each, which is smaller and finds things sooner.
   **One reviewer has only this to do: shared components** (Mark, 28 December 2026). For every function, class and block that was added, they look for what already does it: in this code base, in the other new code, and in Qt, GSL, qwt,
   the standard library and `contrib/`. Three things are not allowed, and the milestone is not squashed while there are any: code that was copied and pasted, a second version of something there is, and one of our own for what a library we depend on has.
   They say what they searched for, and not only what they found. An exception needs a reason in the inventory, and Mark's agreement.
2. **Write it all down**, in an inventory like `CHARTING-REVIEW.md`: a key, the finding, and its status. Each is looked up in the code before it counts. Suspected faults of memory are not put in public, but kept apart until they are confirmed.
3. **Tell Mark** what was found and what is recommended, before any of it is changed.
4. **Fix it.** Every item gets a row: what was done, where, and which check covers it, or that none does. What is not fixed gets a milestone or an issue.
5. **Review the fixes**, by someone other than their author, and only those. Fix what that finds, and go on until one finds nothing that matters. Reviewers read, and do not build. All of this is before build 2.
6. **Then squash**, once. The inventory is up to date before that and not after it. Don't wait for GitHub Actions and AppVeyor after a push, as there are local builds (Mark, 31 December 2026). Windows and Linux are only built there, so look at the last result when the next milestone starts.

**What to keep to while building.** Each of these went wrong at least once in parts 1 to 17:

| | Rule | What happened |
|---|---|---|
| 1 | Look for it first, in this code base, Qt, GSL, the standard library and `contrib/`. Use it, or make one shared version and move the others to it. Never copy and paste, and never write what a library we depend on has | A linear fit was written with GSL linked, and rules to combine a metric were in six places that disagreed |
| 2 | Use the values that are cached. The table *What a formula gets its values from* (11.4) says where they are, and is added to | `bests()` opened the file of every activity, twice for each curve (S2) |
| 3 | What is kept has everything it depends on in its key: filter, dates, athlete, units, parameters. One function forgets it, and every way in calls that | V5, V74, V75, V76 |
| 4 | What is kept for longer than its owner has a copy or a guarded pointer, and what another thread writes has a lock | V17, V18, V24 |
| 5 | A check fails without its fix. Read it with that in mind, and try it only as *Few builds* says | V73 and V74 were in code that had a check |
| 6 | Check what the user sees, through the chart and in the picture, with values that are negative, 0, missing, or one alone | V70, V73, V74 |
| 7 | An input that can't work gives a message, and never a number that looks right | V76 |
| 8 | Time it with a long history, against what it replaces. Work something out once for a chart, not for each curve, activity or frame | S28, S30 |
| 9 | Numbers that change in charts that are saved are listed in 11.4, with why | V30 |
| 10 | No names that Windows takes: `near`, `far`, `small`, `min`, `max`, `interface`. What is removed is looked for on every platform, inside `#ifdef` too | A24 |

**The PR is therefore a short list of commits, reviewed in order.** Every one that is part of the plan is titled the same way:

```
Unify Charts: <description> Part x of y
```

| Part | Title | Milestone |
|---|---|---|
| 1 | Unify Charts: Strategy, baselines and tests Part 1 of 18 | M0 |
| 2 | Unify Charts: GPU chart engine Part 2 of 18 | M1 |
| 3 | Unify Charts: ChartSpec shim Part 3 of 18 | M2 |
| 4 | Unify Charts: User Chart Part 4 of 18 | M3 |
| 5 | Unify Charts: User Chart on Overview Part 5 of 18 | M4 |
| 6 | Unify Charts: User Chart compare mode Part 6 of 18 | M5 |
| 7, 8 | Unify Charts: Overview page / Remove QtCharts | M6 |
| 9 | Unify Charts: Overview layout and style Part 9 of 18 | M6a |
| 10 | Unify Charts: User Chart parameters, trend() and dates Part 10 of 18 | M7 |
| 11 | Unify Charts: User Chart settings and chart types Part 11 of 18 | M7 |
| 12 | Unify Charts: Pedal force v velocity Part 12 of 18 | M7 |
| 13 | Unify Charts: Scatter Part 13 of 18 | M7 |
| 14 | Unify Charts: Heart rate v power Part 14 of 18 | M7 |
| 15 | Unify Charts: Histogram and Distribution Part 15 of 18 | M7 |
| 16 | Unify Charts: Zone and Donut tiles Part 16 of 18 | M7 |
| 17 | Unify Charts: Remove the old versions of M7's charts Part 17 of 18 | M7 |
| none | Unify Charts: Review of parts 1 to 17 (1 of 2, 2 of 2) | Before the rest of M8. The inventory is `doc/agents/CHARTING-REVIEW.md` |
| 18, 19 | Unify Charts: LTM / Remove old version | M8 |
| 20 | Unify Charts: Power Duration charts and linking | M9 |
| 21 | Unify Charts: Interaction | M9a |
| 22 | Unify Charts: The legend | M9b |
| 23 | Unify Charts: Python and R charts on Overview | M12, which is done before M10 |
| 24, 25 | Unify Charts: AllPlot and small charts / Remove old versions | M10 |
| 26, 27 | Unify Charts: Critical Power and Aerolab / Remove the old plots | M10a |
| 28, 29 | Unify Charts: Tabs, tiles and Train / Remove qwt | M11 |
| 30 | Unify Charts: The look of charts | M13 |
| 31 | Unify Charts: Translation | M14 |
| 32 | Unify Charts: Windows port | M15 |
| 33 | Unify Charts: Linux port | M16 |

**From M7 there is a commit for each chart that is converted** (Mark, 25 December 2026), after those of what they share, and the old versions go in the last. So each can be reviewed, and
reverted, on its own. Each has to build and pass the tests of its charts. M8 to M10 are done the same way, which adds to the parts above.

M12 was added after Part 5, M6a after Part 6, translation during M7, the design system during M8, a part for each chart, M9a and M10a before M9, M9b after M9a, and the ports at the end, so there are now 33 parts. Titles keep "of 18" until they are all renumbered, as below.

**Fixes found on the way that are not part of the plan keep commits of their own**, so that the history shows them. They have plain titles
with no part number, and go before the milestone they were found in. One that needs the code or the checks of that milestone goes after it, as seven do after Part 18. From M0:

- Fix Python charts for athletes with missing dates
- Fix drawing on the R graphics device (including drawing the page again after a resize)
- Fix unset values in LTM charts saved by older versions
- Fix layouts that cannot be read back when a perspective has & in its name
- Speed up selecting a ride in User Chart

If the number of parts changes, every title is renumbered in one go before the PR is opened for review.

- The message says what changed, why, how it was tested, and where to start reading.
- Code is moved unchanged where possible, and the message lists the moves, so a reviewer can skip them.
- Before squashing, the working commits are kept under a local tag, `charting-m0-work` and so on. The tags are never pushed.
- Squashing commits that have been pushed needs a force push of this branch (`--force-with-lease`), with Mark's approval each time.
- After squashing, the files must be identical to those that were signed off, apart from changes that came in from `master`.
- A signed-off commit is not reopened. A later fix to it goes in the current milestone, and the message says so.
- Working commits need not follow the title format, because they disappear in the squash.
- Fixes to what `master` does already, which are not about charts, stay in this PR as commits of their own, with plain titles. They are
  left out of the squash (Mark, 26 December 2026).
  The line for `src/Resources` in `.gitignore` is in the review, as the files of the kinds need it.
- Until a chart's old code is deleted, a hidden setting switches between old and new. **The old code is deleted only after sign-off.**
- Rebase on `master` at the start of every milestone, before its first build. If `master` changed a chart, take its baseline again.
- If a milestone fails its exit test, stop and decide. Do not carry the failure into the next one.
- The PR is finished when the last milestone, M16, is signed off, or at an agreed stopping point (11.5).

**ChartTest** is a throwaway athlete with synthetic rides: the typical 2-hour ride, the 5-hour stress ride, and 77 others over six months.
`util/make_charttest_athlete.py` creates it, identically every time. `unittests/Charts/baseline/mixed.py` adds a winter to it for the checks of dates: runs, swims, two activities a day, other sample rates, some that are planned, and New Year.
`durations.py`, beside it, adds performance tests, reference lines and long runs and swims to that.

**Breaks between sessions.** Work may stop at the end of a milestone, or at any other point, and continue in a new session with no memory
of this one. Mark is asked at each milestone. Before stopping, everything is committed on the branch and the handover below is updated.

> **Handover, 2 January 2027**
>
> - **Where we are:** M0 to M10 and M12 are signed off and squashed, M7 and M12 as several commits (11.2). M10 is Parts 24 and 25, and a commit for the smoothing of AllPlot.
> - **Next, in a session of its own** (Mark, 2 January 2027): **test builds on Windows and Linux**, on machines that Mark can sit at. It is not a gate for M10a. What CI can't show is drawing on the GPU, fonts, and the mouse and trackpad. Put what is found in M15 and M16, and fix it there or then, as Mark says.
> - **Then M10a.** Where the results of Critical Power go is with the designer: ask Mark for it before the first build. Aerolab, and the rest of Critical Power, don't wait for it.
> - **Before the next build:** rebase on `master`, which was last done on 30 December, at `a661b387a`. PRs for 3.9 are being merged, so there will be more. #5046 also sorts metrics by their translated names in the list of the old LTM settings: see whether ours has to. Compare with the recordings `baselines/m10` in the private folder.
> - **Faults found in M12 that are old**, and are no part of this plan (Mark, 31 December 2026): #5057, comparing with an athlete that is then closed, #5058, *Esc* while the R console prints, and #5059, filters that take a planned activity for one that was done.
> - **Don't change the source while the tests run.** `baseline.py` builds its program again when the source has changed, so the rest of a run is of something else.
> - **The rest of the plan was made smaller on 1 January 2027** (Mark), so that this PR does not become GC4. Critical Power, Aerolab and Train are ports of their plots, TreeMap is dropped, and the settings panel is for a later plan: start of 11.3, M10 to M13, and 15.5. The design of GC4 is being made apart from this, and M10 did not wait for it. Only Images and Segments do (question 22). `doc/design/Charting UI and Design System.pdf` is from before M9b, and still has names at the curves, so ask Mark for the newer one before M13.
> - **LTM is gone**, in Part 19. What it gave for ChartTest is kept in `unittests/Charts/baseline/ltm.json`, for the tests to compare with (11.4, M8). `LTMTrend` stays, as `PDModel` and `GenericChart` use it.
> - **The plan from M9 on was changed on 29 December**, after Mark's design for charts: 7.5, M9 to M10a and M13 in 11.3, and what was left for later in 15. 4.6 has how settings are to be kept apart from their controls, later. The design is `doc/design/Charting UI and Design System.pdf`.
> - **M9 is in Part 20**, with a commit for the charts, one for linking and one for the review. What the last review found is fixed in a commit after it, and is in section 7 of `CHARTING-REVIEW-M9.md`. **M9a begins with N51 there**, and then N68. What Mark decided when signing it off, and what that leaves for M9a and M10a, is at the start of 11.4, *M9 results*. All of this is done:
>   1. Take baselines of the 7 Power Duration charts in our layouts: 4 in `analysis-perspectives.xml` (`GcWinID` 3) and 3 in `home-perspectives.xml` (33).
>   2. `PDModel` without qwt, with an adapter for `CPPlot`, and the same results.
>   3. V79 and S34, which are about bests and not about drawing.
>   4. The charts as User Charts, looking as they did. Our layouts then use them. Those that users have saved stay on the old window.
>   5. Linking in the engine, then between the charts of a ride. No change to what a drag does until M9a.
> - **Found on 29 December, and not part of the plan:** with no W'bal formula saved, the Options page shows *Differential* (`Pages.cpp`, `GC_WBALFORM`) and `WPrime` uses *Integral*. Saving that page then changes W'bal. Read in the source, not tried. It needs an
>   issue and a PR of its own, and Mark to say which is the default.
> - **Fixes that were also PRs for 3.9:** #5042, #5044, #5048 and #5050 are merged, and come from `master`.
>   Start with `Charts/ChartKinds.cpp`, where the kinds of chart are, `Charts/RetiredCharts.h`, which converts saved ones, and `Core/FormulaParameters.h`.
> - **Parts 1 to 17 were reviewed from 26 to 28 December, and that is closed.** `doc/agents/CHARTING-REVIEW.md` is the inventory: all that was found, what was done about each and what checks it, and what goes to M8, M9, M11 and M13.
>   Add to it if the review is done again. 11.4 (M8) has the table of where values come from.
> - **The old versions of the charts of M7 are gone**, in Part 17. What they gave for ChartTest is kept in `unittests/Charts/baseline/was.json`, for the tests to compare with.
> - **Waiting on Mark:** still to be seen in use: a tile that is moved away should leave a gap (11.4, M6a).
> - **To do apart from the plan:** the Activities tile's first tenth of the days (11.4, M6), and the weights of an average on an axis grouped by date (#4998). Each gets an issue and a PR of its own.
> - **Changed on 23 December:** M7 to M10 retire the built-in charts for pre-built User Charts, instead of porting them (4.5). The review of the layout, which was M13,
>   is now M6a, with the handling and style of tiles.
> - What animation of new data in a chart should be is still open (8). Tiles are settled, in M6a.
> - **Not on the branch:** the recorded M0 baselines (about 140 MB), kept locally. `baseline.py` makes them again from the M0 commit.
>   To compare M3, use a second set made from the M1 commit with the fixtures from M2 (without `Python same name`, which stops it).
>   A set from the M5 commit, 260 charts, is kept too, and is the one to compare M6 with.
>   Record on an athlete that has been opened once by the same build: the first run works metrics out again, and later ones read them back
>   rounded, so 58 charts differ in the last digits. `Images` always differs, as it shows the athlete's folder.
> - **Running tests:** off screen, with the one ChartTest athlete. Ask Mark before a test that needs the real screen. Each run copies the athlete
>   (84 MB a part), so delete the copies afterwards. The shipped Python charts also leave pages of about 5 MB, `GC_*.html`, in the temporary folder.
> - **To start:** read `ARCHITECTURE.md`, then sections 1, 4, 7 and 11 here. Check the branch with `git log master..`. The engine is in
>   `src/ChartEngine/`, and its demo, tests and timings in `unittests/Charts/engine/`. `main.cpp` there says how to run them. To run the
>   unit tests, copy `unittests/unittests.pri.in` to `unittests/unittests.pri`, build, and run each program from its own directory. Skip
>   Wahoo on macOS (#4986).

### 11.3 The milestones

#### M0: baselines

There are no chart tests and CI runs no tests. Before any chart changes:

- Store image and data baselines for each chart, qwt and QtCharts alike, from the old code. For User Chart, cover every chart type, both
  hosts, and the Python and R paths. Record its interaction (7.1) as a checklist and as event-driven tests.
- Turn the shipped chart definitions into round-trip fixtures. They include `LTMSettings` versions 16, 20, 21 and 22 [V]. Versions 11 to 22
  are also written by the test itself.
- Run the unit tests and the `util/` checks by hand at each milestone. They are **not** added to CI: running tests automatically is for the
  maintainers to decide, separately from this plan (decided by Mark, 22 December 2026).
- **Profile** ride selection, date range change and hover on AllPlot, LTM and Power Duration (qwt), and on User Chart in a window and as an
  Overview tile (QtCharts). These are the times each new chart has to beat.

*Exit:* every chart in 9.3 has a baseline or a stated reason why not, and the tests pass. *User test:* confirm the right charts and settings
are covered.

#### M1: engine demo, go or no-go

A small program, built with qmake, that shows the typical and stress rides with the User Chart's interaction: legend readout, axis hover,
selection, zoom, pan and transitions.

| Question | Passes when |
|---|---|
| Frame budget | No slower than today's charts on the typical and the stress ride, on Mark's Mac. Full-page animation measured against the 16.7 ms target |
| Transitions | Smooth to the eye, with old and new data both in GPU memory and both drawn. Frame times recorded |
| No copies | No dataset is created and nothing is uploaded again on zoom, hover, resize or animation (4.3) |
| Thinning | Peaks survive, lines keep their weight, and nothing jumps when the level changes during zoom |
| Text | Axis and rotated labels are as sharp as `QPainter`, at pixel ratios 1 and 2 |
| Shapes | Joins, dashes, gradient fills, bands and symbols are correct |
| Platforms | Metal on macOS. Falls back cleanly to `QPainter` when the GPU is turned off |
| Coexistence | Works beside `QWebEngineView`, `QVideoWidget` and a translucent child widget |
| Lifetime | 35 live charts in one view use acceptable memory. A chart survives moving to another top-level window |
| Page | One surface shows many charts beside real widgets, while tiles move, scroll and animate |
| Export | SVG output is vector |

If QRhi fails on text, platforms or frame budget, test Qt Quick against the same list. Going back to CPU drawing is not an option.

*Exit:* every row passes on macOS. *User test:* the feel of hover, selection, zoom, pan and transitions.

#### M2: shim

- `ChartSpec`, view state, events and theme. `SubjectSet`, built from today's compare lists.
- QtCharts adapter, with User Chart, Python and R on it.
- Host services from 10.3 and the single serialiser.
- "Compare not applied" notice on every chart that ignores compare.

*Exit:* the three Generic producers run through the shim, images match M0, and saved layouts round-trip. *User test:* nothing looks or
behaves differently, apart from the new notice.

#### M3: User Chart in a window

- `WorkoutWizard`'s plot first, to bring the engine up inside GoldenCheetah: one filled curve, no settings.
- User Chart, Python and R charts, drawn by the engine in a chart window.

User Chart goes first because it answers the hardest question, one chart in both hosts, already has a description model, and is the
interaction model for every later chart.

*Exit:* every row of 7.1 passes, and redraws are no slower than the baseline. *User test:* old and new side by side.

#### M4: User Chart on the Overview

- `ChartWidget` hosts the same chart in today's Overview, drawn into an image.
- The mouse rules in 10.5 replace the scene-wide filter for engine charts.

*Exit:* every row of 7.1 and every check in 10.5 passes on an Overview with several User Charts. *User test:* the same, by hand.

#### M5: compare in User Chart

- DataFilter evaluation context (9.4), kept apart from the other changes, because it can change results.
- Subjects, colours and the legend table. Closes #4420, and #4042 in part.

*Exit:* a comparison of one is identical to normal mode, and results changed by the DataFilter fix are listed. *User test:* several rides,
and several date ranges.

#### M6: Overview on `ChartPage`, QtCharts removed

- `ChartPage` replaces `ChartSpace` for the Overview and the athlete view. Tiles not yet converted keep their `QPainter` code, drawn
  into a texture when their content changes.
- User Chart tiles draw directly on the page surface, and the bridge for tiles (`ImageCanvas`) is deleted.
- Zone and Donut, then the hand-painted mini charts, then `AddDeviceWizard`. Compare for every tile.
- Remove `charts` from `src.pro`.
- Charts that have not been seen are not built until they are (10.3). *Moved to M11, see the results.*

**No old and new switch on tiles** (Mark, 23 December 2026). Every tile is built on the container, so keeping both would mean two copies of all of them.
To compare, a copy of the application as it was at M5 is kept beside the new one, and the M5 recordings.

*Exit:* the shipped Overview layouts load unchanged, every tile declares its compare behaviour, tiles redraw no slower than the baseline, and
nothing links QtCharts. *User test:* real layouts, dragging, resizing, every tile.

#### M6a: Overview layout, handling and style

Mark, 23 December 2026: placing and resizing tiles is very hard to use, as they shift around chaotically to fill the space there is. Now that the page is drawn on the GPU there is
also room to do more with how it looks. The two are designed together, as how a tile moves is much of what makes the layout understandable.

- **A prototype first.** A small program with tiles that can be dragged and resized, for Mark to play with, and to compare ways of placing them. Nothing in the application changes
  until he has chosen.
- **What moves now, and why.** Tiles pack upwards, an empty column is closed up and the columns after it take its place, a tile that spans columns pushes others down and
  restarts the layout, changing a column's width changes it for every tile in it, and all of this happens live during a drag.
- **Placing, to weigh:** keep it, keep it but move the others only on release, or tiles that stay where they are put, on a grid that may have gaps. Whichever it is, show clearly where a
  tile will land.
- **What compare needs.** Rows for each subject need room, which depends on how many there are. In M6 a tile fits what it can in the size it has. Decide whether it may grow, and whether turning
  compare on may move other tiles.
- **Look, to try:** frames drawn by the engine, with rounded corners and a shadow. A tile that lifts when it is dragged and glides to its place. Buttons that fade in. Numbers and charts that change
  together. A tile that grows to fill the page. The frame needs a new shape in the engine.
- **Hold back on** blur, anything that moves all the time, and decoration inside tiles that are still painted by hand.
- **Constraint:** saved layouts (column, order, span, deep, widths) must still load and look much the same.

It comes before scripts on tiles (M12), so how they fit is judged then.

*Exit:* Mark's choice, recorded here with reasons, and the page working that way. *User test:* arranging a real page.

**What is left was made smaller by Mark, 1 January 2027.** The design of GC4 covers Train, Aerolab and settings too, and is too radical for this plan, or "we will end up with this PR being GC4". So:

- **This plan:** every chart on the new engine, qwt gone, one modern look for charts, then translation and the ports. What a chart or window does stays as it is.
- **Later:** what needs a new calculation, a new way of working, or something new to be saved. It is in section 15.

#### M7 to M10: the qwt charts

Changed by Mark, 23 December 2026. The first plan ported each chart to the engine. Now they become pre-built User Charts where they can (4.5).

| Milestone | Work | Notes |
|---|---|---|
| M7 | Parameters, `trend()`, the date setting | What every later chart needs |
| M7 | The missing drawing in 4.5 | Only what these four charts need. The rest comes with the chart that needs it |
| M7 | Zone and Donut tiles | As pre-built User Charts (4.5) |
| M7 | Scatter, HrPw, PfPv, Histogram | **The proof.** If they cannot match the originals in values and speed, stop and decide before LTM |
| M8 | LTM | The most used chart in the Trends layouts we ship. It was thought to be close to done, but only 14 of the 47 curves in those are of a metric, see 11.4. "Add metric", labels on the highest few points, and a converter for `LTMSettings` |
| M9 | Power Duration charts | Only those that our layouts need, 7 in all [V], as User Charts with few parameters. The test of whether parameters are enough. They look as they did. **The old window stays.** From the review: V79, bests of a compared range after an edit, and S34, how many durations are kept |
| M9 | Linking, in the engine | Several plots with one x axis, pointer and selection, which 4.2 has and was not built: `ChartGroup` holds scenes that know nothing of each other [V]. The same between the charts of a ride, for a moment, a stretch and an interval that is pointed at. This gives back `intervalHover`, which Scatter, Pedal force v velocity and Histogram lost in M7, and which these charts would lose |
| M9 | `PDModel` without qwt | Moved from M11, as both the charts and Critical Power use it. The models and their fits don't change |
| M9a | Interaction | 7.5, for every chart. A15 is moved here from M11, as names, pins and lanes have to be reached from the keyboard, and read by accessibility tools, from the start |
| M9b | The legend | 7.6, for every chart. In `src/ChartEngine` for the most part. The pictures without a legend must not change, and all the others are recorded again |
| M10 | AllPlot, with the Merge wizard | **A chart, not an app** (Mark, 29 December 2026): it has nothing to work out. Built on the series table (4.4), not line by line, with the layouts of 7.5. Distance along x, smoothing and the data of the user stay as settings. It can have ten series or more, so it is laid out with the legend of 7.6 from the start, and tried with everything on. **Kept** (Mark, 1 January 2027): the full plot with its slider, stacks along distance as well as time, and a plot for each interval when comparing, which are exceptions to 7.5. **Dropped:** the interval navigator, the helper over the plot, and the setting that turns hovering off. **Decided after the first review** (Mark, 1 January 2027): the first seconds of what is smoothed are drawn, as the mean of the samples so far. The line with Tau, CP and W', pace beside speed, and pointing at the shortest interval there stay, and no line goes across a pause of more than 3 minutes for power and what the user has made. The figures on the sections of Alt/Slope go |
| M10 | TreeMap | **Dropped, and nothing takes its place** (Mark, 1 January 2027), as it needs a chart type of its own. One is in our layouts, *Workout*, a tab of Trends (`home-perspectives.xml`, `GcWinID` 18) [V], and is taken out. Its id stays taken. A saved layout that has one has to open without it |
| M10a | Critical Power, Aerolab | See below |
| M10 | SmallPlot, with the Map and Split wizard | Straight to the engine. Has to go before qwt can (M11) |

*Exit for each:* data identical to M0 or the difference explained, images reviewed, compare works as declared in 9.3, no slower than the baseline (for M8, but for curves of a formula of the user, see 11.4), reviewed as in 11.2, saved
charts convert, and dropped options are listed. *User test:* each chart in normal and compare mode, and making and changing one without writing a formula.

#### M12: Python and R charts on the Overview

**Done after M9b and before M10** (Mark, 31 December 2026). It was last, as it has complications that were not wanted in the middle of the plan. The heavy charts then waited for the design of GC4, which they no longer do, and this needed neither that nor qwt gone. It keeps its number.

**One script at a time.** This is the hard part, and is done before any tile.

- Python and R each have one interpreter with one "current chart" (`python->chart`, `canvas` and `perspective`, and the same in `rtool`), and both handle events while a script runs [V]. A page can have many scripts, and the activity can change, or a tile be removed, while one of them runs.
- **One queue runs the scripts of all charts, in windows and on tiles.** It starts them after the selection has returned, never one inside another. One that is waiting is dropped when it is asked for again, or its chart is deleted. It shares no lock with formulas in Python, as one would then wait for the whole of a script (T1 in `CHARTING-REVIEW-M12.md`). *Esc* still stops a script.
- What a script draws goes to whoever asked for it, through an interface that a window and a tile both have, and not to a `PythonChart` or an `RChart`. `PythonHost` is a start.

**Tiles.**

- A Python and an R tile, added after `USERCHART` in `OverviewItemType`. The number is a file format.
- Charts made with `GC.setChart`, which `GenericChart::setTile()` can already draw on a tile [V].
- R's own graphics. `RCanvas` draws each page into a `QGraphicsScene` [V], so the tile can paint that into its picture. Not tried yet. If it does not work they wait for widgets on a page (M11).
- A tile that can't be seen runs nothing until it can, by what tiles have for that (`ChartSpaceItem::seen()`), and not another way of waiting (D6).
- **No hidden chart window behind a tile.** The script and its settings are kept apart from the window (4.6, A2).
- **The script is edited in a plain box in the settings of the tile**, as M13 will replace those. The console stays in the window.
- **A tile of a type that is not known is lost today:** `Overview.cpp` skips it when it loads, and the next save is without it [V]. A build without Python or R has to keep the tile, say why it is empty, and write it back as it was. The same for any type that is not known.

**Python web charts are deprecated** (Mark, 31 December 2026): those with *Web charting* on, which call `GC.webpage()`.
**A web page is on a tab of its own, and never on an Overview** (Mark, 31 December 2026). That is the rule, and it must not be possible to make a chart on an Overview that is not drawn by us.

- So a Python tile has no *Web charting* at all, and `GC.webpage()` on one draws nothing and says why.
- **The Web page chart stays**, on a tab only. It never becomes a tile, not in M11 either.
- **The HTML charts of Train are deprecated entirely.** They are not part of M12. When they go is question 24.
- Maps stay as they are.


- **Those that users have are supported, and no new ones can be made** (Mark, 31 December 2026). One that was saved opens, runs and is saved as before, in a window, with a line in its settings that says web charts are deprecated.
- *Web charting* is on in a new chart today [V, the constructor of `PythonChart`]. It is to be off, and only shown in a chart that was saved with it on. **A saved chart that doesn't say has to stay a web chart**, as that was the default when it was saved. One that is imported from a file counts as saved.
- In any other chart `GC.webpage()` does nothing but say so in the console, and on the tile. It stays in the API (12).
- They stay for all of v4.0. When they are removed is question 21.
- **All five Python charts in our layouts are web charts** [V], and **all five are redeveloped. GC4 ships with no HTML pages for charts** (Mark, 31 December 2026). How each is done is proposed:

| Chart | Layout | What it is | Instead |
|---|---|---|---|
| Tri Mix | Trends, Triathlon | Pies of activities, time and distance by sport | A User Chart. The kind `breakdown` shows one metric, and this has three |
| HRV Trends | Trends, Measures | Averages of 7 days in a band of 60 days | A User Chart |
| SS-SR | Activities, Swim | Stroke rate against pace, over zones | A User Chart, or a script with `GC.setChart` if the zones need it |
| Images | Activities, General | Pictures of the activity | A tile of our own that shows them. Not a chart, so its design comes with GC4, see question 22 |
| Segments | Activities, General | A map and tables of route segments | Tiles: a table and a route, as the Overview has both. What it needs beyond those comes with the design of GC4, see question 22 |

The first three are done in M12. Images and Segments stay as they are in our layouts until theirs are done, which has to be before v4.0.

*Exit:* the same script gives the same chart in a window and on a tile. A tile that can't be seen runs nothing. Nothing goes to the wrong chart, or crashes, when the activity is changed quickly, or a tile, tab or athlete is closed, with several script tiles and a User Chart with a Python formula on one page.
A layout goes through a build without Python and R and back, and is the same. No layout that we ship has a web chart, but for Images and Segments until they are done. The time to select a ride with several script tiles is recorded. A web chart that was saved by an older release works as it did, and a new one can't be made. *User test:* your own scripts on an Overview.

#### M10a: Critical Power and Aerolab

Changed by Mark, 1 January 2027. They were to be made again with controls on the screen. Now **only their plots move to the engine**. The windows, their controls and settings, and the results stay as they are. What the design adds is in section 15.

- **Critical Power:** the 39 saved settings stay [V], with the *CP and W' Solver*. **The panel that slides over the chart goes**, as decided in M8. It has no controls, only results [V]: CP, W', Pmax and Endurance Index, a rank for three of them, and a line about the model. So they need another place. **Proposed:** in the legend above the plot, or a corner of it.
- The panel of the *Motor Unit Model* is only there in a build with `GC_HAVE_MUMODEL` [V]. It goes with `MUPlot` (question 7).
- **Aerolab:** the sliders, the tags that it saves in a ride (12), and the wind that was recorded for each sample all stay.
- **What Aerolab works out is taken out of its plot:** a plain C++ class with no widgets or drawing, tested by itself, as a later version can keep that. Critical Power has `PDModel` for it.
- Saved charts need no conversion, as the windows and the names of their settings stay.
- **Then remove** `CPPlot`, `Aerolab` and `LTMTrend`, with what only they use. `gsl_fit_linear()` takes the place of `LTMTrend`.

*Exit:* the same results as the old plots for the same settings, saved charts and tags load, no slower than before, and nothing in either uses qwt. *User test:* both, with real rides.

#### M11: tabs, tiles, Train, qwt removed

- Tiled perspectives move to `ChartPage` first, then tabs. This can start any time after M6.
- Charts that have not been seen are not built until they are (10.3).
- SpinScan, Realtime, Elevation, then `ErgFilePlot`, which must first be given its data instead of reading `Context` [R].
- **Only the plots of Train change** (Mark, 1 January 2027). How the view is laid out and used is for a later plan (15.5). Anything else in it that has to change is a PR of its own.
- The workout editor moves its drawing only. Its editing, constraints and undo stay as they are.
- Video meters stay as they are until video can be drawn as a texture in the same scene.
- **qwt out of the calculations.** This does not depend on the charts and can be done at any time. `PDModel` is done in M9: it gets a plain function
  interface, plus an adapter while qwt charts remain. Replace the splines with our own code that reproduces today's values, pinned in
  `unittests/Core/splineCrash`. If W'bal values change at all, bump the metric schema version.
- Delete `qwt/`.

- **Moved here from the review of 26 December** (Mark, 26 December 2026), as this rebuilds the code that they are in. The keys are those of `doc/agents/CHARTING-REVIEW.md`:
  - D5: one loop that draws frames, where `ChartView` and `ChartPage` each have one
  - D6: one way of waiting until a chart is seen, where `ChartHost`, `UserChart` and `ChartSpace` each have one
  - D3: one type for what is compared, where there are three, and not made again for each tile
  - A2: a User Chart on a tile without a hidden widget and its settings. Names, units and axes are worked out without them
  - A15, the keyboard and accessibility, is moved on to M9a
  - S13 and S33: formulas that take less for each activity, about 2 us now, and a parser that is locked only while it parses (Mark, 28 December 2026: later in the plan)
  - D10 and V72: the bubbles of the Activities tile are drawn by the engine, which needs symbols sized by a value, and their edges are as they were (Mark, 27 December 2026)

*Exit:* nothing links qwt, metric values are unchanged, shipped perspectives load, and those from the review are closed there. *User test:* the whole app, including a Train session.

#### M13: the look of charts

Before translation, so that the room for longer words is checked once, with the type and spacing that stay (Mark, 26 December 2026). Until then converted charts look as they did, so that a difference from the old chart is a fault and not a choice. By now one engine draws
every chart, so the design is applied in one place. The exception is how charts behave, in M9a (Mark, 29 December 2026), and the legend, in M9b. The design is `doc/design/Charting UI and Design System.pdf`: pages 12 to 22 and 26 are for here.

- **What it sets:** type, line widths, spacing, strengths of a color, axes and grid, and how things move. **No colors** (Mark, 28 December 2026): those of series and zones, and the fonts, come from the theme and settings of the user. Themes are separate work.
- **Only the look** (Mark, 1 January 2027): also of tiles, and what a chart says when there is little to show. The settings panel, marks that have to be worked out (the usual range, dated bests, weeks that are not finished) and a finding in words above a chart are for later (15.5).
- **Where it goes:** `ChartEngine::Theme`, filled by `GCColor::chartTheme()`. A chart, a kind of chart or a tile has no color or size of its own that belongs in there. What has one now is
  listed first.
- **Colors that are fixed in the code today** (Mark, 29 December 2026: there are to be none). Ours: the eight of `ChartNames::palette()`, for curves with no color anywhere else, and the grey of what is compared in `TileCompare.cpp`.
  Kept as they were in what we converted: red for events and for today in `UserChart::addLines()`, grey for what is hidden in the legend and for the text of tiles (`GenericChart.cpp`, `OverviewItems.cpp`, `ChartSpace.cpp`), the lines of a Voronoi
  diagram, blue and brown in the workout wizard, and red for a slice without a color. The defaults of `ChartEngine::Theme` are only there until one is set.
- **It is for charts and tiles.** The windows around them, as those of Critical Power, Aerolab and Train, keep their widgets. The rest of the application is a design system of its own, later.
- **To agree before any code:** the pictures of the Overview still have legends, of donuts and of zones for the whole page.
- **From the review:** D9, one way to pick a metric in the settings of tiles, where there are `DataPicker` and `MetricSelect` (Mark, 27 December 2026).
- The prototype is judged with real rides, on a small tile as well as a large chart, in light and dark, and for those who can't tell all colors apart.

- **Names on a tile that are cut short where there is room** (11.4, *M12 results*). `Legend::lowBox()` takes the width of the widest number from every entry, also from those that have none.
- **What stands out since the legend is there** (31 December 2026). The rest of a chart looks dated beside it. From the recorded pictures: colors at full strength that fill whole bars; an axis in the color of its curve, which the legend now says; points on a line that are larger than it needs, and the last of them cut off by the edge; axis titles that say nothing, such as *Value* and *Date*. Most of these colors and sizes are saved in the charts, so **decide first if the design replaces what was saved, or is only for new charts**.

*Exit:* every shipped chart and tile takes its look from the theme, text and series can be read in light and dark, saved charts keep the colors that were chosen for them, and frames take no
longer than before. The recorded images are taken again, as all of them change. *User test:* your own layouts.

#### M14: translation

Added by Mark, 25 December 2026. The charts we ship were C++, where every word went through `tr()`. They are now programs, with words in them as string literals: the labels of `parameters { }`,
the choices, what `annotate()` writes, and the names of series and axes.

**Now:** the charts we ship are files, and `ChartKind::read()` puts the translation in for every word in quotes that has one. The words are listed in `ChartKinds.cpp`, as `lupdate` reads no other file. So a new one is right, but its words are then saved with it: it stays in that language when the user changes theirs, or
gives the chart to someone else. The formulas in the layouts we ship are XML, and are not translated at all. `Perspective::translateChartTitles` does the titles, from a list in the code.

- **Proposed: `tr("Smooth")` in the formula language.** The program is saved with the English, and the word is looked up when it runs or its controls are made. A user's own text has no `tr()`, so it is never changed.
  Names of series and axes, which are not in a program, need the same mark.
- `lupdate` does not read formulas or XML. A script in `util/` can write the words it finds in both to a source file that it does read.
- A program must not depend on a word: `curve()` already takes the place of a series, and `choice()` gives a number.
- **Room:** words are longer in some languages, so check the settings pages, legends and corners. The words need translators, and those without a translation stay in English.

**`tr()` itself should come earlier, before a version with converted charts is released**, as the words in every chart saved until then stay as they are. The rest can wait until the end, when no more words are being added.

*Exit:* a test makes every kind of chart and layout we ship in a made-up language, and finds no word that is not translated. A chart saved in one language opens in another. *User test:* the application in French or German.

#### M15 and M16: Windows and Linux

Added by Mark, 31 December 2026: build on those platforms, and adapt the engine to use what each has. Until then all is built, tested and signed off on macOS, and CI only shows that the others build. One milestone for each, as each needs a machine, recordings and a sign-off of its own.

**What is there already.** The engine draws through QRhi, so there is no renderer to write for each platform. By default Qt uses Direct3D 11 on Windows and OpenGL on Linux, where it can also use Vulkan [R]. The shaders are built for all of them, HLSL, GLSL and SPIR-V as well as Metal (`util/build_chart_shaders.py`) [V]. None of it has drawn a chart on a real GPU there.

**Which API is used is not the engine's choice alone.** A window can use only one, and web views choose it for the main window (`RhiCanvas.cpp`). So whether Direct3D 12 or Vulkan is worth it is measured, with a map open, and not assumed. The default stays unless another is better.

**For each:**

1. Build with the Qt that we release with, and with the oldest that we support. `RhiCanvas.cpp` uses a private header of Qt, which a distribution may package apart.
2. Run the engine's checks and the chart tests, and draw every chart. Fonts differ, so each platform has recordings of its own. The data has to be the same as on macOS.
3. Look at it on a real screen: text and thin lines at 100, 125, 150 and 200%, two screens with different scales, moving a window between them, a map or web page beside charts, sleep and wake, and a driver that restarts.
4. Measure it as on macOS: the typical ride and the stress case (6.3), on an integrated GPU as well as a fast one.
5. Try it with no usable GPU: a virtual machine and remote desktop. It draws with `QPainter`, says so, and does not animate.
6. What the platform is expected to do: shortcuts, wheel and touchpad, menus and settings windows.
7. The packages: the Windows installer and the AppImage have what QRhi needs, and start on a clean machine.

**For Linux also:** X11 and Wayland, and Mesa as well as NVIDIA's driver.

*To agree before starting:* which machines, which versions of Windows and Linux, and who tests, as Mark's machine is a Mac.

*Exit:* all checks pass, no chart has other data than on macOS, the targets for time are met or the difference is accepted, and the package starts on a clean machine. *User test:* your own layouts, on that platform.

### 11.4 Results

Each milestone gets an entry here when it starts, using this form. Failures and gaps are recorded, not only passes. Large raw files stay
out of the repository, and the entry says how to reproduce them.

> **Commit, date, machine, Qt version**
> **Exit tests:** each one, with pass, fail or not run, and the evidence
> **Timings:** old and new, on the typical and stress rides
> **User testing:** what was tested, what was found, what was done about it
> **Not checked:** platforms, charts or settings not covered
> **Decisions and changes to the plan**

#### M0 results: signed off 22 December 2026

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3.

| Exit test | Result | Evidence |
|---|---|---|
| Application builds and starts | Pass, incremental build only | V3.9-DEV2611 opened ChartTest, loaded 79 rides and calculated their metrics |
| Unit tests build | **10 of 11 programs** | Wahoo needs C++20 date types, which the unit test template does not ask for. With C++20 it still fails on macOS, on a `QDate` conversion that Qt leaves out with Apple's C++ library. The other ten build either way. Logged as #4986 and not part of this work |
| Unit tests pass | Pass, for the 10 that build | Each must be run from its own directory, or `seasonParser` and `seasons` fail because they cannot find their data files |
| Unit tests and `util/` checks | Pass, run by hand | The 10 unit test programs that build, and both static checks. CI is not changed by this work |
| Chart images and data, one subject | Pass, with the gaps below | 90 charts: every shipped layout in Activities, Trends and Plan, plus every User Chart type, Aerolab, and Python and R charts. Repeat runs matched exactly, data and pixels |
| Python and R charts work | Pass, after fixes | Python 3.11 and R 4.1.1, the versions CI uses. See the faults below |
| Chart images and data, compare mode | Pass | 86 charts, all those in Activities and Trends, with three intervals or two date ranges dropped on the real compare pane. They include a Python and an R chart that ask for them. Repeat runs matched exactly |
| Interaction tests | Pass, 59 checks | `baseline.py --test` sends mouse events for every row of 7.1, in a chart window and on an Overview tile, and resizes four R pages. The look of a selection is in the checklist below |
| Chart definition fixtures | Pass, 67 checks, after two fixes | `baseline.py --test` loads and saves every layout and chart in the repository, and `LTMSettings` in each format from 11 to 22. Without the two fixes 18 of them fail. See what it allows, below |
| Real chart timings | Pass, off screen | Table below. Two runs agreed closely, mostly within 10% |
| ChartTest generator committed | Pass | `util/make_charttest_athlete.py` reproduces the rides and zones in use, byte for byte |

**How the baselines are taken.** `unittests/Charts/baseline/baseline.py` runs GoldenCheetah's own objects, driven from a timer, and records
an image and the plotted data of each chart. The application is not changed for it. Python and R charts
need a build that has them. It draws off screen, reuses one ChartTest athlete,
and keeps its own settings. The date and mouse position are fixed, so results should still be comparable
months later. It stops if ChartTest's rides or zones have changed.
`--compare` lists every chart whose data or image differs, and `--times` measures.

**What it takes today**, in ms of GUI thread time. Median, 3060 × 1726 pixels, typical ride then stress ride:

| Chart | Select a ride | Draw again | Mouse move |
|---|---|---|---|
| AllPlot (Ride) | 66 / 98 | 23 / 31 | 0.1 / 0.1 |
| Power Duration | 7.7 / 8.8 | 1.2 / 1.2 | 0.3 / 0.4 |
| Histogram | 14 / 29 | 3.0 / 2.9 | under 0.1 |
| Scatter | 3.4 / 6.2 | 2.8 / 4.9 | under 0.1 |
| HrPw | 13 / 19 | 1.8 / 1.9 | under 0.1 |
| PfPv | 1.0 / 1.2 | 0.8 / 0.8 | 0.1 / 0.1 |
| Aerolab | 2.8 / 3.8 | 2.7 / 3.1 | 0.1 / 0.1 |
| **User Chart, seven series** | **69 / 156** | **37 / 84** | **70 / 91** |
| **User Chart, scatter** | **210 / 935** | **89 / 172** | **31 / 72** |
| **Python, two series** | **36 / 101** | **28 / 80** | **53 / 148** |
| **R, two series** | **63 / 167** | **27 / 80** | **53 / 159** |
| **Overview, shipped** | **57 / 154** | **48 / 138** | **43 / 134** |
| **Overview, four User Charts** | **261 / 1031** | **106 / 203** | **23 / 48** |

| Chart, 6 months of rides | Select a range | Draw again | Mouse move |
|---|---|---|---|
| LTM (PMC) | 3.1 | 1.4 | 0.2 |
| Power Duration | 22 | 2.4 | 0.5 |
| Overview, shipped | 41 | 17 | 5.6 |

Mouse moves are across the middle of a chart. On an Overview they are the slowest of 15 places on the page.

What this shows:

- **User Chart is the slow one.** Scatter is the worst: 210 ms to select a ride, and 89 ms to draw it again. Profiled below.
- **Moving the mouse over a User Chart with ride data misses the 16.7 ms frame**, and so does the slowest part of the shipped Activities
  Overview. The qwt charts take under 1 ms, so they set the mark for hover in the new engine.
- Python and R charts drawn with `GC.setChart` behave as the User Chart does, because they are drawn by the same code.
- The seven-series redraw (37 ms) agrees with the 34 ms in Appendix A, which left out our own legend and selection code.

**Faults found and fixed**, so that the baseline is worth matching:

- **Python.** `GC.athlete()` crashed the application if the athlete had no date of birth. The same fault stopped Segments and HRV Trends from
  working. A missing date is now `None`, and measures are empty lists when there are none.
- **R's own graphics** (`RGraphicsDevice`, `RCanvas`). Text turned the wrong way and sat off its baseline, bold and italic were ignored,
  dashes restarted at every point, rasters and paths were not drawn, the page was sized by its contents, and `grid` started with colours
  from before the theme was loaded. The page is now the size of the plot area, and `GC.size()` returns that. It used to be the whole chart,
  including the script and console when they are showing. Four test pages were compared by eye with the same scripts run in R.

The ChartTest athlete has no date of birth on purpose, so the Images chart checks the crash above.

- **LTM charts from older versions.** Settings their format did not have, such as `run` and `submax`, were left as whatever was in memory.
- **A perspective with `&` in its name** was saved as something that is not XML, so it and the layouts after it could not be read back.

**Where the time went** in a User Chart, as a share of the GUI thread over 5 seconds of doing nothing else. The table was taken before the
conversion of times was fixed:

| | Mostly |
|---|---|
| Select a ride, seven lines | **74% `GenericChart::preprocessData()`**, which turns each time into a `QDateTime` and back. That calls `mktime` twice for each point. 14% drawing, 7% adding series to QtCharts |
| Select a ride, scatter | **85% adding series to QtCharts**, which makes a graphics item for each point. 9% drawing |
| Select a ride, shipped Overview | 71% drawing, mostly the filled areas. 21% `preprocessData()` |
| Select a ride, four User Charts on an Overview | 54% adding series to QtCharts, 33% `preprocessData()`, 4% drawing |
| Move the mouse, lines or scatter | **96% or more drawing everything again.** Finding the point under the mouse is about 0.1% |

- Evaluating the formulas is about 0.2%. It is not worth optimising.
- **`preprocessData()` was fixed in M0.** It now adds seconds to midnight itself, which gives the same values. Selecting a ride with seven lines
  went from 247 to 69 ms, and from 608 to 156 ms for the stress ride. The times above, which M2 and M3 have to beat, include it.
- What is left is QtCharts: scatter selection and mouse movement. The new engine has to fix those.

**Compare mode, seen from outside.** 9.1 is confirmed: User Chart, HrPw, Aerolab and Overview tiles plot the same data with it on.
Any chart is laid out a pixel or so differently the second time it is shown, compare or not, so compare images are only
comparable with other compare images.

**What the definition checks allow**, so that nobody relies on them for more. They ignore the page style and `resizable` of an imported chart,
`videoLayout`, the colours of a User Chart's x axis, the title and dates of an LTM chart, empty `zstring` attributes, any settings added on
saving, and three settings charts no longer have (`secondaryMetric`, `showInterval`, `view`). Only versions 16, 20, 21 and 22 come from
real files. For the others the test writes what today's reader expects, so it guards the reader against change and does not prove that an
old file loads.

**Noticed and left alone:**

- The wheel never reaches a User Chart on an Overview, so it cannot resize a selection there. The test expects this, and M4 changes it.
- The shipped Plan layout sets `secondaryMetric` on Agenda, which is now called `secondaryMetrics`, so the setting is ignored.

**An R page after a resize** is laid out again by R from its own recording, 200 ms after the size stops changing, without running the script.
Text and lines keep their size and axes are redrawn to fit. What a script worked out from the shape of the page is not: `lattice` keeps its arrangement of panels
and `legend()` its spacing until the script next runs. `replayPlot()` in R does the same with `lattice`. The other choice is to run the
script every time, which gets those right but repeats its work and anything it prints. Mark accepted the first, 22 December 2026.

**Checklist for user testing**, with ChartTest open and the `analysis` charts of `unittests/Charts/baseline/fixtures.py` imported as a perspective:

1. User Chart with ride data: hover over the plot. The pointer's value is on every y axis and along the bottom, and the legend follows.
2. Hover over an axis: it is highlighted, a line crosses the plot, and other series hide until the pointer leaves.
3. Drag a range on a line chart: points outside turn grey, and minimum, maximum, duration and trend line are drawn. Drag it along, then
   click to clear.
4. The same on a scatter chart, which adds the equation, r² and standard error. The wheel resizes the selection.
5. An R chart: drag the window's edge. The picture stretches, then is drawn sharply when you stop. Try one with a legend, and a `lattice` one.
6. Your own R charts: text, bold and italic, dashes, colours.
7. Rename a perspective to something with `&` in it and restart. It is still there.
8. Compare three intervals, then two date ranges. The charts that support it are as they were.

**User testing:** Mark ran the current build with ChartTest and confirmed that the mouse handling for a User Chart on an Overview is
bad enough to need fixing (M4). He then looked at the finished M0 build with ChartTest and saw no issues.

**Not checked:**

- `ggplot2`, which is not installed. It uses `grid`, as the `lattice` test page does.
- Dragging the edge of a real window with an R chart in it. The test moves a splitter, off screen.
- Train charts (`RealtimePlot`, `ErgFilePlot`, spin scan). They draw only during a session with a device, or a simulated one. Their
  settings are covered by the definition checks. Record them before M11, which is the milestone that changes them.
- The device and split-activity wizards, and the athlete view. The device wizard needs a device, the plot in the other is the small one that
  HrPw and Map also use, and the athlete view has no qwt or QtCharts chart.
- Timings in compare mode. User Chart ignores it, so there is nothing to compare M3 with, but M8 to M10 will need them.
- Maps and other web views are recorded, but are not expected to match from one machine or day to the next.
- Body measures and planned activities. ChartTest has none, so Weight History, Weight Trend, Energy and Nutrition are recorded with no
  points, HRV Trends shows only training stress, and the run and swim layouts show a bike ride.
- Charts drawn without qwt or QtCharts, such as most tiles, have an image but no data.
- Segments takes its styles from the internet, so it may differ when off line.
- Stacked panels draw every time label as "…". Not yet compared with the same chart on a real screen.
- Linux and Windows. The program has only been run on macOS.
- The macOS look of buttons and sliders, because off-screen drawing uses Qt's own style. Baselines from different machines are not comparable.
- The cost of putting a frame on a real screen. GPU charts will have to be measured on screen, so take the old chart's time the same way.

#### M1 results: signed off 22 December 2026

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3. The application is not changed. M2
adds the description of a chart and its samples to `src.pro`, and M3 the rest of the engine.

| Exit test | Result | Evidence |
|---|---|---|
| Frame budget | Pass. The old charts were timed off screen only | Tables below |
| Transitions | Pass | A new ride cross-fades over 15 frames with both rides drawn in each, then the old one is released. Bars morph by key. A change half way through another starts from what is on screen |
| No copies | Pass | The stress ride is sent once, 616 KB. Hover, zoom, selection, resizing and a second chart then send nothing. Thinned levels are sent when first needed |
| Thinning | Pass | 49 thinned lines against the same lines in full: at most 1.01% of drawn pixels differ (cadence, 200 pixels wide), and weight is within 1.5%. A change of level during zoom alters 0.39%. A peak of one sample survives every bucket from 4 to 4096 |
| Text | Pass | No pixel is more than 3 of 255 from `QPainter`, at ratios 1, 1.5 and 2 and at five angles |
| Shapes | Pass | About 1% of drawn pixels differ from `QPainter`, and the total weight is within 0.3% |
| Platforms | Pass | Metal. Where there is no GPU it says so, draws with `QPainter` and does not animate |
| Coexistence | Pass, with an idle video widget | 18 charts, a web view with an animation in it, a `QVideoWidget` and a translucent label share a window, and the charts stay on the GPU. No video was played, and the look was not checked by a person |
| Lifetime | Pass, after two fixes | 35 charts, each a widget, use 116 MB. A chart moves to another window, draws there, and outlives it |
| Page | Pass | Tiles move, scroll and animate beside real widgets at 60 frames per second |
| Export | Pass | SVG with no images in it, text as text, and every sample of every line |
| Interaction (7.1) | Pass, 34 checks, and 10 on the widget | Statistics are checked against a plain calculation |

`chart-engine --test` makes 76 checks and `--screen` 8 more, and all pass. Both `util/` static checks pass.

**Timings** in ms, median, at 3060 × 1726 pixels as in M0. *Done* includes waiting for the GPU to finish. *CPU* does not.

| | Select a ride: CPU, done | Draw again: CPU, done | Mouse move: CPU, done | M0: select, draw, move |
|---|---|---|---|---|
| Seven series, typical | 0.7, 2.8 | 0.4, 2.4 | 0.4, 1.5 | User Chart 69, 37, 70. AllPlot 66, 23, 0.1 |
| Seven series, stress | 0.8, 3.2 | 0.5, 2.8 | 0.4, 1.5 | User Chart 156, 84, 91. AllPlot 98, 31, 0.1 |
| Scatter, typical | 0.2, 1.0 | 0.2, 0.8 | 0.1, 0.8 | User Chart 210, 89, 31. Scatter 3.4, 2.8, under 0.1 |
| Scatter, stress | 0.2, 1.1 | 0.2, 1.0 | 0.1, 1.0 | User Chart 935, 172, 72. Scatter 6.2, 4.9, under 0.1 |

- **These are not quite like for like.** The M0 times for selecting a ride include reading it and evaluating formulas. These start from samples
  already in columns. Drawing again and mouse moves are comparable.
- **Hover is the one place where qwt is faster**: 0.1 ms against 0.4 ms of CPU. It draws the legend and a value on every axis, which AllPlot
  does not. Both are a small part of a frame.

| Charts on one surface, all zooming at once | CPU | Done | Slowest frame |
|---|---|---|---|
| 1 | 0.3 | 1.8 | 2.1 |
| 10 | 0.7 | 2.4 | 2.9 |
| 20 | 1.0 | 3.0 | 3.5 |
| 35 | 1.6 | 4.5 | 5.2 |

The target is 16.7 ms.

**On screen**, 1530 × 863 at pixel ratio 2, 60 Hz. Everything named is animating all the time:

| | Frames per second | 95% of frames within | Slowest | CPU per frame |
|---|---|---|---|---|
| Typical ride, zooming | 60 | 16.9 ms | 17.1 ms | 4.6 ms |
| Stress ride, zooming | 60 | 16.9 ms | 17.1 ms | 5.5 ms |
| Changing ride, cross-fading | 60 | 16.8 ms | 17.1 ms | 5.0 ms |
| Page of 18, charts zooming and tiles moving | 60 | 18.5 ms | 18.8 ms | 7.9 ms |
| The same, scrolling | 60 | 18.4 ms | 27.8 ms | 9.5 ms |
| **35 separate widgets, all zooming** | **50** | **38 ms** | **86 ms** | 9.3 ms |

- **35 separate widgets miss the target.** The cause was not investigated. It is a reason to prefer one surface for a page (10.2). Until M11 a
  tiled perspective has a widget for each chart, so all of its charts animating at once may not be smooth.
- CPU here is that of the whole process, on every thread.

**Faults found on screen and fixed:**

- **A crash in Qt 6.11.3, reproduced with a plain `QRhiWidget`.** A widget that leaves a window keeps a pointer to the window's graphics device
  until it is drawn again. If the window is deleted first and then the widget, it crashes. `RhiCanvas` clears the pointer, which needs
  Qt's private widget header, so `src.pro` will need `widgets-private` as well as `gui-private` in M3.
- **A chart added to a window that was already open** got no device, and fell back to `QPainter` for good. The canvas is now given its parent
  after it is made.
- **Every chart had 16 MB for text**, so 35 used 614 MB. The texture now starts small and grows.
- **The demo's page scrolled at 42 to 49 frames per second**, because its surface was as tall as the page. **`ChartPage` must have a surface the
  size of what can be seen**, move its charts across it, and not draw those out of sight.

**Decisions and changes to the plan:**

- **Thinning starts at 16 samples per pixel, not 4.** With 4 buckets to a pixel, noisy lines looked the same as in full. With 2, up to 5% of
  drawn pixels differed, and with 1, up to 22%.
- **Bars are morphed on the CPU.** A bar chart has tens of values, so there is nothing to gain from the GPU, and no samples are sent.
- **A curve's dashes are measured along x**, so that they stay with the data during zoom without being worked out again. Steep parts have
  longer dashes than `QPainter` gives. SVG export and straight lines measure along the line.

**User testing:** Mark tried the demo on 22 December 2026: "it felt electric. superresponsive". Nothing was reported to fix.

**Not checked:**

- The old charts on a real screen, a page with a video playing, and a display faster than 60 Hz.
- The crash above on any other version of Qt. It has not been reported to Qt.
- Qt 6.8.3, our minimum. Only 6.11.3 is installed here. The shaders are written in Qt 6.5's format, which 6.8 reads.
- Morphing a line, and panels, pies, stacked bars, log axes and legend positions. They come with the shim (4.2).

#### M2 results: signed off 22 December 2026

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3.

| Exit test | Result | Evidence |
|---|---|---|
| Three producers run through the shim | Pass | `GenericChart` still takes the same four calls from User Chart, Python and R. `finaliseChart()` now describes each plot as a `ChartSpec`, and `GenericPlot` draws it with QtCharts. There is no other way in |
| Data matches M0 | Pass | All 176 charts, the same to the byte |
| Images match M0 | Pass, but for the notice | One subject: all 90 charts match, to the pixel. Compare mode: 32 charts have the notice and differ nowhere else. Another, `R compare`, is laid out a pixel differently because the fixtures now have a perspective after it. The M1 commit draws it the same way with the same fixtures |
| Things M0 did not cover | Pass, after one fix | Five new fixtures: every kind of `annotate()`, log axes, ranges with one end given, times on a y axis, dates, a chart at 1.5 times the size, and each place for the legend. Compared with the M1 commit |
| Saved layouts round-trip | Pass | 67 checks. All 39 definitions they save are the same to the byte as before |
| Interaction | Pass, 59 checks | As in M0 |
| Host services | Pass, 18 checks | Subjects against the compare pane, the notice, and that a hidden chart is told of changes once, when it is shown |
| Engine | Pass, 76 checks | Its description of a chart changed. One check from M1 failed unless it was run by itself, because it counted what earlier tests had sent to the GPU. The check is fixed. The engine was right |
| Unit tests and `util/` checks | Pass | The 10 programs that build, and both static checks |

**Timings.** The median chart takes the same time as the M1 commit, within 1%, for each of select, draw again and mouse move. The worst is 3% slower,
and charts that this does not touch vary by 4%.

**What there is now:**

- `src/ChartEngine/ChartSpec.h`: the description. What only the adapter draws so far is marked (M3).
- `src/Charts/GenericChart.cpp`, `describe()`: makes one from what a User Chart or script said.
- `src/Charts/GenericPlot.cpp`, `setSpec()`: the QtCharts adapter.
- `src/Charts/ChartHost`: subjects, theme, one notification with flags, visibility, and the notice. Every chart window has one. User Chart, Python and R
  windows use it, and the others only have the notice. No chart uses `SubjectSet` until M5.
- `src/Charts/ChartProperties`: the one serialiser, in place of four copies.

**Faults found:**

- **Two curves with the same name crashed GoldenCheetah**, from a Python or R script. The last one is now drawn.
- The first version of the adapter was 12% slower to select a range on the Trends Overview, because it converted dates more than once.
- The first version drew the text of an annotation at its normal size whatever the scale of the chart. M0 had no chart to show that.

**Decisions and changes to the plan:**

- **Lazy construction is not done. Mark agreed that it waits for M6.** Until a chart is first shown its properties would have to be held as text, and saving
  a layout would have to write that text back. A mistake loses someone's settings. The recommendation is M6, where `ChartPage` decides when a chart is made.
- **Hover and selection are not events yet.** Only a click leaves the adapter. Nothing would listen to the others before M3.
- **Oddities are kept**, so that the images could be compared. To be settled in M3, where the engine draws these charts:
  - Times and dates on a y axis are not converted, though the axis is labelled as if they were.
  - -1 as the end of an axis means that it was not given, so an axis cannot start or end there.
  - An axis fitted to its data takes no notice of filled series. One that was never configured always includes zero.
  - A log axis that would start at 0 is not moved to 1, though the old code meant to.
  - A regression line on a hidden series stops the rest of that series' annotations.
  - An axis's `visible` setting does nothing, and `GC.setAxis` in R ignores alignment, colours and categories.

**Checklist for user testing**, with ChartTest open and the charts of `unittests/Charts/baseline/fixtures.py` imported:

1. Use your own User, Python and R charts. They look and behave as before, in a window and on an Overview.
2. Select rides and date ranges, change a filter, and switch between perspectives. Charts keep up, and none shows the last ride.
3. Change the colours and fonts in preferences with a chart on another tab. It has them when you go to it.
4. Compare intervals, then date ranges. Charts that take no notice say "Compare not applied" in the bottom right corner, and stop when compare is
   turned off. Is it in the right place, and is it wanted on lists such as Calendar, Agenda and Navigator? (Mark, later: yes, on lists too.)
5. Change a chart's settings, restart, and check that they were kept. Export a chart and import it again.

**User testing:** Mark ran the build with ChartTest on 22 December 2026: "no issues so far". He did not say which parts of the checklist he tried.

**Not checked:**

- The notice on a real screen, or in a perspective of tiles, where it is large beside a small chart.
- The notice on Navigator, Calendar, Agenda and Plan Adherence. No recorded layout compares with them in it.
- A change of colours or fonts while running. It is in the checklist.
- What M0 lists, other than the fixtures above. Linux and Windows. CI had not finished a build of this when it was signed off.

#### M3 results: signed off 22 December 2026

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3. The checks were run off screen, with
a stand-in for `RhiCanvas` that has the same renderer. `RhiCanvas` itself was then tried on a screen, once, for half a minute: a chart of seven
series, stacked bars and a Python chart were drawn by the GPU at 2x, changed ride, answered the mouse, were saved as PNG, and the window closed.

| Exit test | Result | Evidence |
|---|---|---|
| Every row of 7.1 | Pass | `baseline.py --test`, 342 checks. They send mouse events to User, Python and R charts, and compare what the chart says with the samples |
| Redraws no slower than the baseline | Pass, but for bars | Bars take 0.7 ms longer to draw again and 0.4 ms longer to follow the mouse, as measured. About 1 ms of the new time is the test waiting for the GPU. A window should not wait, but that has not been timed on a screen |
| Drawn by the GPU | Pass | Checked for every chart, as QPainter would otherwise take over without a word |
| Same data and axis ranges | Pass | Every range that the old record has is the same, in the fixtures and in the shipped User and Python charts. It has none for times, dates and categories, which were compared by eye |
| Nothing is copied | Pass | Hover, selection and resizing make no column and send no samples to the GPU |
| Other charts | Pass | 59 charts that are not User Charts are the same as M0 to the pixel, but for one that shows the name of the athlete's folder. Not run in compare mode |
| Engine | Pass, 115 checks | Bars on top of each other, pies, log and date axes, markers, values and legend places are new |
| Unit tests and `util/` checks | Pass | The 10 programs that build, and both static checks |

**Timings**, in ms, old then new, from the same build. The new ones include about 1 ms waiting for the GPU.

| Chart | Data | Select | Draw again | Mouse move |
|---|---|---|---|---|
| Seven series | 2 h ride | 68 to 6.7 | 36 to 2.8 | 71 to 2.3 |
| Seven series | 5 h ride | 158 to 7.9 | 86 to 3.6 | 119 to 2.1 |
| Scatter | 2 h ride | 221 to 2.6 | 80 to 1.9 | 30 to 1.6 |
| Scatter | 5 h ride | 927 to 3.3 | 202 to 1.8 | 71 to 1.8 |
| Stacked bars | | 3.7 to 2.1 | 1.0 to 1.7 | 1.0 to 1.4 |
| Python lines | 5 h ride | 97 to 8.9 | 77 to 3.1 | 151 to 2.9 |
| R lines | 5 h ride | 163 to 76 | 77 to 3.1 | 152 to 2.4 |
| Weekly | 6 months | 8.0 to 2.7 | 4.9 to 1.8 | 5.2 to 1.6 |

What is left of selecting a ride in an R chart is R itself.

**What there is now:**

- `src/Charts/ChartWidget`: the host. One surface, with a `ChartScene` for each plot. Scrolling moves the scenes.
- `GenericChart::finaliseChart()` gives its specs to that, or to `GenericPlot` when on an Overview.
- **To see old and new side by side**, put `(old)` in the Sub-title of a User Chart, in its settings, or in the title that a Python or R script
  gives to `GC.setChart`. It is then drawn by QtCharts, at once. The name of the chart's window does not matter. `oldcharts` in
  `configglobal-general.ini` is other text to look for, or `*` for all of them and the workout wizard. It goes when the old code does.
- `WorkoutWizard`'s plot, by the engine. The qwt one is still there, behind `*`.
- Exporting an SVG writes lines and text, not a picture of them.
- `unittests/Charts/baseline/canvas.cpp`: Qt will not draw a `QRhiWidget` without a screen, so the baseline program is linked with this in place
  of `RhiCanvas`. It is the same renderer on the same GPU. `RhiCanvas` itself is only tried on a screen. `baseline.py --old` draws the old way.

**Faults found in the engine from M1:**

- Dashes were measured along x, so a dashed line lost its steep parts. They are now measured along the line.
- The last label of an x axis was cut off when there was no axis on the right.

**Different on purpose:**

- Axes have round numbers. Before, they divided the range in four, whatever that gave.
- The legend is in the order of the series, after x. It was the other way round. The x axis of a scatter chart has an entry even when a series has its name.
- Hover gives the nearest sample, and zero is a value (7.2). Hold and drag pans. Double click zooms to a selection, or shows everything. Ctrl and the wheel zooms.
- Bars are wider. Labels that would have been "..." are drawn. Values beside samples are the size of the legend's text.
- A chart with no dates in it has no labels on its date axis. They were all 1 January 1970.
- The equation of a trend is written `y = m x + c   r² = n`, and is left out when there are fewer than two samples to fit. It was all zeros.
- The workout wizard's watts start at zero. They started at the lowest in the workout.

**Oddities from M2, and what the engine does:**

| Before | Now |
|---|---|
| Times and dates on a y axis were not converted | They are |
| An axis fitted to its data ignored filled series | It includes them |
| A trend on a series that has no line was not drawn, and stopped the rest of its annotations | All are drawn |
| A log axis that would start at 0 was not moved | It starts at the lowest value above 0 |
| -1 as the end of an axis means it was not given | The same, as scripts depend on it |
| An axis never configured always includes zero | The same |
| An axis's `visible`, and most of `GC.setAxis` in R, do nothing | The same. It belongs in a change of its own |

**Decided by Mark, 22 December 2026:**

- New data cross-fades only when the chart's own Animate setting is on, as now. Zoom, and hiding a series, are always animated.
- The oddities are settled as in the table: the four changes stay, and -1 and zero on axes stay as they were.
- An axis's `visible`, and `GC.setAxis` in R, are to be fixed in a change of their own with its own issue, outside this plan.

**Checklist for user testing**, with ChartTest open and the charts of `unittests/Charts/baseline/fixtures.py` imported:

1. Duplicate a User Chart and add `(old)` to the Sub-title of one, in its settings. Compare them side by side, on a tiled perspective.
2. Hover over the plot, an axis and the legend. Drag to select, drag the selection, click to clear. Double click to zoom, and again to go back.
3. Select rides quickly, the 5 hour one included. Resize the window, and scroll a chart with stacked series.
4. Python and R charts, then close the tab and the athlete. A Python chart has a history of crashing on close.
5. Move the window between screens of different sharpness. Text stays sharp.
6. Change colours and fonts in preferences.
7. Save a chart as PNG and as SVG.
8. Options, Create a new workout.

**Found, and not changed:** deleting a row in the workout wizard does not redraw its plot, in `master` too. It needs an issue of its own.

**Not checked:**

- On a real screen: R charts, moving between screens, resizing, tiled perspectives beside web views, and closing one athlete of several.
- Timings on a real screen. A mouse move took as long as a frame for every chart, so it says nothing about the bars. Changing colours while running.
- Compare mode, which these charts ignore until M5. Linux and Windows.

#### M4 results: signed off 22 December 2026

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3. Checked off screen only. The tile's own drawing code is what was tested, with
no stand-in, as it needs no window.

| Exit test | Result | Evidence |
|---|---|---|
| Every row of 7.1, on a tile | Pass | `baseline.py --test`, 414 checks in all. Events are sent to the page, as the system does, for 11 tiles of every kind on three Overviews |
| Every check in 10.5 | Pass | Selection, moving it, click-through, legend, hover, wheel, and moving and resizing a tile. A drag that ends over another tile stays with its own chart, which gets the release |
| Redraws no slower than the baseline | Pass | Below |
| Drawn by the GPU | Pass | Checked for every tile |
| Nothing is copied | Pass | All of 10.5, and resizing the page, makes no column and sends no samples to the GPU |
| Other charts | Pass | 67 charts of the shipped layouts against M0, one subject. Those that differ are User Charts, Overviews that have one, and a page that shows the name of the athlete's folder |
| Engine | Pass, 120 checks | Text at the sizes a tile has, and thin lines, are new |
| Unit tests and `util/` checks | Pass | The 10 programs that build, and both static checks |

**Timings** for a whole Overview, in ms, old then new, from the same build, and including the GPU and bringing the image back.

| Overview | Data | Select | Draw again | Mouse move | A frame while the page zooms |
|---|---|---|---|---|---|
| Seven series, scatter, bars, pie | 2 h ride | 259 to 17 | 97 to 12 | 25 to 2.3 | 37 to 12 |
| Seven series, scatter, bars, pie | 5 h ride | 988 to 21 | 194 to 13 | 47 to 2.2 | 67 to 11 |
| Panels, marked, styles, annotated | 2 h ride | 488 to 18 | 142 to 13 | 66 to 2.0 | 89 to 13 |
| Panels, marked, styles, annotated | 5 h ride | 1936 to 22 | 420 to 14 | 253 to 2.0 | 298 to 14 |
| Weekly, pie, rides | 6 months | 20 to 10 | 22 to 8.5 | 8.8 to 2.0 | 16 to 7.8 |

While the page zooms, every chart is drawn at a new size in every frame. With four charts that is close to the 16.7 ms target, so a page with many
more will miss it. M6 removes the cause.

**A fault from M3, fixed here:** a double click on a selection did not zoom to it with a real mouse, in a chart window or on a tile.
The first click cleared the selection. The tests sent a double click without that first click. They now send what the system does.

**What there is now:**

- `src/ChartEngine/rhi/ImageCanvas.cpp`: a third way for a `ChartView` to be drawn, `Image`. The GPU draws into an image at the size it has on the screen, and
  the image is painted until something changes. All tiles share one graphics device. An SVG export gets lines and text.
- `GenericChart` gives its specs to `ChartWidget` on an Overview too. QtCharts now draws only charts with `(old)` in the title.

**Different from the plan, agreed by Mark on 22 December 2026, as M6 deletes either one:** there is no `ChartTile` class. The User Chart stays in its `QGraphicsProxyWidget`, which Qt supports for ordinary widgets, and
only its canvas is different. Its input is from its own widget, with no filter on the scene, so the rules in 10.5 hold. This keeps one copy of the mouse and
scrolling code, and there is less to delete in M6.

**Different on purpose:**

- The wheel resizes a selection in a scatter chart on a tile. Before, it was not sent to a tile. Elsewhere it scrolls the page, as before.
- "Within 10 pixels" of a point, and how far a click may move, are measured on the screen. They were measured in the units of the scene, about four to a pixel,
  so a hand had to be very still.
- A line of data is never thinner than one pixel of the screen. Lines of the grid and axes fade when they are, as before.

**Checklist for user testing**, with ChartTest open and the charts of `unittests/Charts/baseline/fixtures.py` imported in Activities and in Trends:

1. Drag to select on a tile, let go, and move the mouse. The selection must not follow it. A lost release was the fault in #3992, and only a real mouse can show it is gone.
2. On an Overview with several User Charts, hover over the plot, an axis and the legend. Drag to select, drag the selection, click to clear.
3. Double click to zoom, and again to go back. Hold and drag to pan.
4. Click a point of a scatter chart of rides in Trends. It goes to the ride.
5. Scroll with the wheel or trackpad over charts, and with a selection in a scatter chart.
6. Move and resize tiles, resize the window, and add and remove a User Chart.
7. Put `(old)` in the Sub-title of one of two copies, and compare them. Is the text sharp, and are the lines the right weight?
8. Select rides quickly. Change colours and fonts in preferences.
9. Save the Overview as PNG and as SVG.

**Not checked:**

- Anything on a real screen: sharpness, the feel of it, a trackpad, the cursor while panning, and moving between screens.
- A machine with no usable GPU, on an Overview. Many User Charts on one Overview: the most tried was four. Linux and Windows.
- `--version` prints `QObject::connect(QObject, Unknown): invalid nullptr parameter`. Where it comes from, and whether it was there before this work, is not known.

#### M5 results: signed off

**Signed off by Mark, 23 December 2026**, with the six points at the end as built.

**Started 22 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3. Checked off screen only.

| Exit test | Result | Evidence |
|---|---|---|
| A comparison of one is identical to normal mode | Pass | With one ticked, 18 charts of every kind are the same as when that ride or range is selected, in data and to the pixel, and it goes when comparing ends (`compare.h`). Two differences for an interval are not in those charts: see below |
| Nothing changes when not comparing | Pass | Recorded before and after compare was added. Every chart that is not a User Chart being compared is the same to the byte and the pixel |
| Results changed by the DataFilter fix are listed | Pass | Below |
| Each subject has the right values | Pass | Two whole rides and three ranges. Every series has the values it has when that ride or range is selected |
| Every row of 7.1, when comparing | Pass | `baseline.py --test`, for line, scatter and bar charts of rides |
| Engine | Pass, 151 checks | The legend table is new |
| Unit tests and `util/` checks | Pass | The 10 programs that build, and both static checks |

**Timings**, in ms, off screen. One ride or range is no slower than M3 and M4. Comparing, the time for this chart alone when something is ticked:

| Chart | Data | Compute and draw | Draw again | Mouse move |
|---|---|---|---|---|
| Two axes | 2 h and 5 h rides | 6.1 | 2.8 | 1.6 |
| Scatter | 2 h and 5 h rides | 4.3 | 2.1 | 2.1 |
| Days | 3 ranges | 3.5 | 2.1 | 2.2 |
| Weekly bars | 3 ranges | 3.4 | 1.4 | 1.3 |

When something is ticked in Activities, the charts that already compared take about 60 ms more, even when none of them is showing. That was there before.

**A whole ride as an interval is not quite the ride.** Its metrics are worked out again, so differ from the saved ones in the last digits (less than 1 in 100,000), and the
fixture rounds them. `l1_sustain` to `l10_sustain` are 0 for any interval, by design. `intervals()` finds none in a compared interval, where it gave those of the whole ride.

**Results changed by the DataFilter fix.** Of 220 charts, 12 changed, and all are in the new fixtures. Nothing in the shipped layouts did.

| What | Before | Now |
|---|---|---|
| `daterange(from, to, daterange(start))`, and `stop` | The dates selected, or 0 in Activities | The dates given |
| `zones()` in a User Chart | Of every ride there is | Of the dates selected, and the rides found by a search or filter |
| `zones()` inside `daterange(from, to, ...)` | Of every ride there is | Of the dates given |
| `estimates()` in a User Chart | Of all dates | Of the dates selected. From reading the code: ChartTest shows no difference |
| Trends formulas on an Overview with no ride selected | Nothing | Work, using the last ride in the range. From reading the code: not run |

**What there is now:**

- `ChartHost::comparing()` and `subjects()` say what a chart is about, and skip an athlete that has been closed. `UserChart` runs its programs for each subject, with
  that subject's athlete, dates and filters, and lines up the results.
- Colour is the subject's. The legend is a table: a row for each subject and a column for each series. A click on either hides all of it, and on a value just that one.
- Dates count in days, weeks, months or years from the start of each range, from 0, and the legend has the real date. A range that starts more than a year before its data
  counts from the data. Limits set on a date axis are not used. Bars with names go together by name.
- Pies, stacks and percentages have a chart for each subject. Stacks share a scale.
- A chart with `(old)` in its title ignores compare, as before.
- What is selected makes no difference while comparing, and no ride need be selected. With nothing ticked, nothing is drawn.
- An interval has bests of its own. `meanmax()` gave those of the whole ride. That applies to every chart that uses the interval's ride, and is a commit of its own.

**Checklist for user testing**, with ChartTest open and the page called Compared from `unittests/Charts/baseline/fixtures.py` imported in Activities and in Trends:

1. In Activities, drag two or three intervals of different rides to the compare pane and turn it on. Look at each chart. Turn it off, and on again.
2. In Trends, the same with two or three seasons, of different lengths.
3. Move over the lines and read the table. Are the values, names and dates right? Is it clear which line is which?
4. Click a subject, a series and a value in the table, and click again.
5. Untick all but one. It should look as it does when that ride or season is selected.
6. Change a colour in the compare pane, and tick and untick.
7. In the Rides chart in Trends, click a point of each subject. It goes to the ride.
8. Drag to select, double click to zoom, and hold and drag to pan, while comparing.
9. Your own User Charts, comparing: is anything hard to read?
10. Open a second athlete, and compare a season or an interval of theirs with one of ours. Then close them.

**Not checked:**

- Anything on a real screen, Linux and Windows.
- A second athlete. The tests have one. A range taken from another athlete keeps the filters active in *our* window, so with a search active it finds none of their rides. LTM does the same.
- `store()` and `fetch()` in a program that is run for several subjects, which share what is stored.
- More than three subjects. The table grows by a line for each.

**Decided** with the sign-off, all as built:

1. *User Charts on an Overview* keep the notice until M6, which makes every tile compare. Recommended, as all of a page then changes at once.
2. *User Charts in Plan* do not compare. It has no compare pane, and what is on in Trends would leak into it. Recommended.
3. *Functions and the perspective's filter.* `metrics()` and others honour a search but not the filter of the perspective, while `activity { }` honours both. That is as it
   was. Changing it would be more consistent, but changes existing charts. It is left here, and is #4996.
4. *How series share a panel*, as in 9.2. The alternative is a panel for every series.
5. *Dates count from the start of each range*, with the real date in the legend. Recommended, as ranges would otherwise be drawn one after the other.
6. *Nothing ticked draws nothing*, where the old charts vary. Recommended, as showing the selected ride would look like a comparison.

**Found, and changed in M9b:** the Model curve of the shipped ODPM chart has an opacity of 1%, so it can't be seen, with QtCharts either. So have 13 others that we ship, in Weight Trend, Energy and Nutrition. They are read as 100% (12).

#### M6 results: finished 24 December 2026

**Started 23 December 2026.** Apple M4, macOS 27.4, Qt 6.11.3. Checked off screen only.

**Before the container changes**, so that what follows can be compared with it:

- Every tile's contents are recorded, and how tiles answer the mouse is checked (`tiles.h`): 103 checks passed on the old code.
- The time for a mouse move is measured over each kind of tile, wherever it is on the page (`baseline.py --times`).

**Mouse handling, still on the old container.** Positions come from events. What is under the mouse is worked out by one function for each tile, used for both
painting and clicks. The same 103 checks pass, with 2 more, and all 24 Overview recordings are the same to the pixel and in what the tiles hold.

- **Fixed on the way:** a click on a table, one of the bests or a bubble was only understood once the tile had been painted again, so a quick one could be lost.
  A check covers the table. A bubble also stayed highlighted if the mouse left quickly.

| Mouse move, middle of 40 in ms (slowest but one) | Before | After |
|---|---|---|
| Table, activities | 0.75 (1.80) | 0.74 (1.85) |
| Intervals | 0.61 (0.87) | 0.61 (0.65) |
| Rating | 0.01 (5.56) | 0.01 (4.41) |
| Table, trends | 0.65 (0.97) | 0.79 (1.10) |
| Bests | 0.41 (1.86) | 0.35 (0.53) |
| Activities | 0.79 (0.94) | 1.04 (1.74) |
| Donut | 0.02 (0.34) | 0.03 (0.58) |

One run of each, so small differences mean little.

**Engine, for a page that scrolls.** Two gaps, found by reading it and now covered by tests (184 checks pass, 23 of them new). Charts recorded in the application are the same as in M5.

- `Clip` did not apply to lines, fills and points on the GPU, though it did in `PainterRenderer`. A chart scrolled partly off the page would have drawn over what is beside it.
  A fill also faded over the part that can be seen, and not over the whole plot.
- Pictures shown only while the mouse is over something were kept until the page was next drawn in full.

**Labels without colons on small tiles.** In `More_tiles` the time labels of one tile have no colons, if the same chart was shown in a window first. This is in the M5 recording too, and
can be repeated. For the same text, font, size and scale, `QPainter` gives different pixels once the font has been used at full size, seen where the text is scaled to
less than a quarter and is about 10 pixels high. The new page had it too, when zoomed out.
**Fixed:** text that ends up tiny on the screen is filled as a shape (`paintText()`), except when exported. Pages at their normal size are the same to the pixel.

**The new page.** `ChartPage`, `PageItem` and `ChartSpace` replace the `QGraphicsScene`, and every tile, the athlete view and export are on them.
`ImageCanvas` and the proxies are deleted. `ChartSpace::layoutItems()` is not changed by a line.

- All 24 Overview recordings have the same tiles in the same places as before, and hold the same, but for zones with no data, which were not a number and are now zero.
  User, Python and R charts in windows are recorded the same as in M5, to the pixel (31 compared).
- The mouse checks all pass on the new page, as do those of charts, compare and the rest of `baseline.py --test`, and 241 checks of the engine.
- Zone and Donut are drawn by the engine.
- A User Chart tile that is out of view is not computed until it is scrolled to. A check covers it.

**What looks different:**

- Text keeps its size. In a window 1600 wide the shipped layouts have larger text or smaller by up to a tenth, so more or less of a page fits. It no longer changes with the width.
- Zone bars are wider, as in User Charts. The slices of a donut are all slightly apart, and not only the largest, and its labels no longer overlap.

| Every tile, ms | Old page | New page |
|---|---|---|
| Choose another activity | 5.0 to 5.3 | 7.2 to 7.7 |
| Choose another date range | 5.4 to 7.1 | 6.6 to 8.0 |
| Draw all of it again | 3.2 to 5.5 | 5.0 to 6.5, with 1.1 to 1.7 of it waiting for the GPU |
| Mouse move, slowest of 15 places | 0.7 to 1.5 | 0.01 (activities), 1.0 (trends) |
| Mouse move over a table, middle and slowest but one | 0.7, 1.9 | 0.01, 3.9 |
| One step of a zoom | 4.3 to 6.5 | 6.0 to 9.0 |

The new page is timed until the GPU has finished, which a window does not wait for. A mouse move is only paid for when something changes.
Measured again at the end: another activity 6.8, another range 6.1 to 6.7, all of it again 4.5 to 5.6, and a step of a zoom 5.1 to 6.3. So date ranges are no slower, and
**choosing an activity is still about 2 ms slower**, as all tiles are painted into new pictures. That is within a frame.

The athlete view has checks of its own: its buttons, dragging a card, and choosing an athlete.

**Compare on every tile.** The page tells each tile who the subjects are (`ChartSpaceItem::setCompared()`), as it gets them from its `ChartHost`. Plan is meant to be left alone, which no check covers. What a tile does is in 9.3.

- Values are beside each other, with how much each differs from the first, which is worked out from what is written. When there is no room the font gets smaller, then the differences go,
  and then it says how many more there are.
- A tile with nothing to compare says so. Tables of intervals are among those, as something in the compare pane is an interval already and has none of its own.
- The Intervals tile has one bubble for each. The Activities tile counts days from the start of each range.
- Routes are drawn at one scale, in place if they are near each other, and otherwise on top of each other.
- **Checked:** with two rides, and with three ranges of dates, each of the tiles says of each subject what it says when that is all that is selected. Also one ticked, none ticked, comparing on and off, a
  hidden page, a sorted table, and that selecting something else changes nothing. Values were laid out for 1 to 40 subjects in small and large tiles.

**The small charts are drawn by the engine:** the sparkline, bubbles and route. One route now fades into the next, where it used to bend into it. The stars, bars and rating are still painted.

**The device wizard's plot** is drawn by the engine, with the fit as a line and not as 200 squares.

**QtCharts is gone**, with `GenericPlot`, its legend, selection and annotations, `Quadtree`, and the `(old)` switch. The linear fit of `lr()` moved to `DataFilter`, with the same arithmetic.
About 4,600 lines fewer.

- Built from nothing in a clean checkout, neither the application nor any test program links QtCharts. The application starts, and the unit tests pass (Wahoo not run, #4986).
- **The Windows installer** listed `Qt6Charts.dll`, and AppVeyor builds the installer, so that line is gone. `Qt6OpenGLWidgets.dll` was only there for QtCharts, so it is now optional.
  Neither has been tried: the next AppVeyor build is the test.
- The AppVeyor build for macOS still installs the QtCharts module, which does no harm. That is for the maintainers.
**Compared with M5 at the end:** 235 of the 260 charts recorded in both are the same to the pixel and in their data. The rest are 22 of Overviews, `Images` twice, which always differs, and one PMC in compare,
where the bars are about 5 pixels to the side. That one is drawn by qwt, and holds the same data. The cause is not established. It may be the page size it was first laid out at.

**Found, and not changed:** the Activities tile leaves out the first tenth of the days when x is the date. It is meant to leave out activities with next to nothing, and treats dates the same way.
It does not when comparing.

**Known, and put right in M6a:** in a small donut, the label of a slice could lie over the name of the subject when comparing.

**Not checked:** compare with a second athlete's activities on an Overview, by a check or by eye. An Overview in Plan or the diary, which is not among the recordings, while comparing. Comparing with no activity selected. The real screen, for anything after Mark's look on 23 December. Windows and Linux, other than that CI builds them.

**Signed off by Mark, 24 December 2026**, after using a build with compare on the tiles. With it:

- Choosing an activity may be about 2 ms slower than before, an exception to the exit test.
- Building a chart only when it is first seen (10.3) moves to M11, where tabs move to `ChartPage`. Holding settings as text and writing them back can lose them, so it needs care. A User Chart
  tile already waits to compute until it can be seen.
- The first tenth of the days in the Activities tile is to be fixed apart from this plan.

#### M6a results: signed off by Mark, 24 December 2026

**Chosen by Mark, 24 December 2026**, after using the prototype:

- **Tiles stay where they are put**, on a grid that may have gaps. Others make way when the mouse pauses. Gaps are closed only when asked. When others move matters more than how they are placed, as measured below.
- **While comparing, tiles with a single value grow** to show everyone, and those below move down. Tables keep their size, as with 5 rides they would be about three times as tall. A saved layout is not changed by it.
- **All of the look:** rounded corners and shadow, a tile that lifts and keeps its contents, buttons that fade in, numbers and charts that change together, a tile that fills the page.

**As built in the application:**

- **Placing:** `Gui/TileGrid`. The bottom edge, right edge and corner of a tile set its size, and the gap between two columns their widths. Esc puts a drag back, and
  Undo Move and Tidy Tiles are in the chart's menu. A new tile goes to the top left.
- **Tiles that touch are a stack** (Mark, 24 December 2026, after trying it). Those that rest on a tile follow its bottom edge down and up, and the same when its width changes. They close up when it is
  removed. One with a gap above it stays, until the edge gets to it. A wide tile goes up only as far as those above it in its other columns allow. A tile that is moved away does leave a gap. It is meant to: a tile stays where it is put, and the rest stays too. If in use Mark nearly always tidies after a move, look at it again. A gap that
  was filled by making a tile taller does not come back when it is made shorter later, other than with undo.
- **Saved layouts** have a new key, `row`. Without it, rows are worked out from `order`, and tiles are where they were. The M6 build opens a layout with rows, and drops them when it saves.
- **While comparing**, the KPI, RPE, Metric and Metadata tiles grow. Tiles can't be arranged while any has grown, as the rows seen are not those that are saved. A tooltip says so.
- **The athlete view** has the look, but its cards always close up, and only their height can be changed.
- **Buttons** show only while the mouse is over a tile. Three dots take the place of the gear.
- **A double click on a title** fills the page with the tile. Another, or Esc, puts it back. This is not saved.
- **In a small donut**, labels now keep clear of the subject's name.

**Timings**, off screen, against the M6 build on the same computer, in ms:

| | M6 | M6a |
|---|---|---|
| Choose another activity or date range, Overview | 12.9 to 17.7 | 12.9 to 17.7 |
| The same, a page with every tile | 6.1 to 6.9 | 6.4 to 7.1 |
| Draw all of it again, Overview | 6.2 to 6.8 | 6.0 to 6.5 |
| The same, a page with every tile | 4.6 to 5.4 | 4.3 to 5.1 |
| Mouse over a tile, once its buttons are there | 0 to 1.2 | 0 to 1.3 |
| A frame while its buttons fade in, slowest of 15 places | no fade | 1.9 to 2.9 |
| A frame while every tile fades, or tiles grow and move down | not measured | 1.6 to 2.0, slowest 3.6 |
| One step of dragging the gap between columns | not measured | 2.8, slowest 4.2 |
| One step of dragging the largest tile | not measured | 4.2 |
| One step of changing its size | not measured | 4.6 |

All that is done for every frame is within the 16.7 ms there is. Choosing a date range on the shipped trends
Overview takes one frame longer than that, as it did in M6.

**Checked**, off screen, on macOS: 737 checks of tiles and of User Charts on the page, the rest of the interaction checks, and 246 of the engine, with none failing. 260 charts were recorded and compared with
those of M5. Overview pages differ, as they should, and *Tracker* is one. In windows, a pie differs, as its lowest label now keeps inside the plot, and `Images`, which shows the folder. *PMC (TriScore)* and the four
*Ignores* differ from M5, but not from the M6 build recorded on the same day. Before the look was changed, 20 pages were the same to the pixel as in M6, so layouts load as they were.

**Tried by Mark** on the real screen, with real rides. **Not checked:** the page with QPainter in place of the GPU, other than as it is exported. The athlete view with more than one card.

**The prototype**, 24 December 2026, was `unittests/Charts/layout/`, a program of its own on the chart engine. It is deleted, as the choice was made, and is still in `32798a55c`. It opened the two shipped Overviews, or any
exported `.gchart` of one, with made up contents. Nothing in `src/` is changed. These can be switched at any time:

- **Tiles:** *as now*, copied from `ChartSpace`. *Stay where they are put*, on a grid that may have gaps, where what is in the way goes down. *Close up*, the same, but tiles then go up to fill gaps.
- **Others move:** during the drag, when the mouse pauses for a quarter of a second, or on letting go. An outline always shows where the tile will land.
- **Look:** rounded corners and a shadow, a tile that lifts and keeps its contents while dragged, buttons that fade in, numbers and charts that change together, a tile that fills the page. Light and dark.
- **Compare:** 2 or 5 rides, with tiles that keep their size or grow.

On the grid what a drag does is always worked out from how things were when it began, so taking a tile back puts all the others back too. A tile's right edge, or its corner, sets how many columns it
spans. Column widths are changed between columns, and one gives what the other gets. Edges can be taken hold of within 9 pixels, and now it is 4. Esc cancels, and there is undo.

**Measured:** every tile of the shipped layouts dragged to where each of the others is, 848 drags of about half a second, with tiles gliding as they do on screen. Averages for each drag, for activities and trends:

| Tiles | Others start to move, on the way | Others that ended somewhere else | By how many rows in all |
|---|---|---|---|
| As now | 12.3, 9.0 | 6.0, 5.6 | 151, 180 |
| Stay | 25.2, 22.2 | 5.1, 4.8 | 84, 90 |
| Close up | 14.3, 13.5 | 5.7, 5.2 | 90, 97 |

- **A grid alone does not calm it.** If others make way during the drag, more of them move than now, as each place on the way is made room for and then put back. On letting go it is none, and on a pause only
  where the mouse stops. Drags of two seconds say the same. When they move matters more than how they are placed.
- A grid about halves how far things have moved at the end. The number of tiles that move is much the same, as the shipped layouts are full, so a tile that is put among others has to push some down.

**Saved layouts:** both shipped ones start in the same place on a grid, and closing up moves none of their tiles. A grid needs one thing that is not saved now, the row of each tile. It would be a new key, worked out from
the layout when it is missing. `order` can be written so that an older release, which ignores the key, shows the same tiles in the same columns without the gaps.

**For the engine, if chosen:** frames in the prototype are made of small stretched pictures. The shape for them is not added yet.

**Checked off screen:** 69 checks, of placing, the mouse events a window gets, and everything there is to choose in the window.

**Not checked:** the real screen, so the first start on it is a test. That *as now* does the same as the application during a drag, other than that the code is a copy of it. Older releases with a new key.

#### M7 results: signed off by Mark, 25 December 2026

The proof came before parameters, as they are of no use if a formula can't match the original. The four charts, and the
Distribution in Trends, were written as plain User Chart programs with fixed values, and compared with the originals in the same build.

**Values.** Compared for the settings we ship, on the typical ride, or six months for Distribution:

| Chart | Result |
|---|---|
| Histogram: power, heart rate, speed | Every bin the same |
| Distribution: power in W/kg, speed | The same but for the last bin, which the original loses |
| Scatter: gear ratio and slope | All 7,201 points and the averages of 22 intervals the same |
| HrPw | The fit, R, delay, power at 150 bpm and both histograms the same. 38 more points at the end, which the original leaves out though it does not shift the rest |
| PfPv | The same points in each band of gear ratio. Repeated points are not removed |

**Speed.** Milliseconds to select a ride, typical then stress, or 6 then 3 months. Drawing again is quicker than the original in every one:

| Chart | Original | User Chart |
|---|---|---|
| Histogram, power | 14.6, 30.7 | 2.1, 1.8 |
| **Histogram as it is shipped, with zones and intervals** | 14.6, 30.7 | **2.1, 2.6** |
| Scatter | 3.3, 6.4 | 2.0, 2.3 |
| **Scatter as it is shipped: three series** | 3.3, 6.4 | **2.6, 3.8** |
| **Scatter with a trend line, smooth** | not timed | **2.7, 4.7** |
| HrPw | 13.3, 19.4 | 7.8, 13.4 |
| **HrPw as it is shipped: five series** | 13.3, 19.4 | **6.0, 11.5** |
| PfPv, a series for each band of gear ratio | 3.7, 6.1 | **5.5, 8.6** |
| PfPv, one series, without the colours or averages | 3.7, 6.1 | 3.3, 4.9 |
| PfPv, one series with a colour for each point, and the averages of intervals | 3.7, 6.1 | 3.3, 4.3 |
| **PfPv as it is shipped: five series, by gear ratio** | 3.7, 6.2 | **3.5, 5.1** |
| **The same, by power zone** | 3.7, 6.2 | **3.5, 5.2** |
| Distribution, power | 2.4, 2.5 | 1.9, 1.6 |

- **PfPv is one series, with a colour for each point.** It passes, but only just did at first (4.3 against 3.7). Two things made up for it. Only the first series gets the samples, and
  the others use its points with `curve()`. And the table of metric names is shared by every program, instead of made again for each, which saves about 0.15 ms for each
  series of any chart whenever it is drawn. Drawing PfPv again takes 1.3, against 2.1.
- The 3,703 different points, the four quadrants and the averages of all 22 intervals are the same as in the original. **Different on purpose:** a point without a gear ratio is drawn in the colour of
  the series, where the original leaves it out. An interval has its own colour, not one by its place in the list.
- **PfPv is a kind of User Chart, `pfpv`, and the old chart becomes one when it is loaded** (`src/Charts/RetiredCharts.h`). It has the maximum power curve, the time in each quadrant in the
  corners (`annotate(topleft, ...)`, and the other three), and the points of selected intervals, with or without the rest. The checks are in `unittests/Charts/baseline/pfpv.h`, which works everything out from the
  ride itself. The code of the old one is still built, but not used, until Mark signs off.
- **Points are coloured by power zone, instead of shading behind them** (Mark, 25 December 2026). *Color by* is nothing, gear ratio or power zone. A saved chart with shading on becomes one by power zone, whatever it
  had for gear ratio. **Gone:** *Merge intervals*, which was hidden, and the points of an interval when the mouse is over it in the sidebar. A saved watts, cadence or crank length was never used.
- **Scatter is the kind `scatter`, and the old chart becomes one.** The checks are in `unittests/Charts/baseline/scatter.h`. They work the points out from the ride, and also run the old plot
  beside the new for eight settings: the points, the averages and the selected intervals are the same, but for what follows. **Different on purpose:**
  - *Ignore zeros* leaves out zeros. The original left out everything between -1 and 1, such as 1,549 of 7,084 points of slope, and altitudes under 1 m.
  - Smoothing is the average of a point and those before it. The original took whole numbers away from its running total, so it drifted.
  - The axis of gear ratio fits the data, and was always 0 to 7. An interval has its own colour.
- **Gone from Scatter:** the right side of torque effectiveness and pedal smoothness, the ways of comparing that took X or Y from the first interval, and the points of an interval under the mouse in the sidebar.
- Pedal force and velocity are not data series. Of each other, a saved Scatter becomes `pfpv`. With anything else the formula is put in place of the parameter (`UserChart::Instead`). Torque
  would not do instead: files from FIT have none.
- **HrPw is the kind `hrpw`, and the old chart becomes one.** The checks are in `unittests/Charts/baseline/hrpw.h`, and ran the old chart beside it: the fit, R, delay, power at 150 bpm, averages, points and both
  histograms are the same. Smoothing and the delay are in seconds, whatever the recording interval; they were never saved. Points are coloured by time, power zone or not at all. As in PfPv, a zone colour takes the
  place of the shading. **Different on purpose:** the axes end where the data does, and not at 500 watts, and the histograms are outlines, as an area is only filled downwards. The last 6 points, which the original left out,
  are there. **Gone:** the small chart of power and heart rate below it, which was hidden in the one we ship.
- **A converted chart does not make its settings pages until they are seen.** Each saved property converts it again, which took 58 ms to open one, and takes 3.
- When comparing, each subject has its own quadrants, one below the other. The original added them all up.
- **Checking a program was most of the cost of a short one.** Twelve regular expressions were made again for every function in it, about 0.9 ms for each series. They are made once for each thread. PfPv went from
  7.5 to 3.5, and every formula gains.
- **The M0 time for PfPv is wrong.** ChartTest has no crank length, so the original drew no points. The times here are with 172.5 mm. Set it for the baselines.
- PfPv ignores the watts and cadence saved with it: choosing a ride puts CP and the average cadence in their place. The User Chart does what is seen, not what is saved.
- At first HrPw took 17.5 and 38.6. The functions for vectors were made up to 7 times quicker, for every formula. 142 recorded charts, all those with a formula among them,
  are the same to the byte.
- Hover takes about 1 ms, nearly all of it waiting for the GPU, where the originals take 0.05.

**Histogram** in Activities is the kind `histogram`, and the old chart becomes one, or the kind `zones` with bars when it showed the time in zones. The checks are in
`unittests/Charts/baseline/histogram.h`, and ran the old chart beside it: every bin is the same for 9 kinds of data and widths, from 0.05 W/kg to 3 watts, with and without zeros, in
minutes and percent, and in miles per hour. So is the time in each zone of power, heart rate and W'bal.

- **What it needed.** *Steps* as a way to draw a series, which are in the engine so that a bin is counted once in a selection, and hovering is in the bin up to its end.
  `annotate(vbands|hbands, labels, colors, starts)`, for the zones behind it. `dist(SERIES, values|secs|step)`: what is counted, when it was, and how far apart the bins are. `zones()` takes a data series, and
  has `from`, `seconds` and `label`. A bin can be as narrow as 0.01.
- **Different on purpose:** the time in the intervals that are selected is drawn. The original has a curve for it, but `isSelected()` tests for no ride where it means a ride, so it was always empty but for W'bal.
  The axis starts at the first bin with something in it, for all data and not only heart rate. Zones always have their limits, and there are none for speed on a ride, where the original went back to
  the plain histogram. Torque stays in N-m in imperial units, as everywhere else.
- Polarised zones were gone at first, which Mark agreed to on 25 December. They came back with the Zone tile, which needs them.
- *Show Data Labels* was never obeyed by bars, and two charts we ship have it ticked. `barlabels` says that it is, for those of the kind `zones`, and any where it is ticked from now on.
- With seven zones in a narrow chart, some names along the axis are left out for want of room.

**Distribution in Trends and Plan** is converted too. 62 checks, with `--only '^distribution$'`, and 17 for the filter, with `--only '^filter$'`. Of data it is the kind `histogram`, and every bin is what
the original has, for nine kinds of data. The last bin, which the original loses, is there. Of a metric it is a kind of its own, `distribution`: the total of one metric for the activities at each value of
another. The original cut what each activity adds to a whole number. Now it is what the activities add up to, checked in both units.

- Its dates and filter are those of any User Chart now (4.5). With a filter, `dist()` and the bests have to read every activity, so a program does that once each time it is drawn.
- **Different on purpose:** zones of W'bal are those of the metrics. The original cut the percentage to a whole number first, so 25.9% was in 0-25%, which moved about 2% of the time.
- **The same on purpose:** zones are not shaded in a converted chart. *Shade zones* was ticked in most, and never did anything in Trends. It works when it is ticked from now on, with the zones at the end
  of the range.
- For a metric, percent, a log axis and zeros were ignored, and still are when one is converted. *Include zeros* is there to be ticked.
- *This* week, month or year did not save which of them it was, and was a week when loaded. It still is.
- **Added to formulas:** `bin(values, bins, weights)`, and `conversion(metric)`, which has a metric of time in minutes. Scatter in Trends uses it, where it had seconds.

**Zone and Donut tiles.** 163 checks, with `--only '^zones$'`. The old tiles worked out the same beside them: power, heart rate, pace and W'bal, polarized or not, over all dates and two months, with
filters, for a ride, a run and a swim, and donuts of eight metrics by sport and by workout code. That is the check of pace with a run that Histogram was waiting for. They have the name, place, colour and filter
of the old ones, and the pictures match those of M6a, compared or not.

- A tile with room says one decimal of a percentage, where it was a whole number. A zone with less than half a percent has a sliver of a bar, and no number.
- A tile of pace is empty when there are no pace zones. It had the names of zones and no bars.
- Any of them can be made another kind of chart, or be given a formula, and either can be added in Trends as a chart.
- A donut of a metric that is no more, such as one of the user's that was removed, is empty. It crashed until it was checked here.
- They take 0.1 ms each for 79 activities, and took 0.02.
- **Added to formulas:** `breakdown(metric, "field", values|names)`, by the metric's own way of adding up, largest first, and `zones(x, polarized)`.
- Three zones, and the limits of zones, are options of `zones`. So a Histogram keeps both of them, which were lost when it was converted.
- *Show the axis* is in the settings of an axis, and Python and R charts can hide one with `visible`.

**The old versions are removed**, in Part 17: the windows and plots of PfPv, Scatter, HrPw and Histogram, and the old Zone and Donut tiles. Their ids stay taken, and saved ones are still converted.
`penTooltip`, which Power Duration and the workout plot use, was in `PowerHist.h` and has a header of its own.

- The tests ran the old charts beside the new. What the old ones gave for ChartTest was written to `unittests/Charts/baseline/was.json` by the last build that had them, and the tests compare with that
  (`was.h`). It can't be made again without that build.
- Scatter, and the points of HrPw, are checked against the ride itself instead.

**Missing from formulas, and added:** `GEARRATIO`, `WATTSKG`, `APOWER`, `O2HB` and `HHB` as series. Without them neither Scatter nor PfPv could be made as we ship them.

**Found, and not part of this plan:** `cumsum(samples(POWER))` gives the sum of the times, as `cumsum()` and `mid()` do not check what they are given. Put the samples in a
variable first. Decimals in a formula have the precision of a float, so `0.1` is not a tenth, but `1/10` is.

**Parameters.** 36 checks, with `baseline.py --test --part --only '^parameters$'`: a value gives what writing it in the program would, mistakes are reported, the controls
show and save the values. The 150 files recorded from charts with formulas are the same as in M6a. The first run on a new copy of the athlete works out every metric again and
differs in the last decimals, so warm the copy first. Not checked: the time taken, and the four charts written with parameters.

**`trend()`.** 25 checks, with `--only '^trend$'`. 378 metrics are the same as LTM's own code gives for them, by day, week, month, year and all, in a range that starts on a
Monday. Three things differ from LTM, on purpose:

- LTM takes the weight of an average as a whole number. That matters for `aBikeStress_per_hour`, whose weight is in hours: 74.78 here and 74.40 in LTM.
- Some metrics count zeroes in an average, such as time in zone in percent. LTM does so for bars and not for lines. `trend()` always does.
- By time of day, LTM gives the last value instead of the average.

It leaves out the activities that the perspective does, as LTM does and `metrics()` does not. 26 weeks take 0.16 ms.

**Dates.** 22 checks, with `--only '^dates$'`. The ranges are worked out in one place now, for LTM and Histogram too. That puts right "this month, prior 1" there: in February it
stopped on 28 January. A week starts on the day set in Preferences in a User Chart, and on Monday in the others, as before.

**Settings.** 94 checks, with `--only '^settings$'`, made through the controls: adding, choosing, renaming, moving and removing curves, every kind of chart in both views, changing one to another and undoing it, and
what is saved. A chart that is added now shows its settings beside it, which were hidden before. Bars and lines on one chart have 18,
with `--only '^bars$'`. 408 files recorded from other charts are the same as in M6a, but for `Functions` and `Weekly bars`, whose axes now fit every bar. Not checked: the look on a real screen.

**Not checked yet:** other settings of each chart, compare, and rides with gaps or not recorded every second.

#### M8 results: signed off by Mark, 29 December 2026

Mark used a build with ChartTest, and with a copy of a real athlete with years of activities: "the speed is terrific". Found by it, and fixed before the squash:

- A click on an activity in Trends only went to it once Activities had been opened. `Context::viewActivity()` is what everything that is clicked calls now, Calendar and the like too. In `master` as well (#5047).
- When we start in Trends, its first page had no dates, so *PMC* and *Scatter PMC* on the Overview were empty and others showed everything. In `master` as well (#5049).
- The axis of the Equipment chart had no name, so its legend had an entry without one. A layout that is saved keeps it like that until it is reset.

**The proof, 26 December 2026.** Every curve of every LTM chart in the repository, those we ship, those of `charts.xml` and those in `test/charts`, is worked out by LTM's own code and by a
formula, by day, week and month. Then by week with a filter in the sidebar, and for a range that starts in the middle of a week. One curve of each type also has a filter of its own, and it is checked that
LTM's values change with it. (The first version of this had a filter that every activity passed, which hid that `bests()` ignored it.) With `--part --only '^ltm$'`. ChartTest is given runs, swims,
measures, tests and pace zones in memory for it.

| Curves | Of the 47 we ship | Same as LTM |
|---|---|---|
| Metric | 14 | All. 11 in the repository have no data to compare, most of them swim or run pace |
| PMC and stress | 20 | All |
| Formula | 6 | All but 4 without data. 3 in `test/charts` are of an older language, that LTM can't read either |
| Estimate, best | 4 | All |
| Measure | 3 | All but the last period, see below |
| Banister, performance | 0 | All but the first period of Banister |

What it took, none of which was there:

- `pmc()` follows `activities()`, which it ignored without a word, and the filter of a chart that has one or follows its page. A chart that was saved before keeps its numbers.
- `estimates()` has `ei` and `vo2max`, and `perkg` for those by weight.
- `performances()` is new: the best test of a day or the best of a week, and whether to use those that are submaximal.
- `banister()` has `shortload` and `longload`, which LTM calls NTE and PTE. `nte` and `pte` are those multiplied by what the fit found. It is brought up to date before it is read.

**Differences, on purpose.** LTM averages a measure over all days of a period, with 0 for a day without one, so two measures of 46 in a week are shown as 13. That is kept. But after the last measure
(or before the first ride, for Banister) a formula has no value rather than 0, so that one period differs.

**Time** for a whole chart by week, everything that a chart does each time it is drawn, in ms. With 3,002 activities over ten years, `--part --only '^history$'` on an athlete made for it:

| | LTM | User Chart | With a filter: LTM | User Chart |
|---|---|---|---|---|
| 3 curves of PMC | 0.5 | 0.5 | 1.1 | 0.9 |
| 4 curves of bests, the first time | 109 | 1.8 | 0.9 | 2.2 |
| and after that | 1.1 | 1.6 | 0.8 | 2.2 |
| 5 metrics | 1.8 | 1.5 | 1.7 | 1.8 |
| 2 measures, with a reading each day | 1.0 | 1.4 | 1.0 | 1.6 |
| 2 estimates | 0.1 | 0.6 | 0.2 | 1.0 |
| Banister | 0.1 | 0.4 | 0.1 | 0.4 |
| Performances | 6.6 | 0.2 | 6.8 | 0.6 |
| 2 formulas | 3.4 | 11.3 | 2.4 | 8.0 |

Bests are kept for the athlete (`RideFileCache::bestOf()`), which LTM uses too, and it is run first here. Before that it took 99 ms each time.

A formula takes about 2 us for each activity, and what LTM has around one takes less than that.

Selecting each of the 39 charts of `charts.xml` in the sidebar, on that athlete with all ten years, and drawing it, takes a User Chart 6 ms on average and 22 at most (*KPI Tracker*). LTM took 356 ms, and 1951 at most, mostly for bests. None is slower than LTM, which the same part checks. An earlier 3 ms was of too few dates.

**Decided for the rest of M8** (Mark, 27 December 2026):

- **Charts saved in the sidebar** (`charts.xml`): the list stays, and each is converted when it is opened.
- **Curves of a formula of the user** may take up to 5 times what LTM does, and no more than 16 ms for a chart with a long history (Mark, 28 December 2026). All others are to be no slower, which the tests take as 1.5 times what LTM does and 1 ms, as most take less than that. Making formulas quicker is moved to M11.
- **The average of a measure** leaves out days without one. LTM counts them as 0. This replaces "That is kept" above. The converter asks for it with `measures(group, field, readings, units)`: only the days that have one, in the units of the user. Without those `measures()` is as it was, metric and with a weight carried forward.

**The converter** is `LTMConvert`: `curve()` for a `MetricDetail` and `chart()` for `LTMSettings`. All 68 charts in the repository, with 261 curves, convert, save and load, and no curve is left out.

- A curve of a metric is as a new one is, with a control for the metric and an axis of times for one that is a time. All others are formulas, grouped by `$group`, which is a setting of the chart.
- **A curve has a filter of its own** (`filter` of a series), as in LTM. It adds to that of the chart, the page and the sidebar, and can be a search. It is in the dialog of a curve.
- **An axis can always have zero on it** (`zero`), with room above the highest for a label. It is in the dialog of an axis. Those of LTM did, but for the third and the fourth y axis, which were fitted to the data, so W' in "CP History" is.
- **On top of a curve**, each an option of it in its dialog: a trend line (linear, quadratic, moving average, average), marks on the highest and lowest few with their values, only of peaks and troughs where it says so (as LTM did for a PMC), and on outliers. `GenericChart::onTop()` works them out, with `gsl_multifit_linear()` for a quadratic one, `LTMTrend` and `LTMOutliers`, and the engine draws them as `MarkerSpec::Segments` and `Points`.
- **Bars can be shaded** (`shaded`), as those of LTM were when not stacked: half as bright at the top of the plot, and a little transparent at the bottom. Those of any other chart are flat as before.
- **A line can have a gap** where there were zeros (`gaps`), as LTM had for measures, estimates and Banister. A sample with none on either side has no line, so measures that are days apart show only what is on top of them, as in LTM.
- A curve can be **hidden until it is clicked** in the legend (`hidden`), as LTM saved it.
- The number a chart was grouped by is not in the settings of the older presets, which have any number at all there. It is the window that knows.
- All 257 curves that can be told apart by name are compared with what LTM draws: lines, bars, symbols, fill, where the axis starts, trend lines and what is marked.
- Sticks are bars, and the symbols that a User Chart does not have are circles. Where some bars were stacked, all are.
- `trend(date, ...)` for a range with both ends no longer goes through the activities, which it did not need.
- Different: a linear trend and an average are of all there is, where LTM left out the last (its count was the place of the last one), so they move. The moving average is not a period late. A mark whose value would be over another of the same curve has none. Where a chart marks both the highest and the lowest, LTM worked out the lowest and did not show them. They are shown now, on 20 of the 257 curves that are compared. "Date" is in the legend, as in any User Chart, with that under the pointer.
- **Seasons, events and today** are lines up the chart (`events` and `today` of a chart, in its layout tab). Four of the charts we ship have events, which is a setting of the window and not in `LTMSettings`. They are not there when comparing. Leaving out zeros no longer leaves out their dates, so the axis goes to the end of the range.
- **Saved LTM windows open as User Charts**: `RetiredLTM`, which a Performance Manager is too. One that followed the list in the sidebar still does (`preset` of a chart). What could not be converted is said in the notes of the chart.
- **The list of charts in the sidebar** is edited with the settings of a User Chart. In `charts.xml` one that was changed, or is new, has its settings in the attribute `userchart` (`LTMSettings::chart`), and what LTM saved stays beside it, as an older release only reads that. One that was not changed is saved as it was. `LTMConvert::settings()` is what either is.
- **Axes in the color of the theme** (`plain` of an axis), as LTM had them. Without it an axis has the color of its curve, as in any other User Chart, whatever color was saved with it.
- A chart that was LTM and has a user metric in a formula, a setting or a filter still can't be uploaded.
- No chart in the repository has a quadratic trend (the test makes one, and compares the kind of each trend line with LTM), outliers, smoothing or a hidden curve, and none is shown with zones shaded, as a table or as a stack of plots. A baseline is only set for lines that are not filled, where it does nothing.
- **A curve without a formula can be all that LTM had** (M8): *Curve of* in its dialog is a metric, a best, stress (PMC), an estimate, performances, Banister or a measure. Each is a program of `ChartCurve`, with what can be chosen as `parameters { }`,
  and the converter uses the same ones, so a converted curve can be changed there too. It is told by its program, so one that was edited is a formula of the user's.
- `bests()` can be of `XPOWER` and `VAM`, which no activity has samples of. LTM had them, and a chart that did was converted to a formula that could not be read. No chart in the repository has one.
- **A smooth line** (`smooth` of a series) is a curve through all its points, fitted by qwt as in LTM, and drawn in place of the line (`SeriesSpec::drawn`). What is read and selected is still the points.
- **A baseline** (`base` of a series) is where bars that are not stacked start, and what fills a line.
- **Power zones are shaded** (`zones` of a chart) where a curve has an axis named watts and there are dates along it: each range of zones from the period it starts in until the next, with the names of those in the middle.
  It is a `BandSpec` with an extent along the other axis. Not by time of day, and not when comparing.
- **A chart can be shown as a table** (`table` of a chart), with a row for each period, or for each place on every x axis it has, and the highest and lowest marked as on the chart: `ChartTable`. Days with nothing on them are left out. It has all values, also of a curve that is hidden. Not on a tile, and not when comparing.
  *Export Chart Data...* in the menu of any User Chart saves the same as CSV, with ISO dates.
- **A click on a point lists the activities of its period**, with the `LTMPopup` that LTM had, for a chart whose curves are grouped by an option of it. A point that is of one activity still selects that.
- Not kept: how wide a stack of plots is, as they share the room there is, and lines for seasons when comparing.
- **The *Banister Model* panel is dropped** (Mark, 28 December 2026), as is the one like it over the CP chart, with M10a. It slid over an LTM chart with a Banister curve, showed the peak and the error of the fit, and had the only controls
  for the two decays (`Banister::setDecay()`), which were not saved. The curves stay, with the decays that they always began with.
- **Before M9 is planned** (Mark, 28 December 2026). *Settled on 29 December, see M10a in 11.3, and 15:* what to do about apps for analysis, with controls on the screen, that are more than a chart. The CP chart and the Banister model are such. Mark will show a draft of the design system (M13), to decide whether these go
  together or come after it.

#### M9 results: signed off by Mark, 30 December 2026

**What Mark decided:**

- The Power Duration charts are accepted as they are, as an app for modelling CP comes in M10a. What was dropped, as the percentiles, is for that app. *Since 1 January 2027 that app is for a later plan (15).*
- Selecting dates in Trends takes longer than it did, and is accepted (*Checked*, below).
- Linking stays in M9 and is not done with the design system, as M9a needs it: a drag will no longer add an interval, and Scatter, Histogram and the charts of durations follow those (7.5). Mark has not judged how it feels to use. That is for M9a, and how it looks for M13.
- The date of a best and the pace of a point were left for M9a, with the readout, and are there now. The programs for Activities and Trends stay as two.
- Before M9a there is one more review, by another model than the one that wrote it. What it found is in section 7 of `CHARTING-REVIEW-M9.md`, and is fixed in a commit after Part 20.

**The baselines** of the seven Power Duration charts are the same as those of M6a, to the byte and the pixel. They did not show enough, as ChartTest has no performance tests, runs or swims. `durations.py` makes an athlete that has them, with reference lines, and
`baseline.py --athlete durations --ride <activity>` records them for a ride, a run and a swim. What is in a panel over a chart is now recorded too, as CP, W' and the summary of the fit were not.

**`PDModel` does not know qwt.** It has `size()`, `x()` and `y()`, and `ModelData` in `CPPlot.cpp` gives those to a curve. Before it was changed, the results of 1,231 fits were written out with 17 digits, of the five models with each fit, in the order that the
chart, `Estimator` and `estimate()` make their calls, and with too few points, none and zeros. All 19,291 lines are the same after it, where a change of 1 in 5 million to one constant alters 912. The charts above are the same as well.
`unittests/Metrics/pdModel` keeps 41 of the fits, with what the old class gave.

**V79:** a compared range kept bests of its own over those of the athlete, and was not told when an activity changed. It now asks for them each time, and gets a copy of what the athlete keeps. They also were never freed.

**S34:** `Athlete::bests` is limited by how many values it has (`RideFileCache::maxbests`), and no longer by 100 durations. When it is full one goes, by chance, and not all of them.

**What the old chart gets wrong**, found in those recordings, and not to be done again:

- With no data at all it shows what the fit starts from as the result. For a swim that has no power, that is a CP of 250 watts and a W' of 18 kJ with a percentile, from "0 points".
- The 3 parameter model gives a P-max of -467 watts when it is fitted to tests of 3 minutes and more, as nothing says how short efforts go.
- The Extended model needs more than 4000 seconds with our settings. With less, its line is drawn along 0 and all its results are 0.
- In Trends the y axis can end below the curve: the axis is made for P-max of the model, which is lower than the best of 1 second.

**The charts are a kind of User Chart**, `durations`, for an activity and for dates. The seven in our layouts name the kind, what is chosen in it, and an axis or a filter where they have one of their own. Ones that users have saved open in the old window.

- **The options:** *Data*, *Model* (none, 2 parameter, 3 parameter, Extended), *Fit* (envelope, least squares), *Fit to* (bests, or performance tests when there are 3), *Only the best efforts* and *Shade zones*. For an activity also *Months of bests before the activity*.
- **Dropped:** the percentiles beside the results, which only the old window has now, with the summary of the fit, the endurance index, the pace of Vmax and min/500m for rowing. The date of a best, and the pace of a point, which its tooltip had, came back in M9a.
  Heat, effort, delta and percent are not on in any chart we ship, nor are the limits of each part of the fit, which are those we ship, linear regression, two models that can't be chosen anywhere else, and work, xPower, VAM and the veloclinic plot as data.
- **For it, and for any formula:** `pdfit()`, `pdmodel()`, `activities(sport, ...)`, `meanmax(SERIES, efforts, ...)`, `meanmax(SERIES, dates, ...)`, `meanmax(SERIES, interval)`, `pacestring()`, `monthsbefore()`, `config(runpace)`, `sport(run)`, `series("Label", POWER, bests)`, `references()`, `comparing()`, `annotate(points, ...)`, a series for each selected interval (`eachinterval`), and `$series = POWER` in a formula.
- **Compared with the old window**, on a ride, a run, a swim and a year, with `--part --only '^durations$'`: bests, best efforts, tests, the curve of the activity and what a model was fitted to are the same. So is the Extended model, and the other two are once moved by a second, see below.

**Numbers that change**, from the old window:

- The models of 2 and 3 parameters were drawn a second early, and least squares on bests that are not filtered was fitted a second out.
- D' of a run or a swim was 3.6 times too large, as kph times seconds was taken to be metres: 392 is 109 m for the run and 102 is 28 m for the swim.
- A fit that can't be, such as a P-max below 0, is not shown. It is fitted to the bests in place of the tests, and says so. With no data there are no results.
- Which are best efforts is worked out once, by `RideFileCache::bestEfforts()`, for the old window and for `meanmax(efforts)`. The regression in it was a second out, and its power index went to 120 s in a formula and to 2 hours in the chart. `keep.pix` has the picture of now.
- In Trends performance tests are shown when the sports are mixed. The old one showed none.
- `string()` of one number had 6 places and spaces before it, and is that number now.
- The curve of an interval is of the samples that its metrics are of, in the old window too. It had one more at each end.
- `meanmax()` of a series that has no bests, as altitude, gave those of power. It is refused now, with a message, in any chart that has it.
- `meanmax(efforts)` of one activity counted from 0 and not from 1, and is now like that of dates.
- There is no model by least squares, of 2 or 3 parameters, with fewer than two efforts of 2 minutes or more, as shorter ones say nothing about CP.

**Looks that change:** a line of bests that is not shaded is a line, a model ends at the last best and not after 5 hours, dots are 6 pixels and crosses upright, labels of tests that would overlap are left out and have no pace, and the y axis fits the curve.
In any User Chart, a series that has nothing is no longer named in the legend, unless none has anything. The symbols 3 to 5 that a Python script can ask for were circles, and are a triangle, a diamond and a cross.

**Linking changes charts that people have:** every User Chart of an activity that has time along its x axis shows what is pointed at and selected in the others, and plots stacked in one chart have their zoom and selection in common. See 10.6.

**Checked** on 29 December, at the last change to the program:

- The whole suite: 2,269 different checks, none fail. The engine has 339, and the unit tests pass. After the last fixes, on 30 December, it is 2,297, and the times are the same: before and after them were taken in turns, six times each.
- All 283 charts were recorded and compared with those before M9. The data differs for the seven and nothing else. Of the other charts, 17 have another image: two Images charts, which show their folder, and 15 where the legend no longer names a series that has nothing, as *Selected intervals* on a histogram when none is.
- **Selecting an activity is faster and selecting dates is slower than before**, so *no slower than baseline* is not met for Trends. Median in ms, on ChartTest and on the athlete of `durations.py`:

| | Select, was | Select, now | Draw again, was | Draw again, now |
|---|---|---|---|---|
| Activity of 2 hours | 7.9 | 3.0 | 1.1 | 1.3 |
| Activity of 5 hours | 9.0 | 4.4 | 1.1 | 1.7 |
| Trends CP, 6 months | 3.1 | 7.1 | 2.0 | 2.0 |
| Trends CP, ten years of activities | 3.8 | 7.9 | 2.1 | 2.0 |
| Trends Run CV | 3.1 | 4.1 | 2.2 | 1.9 |
| Trends Swim CV | 3.3 | 4.1 | 2.3 | 1.3 |

  A third of it is the fit of the Extended model, and the rest is spread over the formula and what is drawn. It is once for each change of dates, and under a frame.
- The curve of a model is not drawn where it is more than a tenth above all bests, and is a straight line across that. The Extended model often is, between 10 and 40 seconds, and has a flat top there. The old chart let it go out at the top.
- On an axis that is not logarithmic, the names of zones that are very short can overlap.
- The program that records charts could begin before the window was shown, when nothing had to be worked out, and then found them empty. It waits for the window now.

**The fixes were reviewed twice**, by two that did not write them. Of the first, one refused a model for tests of 3, 12 and 20 minutes, which was found there. See the end of `CHARTING-REVIEW-M9.md`.

**Checklist for user testing**, with the athlete of `unittests/Charts/baseline/durations.py` open, and a page of time charts and others side by side for 6 to 8. It has rides, runs, swims and performance tests. For 1 to 8 use Activities:

1. *General*, CP: 20 December (Typical 2h), then 1 December. Is it as it was, with CP, W' and P-max in the corner?
2. *Run*, CV and CP, on 17 December (07:00). *Swim*, CV, on 16 December (07:00). Are the paces right?
3. Select an interval or two in the sidebar. Each has its own curve. Move the mouse over others in the list, and off it: their curves come and go.
4. Edit the chart: change *Data*, *Model*, *Fit*, *Fit to* and the rest, without a formula. Try what can't work, as tests on an activity whose months have fewer than 3. Does it say so?
5. Add a new chart of durations, change its colors, save the layout and restart.
6. The page with *Power and heart rate*, *Scatter*, *Cadence*, *Durations*, *Histogram* and *Map*. Move over one: a dot moves on the other. Drag to select: the rest is grey on the other. Clear it.
7. Point at an interval in the sidebar, on the map and on Ride. Each chart that has time in it shows it, and stops when the mouse leaves. Ride is on *Map*, where it and the map are side by side.
8. With a selection, go to another activity, to another perspective and back. Nothing may be left of the activity before.
9. Trends, *Power Duration* CP, and *Triathlon* Run CV and Swim CV. Change the season, and filter.
10. Compare: two or three intervals in Activities, and two seasons in Trends. Is it clear which is which?
11. A chart of your own from 3.8 or earlier, and a CP chart that you had saved. Those stay on the old window, and should be as they were.

**Not checked:**

- Anything on a real screen, Linux and Windows.
- Linking with a tile of an Overview, and leaving a tile or the map while an interval is pointed at.
- D' in yards for a swim, and the bests of Iso Power for an interval.
- Labels beside points on a chart that is smoothed.
- `activities(sport, ...)` by itself.
- A tile that is removed while something is selected in it: the chart is, as a tile would.
- Data other than power and speed in the charts of durations, and units that are not metric but for a pace.

#### M12 results: signed off by Mark, 31 December 2026

How it works is in `ARCHITECTURE.md` (Python and R), and all that the three reviews found in `CHARTING-REVIEW-M12.md`. Measured on Mark's Mac (arm64, macOS 27.4, Qt 6.11.3).

**There were 2 full builds.** After the second, three layouts, some checks and four files that the last review was about were changed, and only those compiled. That was before Mark tried it, with ChartTest and an Overview of two charts in Python and two in R.

| Exit test | | Evidence |
|---|---|---|
| The same chart in a window and on a tile | Pass | Python and R, 7,206 lines of what is drawn |
| A tile that can't be seen runs nothing | Pass | Below the page, on a hidden page, and scrolled away while it waits |
| Nothing to the wrong chart, no crash | Pass | 30 activities selected quickly with five script tiles and a formula in Python, and a tile, page, window and athlete closed while a script runs |
| Through a build without Python and R | Pass | Both switched off while running, and the changed files compiled without them. No such build was linked |
| No web chart in our layouts but Images and Segments | Pass | `shipped.h` |
| A saved web chart works, and no new one can be made | Pass | With a blank page, and not with one of Plotly |
| Time to select a ride | Recorded | Below |

- **Tests:** all 32 parts pass, and so do the 15 of `testScriptQueue`. The parts that compare times fail when they are run at background priority.
- **All 283 charts were recorded**, and compared with `baselines/m9b`: 8 differ, which are the three charts that were done again, alone and compared, and Images. They are kept as `baselines/m12`.
- **Selecting a ride of 2 hours** returns after 0.01 ms with one script tile, and 1.3 ms with five and a formula.

| Tiles | Busy at most | All drawn after |
|---|---|---|
| One in Python | 10 ms | 19 ms |
| One in R | 180 ms | 180 ms |
| Three in Python, two in R, a formula | 190 ms | 418 ms |

  **R blocks the program while it works**, as it runs on the GUI thread, and always has. Of the 180 ms, 60% was R compiling a loop of the test's script, and most of the rest `GC.activity()`.
- **Only the pictures showed two faults** in the redone charts: dots six times too large, and limits of axes that were not applied.

**Different from the plan or from before:**

- No lock is shared with formulas in Python, which the plan asked for. It would have stopped the program for as long as a script runs.
- `GC.seasonMeanmax()` and `GC.activities()` have another result when the page is filtered (`CHARTING-REVIEW-M12.md`, 5).
- *HRV Trends* has *Reading* as its second series, and *SS-SR* has pace from fast to slow, where the script had it from slow to fast.
- An older release drops the new tiles from an Overview when it saves it.

**Found, old, and not part of M12:** filters go by the name of a file, and an activity can have that of a planned one of another sport. `activities("isRide", ...)` then counts a run whose name a planned ride has (`DataFilter::matches()`, `FilterSet::pass()`). It is #5059. *Tri Mix* asks for `isPlanned = 0`, which avoids it.

**Not checked:** *Esc* for a script on a tile, closing while a script is stuck (*Wait*, *Don't Close*, *Quit Anyway*), quitting from the Dock with two windows, *Esc* in two windows, a web chart with a page of Plotly, a dark theme, script tiles in Trends with a filter on the page or when comparing, and Windows and Linux.

**Seen in the build that Mark tried, and older than M12:** the name of a curve is cut short on a tile where there is room for it, as "Heart …". The low legend (M9b) keeps room for the widest number and its unit, also when it shows none, as for points. It is for M13.

**Commits:** the text in tiles and the lock of the parser, each alone as they are old faults, then one for each of the three charts, the queue and the windows, what a build can't show, web charts, and the tiles, with the tests and documents.

#### M10 results: accepted by Mark on the second build, 2 January 2027

Mark tested the second build. The third has what Mark found, the smoothing, and the old files deleted. What was found, and what became of it, is in `CHARTING-REVIEW-M10.md`.

**Builds:** three.

**Checks.** On the third build all 23 parts pass, and the whole suite, in ten runs. The engine passes 791 of 791. There are 2,627 different checks. Three of those before are gone, as they were of TreeMap. On the second build three checks of `activity` failed that were wrong themselves.

**Recordings.** 277 compared with `baselines/m12`, and kept as `baselines/m10`:

- AllPlot differs, alone and compared, as meant
- Eight User Charts that compare, in low plots, have more numbers on their y axes, where 0 was often the only one. Their data is the same
- Images differs only by the path of the folder that it shows
- TreeMap is gone from *Workout* and from a test layout

**Numbers that change:**

- The left power phase without smoothing. The old chart drew it to the end of that of the right leg
- W'bal by distance, after the units are changed while the activity is open. Its distances stayed in the unit from before
- Units are named as they are converted: temperature, torque and headwind, which said °C, N and kph in any unit
- What is smoothed: over N seconds it was the mean of N + 1 samples, and is now of N. Done after the second build, in a commit of its own

On the second build, which had the smoothing as it was, all 42 other curves were the same as those of the old chart, by time and distance, smoothed over 1, 10 and 30 seconds.

**Not tried by anyone yet:** the third build in use. Mark tested the second. Since then there are the smoothing, the numbers on low axes, what is hidden in a legend, and the label of *Alt/Slope*. Each has checks but the last.

**What Mark saw with altitude** in the second build was not confirmed to be V34. G5 is another way to see it.

**Left for later:** a series that is hidden in the legend is shown again after an activity without it (G5 of the review), for M13.

#### M9b results: signed off by Mark, 31 December 2026

The legend is as in 7.6, which has what was chosen while building it. `ChartEngine/Legend` lays it out and draws it, and the rules are in `ChartScene`, for one plot and for lanes. It was read three times (`CHARTING-REVIEW-M9B.md`).

**There were 4 full builds**, one more than the budget: before the review, after it, with what the pictures showed and the settings, and with the opacity below, which Mark asked for.

- **Tests:** 3,797 checks pass and none fails, in 30 parts. The engine has its own.
- **All 283 charts were recorded**, and compared with `baselines/m9a-fixed`. 205 have another image. The only plots that differ are ODPM's, alone and compared, where the model can now be seen. No data differs.
- **Only the pictures showed two faults**: names that had no room with 24 curves, and a month that was cut short. So look at pictures of many curves and of long words, and not only at checks.
- With 24 curves there is still only room for the start of each name, and 9 of them are under *N more*.

**Changed on the way**, in commits of their own:

- **Chart settings** could not be made larger than 650 by 600, and *Axes & Layout* was squashed. The dialog has no limit now, every crowded tab scrolls, and the wheel doesn't change what it passes over. What is on each tab is for M13.
- **Curves that could not be seen:** an opacity of 1% in a chart from before v4.0 is read as 100% (12), and the default of a curve in Python is 100. Weight Trend, Energy and Nutrition have nothing to draw for ChartTest, so of the 14 curves only the model of ODPM was seen.

#### M9a results: signed off by Mark, 30 December 2026

Mark used it with the test athlete: "totally works". **But not the names beside the curves:** "it just looks really strange and wastes space. too radical". They go back to the design system (7.5).

There were about 100 builds, far too many, so 11.2 now has a budget. The squash was not built again, as its code is what was tested.

**A stretch has a curve on a histogram and on durations** (N51), and it is drawn as any series is (N68). See 10.6.

- **It follows the drag.** Median for a step, on the activity of 5 hours: 9.9 ms for the histogram and 12.2 for durations. That was 16.3 for durations, until the bests of an interval no longer worked out series that they don't use (`RideFileCache::meanMaxOf()`). The bests are the same.
  Several such charts on a page add up, and that was not timed.
- **Not yet:** a chart that is opened while something is selected in another does not know of it until the selection changes, as `ChartHost` only hears of changes. Older than M9a.

**Every chart is recorded without its legend too**, as `<name>-plot.png`, for the 227 of 283 that the engine draws. `--compare` says `plot differs` when that has changed.

- All 283 were recorded with the commit for N51 and N68 and with the one before it, on the same athlete. Only the two Images charts differ, which show their folder.
- The recordings to compare names with are in the private folder, as `baselines/m9a-before-names`. Those called `m9` are from before the Power Duration charts, so 31 differ from them: 14 are those seven charts, alone and compared, 2 are Images, and 15 have a legend that now leaves out series with no data.
- They are taken with neither legend nor names, so they show that what is drawn in the plot has not changed. They don't show the room that names take from it, which needs checks of its own. For a chart whose y axes become one (7.5) they will differ, so do that apart from the names, and record again between the two.
- An athlete has to be warmed by recording a chart, until it no longer says that the metrics were calculated again. A run of `--test` is not enough. Metrics are rounded when read back, and nearly 100 charts then differ.

**One y axis is seen, of the curve in front**, and the grid is its grid (`ChartScene::inFront()`, `seen()`).

- In front is the first series that is not hidden, or the one whose name the pointer is on, which is then drawn over the others too. A click on a name keeps it in front, and another lets it go.
- All y axes are on the left, in the same place, with room for the widest. So the plot doesn't move when another is in front. `opposite` is only for x axes now, and *right* from a script means left.
- All 283 charts were recorded. The 26 with several y axes have another image, and two Images charts. No data differs, but for the side of the axis. The recordings to compare names with are now `baselines/m9a-one-axis`.

**Names are in place of the legend** (`ChartScene::layoutNames()`, `placeNames()`, `drawNames()`).

- **At the ends of curves**, with the value under each: that at the pointer, or the average of what is selected when the pointer is not there. They move apart when they would be over each other, and a line joins each to its curve. They follow it as the chart is zoomed.
- **Along the top** where there is no such end: with bars, on a scatter, and on a histogram, which is a line with steps along something other than time. The x axis is there too, as not every category has its name along the axis.
- **The eye** hides the curve, and is in its color. The name is in the color of text, as some curves are too pale to read. A click anywhere on one that is hidden brings it back.
- **Pointing at a name** makes the others grey and brings its curve to the front.
- **Room:** names take at most 0.3 of the width, and are cut short with "…". A chart too narrow for a value has none, and one that is not tall enough has those that fit.
- **Compare:** one for each subject, whose eye hides all of its series. The table of subjects and series is gone, so one series can't be hidden for them all, and nothing says which style of line is which.
- **Settings** have *Names*: at the curves, or none. The places that were saved are read as at the curves.
- All 283 charts were recorded. 211 have another image, and none has another plot, other data or other tiles.
- A chart that asks for no legend has no names. Up and down on the keyboard are the only way to its other y axes.

**A click pins, and Esc lets go** (`ChartScene::pins()`, `letGo()`, `key()`).

- **A click on a line** along time, distance or durations pins that place. The names then have the difference from it, or the values there when the pointer is elsewhere. The pointer's label says how far away it is. Charts beside it with the same x axis are pinned with it. Charts in other windows are not.
- **Not on dates or when comparing dates**, as in the design. A click there, and on a scatter, opens the activity if there is one, and otherwise clears the selection, as before.
- **A click no longer clears a selection on a line.** Esc does. It lets go of one thing each time: the pin, the selection, the curve kept in front, and then the zoom. The first click of a double click moves no pin.
- **The keyboard:** left and right move the pointer, with shift they pick a stretch, up and down change the curve in front and go on to the chart beside it, Enter zooms to what is selected or pins, H hides the curve in front, and with shift it brings back all that are hidden, as there may be no room for their names.
- **On an Overview** a chart has the keyboard once it is clicked, or tabbed to, which draws a line around it. Before that, and after Esc has nothing left to let go of, the arrows scroll the page.
- **For accessibility tools** what is seen is said in words (`ChartScene::sentence()`), as the description of the widget, and as an announcement when a key changes it. Not tried with VoiceOver.

**Pointing at an axis shows the time at each value** (`ChartScene::spread()`, `beyond()`), in place of isolating its series.

- **Of the curve in front**, over what is seen of it: bars along the axis, the curve in color only above the pointer, and "0:33:30 above 229, 28%". On a scatter it is the number of points, on either axis. By distance and by date it is distance and days.
- **Not on durations, bars or histograms**, as there is no time at a value there.
- **The bars are round numbers wide** (1, 2 or 5). Whole watts in bars of 2.3 W made a comb that was not in the ride.
- **A stop in the recording is not counted.** A step of more than 10 times the one before it is one.
- **It is drawn with the chart and not over it.** The GPU draws no curves in the overlay (`RhiRenderer.cpp`, a warning is all there is), so the lit curve was missing there and no check saw it. The checks now fail for any curve in an overlay. A move along the axis takes 0.5 ms for the 5-hour ride.
- **With the keyboard:** A goes to the axis, up and down along it, Esc leaves it.
- **Not in M9a:** keeping a level or a range by a click on the axis, as in the design. It is kept as a reference line, which has no place for a name yet (7.5).

**A stretch that is selected has a bar, and there is a strip while zoomed in** (`ChartScene::refit()`, `buttons()`, `drawStrip()`).

- **They take room only when there is a use for them,** and only once the mouse button is up, as the plot would move under it. What is selected stays in its place along x. A chart too low for them has none, and the keys and double click do the same.
- **The bar** has *Keep as interval* (K) and *Zoom in* (Enter). The engine knows nothing of rides: `ChartScene::Action` is what it can ask for, and `ChartGroup::acted()` says which.
- **`ChartHost::keep()` is the one place that makes the interval.** It is called "Interval 1" and so on. AllPlot and the map change the last interval when its name starts as theirs do ("Selection #"), so none that is kept may. The selection goes, and the interval is selected in its place.
- *Keep as interval* is on User Charts of an activity, and not in Trends, when comparing, on Python and R charts, or where samples have no time.
- **No bar on a scatter.** Its points would move under a box as it is let go, and a double click zooms.
- **The strip** has all of the curve in front. Drag it to move along, an end to show more or less, and click elsewhere to go there. Not on scatters, bars and durations. With the keyboard, left and right at the edge move what is seen.
- **Of plots one above the other** with the same x axis, the first has the bar and the last the strip (`ChartGroup::arrange()`).

**The day of a best and the pace of a point** are under the value on the charts of durations (N10).

- `meanmax(SERIES, dates)` gives the day of each best, and `pacestring()` and `datestring()` take a vector. The program puts them in `texts { }`, which `ChartScene::more()` writes.
- A best has its day, and for speed its pace. The model, an activity and a selected interval have the pace only.
- Where there is no room for more lines, or names are along the top, they follow the value in brackets.
- The checks look for an activity on that day which has that best, and compare the pace with `PaceZones::kphToPaceString()`.

All 283 charts were recorded with the final code. Against those from before the fixes 8 differ, all as meant: the six of durations have another width or curve at their names, and the plots of the two with stacked panels are about a pixel narrower, as their lanes are now measured at the size they end up with. Without names they are the same to the byte. The recordings to compare M10 with are `baselines/m9a-fixed`.

**The review of M9a** found 31 things, and those of the fixes 8 more and then 3. All are in `CHARTING-REVIEW-M9A.md`, and all but one are fixed: the last row is whole when the end of the axis is fixed.

**Lanes, and rows of equal time** (`ChartGroup::setShape()`, `GenericChart::laned()`, `inRows()`).

- **There is no other way of drawing for them.** Each lane of each row is a `ChartScene`, as each plot of a stack was. `GenericChart` cuts the description, `ChartGroup` places the scenes and what they do together, and `ChartWidget` scrolls. Rows have the same `Dataset`, so no samples are copied.
- **Lanes are what *Single series per plot* gives** when every series is a line or an area of one activity, along the same time or distance, one above the other. Plots begin and end at the same place and are as high, with one x axis under the last. A lane that is hidden leaves its room to the others and keeps its name. Tiles have lanes too.
- **Rows are a setting of a User Chart**, `rows` in its JSON, in minutes: 5, 10, 15, 20, 30, 45, 60 or 120, as AllPlot's stacks. Not there when it is none, so other charts are saved as they were.
- **Rows have the same y axes**, begin on a round time, and say the averages of the row with the names when nothing is pointed at.
- **A selection runs on from one row to the next** (`ChartGroup::run()`), with the mouse and with Shift and the arrows. It is one stretch for the bar, for *Keep as interval* and for linked charts, and its length is written once, where it starts. Averages and trends are of all of it, in every row. What is hidden, in front or pinned is so in every row.
- **The keyboard** goes on to the next row, which is scrolled into view.
- **Rows are only along time**, not on tiles, in Trends or when comparing, and rows are not zoomed.
- **Time for the 5-hour ride:** 420 lanes (7 in each of 60 rows) are set in 37 ms and 60 rows in 9 ms. A move or a drag takes less than 0.1 ms, and a frame of what is seen up to 9 ms with a selection, so scenes are made for all of them and not only for those in view.
- **All 283 charts were recorded again.** 3 differ, the stacked ones along time, as they should. A stack with no samples in it, or not of an activity, is as it was.
- **Found on the way:** the bar and the strip did not move with a chart that is scrolled, and a press on another plot that came with no move left the pointer on the first. Both have a check.

What was chosen while building is at the end of 7.5.

#### What a formula gets its values from

Anything new uses what is in this table, or adds to it. It does not work the same out again.

| Of | Comes from |
|---|---|
| A metric for many activities | `Trend` has the only rules to combine one. `RideCache::aggregate()` is one value for all that pass, and `getAggregate()` is that as text. Tiles, `trend()`, `breakdown()`, `aggmetrics()` and `zones()` use these |
| `pmc()`, `lts()` and the like | `Athlete::getPMCFor()`: one for a metric however it is asked for, and the last 20 of a metric and a filter. One of an expression has the values of its parameters in the name it is kept by, and can't use a variable or function of its program |
| `meanmax()`, `dist()` for dates | `Athlete::cpxCache`, by dates and filter |
| `bests()` | `Athlete::bests`, what the .cpx file of each activity has, until that file is written again |
| `best()`, `tiz()` | The .cpx file, or `RideItem::fileCache()` for an interval that is compared |
| `estimates()`, `performances()`, `banister()` | `Athlete`'s estimates, `Estimator` and `Athlete::getBanisterFor()` |
| `lr()`, trend lines, what is selected | `gsl_fit_linear()` |
| Which activities | `DataFilterRuntime::activities()`, for every function about many of them: what is filtered, `activities()`, the dates, and none that are planned unless a filter says so |
| What is filtered | `DataFilterRuntime::activityFilter()`. That is `only`, which `UserChart::refresh()` sets once for all curves of a chart that has a filter or follows its page, and `ChartSpace::filters()` for a tile. Without it, it is `DataFilter::filtersOf()` |
| What is kept while a program runs | `DataFilterRuntime`, and `begin()` forgets it. Whatever runs a program calls that first |
| The bests of an interval | `RideItem::bestsOf()`, for `meanmax(SERIES, interval)` and the old CP window. It keeps them until the activity, its weight or its recording interval changes, and `RideFileCache::meanMaxOf()` works them out |
| Which sport the activities are | `sport()`, by `RideCache::getRideTypeCounts()` |
| A name that no other has | `Utils::nameApart()` |
| Whether a series has bests | `RideFileCache::hasMeanMax()` |
| A pace, and its units | `PaceZones`, by the settings for run and swim: `pacestring()`, `config(runpace)` and `config(swimpace)` |
| Which day a best is from | `RideFileCache::meanMaxDates()`, by `meanmax(SERIES, dates)` |
| Best efforts | `RideFileCache::bestEfforts()`, for `meanmax(SERIES, efforts)` and the old CP window. The rest are the bests of `meanmax()` |
| A model of power or speed by duration | `PDModel`, by `pdfit()` and `pdmodel()`. `PDModel::kinds()` is all of them. The estimates of an athlete are fitted by `Estimator` |
| Zones, and lines at a value | `zones()`, `config()`, and `references()` for the reference lines of the user |
| Which moment a sample is of | `moments { }` of a program, and `SeriesSpec::moment` |
| What a metric is called | `DataFilter::nameOf()`, and `metricNamed()` for the metric of a name. `formulaNames()` is all of them |

**Numbers that change** in charts, tiles and summaries that are there already:

- The average of a measure in LTM, by week or more, is of the days that have a reading once the chart is converted. It counted the others as 0, or for a weight as the last there was.
- By time of day in a chart that was LTM, the average of a metric is that of its activities, weighted as it is by day. LTM had the value of the last one. The lowest is the lowest, where LTM's was never above 0.
- A best of speed in a chart that was LTM is in the units of the user. It was always in kph.
- A curve in Trends is worked out again when metrics or estimates are, an activity is added, saved or deleted, or seasons and events change. A User Chart was not, until something else did.
- *All Dates* starts and ends with the activities in any chart in Trends that is grouped by an option of it, where its dates go on for more than a year.
- Comparing zones with their limits, the labels have only the names when the limits are not the same for all. They had those of the first.
- A summary of a metric whose rule is the lowest value was never above 0, one of a standard deviation was a sum, and a missing value counted as -255 for all but the average temperature.
- A tile of a metric that is a standard deviation or a mean square root had the average.
- `estimate()` and `estimates()` for a duration, with the models of 2 and 3 parameters, were those of a second later: with a CP of 250 W and a W' of 20 kJ, 5 seconds had 3583 W and has 4250. `vo2max` of `estimates()` is of 300 seconds, and was of 301.
- `bests()`, and `meanmax()` and `dist()` for dates, follow `activities()`.
- `best()` and `tiz()` for an interval that is compared had those of its whole activity.
- Activities that are planned no longer count, unless a filter or a formula says `isPlanned`, see below. Nor do they in the load of a Banister model. A chart of weeks to come that relied on it needs that filter.
- Weeks are marked on the day they start, when that is not Monday.
- An axis grouped by date has other values for the lowest, highest, running total, mean square root and standard deviation, as #5040 does on `master`. As in `trend()`, a value that is missing (-255) is left out, and one that is not a number counts as 0.
- All that the formula of a KPI or a Table asks for follows the filter of the tile and of its page, but not `pmc()`. Before, `metrics()`, `bests()` and others took no notice of them.
- When comparing, KPI, Metric and Bests tiles follow the filter of the page, as they do when not comparing.
- `zones()` for dates has the time in all zones that there were in the range, not only in as many as there are at the end of it.
- The W'bal distribution and histogram of an activity use the W' that is set for it, if there is one.
- The PMC of an expression with brackets is its own, when one without them is there too.
- `zones(..., time)` and `zones(..., percent)` for dates follow `activities()`, and `zones()` goes by the sport of the activities that are left.
- `pmc()` inside of `activities()` is of those activities.
- `pmc()`, `lts()`, `sts()`, `sb()` and `rr()` of an expression with a variable or a function of the program are refused with a message. Before, what they did not know was left out.
- When comparing, one that is left by itself has the limits of its own zones in the labels.
- Dates of "this month" with some prior have all of that month. They ended on the last day of this one, so from February 1 prior ended on 28 January.
- HrPw averages the samples of the seconds before each, so none from before a stop that was not recorded. The old one had an average for each second of the stop too.
- Scatter leaves out the points of a selected interval where either value is 0, when zeros are ignored, and not only where both are. It no longer leaves out a balance of 100%.
- PfPv leaves points over 2500 N, which it doesn't draw, out of the percentages too. The average cadence is not cut to a whole number for each sample, and CP is that of the activity, if one is set for it.
- A histogram of speed in zones, for an activity that is not a run or a swim, has the time at each speed by 5, whatever the width of its bins was.
- A Metric tile leaves out a value that is missing, as a summary does.
- When comparing, a histogram in zones leaves out the time at zero if it does when not comparing. The old one always had it in the first zone.
- When comparing, the percentages in the corners of PfPv are of each subject, and not of all of them together. A Distribution uses the filter that each range was saved with.

**Looks that change** a little, and were not in a list before: a Route tile draws a ride of less than 250 samples, fits the line in the tile, and has it as thick whatever its shape is. A slice of a Breakdown for no name is
called "(blank)", and names that only differ by a space are one. HrPw has no strip of the whole ride under it, which was on for one from the menu. Comparing PfPv has the curves of CP and the most power for each subject, in its color.

**Activities that are planned** counted as those that are done do, and one that was planned and then done counted twice. **Fixed**, in a commit of its own. Decided by Mark, 28 December 2026:

- They never count, in formulas, tiles, summaries and LTM, unless a filter or a formula says `isPlanned`. That can be the filter of a curve, a chart, a tile, the page or the sidebar, `activities("isPlanned = 1", ...)`,
  or an `activity { }` that asks for it. So planned against done is two curves. `PlanFilterType::IncludeIfChosen` is the rule, and `DataFilterRuntime::activities()` gives it to every function about many activities.
- The PMC is as it was. It keeps what is done, planned and expected apart by itself, and a rule would take the last two away. The load of a Banister model is only of what was done.
- Python and R get all of them, as before, so that no script changes. Their totals can differ from those of a User Chart.
- Only the names of files are left of a filter, and one that was done can have the name of the one that was planned. A filter that says `isPlanned` lists the folder of each too (`FilterSet::add()`), which also is how it is known to choose.
  One that doesn't say goes by the name alone, as all did, so an activity passes if the one that was planned does and has the same name. Listing the folders always would make every filter twice as long, and calendars search it for each activity.

**The old version is removed**, in Part 19: `LTMPlot`, `LTMWindow`, `LTMTool`, `LTMTrend2` and `EditChartDialog`, with the panel for a Banister model. Its id stays taken, and saved charts are still converted.

- What others use was moved before that, unchanged: `LTMToolTip` to a header of its own, and `DataFilterEdit` to its own files.
- `Banister::setDecay()` and `getPeakPerf()` were only called by the panel. They are kept for what comes in its place.
- What LTM gave for ChartTest was written to `unittests/Charts/baseline/ltm.json` by a build of `7409a5fed`, the last that was pushed with it: 3,794 entries, of every metric by each period, every curve of every chart by period but for measures, with
  a filter and from the middle of a week, and how each curve is drawn. It can't be made again without that build, and the code that wrote it is not in the repository. It has 9 digits, so values are compared to 1 in 10 million, where they were to 1 in a billion.
- It was compared with LTM itself on another copy of the athlete before LTM was removed. All are the same but for the sum of `activity_crc`, by 4 in 100 million, which is a checksum and not yet there when metrics are first worked out.
  Metrics are rounded when they are read back, by more than is allowed for, so the checks start without those that were saved.
- **Times are now compared with those that LTM took on Mark's Mac on 29 December 2026**, for 79 and for 3,002 activities, with the same limits, and the fastest of a few runs of ours counts against the middle one of LTM, which is less strict than before. On another machine they mean less. `long.py` makes the athlete with 3,002.
- Nine checks went with it: seven of what LTM itself did with the activities that are planned, one that there was an LTM to compare with, and one that a filter changes what LTM has. Nor are there pictures of LTM beside ours.
- **What LTM called its units is still looked up**, in `ChartNames::isUnit()`, as charts were saved with it. AppVeyor runs `lupdate` before it builds, which drops the words of a class that is gone, so they are named there with
  `QT_TRANSLATE_NOOP`. Tried with `lupdate` and the German translation: without that all six are dropped. No check covers it, as the tests don't build translations.
- *Add Current* put the chart on a page in the list of the sidebar. A User Chart in Trends or Plan has *Add to Sidebar* in its menu for that. The list is only shown in Trends.

What the reviews found, what was done about each, and what is left for M8, M9, M11 and M13, is in `doc/agents/CHARTING-REVIEW.md`.

**Not checked yet:** where a trend line of ours is beside that of LTM, as only its kind, color and width were compared, which now needs a build of `7409a5fed`, values that are not in metric units, but for measures. A real athlete with a long history was only looked at by Mark, and not compared with LTM.

### 11.5 If we stop early

M2 delivers no GPU drawing, so it is not a finishing point. M6 is the earliest one.

| Stop after | What we have |
|---|---|
| M2 | Consistent compare messaging and host clean-up only |
| M6 | QtCharts gone, compare in User Chart and Overview, GPU charts in both hosts |
| M7, M8 or M9 | Those charts are User Charts. The others stay on qwt, without the new compare |
| M9b | As M9, with pins, lanes and rows, and a legend that is accepted |
| M12, which comes before M10 | The same, with scripts on the Overview |
| M10 | One engine for all but Critical Power, Aerolab and Train |
| M10a | Compare as declared in 9.3, one engine for all but Train |

---

## 12. What must not break

These are file formats or public interfaces, whatever they look like in the code.

| Contract | Detail |
|---|---|
| Layout files | `USER` property names, and their order. `useSelected` must stay last in LTM, Power Duration and Histogram [R] |
| Property types | `Perspective::toXml` handles seven types. Any other type is saved empty [R] |
| `GcWinID` and tile types | Never renumbered. Retired ids still load |
| `LTMSettings` | A positional binary stream, version 22 [V]. **Older releases read a newer version as an empty chart** [V], so keep writing version 22 |
| qwt values in `LTMSettings` | Curve style is stored as the qwt enum minus one, symbol style as the raw enum [V]. Use our own enums with an explicit mapping |
| Combo indexes | Power Duration `mode`, Histogram `series`, Scatter x and y are saved as list positions [R]. List order is a file format |
| Theme colours | `QColor(1,1,n)` means theme slot *n* [V]. Slots are never renumbered |
| Overview and User Chart JSON | The `opengl` key is no longer written. A chart that has it is from before v4.0, and a curve of it with an opacity of 1% is read as 100% (Mark, 31 December 2026) |
| Python and R chart API | Function names, argument order, defaults and constants. The default opacity of a curve in Python was 0, which can't be seen, and is 100 as in R since M9b (Mark, 31 December 2026) |
| Tags of Aerolab in a ride | `aerolab.Cda`, `aerolab.Crr`, `aerolab.Eta`, `aerolab.Rho`, `aerolab.EOffset`, `aerolab.Comment` and `Total Weight`, written by *Save parameters* [V] |
| DataFilter `curve()` and `annotate()` | They reach into the chart and must keep working [R] |

**Appearance will change slightly** where filtering lost information: PfPv gains density, and the Route tile and elevation meter gain
detail. Review those images as improvements, and say so in the release notes.

**Existing bugs:** where a chart draws something plainly wrong, record it, fix it apart from the move, and list it separately in the
milestone's commit message. Otherwise nobody can tell a fix from a regression. One example is the third and fourth y axes in LTM, which skip
their scaling because an index is compared with an axis enum [V].

---

## 13. Risks

| Risk | Response |
|---|---|
| Two systems for a long time, and the move stalls | Each step deletes code. M6 leaves a usable result that could be merged |
| A long-lived branch drifts from `master` | Rebase on `master` at least at the end of every milestone. Take baselines again if `master` changed a chart |
| The recorded baselines and private notes have no second copy | Back them up. The branch itself is on GitHub, in the draft PR |
| One very large PR is hard to review | One or two commits per milestone, in order, with old code removed separately (11.2) |
| Rebasing after the branch is pushed rewrites its history | Needs a force push of this branch only, never `master`, and Mark's approval each time |
| QRhi changes in a Qt release | One directory, both ends of the version range in CI, replaceable back-end |
| Text quality or driver problems on Windows and Linux | **Accepted:** found only in M15 and M16, at the end of the plan, as the rest is done on macOS. Shaders are built for every QRhi back-end from the start, and `QPainter` is the last resort |
| The copy and paste for each series is ported into the new code | The rules and the "add a series" test in 4.4. Refuse it in review |
| Features lost quietly | Per-chart checklist from the reviews: axis isolation, label placement, dragging from axes, zones that follow CP history, trend forecasts, CSV export |
| User charts change values when DataFilter is fixed | Tests, release note, own section in the commit message |
| The adapters grow into a third system | The rules in section 5 |
| Making a chart without a formula gets harder than in LTM today | "Add metric" and parameters are part of M7 and M8, and are user tested before LTM's settings go |
| A saved chart changes or is lost when converted | Original settings kept, converted again if need be, checked on every chart we ship |
| Interpreted formulas are slower than the code they replace | Timed against the baseline for each chart, before the old one goes |
| Adding compare multiplies slow calculations | Provider results cached per subject and computed off the GUI thread |

Moving providers off the GUI thread needs care. The DataFilter parser uses global state and is not re-entrant (see
`ARCHITECTURE.md` §3.7), so programs must be compiled on the GUI thread, or the parser fixed first.

---

## 14. Decisions needed

| # | Question | Recommendation |
|---|---|---|
| 1 | QRhi or Qt Quick? Both use the GPU | **Decided: QRhi.** It passed the M1 gate |
| 2 | One surface per page, or one per chart? | Per page. The Overview in M6, tabs and tiles in M11, one per chart until then |
| 3 | Freeze `LTMSettings` at version 22? | Yes. Put new settings in new properties |
| 4 | Colour by subject in compare? | Yes, series separated by panel or line style |
| 5 | Tile heights are a fraction of the window now, and fixed rows in the new layout. Accept an approximate conversion? | Yes, convert once on load |
| 6 | Fold PfPv into Scatter? | Yes, as a pre-built User Chart (4.5), keeping its window id |
| 7 | Delete `MUPlot` and `ExtendedCriticalPower` plotting? | Yes |
| 8 | Which machine sets the performance test? | **Decided:** Mark's Mac, where the baseline is taken. A pass is no worse than today |
| 9 | What happens on a machine with no usable GPU? | It still works, drawn by `QPainter`, without animation and with a notice. The alternative is to refuse to run |
| 10 | R's own graphics canvas (`RCanvas`) receives drawing commands, not chart data. Convert? | No, leave it as a widget |
| 11 | The qwt charts lose their tooltips, and values move to the legend? | **Decided: yes** |
| 12 | Does wheel zoom need a modifier key? | **Decided: yes** |

| 13 | Port the built-in charts, or ship them as User Charts? | **Decided: User Charts where they can be** (4.5). AllPlot stays a chart of its own, Critical Power and Aerolab keep their windows with a new plot (M10a), and TreeMap is dropped (Mark, 1 January 2027) |
| 14 | Do names replace the legend before M13? | **Decided: yes, in M9a** (Mark, 29 December 2026). **Changed:** not beside the curves (Mark, 30 December 2026). A legend with gauges above the plot, in M9b (31 December 2026) |
| 15 | Are apps that a user can change part of this plan? | **Decided: no** (Mark, 29 December 2026). See 15 |
| 16 | How are settings and controls kept apart from charts? | **Decided: as in 4.6** (Mark, 29 December 2026), in a later plan (1 January 2027) |
| 17 | What do Critical Power and Aerolab do in compare? | Critical Power as today. Aerolab ignores it today, so *not applicable*, which would change 9.3. For M10a, which keeps both as today |
| 18 | Which CP is right when the zones, the estimates and Critical Power differ? | For the later plan (15), as M10a changes no results |
| 19 | Where are notes, and names of reference lines, kept? | Not in M10, which keeps how reference lines and exhaustion points are made and saved today: a drag from the axis, and their two dialogs (Mark, 1 January 2027). Open for later |
| 20 | Does a chart saved with *Animate* off stay still when *Motion* is on by default? | For M13 |
| 21 | When are Python web charts removed, and `GC.webpage()` with them? | **Decided:** not in v4.0 (Mark, 31 December 2026). Users get time to move. Which later release is open |
| 22 | When are Images and Segments redeveloped, and as what? | **Decided:** they are, before v4.0 (Mark, 31 December 2026). As tiles, once the design of GC4 says what they are to do. They need a milestone then |
| 23 | Do averages in the legend leave out zeros where our metrics do? | **Decided: no, and no exceptions** (Mark, 31 December 2026). They are of what is plotted (7.6) |
| 24 | When do the HTML charts of Train go? | **Decided:** they are deprecated entirely (Mark, 31 December 2026). Taken to be *HTML Chart* and *Video + HTML*, and not *Live Map*, which is a map. What takes their place and the release are open. For M11, with the rest of Train |
| 25 | Can a new Python web chart still be made, on a tab? | **Decided: no.** Only those that users have are kept (Mark, 31 December 2026) |

The order of work is in section 11.

---

## 15. Later, with the analytics work

**Not in this plan** (Mark, 29 December 2026). It is kept here so that we can come back to it. It comes from Mark's design for charts and analytic apps, of 28 and 29 December 2026, and from the review of it. The design is
`doc/design/Charting UI and Design System.pdf`, pages 23 to 25 and 30 to 36. The pictures and prototypes behind it are not in the repository, and Mark has them. Nothing here has been built or timed.

**The idea:** a chart shows what happened. An app answers a question, and lets the user argue with the answer.

### 15.1 What an app is made of

- **Four parts:** the numbers (each with a unit, limits, and where it came from), the rule that works out the answers, the rides that are evidence, and what counts as good.
- **Four questions, which differ only in what counts as good:** *What if?* *What would it take?* *What do my rides say?* *What is best?*
- **A sentence with the numbers in it.** Drag one to change it, or click one to have it worked out instead. About eight at the most.
- **What moves it most:** each number is changed by a step, and the effects are listed with the largest first.
- **How sure it is:** leave each ride out in turn, and see how far the answer moves. It is one more fit for each ride.
- **An app starts from the global setting and can differ from it**, says so, and never writes it back.

### 15.2 Critical Power and Aerolab

- **Critical Power:** a choice of rule, efforts that can be clicked to leave them out, less weight for old ones, and *Never short of your best*, a fit that costs more where the curve is under a best.
- **Aerolab:** judged by laps that should match, with a CdA for each of two positions, and laps that don't fit found and named.
- **With laps matching, the fit is linear** in the two CdA and the Crr, so `gsl_multifit_linear` is enough. Checked on the design's invented data, where it gave the same results.
- **The difference between positions is found much better than CdA itself.** On that data, made with 0.312 and 0.287, it found 0.302 and 0.277 with one bad lap left out, and the difference of 0.025 was right. So lead with the difference.

### 15.3 Other apps

*Speed* (power, CdA, weight and slope against speed), *Be ready* (the load to reach a target by a date), and *Pacing* (the fastest way round a course). We have no pacing model today. Also targets of any metric for an event, forecasts and how
sure they are, and finding efforts like this one. Building an app with an AI is a section of its own, for later still.

### 15.4 Apps that a user can change

Looked at on 29 December 2026, and put off as too much for this plan. The idea was an app as a file, as the kinds of chart are, with its rule in DataFilter. It would need:

1. Numbers that are declared with units, steps and where they came from, and which can be worked out.
2. Evidence that is read once, apart from a rule that is run for every step of a drag.
3. Rules without side effects. Programs share one table of symbols that they change, and `set()` and `postprocess()` change data.
4. A general fit, with weights, limits and numbers that are held. `lm()` only fits y = f(x), behind a lock for the whole application (`DFModel::fitData()`) [V]. `lmmin` of the lmfit we have takes any list of misses.
5. W'bal and the models of `PDModel` as functions that take their numbers, as they are too slow or not possible as formulas. That they are too slow is a guess.
6. A few standard pictures, and a way for an app to bring its own.
7. The last rule that worked kept while another is typed, and a limit on how long one runs.
8. No Python in a rule from someone else without asking.

**The main risk is the format**, which has to be supported once users save and share apps.

**Before starting:** write Critical Power and Aerolab as definitions, on paper. If either needs a special case, the format is wrong. `PDModel` and the class that M10a takes out of Aerolab are what the first two would call.

### 15.5 Settings, Train, and what a chart says

Moved here by Mark, 1 January 2027. Each was in this plan, or in the design of GC4 for it.

- **The settings panel** of 4.6, beside the chart or the page, which makes room for it and changes the chart as you go, with *Undo* and *Done*. It was part of M13 (Mark, 28 December 2026). The options that are made by hand today are declared then.
- **Critical Power and Aerolab** with controls on the screen. First time W'bal and a fit of CP on the rides of 2 h and 5 h, to know which controls can follow a drag and which have to wait until it ends.
- **Train:** how the view is laid out and used.
- **Marks that have to be worked out**, as the usual range, dated bests and weeks that are not finished, and **a finding in words** above a chart. A finding is a sentence that a rule puts together, so translation (M14) has to be able to handle it.

---

## Appendix A: the measurements

A throwaway program compared the renderers on the same data. It is not in the repository.

**Conditions.** Apple M4, macOS, Qt 6.11.3, release build, 1400 × 500 at pixel ratio 2, six series, antialiased lines of 1 logical
pixel, axes hidden. The time is one full redraw after a range change. "Noisy" is random variation at every sample, like raw power,
and is the worst case for CPU drawing. "Smooth" is slowly varying, like heart rate or altitude.

| Median time per redraw | 14,400 points, noisy | 14,400 points, smooth | 100,000 points, noisy | 100,000 points, smooth |
|---|---|---|---|---|
| qwt, filtering points (its default) | 39.0 ms | 4.3 ms | 230 ms | 13.5 ms |
| qwt, drawing every point | 39.5 ms | 9.1 ms | 233 ms | 36.8 ms |
| QtCharts | 57.8 ms | 36.9 ms | not run | not run |
| QRhi on Metal, waiting for the GPU | 1.2 ms | 1.0 ms | 6.2 ms | 4.4 ms |
| QRhi, copied back and painted as an image | 2.6 ms | 2.2 ms | 7.6 ms | 5.6 ms |

Points are per series. QtCharts and QRhi drew every point. Noisy data gains nothing from qwt's filter because few points coincide.

| On screen, 4 series × 14,400 points per chart, every chart redrawn every frame | CPU per frame |
|---|---|
| One `QRhiWidget` | 1.7 to 1.8 ms |
| Twenty `QRhiWidget`s | 3.0 to 3.3 ms |
| Twenty charts on one surface | 2.1 to 2.2 ms |
| Twenty `QRhiWidget`s and a web view | 2.6 to 3.3 ms |

All held close to 60 frames per second, the display's limit. A `QRhiWidget` in a `QGraphicsProxyWidget` rendered without error,
including with the view scaled to 0.4, at 3.8 ms per repaint.

The typical and stress rides in section 6.3 used the same setup: a large chart is 1400 × 500 and a small tile 400 × 200, both at pixel ratio 2.
The QtCharts times are for a plain `QChartView` with line series, set up as `GenericPlot` does it. They leave out our legend, selection
tool and Overview proxy, so a real User Chart is probably slower. A pixel counts as different when any colour channel changes by more than 32 of 255.

**What this does not show.** It draws lines only: no text, fills, axes or layout. It is one machine and one graphics API, and not
our minimum Qt version. Windows, Linux and machines without a GPU are untested. No GoldenCheetah chart was profiled.

## Appendix B: sources

Seven source reviews of the chart code at `a3f35397d`: activity plots, trends plots, power duration with histogram and
scatter, Generic charts with the Overview, hosting and theming, compare mode, and Train with the wizards.

Qt documentation: [QRhiWidget](https://doc.qt.io/qt-6/qrhiwidget.html), [QRhi](https://doc.qt.io/qt-6/qrhi.html),
[Qt Charts](https://doc.qt.io/qt-6/qtcharts-index.html), [Qt Graphs](https://doc.qt.io/qt-6/qtgraphs-index.html),
[QQuickWidget](https://doc.qt.io/qt-6/qquickwidget.html),
[QGraphicsProxyWidget](https://doc.qt.io/qt-6/qgraphicsproxywidget.html),
[Qt Shader Tools](https://doc.qt.io/qt-6/qtshadertools-index.html).

Open issues this plan covers: #4042, #4420, #4419 (interval highlighting and zoom), #4028 (annotations).
