# GoldenCheetah Architecture Overview

Snapshot of `master` at `07bdbf090` (December 2026). Paths are relative to the
repository root. References name a file and a symbol rather than a line number,
so they survive edits; use `grep` to locate them.

This document describes how the code is organised and how the main pieces fit
together. It is a map for contributors, not a specification. Where something is
fragile or easy to get wrong, it is called out under *Hazards*.

---

## 1. Repository layout

| Path | Contents |
|---|---|
| `build.pro` | qmake `subdirs` project: `qwt`, `src`, `unittests` (ordered) |
| `src/` | The application, ~450k lines of C++ across 13 subsystems (below) |
| `qwt/` | Vendored Qwt 6.x with a GoldenCheetah patch (`0001-GoldenCheetah-patch.patch`), built as a static lib |
| `contrib/` | Vendored third-party code compiled into the app (qxt, qtsolutions incl. JSON/flowlayout, lmfit, kmeans, voronoi, qzip, httpserver, boost subset) plus legacy driver archives |
| `deprecated/` | Source of retired features and cloud services, kept for reference, not built |
| `unittests/` | QtTest unit tests, opt-in (see §5) |
| `test/` | Sample data (activities, workouts, measures, chart sets) for manual and round-trip testing; not wired into an automated runner |
| `util/` | Developer scripts: secret injection, static checks, FIT metadata generator, bundle fix-ups |
| `doc/` | Design artefacts, user docs, wiki/web material |
| `.github/`, `appveyor.yml`, `appveyor/` | CI (see §2.4) |

### `src/` subsystems

| Dir | Approx. lines | Role |
|---|---|---|
| `Core/` | 33k | `main()`, Context, Athlete, RideCache/RideItem, DataFilter, Settings, Seasons, Measures, Specification |
| `FileIO/` | 48k | `RideFile` model, file readers/writers, device download, data processors |
| `Metrics/` | 35k | `RideMetric` framework and ~370 metric registrations, PMC/Banister/CP models, zones, `RideMetadata` |
| `Gui/` | 66k | MainWindow, AthleteTab, views, perspectives, chart registry, sidebars, preferences, theming |
| `Charts/` | 80k | All chart implementations |
| `Train/` | 62k | Train view: realtime controllers, workouts (ErgFile), video sync, workout library |
| `ANT/` | 8k | ANT+ stick and channel handling |
| `Cloud/` | 25k | Cloud service framework and ~18 integrations |
| `Planning/` | 1.5k | Training-plan bundle import/export (`PlanBundle`); planning UI lives in `Gui/` |
| `Python/`, `R/` | 9k / 6k | Optional embedded Python (SIP bindings) and R |
| `Resources/` | n/a | `application.qrc`, icons, built-in perspectives/charts, translations |

---

## 2. Build system

### 2.1 Structure
- qmake throughout. `build.pro` builds `qwt` → `src` → `unittests`.
- `src/src.pro` is the single application project. It includes the developer's
  local `src/gcconfig.pri` (copied from `src/gcconfig.pri.in`; git-ignored), as
  does `qwt/qwtconfig.pri` (from `.in`).
- Minimum Qt is 6.8.3 (`versionAtLeast` check at the top of `src.pro`); C++20.
- `DataFilter`, `RideDB` and `JsonRideFile` are bison/flex grammars
  (`YACCSOURCES`/`LEXSOURCES`). Bison ≥ 3.x is required (Xcode ships 2.3); with
  bison ≥ 3.7 set `QMAKE_MOVE = cp`.
- Translations: 14 `.ts` files in `src/Resources/translations/`; `lrelease`
  runs as a build step and the `.qm` outputs are embedded via the qrc.

### 2.2 Mandatory dependencies
- Qt modules, unconditionally: `xml sql network svg widgets concurrent serialport
  multimedia multimediawidgets webenginecore webenginewidgets webchannel
  positioning webenginequick core5compat bluetooth charts opengl`.
  **QtWebEngine is required** — there is no build without it (it is used by
  Context, OAuth login, maps, summaries, web/HTML/video charts).
- GSL (`GSL_INCLUDES`/`GSL_LIBS`; not checked by qmake, fails at compile time if absent).
- libical (`ICAL_INSTALL`; qmake `error()` if absent, mandatory since v3.9).
- zlib (`LIBZ_LIBS`), flex, bison, bundled qwt.

### 2.3 Optional features (`gcconfig.pri`)

| Setting | Defines | Enables |
|---|---|---|
| `DEFINES += GC_WANT_PYTHON` | — | Embedded Python, Python charts, Python data processors |
| `DEFINES += GC_WANT_R` | — | Embedded R (libR loaded at runtime via `QLibrary`) |
| `D2XX_INCLUDE` | `GC_HAVE_D2XX` | FTDI D2XX port for device downloads (`dlopen` at runtime) |
| `SRMIO_INSTALL` | `GC_HAVE_SRMIO` | SRM device download via srmio (the SRM *file* reader is always built) |
| `LIBUSB_INSTALL` | `GC_HAVE_LIBUSB` | Fortius/Imagic trainers, ANT USB2 sticks |
| `USBXPRESS_INSTALL` | `GC_HAVE_USBXPRESS` | Windows ANT USB1 sticks |
| `SAMPLERATE_INSTALL` | `GC_HAVE_SAMPLERATE` | libsamplerate resampling (fallback otherwise) |
| `CloudDB = active` | `GC_HAS_CLOUD_DB` | CloudDB shared charts / telemetry |
| `DEFINES += GC_WANT_GOOGLECAL` | — | Google CalDAV calendar service |
| `DEFINES += GC_WANT_TRAINERDAY_API` | — | TrainerDay workout search |
| `DEFINES += GC_WANT_ROBOT` | — | "Robot" simulated device in the device list |

Always defined by `src.pro` regardless of config: `GC_WANT_HTTP`,
`GC_HAVE_OVERVIEW`, `GC_HAVE_GENERIC`, `GC_HAVE_ICAL`. Optional dependencies are
mostly gated by qmake adding `SOURCES`, not by `#ifdef` in the code.

### 2.4 Continuous integration
- **GitHub Actions** (`.github/workflows/ci.yml`): one job on `macos-latest`
  (arm64), on every push and pull request. It runs `util/add_secrets.ps1`, then
  `.github/scripts/build.sh` (Homebrew Qt6 + deps, R 4.1.1, srmio, D2XX, Python,
  R and Robot enabled), then a smoke test (`GoldenCheetah --version`), and
  uploads a DMG.
- A head commit message containing **`[publish binaries]`** makes CI publish the
  DMG to the `snapshot` pre-release. Never include it unintentionally.
- **AppVeyor** (`appveyor.yml`, `appveyor/{windows,linux,macos}/`): Windows,
  Linux and macOS builds for pushes to `master` and for pull requests that
  target `master` (`branches: only` filters on the PR's base branch).
- **CI does not run the unit tests or the `util/` static checks**, so PR CI only
  proves the app builds on each platform (and, on GitHub Actions, starts).
- `.github/scripts/before_build.sh` patches `src/FileIO/D2XX.cpp` in place and
  `util/add_secrets.ps1` rewrites `src/Core/Secrets.h` in place; both are meant
  for throwaway CI checkouts — do not run them in a working tree you commit from.

---

## 3. Runtime architecture

### 3.1 Startup and ownership
- `main()` is in `src/Core/main.cpp`. It creates one `QApplication`, then loops
  (`do … while (restarting)`) so the app can restart itself in-process.
- It resolves the root data folder **gcroot** (`GC_HOMEDIR` override, else the
  platform library location), initialises global settings, then the global
  registries: `RideMetricFactory`, `GcWindowRegistry`, `OverviewItemConfig`.
- It picks an athlete: command line, else the last-opened (skipped if the
  previous session did not exit cleanly, `GC_SAFEEXIT`), else
  `ChooseCyclistDialog`. `GcUpgrade` may migrate the athlete folder first.
- Ownership chain per open athlete:

```
MainWindow ─┬─ Context (per athlete; signal bus + selection state)
            │    └─ Athlete (data: RideCache, Seasons, Zones, Measures, Cloud, PMC…)
            └─ AthleteTab (UI) ─ QStackedWidget of views:
                 0 TrendsView ("home")  1 AnalysisView  2 PlanView  3 TrainView
```

- The **first** athlete loads synchronously: the `Athlete` constructor spins a
  nested event loop until `RideCache` signals load complete. **Subsequent**
  athletes load asynchronously; the `AthleteTab` is created on `loadCompleted`.
- Teardown order: tab, then athlete, then context.

### 3.2 Context and GlobalContext (`Core/Context.h`)
- **`Context`** — one per open athlete. It holds the current selection (ride,
  date range, season, workout), the active filters, compare state, and a
  `QWebEngineProfile`. Contexts register in a static list; use
  `Context::isValid()` before touching a context from async code.
- Context is the application's **signal bus**. Main groups:
  - Lifecycle: `loadProgress`, `loadCompleted`, `athleteClose`
  - Selection: `rideSelected`, `dateRangeSelected`, `seasonSelected`
  - Ride CRUD: `rideAdded`, `rideDeleted`, `rideChanged`, `rideSaved`, `rideDirty/Clean`
  - Intervals: `intervalSelected`, `intervalsChanged`, `intervalHover`, `intervalZoom`
  - Filters: `filterChanged`, `homeFilterChanged`
  - Refresh: `refreshStart`, `refreshEnd`, `refreshUpdate`, `estimatesRefreshed`
  - Config: `configChanged(qint32 flags)`, `userMetricsChanged`
  - Train: `telemetryUpdate`, `start`, `stop`, `pause`, …
  - Compare mode signals
- `configChanged` carries a bitmask (`CONFIG_ATHLETE`, `CONFIG_ZONES`,
  `CONFIG_GENERAL`, `CONFIG_USERMETRICS`, `CONFIG_APPEARANCE`, … up to
  `CONFIG_WORKOUTTAGMANAGER`). Receivers test the bits they care about;
  `RideCache` restarts a metric refresh for the bits that affect metrics.
- **`GlobalContext`** is a singleton holding app-wide state (`rideMetadata`,
  `colorEngine`, units). `notifyConfigChanged` re-reads config and fans out to
  every valid Context.

### 3.3 Athlete and its folder (`Core/Athlete.h`)
- `Athlete` owns the athlete's data objects: power/HR/pace zones (per sport;
  non-bike sports fall back to bike), `Seasons`, `Routes`, `RideCache`,
  `Measures`, CP caches, `PMCData`/Banister models, cloud auto-download, calendar
  sync, auto-import, chart presets and a DataFilter cache.
- `AthleteDirectoryStructure` defines the on-disk layout under
  `<gcroot>/<athlete>/`: `activities/`, `planned/`, `tempActivities/`,
  `imports/`, `records/`, `downloads/`, `bak/`, `config/`, `cache/`,
  `calendar/`, `workouts/`, `logs/`, `temp/`, `quarantine/`, `snippets/`,
  `media/`.

### 3.4 Settings (`Core/Settings.h`)
- Global `appsettings` (`GSettings`). The **key prefix selects the store**:
  - `<system>` — OS-native QSettings (org `goldencheetah.org`).
  - `<global-…>` — `configglobal-general.ini`, `configglobal-trainmode.ini` in gcroot.
  - `<athlete-…>` — `athlete-{general,layout,preferences,private}.ini` in
    `<athlete>/config/`, accessed with `cvalue()` / `setCValue()`.
- Keys are `GC_*` macros in `Settings.h`. Other gcroot files: `usermetrics.xml`,
  `measures.ini`, `namedsearches.xml`.
- Per-athlete config files: `seasons.xml`, `power.zones` / `<sport>-power.zones`,
  `hr.zones`, `run-pace.zones`, `swim-pace.zones`, `<group>measures.json`.

### 3.5 Activities: RideCache, RideItem, RideFile
- **`RideCache`** (`Core/RideCache.h`) holds one `RideItem` per activity in a
  date-sorted `rides_` vector. **Planned and completed activities share this
  vector**, distinguished by `RideItem::planned` (planned files live in `planned/`).
- On construction it lists `activities/` and `planned/`, then a
  `RideCacheLoader` thread loads `cache/rideDB.json` (bison grammar
  `Core/RideDB.y`, schema "2.0") to restore cached metrics without opening files.
- **Staleness** (`RideItem::checkStale`): metric schema version, athlete weight,
  a fingerprint of zones/CP/pace/HR/routes/HRV/discovery settings, and the file's
  timestamp and CRC. Stale items are refreshed by `maxThreadCount/2`
  `RideCacheRefreshThread`s pulling work under `updateMutex`; `refreshEnd` fires
  when done (and also, after a short timer, when nothing was stale).
  `rideDB.json` is rewritten on a dedicated save thread after refresh and on exit.
- **`RideItem`** is the lightweight, always-resident record: metadata, cached
  metric values (indexed by metric index), intervals, and a lazily-opened
  `RideFile`. Planned↔actual linking uses the `Linked Filename` tag.
- **`RideFile`** (`FileIO/RideFile.h`) is the full in-memory activity:
  - samples in `dataPoints_` (`RideFilePoint`, plain doubles per series;
    `RideFile::seriestype` enumerates series)
  - metadata tags (`QMap<QString,QString>`), `metricOverrides`
  - `XDataSeries` for extra sensor streams
  - `RideFileInterval`s (types DEVICE, USER, PEAKPOWER, PEAKPACE, EFFORT, ROUTE, CLIMB…)
  - edits go through `RideFileCommand` for undo/redo.
- The native storage format is GoldenCheetah JSON, read and written by the
  `FileIO/JsonRideFile.y` grammar (a purpose-built parser, not a general JSON one).

### 3.6 Metrics (`Metrics/RideMetric.h`)
- `RideMetric` subclasses implement `compute(RideItem*, Specification, deps)`
  plus `clone()`. Metrics register with **static initialisers**
  (`static bool added = addX();` → `RideMetricFactory::instance().addMetric(...)`),
  declaring dependencies by symbol (e.g. `coggan_tss` depends on `coggan_np`,
  `coggan_if`).
- A metric's numeric `index()` is assigned in registration order, i.e. static
  initialisation order. Cached values in `rideDB.json` are keyed by symbol.
- `RideMetric::computeMetrics` resolves dependencies with a worklist: built-ins
  first, then user metrics; each metric is cloned per computation for thread
  safety; user overrides are applied after compute.
- **`Specification`** (`Core/Specification.h`) scopes a computation to a date
  range, filter set, plan filter and/or an interval; `RideFileIterator` turns it
  into sample bounds.
- **User metrics** (`UserMetric`) are DataFilter programs with `init`,
  `relevant`, `sample`, `before`, `after`, `value`, `count` functions, persisted
  in gcroot `usermetrics.xml`. TSS/IF/NP compatibility metrics are injected
  unless the user defines them.
- **Models**: `PMCData` (CTL/ATL/TSB, default 42/7 days), `Banister`,
  PD models in `PDModel.h` (CP2, Morton CP3, Ward-Smith, Veloclinic,
  Extended CP), `CPSolver`, `WPrime` (W'bal), and the `Estimator` thread that
  fits weekly CP estimates from rolling bests (CP2, CP3 and Extended active;
  Ward-Smith and Veloclinic disabled). Estimates are in-memory only.
- `Metrics/` also hosts `RideMetadata` (metadata field definitions and their
  editing widgets) and the Zones classes.

### 3.7 DataFilter — the formula language (`Core/DataFilter.{y,l,cpp}`)
- A C-like expression/scripting language (if/while/blocks, `?:`, `matches`,
  `contains`, indexing) with a large built-in function table,
  `DataFilterFunctions[]`.
- Used by: search/filter box, perspective filters, user metrics, User Chart /
  Overview tiles, PMC, user data series.
- Evaluation dispatches on the **position** in `DataFilterFunctions[]` — new
  functions must be appended at the end (the source says so).
- Functions about many activities get which ones from `DataFilterRuntime::activities()`,
  never from the `Context`, and dates from what they are evaluated for. When comparing,
  neither is what is selected. It leaves out those that are planned, unless a filter
  says `isPlanned`. The PMC does that by itself, and Python and R get all of them.
- The bison parser uses globals (`DataFilterroot`, `DataFiltererrors`) and is
  not reentrant; `RideDB` and `JsonRideFile` parsers are reentrant.

### 3.8 File import, devices and data processors (`FileIO/`)
- **Readers** register with `RideFileFactory` by suffix via static initialisers
  (25 registrations, e.g. fit, tcx, gpx, pwx, srm, json, csv, hrm, sml, wko…;
  `qla` only if the external `qollector_interpret` tool exists). Writers opt in
  with `hasWrite()`: json, fit, tcx, gpx, pwx, csv, gc, fitlog.
- `RideFileFactory::openRideFile` handles `.zip`/`.gz`, normalises
  timing/distance, promotes `name##field` tags to intervals, and recalculates
  derived series.
- FIT (`FitRideFile.cpp`, ~5.5k lines) is a hand-written parser/writer. Its
  first use fetches `FITmetadata.json` over the network (5 s timeout).
- Import UI: `Gui/RideImportWizard` parses, runs auto data processors
  (`"Auto","Import"`, then `"Save","ADD"`), writes JSON into `tempActivities/`,
  adds to the cache, then moves it into `activities/`.
- **Device download**: `Devices::addType` registry (PowerTap, Joule, Macro,
  Moxy, SRM) over `CommPort` back-ends (serial; D2XX when built).
- **Data processors** (`DataProcessor`, `DataProcessorFactory`): ~21 core
  processors (FixGaps, FixSpikes, FixGPS, Snippets, …) registered statically;
  user processors are Python scripts in `gcroot/<pyfixes>/`. `autoProcess`
  runs them in id (QMap key) order filtered by their automation setting.

### 3.9 User interface (`Gui/`, `Charts/`)
- **Views**: `AbstractView` subclasses — `TrendsView` ("home"), `AnalysisView`,
  `PlanView`, `TrainView`. Trends and Plan share one `LTMSidebar` per Context.
  There is no separate Diary view: the calendar is a chart. The left
  `NewSideBar` switches views; "reflect" and "apps" are placeholders.
- **Perspectives** (`Gui/Perspective.h`): each view holds a set of
  perspectives; a perspective is a set of charts with a style (tabbed / tiled,
  plus a legacy single-column list, style 1, that the code still handles),
  an optional DataFilter expression (Analysis auto-switches to the first
  perspective whose expression matches the ride, e.g. `isRun`, `isSwim`;
  Trends uses it to filter), and a train-switch mode.
  - Saved per athlete as `<view>-perspectives.xml` (`<layouts><layout>…`).
  - Built-in defaults: `Resources/xml/<view>-perspectives.xml`.
  - Exported/imported as `.gchartset` (same XML); single charts as `.gchart`
    (JSON).
- **Chart framework** (`Charts/GoldenCheetah.h`): `GcWindow` → `GcChartWindow`.
  Charts are created by id through `GcWindowRegistry` (`GcWinID` enum and
  `GcWindowsInit[]` table, view-relevance bitmask; the factory silently maps
  retired ids to their replacements).
  **Chart settings persist via Qt reflection**: every `Q_PROPERTY(... USER true)`
  is written to and restored from the layout XML (int, double, bool, QString,
  QDate, QTime, and `LTMSettings` as base64), by `Charts/ChartProperties`, as are
  `.gchart` files. Each chart supplies a `controls`
  widget shown in the per-tab Chart Settings dialog.
- **Rendering stacks** — four are in use:
  - **ChartEngine** (`src/ChartEngine/`, GPU through `QRhiWidget`): User Charts, in a
    chart window or on an Overview, all charts in Trends that were LTM, Python and R charts that use `GC.setChart`,
    also in both, the Overview and athlete view, the chart of the samples of an activity (`ActivityChart`, from the table in
    `ActivitySeries.cpp`), the plot by the map, and the plots in the workout, device, Merge and Split
    wizards. New charts go here
  - **qwt**: Power Duration as saved by users (`CPPlot`; ours are User Charts),
    histograms, scatter, Aerolab and several Train plots. qwt is also used
    outside charts: W'bal smoothing (`WPrime`) and
    `RideFile::resample`
  - **QGraphicsView/QPainter**: R's own graphics (`RPage`, which a window shows in an `RCanvas` and a tile paints)
  - **QtWebEngine**: maps (Leaflet + OSM, QWebChannel bridge),
    Web/HTML/Video charts, and web-mode Python charts, which are deprecated: those that were saved still work,
    and no new one can be made. A web page is on a tab only, never on an Overview

  **Charts that are retired** open as User Charts: a class in `Charts/RetiredCharts` has the
  properties that the old one saved and makes the settings of a User Chart of them. For LTM that is
  `RetiredLTM`, and `Charts/LTMConvert` turns its curves (`LTMSettings`) into formulas. The curves
  that a chart in Trends can have without the user writing a formula are in `Charts/ChartCurves`,
  and `Charts/ChartTable` is a chart shown as a table. Of LTM only that is left, and what others use:
  `LTMSettings` and `LTMChartParser` (saved charts), `LTMPopup`, `LTMToolTip`, `LTMCanvasPicker`,
  `LTMOutliers` and `LTMTrend`.

  `doc/agents/CHARTING.md` is the strategy for unifying these, which is under way.
  User, Python and R charts are described by a `ChartSpec` (`ChartEngine/ChartSpec.h`),
  which `GenericChart` makes. The engine draws it, on the GPU, through
  `Charts/ChartWidget`. The legend above a plot, or above lanes and rows, is `ChartEngine/Legend`: it lays out and
  draws, and `ChartScene` has the rules for what is in it. Every `GcChartWindow` has a
  `ChartHost` (`Charts/ChartHost`): one notification of what changed, held back while
  the chart is hidden, plus the theme, what is being compared, and what is pointed
  at and selected in the other charts of the activity (`CHARTING.md` §10.6).
- **Overview** (`Charts/Overview.h`) is a configurable tile dashboard; built-in
  layouts are `.gchart` files in `Resources/charts/`. The athlete view uses the same page:
  - `Gui/ChartPage` is one widget with one GPU surface for all that is on it. It has the zoom, scrolling, mouse and
    export, and knows nothing of columns. What is on it is a `PageItem`: a tile, or a part of one
  - `Gui/ChartSpace` is the page with columns, in units that layouts are saved in. `fit()` stretches the columns to the
    width, and zooms out only when they would be too narrow
  - `Gui/TileGrid` places tiles, and knows nothing of widgets. Tiles stay in the row they are put in, and gaps are allowed.
    What is in the way goes down, and tiles that touch one that is made smaller or removed follow it up. The row is saved as `row`, and worked out from `order` for a layout without it. The
    athlete view has no gaps (`setClosedUp()`)
  - what a drag does is always worked out from how tiles were when it began, and is final on release, through `change()`,
    which can be undone. While comparing, tiles that say `growsToCompare()` are taller. That is never saved
  - tiles are cards with a shadow (`Shape::Card`), drawn by the engine under the tile's picture. The picture is not
    clipped, so what is painted up to an edge must keep inside `cornerRadius()`. When it changes, the new one fades in
  - `GC_ANIMATE` turns off all movement, on the page and in charts
  - a tile's `paint()` uses `QPainter`, into a picture that is kept until `update()`. Its `charts` (`ChartEngine/ChartGroup`)
    are drawn by the engine, over that. Paint only what is there: what is under the mouse comes from `mouse()`, and never
    from `QCursor`
  - a part of a tile can be drawn by the engine instead, as sparklines are: `draws()` returns true and `draw()` adds
    to a `DrawList`. Call `moved()` when it changes, as the tile then need not be painted again
  - a tile says what it has with `setData()` or `setDateRange()`, and with `setCompared()` while comparing. That gets every
    subject, and must not keep the rides in them. `Charts/TileCompare` lays values out beside each other
  - a User Chart tile does nothing while it is out of view. `seen()` tells it to catch up
- **Theming** (`Gui/Colors.h`): a global table of ~110 numbered colour slots
  read with `GColor()`, a fixed list of built-in themes, light/dark inferred from
  background luminance, stylesheets generated in code. High-DPI scaling uses the
  global `dpiXFactor`/`dpiYFactor`, applied manually throughout widget code.
- **Sidebars**: `AnalysisSidebar` (calendar, `RideNavigator`, interval tree),
  `LTMSidebar` (date ranges/seasons, events, presets, filters). The toolbar
  `SearchFilterBox` switches between free-text search and DataFilter filtering.
- **Translations**: language from `GC_LANG` (default: system locale); built-in
  chart titles are translated through a hand-maintained map when defaults load.

### 3.10 Train (`Train/`, `ANT/`)
- `TrainSidebar` drives a session with timers: GUI refresh (200 ms), disk
  sample (1 s), load update (1 s). In ERG mode it sets target watts from the
  workout; in slope mode gradient and wind resistance.
- **`RealtimeController`** is the device abstraction (start/stop, discover,
  `setLoad`, `setGradient`, `setMode`, calibration). Concrete controllers:
  Computrainer, Monark, Kettler, KettlerRacer, Ergofit, Daum, Null (simulator),
  ANTlocal (ANT+), BT40 (Bluetooth LE: Cycling Power, FTMS, Tacx FE-C over BLE,
  Kurt InRide/SmartControl, VO2Master), and Fortius/Imagic when built with libusb.
  Wahoo Kickr is handled inside the ANT and BLE paths, not as its own controller.
- **ANT**: `ANT` (QThread, up to 8 channels), `ANTChannel` (HR, power, speed,
  cadence, footpod, Moxy, FE-C, Vortex, core temp…), `ANTMessage` builders.
- **Workouts**: `ErgFile` reads `.erg .mrc .crs .pgmf .zwo .gpx .tts .json
  .erg2`. `VideoSync` reads `.rlv`/`.tts`. The workout library is indexed in
  SQLite (`TrainDB`), scanned by `LibrarySearch`.

### 3.11 Planning
- Planned activities are `RideItem`s in `RideCache` with `planned` set, stored
  under `planned/`, linked to completed activities via a tag.
- `src/Planning/PlanBundle` imports/exports training-plan zip bundles
  (`manifest.json`, `bundleVersion` 1). Planning UI (plan wizards, adherence,
  calendar, agenda) lives in `src/Gui/`. `PlanningWindow` in `src/Planning` is
  an unused 2016 stub.

### 3.12 Cloud services (`Cloud/`)
- `CloudService` base class with capabilities (OAuth, UserPass, Upload,
  Download, Query) and types (Activities, Measures, Calendar). Services
  self-register with `CloudServiceFactory` via static initialisers.
- Active: Strava, Garmin, Dropbox, Wahoo, PolarFlow, Withings, Xert, Nolio,
  RideWithGPS, SportTracks, Tredict, CyclingAnalytics, Selfloops,
  SportsPlusHealth, SixCycle, Azum, LocalFileStore, CalDAV (and Google CalDAV
  behind `GC_WANT_GOOGLECAL`). Retired services live in `deprecated/`.
- OAuth runs in an embedded `QWebEngineView` (`OAuthDialog`) that captures
  the redirect.
- Client secrets: `src/Core/Secrets.h` holds `__GC_…__` placeholders that CI
  substitutes from repository secrets (`util/add_secrets.ps1`); client ids are
  in `Settings.h`. Local builds have no secrets, so OAuth services will not
  authenticate.
- `CloudServiceAutoDownload` (a QThread) syncs services marked "sync on
  startup" after the first `refreshEnd`.

### 3.13 Scripting
- **Python** (`GC_WANT_PYTHON`): CPython embedded via `PythonEmbed`, with a
  `goldencheetah` module whose SIP-generated bindings are committed under
  `src/Python/SIP/` (regenerate with `Makefile.SIP`; sip version pinned in
  `requirements.txt`). Used for Python charts and data processors.
- **R** (`GC_WANT_R`): libR loaded at runtime through `QLibrary`; `REmbed`
  follows the RInside pattern. Used for R charts.
- Both can also be disabled at runtime (`--no-python`, `--no-r`, or settings).
- **The scripts of charts run one at a time**, in the order they were asked for, as there is one interpreter of each with one
  set of variables. `Charts/ScriptQueue` starts them, never inside another and never before what asked for it has
  returned. Python runs on a thread of its own, and R on the GUI thread, where it handles events meanwhile, so anything can be deleted while a script runs.
  - `Charts/ChartScript` is one script (`PythonScript`, `RScript`). What it draws is collected in a `ScriptOutput`, and given to
    the window or tile when it has ended, if that is still there and has not asked again
  - A `Context` is not deleted while a script uses it: closing an athlete stops the script and waits, with `ScriptQueue::release()`
  - Data processors and `python()` in a formula are not in the queue. They take turns with a script by the GIL, and each run of
    `PythonEmbed::runline()` keeps its own context, result and output. **Never hold a lock for the whole of a script**: a formula on
    the GUI thread would wait for it. Formulas have a lock among themselves (`formulas`, recursive), as two would mix their
    variables. Only `formula()` takes it, and it lets go of the GIL to wait for it. Don't hold the parser's lock
    (`DataFilterlock`) while anything is told or evaluated
  - A stop is a request. `MainWindow::wontStop()` asks what to do after 3 seconds, and *Quit Anyway* deletes nothing, so what is
    saved in a destructor has to be saved in `quitAnyway()` as well
  - A script is limited by a `FilterSet` (`ChartScript::only`), which a tile has from `ChartSpace::filters()`
  - `Charts/ScriptConsole` is the console of both languages
- **On an Overview** a script is a tile, `Charts/ScriptOverviewItem`, with no chart window behind it. One that can't be seen runs nothing.
- **What a build can't show is kept.** A tile of a type that isn't known, one in Python or R without those, and a chart window
  of a layout that isn't in the build or isn't known, are saved again as they were. Importing a `.gchart` of an unknown type is still refused.

---

## 4. Threading model
- The GUI thread owns all widgets and normally all `Context`/`Athlete` objects.
- Worker threads: `RideCacheLoader` (initial cache load), N ×
  `RideCacheRefreshThread` (metric refresh), the rideDB save thread,
  `Estimator` (CP estimates), `CloudServiceAutoDownload`, `LibrarySearch`,
  `ANT`, plus QtConcurrent in Python data processors and the scripts of Python charts.
- Shared-state protection is coarse: `RideCache::updateMutex` for the refresh
  work queue, `RideMetricFactory` mutex for user-metric clones, the recursive
  `PythonEmbed::formulas`, a global lmfit mutex.
- Signals are emitted from worker threads (e.g. `rideChanged`,
  `refreshUpdate`, `refreshEnd`); receivers rely on Qt's automatic queued
  connections. Any new `connect` to such a signal **must pass a context
  object** so the connection dies with the receiver (enforced by
  `util/check_unsafe_connects.py`).

---

## 5. Tests and static checks
- `unittests/` uses QtTest and is **off by default**: copy
  `unittests/unittests.pri.in` to `unittests/unittests.pri`. Tests link object
  files from the `src` build. Coverage: Wahoo client (mocked network), seasons
  and season parsing, phases/mesocycles, units, utils, spline lookup, calendar
  data, and a signal-safety suite that runs the util checks.
- `unittests/Charts/baseline/baseline.py` records an image and the data of every
  shipped chart, off screen, and compares two recordings. With `--test` it checks
  how User Charts answer the mouse, and that saved charts and layouts survive
  loading and saving. It is not part of the unit test build, nor run in CI (see
  `CHARTING.md` §11.4).
- `unittests/Charts/engine` is a program to try, test and time the new chart engine
  (`src/ChartEngine/`), apart from the application. It is built by hand, and is not
  part of the unit test build.
- `unittests/Metrics/pdModel` checks the fits of the power duration models. There are no other unit tests
  for Metrics, and none for FileIO; `test/` holds data files only.
- `util/check_unsafe_connects.py` flags `connect(sender, signal, [lambda])`
  without a context object. `util/check_unsafe_tree_child.py` flags
  `invisibleRootItem()->child(i)->` dereferences. Both pass clean on this
  snapshot. Neither runs in CI.

---

## 6. Recurring patterns (follow them)
- **Self-registration via static initialisers** for metrics, file readers,
  data processors, cloud services and devices. Add a new one by following an
  existing file's `static bool added = addX();` pattern. (Overview tiles and
  chart types are the exception: they are listed explicitly in
  `OverviewItemConfig::registerItems()` and `GcWindowRegistry`.)
- **Append-only tables**: `DataFilterFunctions[]`, `GcWinID`, colour slots,
  and `configChanged` flags are indexed numerically and persisted or
  dispatched by position — append, never reorder or reuse.
- **Chart state = USER Q_PROPERTYs**. A new persisted chart setting is a new
  `Q_PROPERTY(... USER true)`; supported types are limited (see §3.9).
- **Context signals, not direct calls**, for cross-component notification;
  check `Context::isValid()` in anything asynchronous.
- **Settings through `appsettings`** with the right prefix; athlete-scoped
  values with `cvalue`/`setCValue`.
- **Bump metric schema** when metric computation changes, so `rideDB.json`
  caches are invalidated.

---

## 7. Hazards for contributors
Things in the current design that make changes risky. They are structural,
not bug reports.
- **Order dependence.** Metric indices depend on static-init order; layout
  properties are applied in file order (`RetiredLTM` needs the settings of its curves last);
  DataFilter functions dispatch by table position.
- **Core is coupled to the GUI.** `Context` creates a `QWebEngineProfile`,
  `RideCache.h` includes `MainWindow.h`, and `Athlete` can show dialogs. Core
  types cannot be unit-tested without the full GUI stack.
- **FileIO and Metrics depend on each other**: several readers call
  `RideMetric::computeMetrics`, while metrics use `RideFileIterator`.
- **Planned and actual activities share `RideCache`**: code that looks up or
  iterates rides must consider `RideItem::planned`, or use a `Specification` with
  `PlanFilterType::IncludeIfChosen`. Both can have the same file name; `RideCache::find` matches on
  start time only, and `rideDB.json` does not record whether an item is planned.
- **Compare mode is implemented separately in each chart** that supports it. User Chart and
  the Overview get what is compared from `ChartHost::subjects()`, which is how the others are to do it (see `CHARTING.md` §9).
- **Four rendering stacks and two JSON stacks** (vendored MVJSON and
  `QJsonDocument`, plus hand-built JSON strings with two escaping helpers in
  Overview/User Chart). Chart settings nest JSON inside XML attributes.
- **USER properties are saved and read by `ChartProperty`** (`Charts/ChartProperties.cpp`), for layouts, chart import and
  `.gchart` files. Don't write another.
- **Qt5 compatibility APIs** (`QXmlSimpleReader`, `QXmlDefaultHandler`,
  `QRegExp`) remain throughout, hence the `core5compat` dependency.
- **CI only proves the app builds (and starts, on macOS).** Verify behavioural
  changes locally; run the unit tests and the `util/` checks yourself.
