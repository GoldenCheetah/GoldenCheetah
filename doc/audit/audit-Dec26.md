# Code audit — December 2026

Snapshot: `master` at `07bdbf090`, before `doc/agents/` was added.

This audit came from a full survey of the codebase (see `doc/agents/ARCHITECTURE.md`)
and a clean local macOS build. Each finding is tagged:

- **[V]** Verified: confirmed by reading the source.
- **[R]** Reported: raised by a survey pass but not yet checked independently. Treat it as a lead and
  confirm it before acting.

Security findings are handled privately and are not listed here. The other findings are candidates for issues. Each fix follows the normal issue + PR process. Locations are
given as file plus symbol, because line numbers drift.

---

## A. Bugs

1. **[V] Autosync use-after-free.** `CloudServiceAutoDownload::run()` calls `exit(0)` when the
   context is invalid. In a `QThread` subclass that call resolves to `QThread::exit()`, which does
   not return from `run()`. Execution carries on and dereferences `context->athlete`.
   Triggered by opening and closing an athlete quickly. **Fix:** `return;`.
2. **[V] JSON activity parse errors are ignored.** `JsonRideFileReader::openRideFile` checks the
   caller's `errors.count()` *before* it appends `jc->JsonRideFileerrors`. A malformed `.json`
   activity therefore comes back as a partial `RideFile` with no error. **Fix:** test
   `jc->JsonRideFileerrors`.
3. **[V] Athlete constructor returns early and leaves members uninitialised.** After `GcUpgrade`
   fails, `if (returnCode != 0) return;` leaves `seasons`, `rideCache`, `measures` and others
   uninitialised; `Athlete.h` gives them no member initialisers. The destructor deletes them
   anyway, and `MainWindow` goes on to build an `AthleteTab` on top. Triggered by a failed athlete
   upgrade.
4. **[V] Plan Overview has no default layout.** `OverviewWindow` loads
   `:charts/overview-plan.gchart`, which is neither in `src/Resources/charts/` nor in the qrc. It
   hits `badconfig` and shows no tiles.
5. **[V] Perspective title is not XML-escaped.** `Perspective::toXml` writes the title raw while
   escaping the expression next to it. A title containing `"` or `&` corrupts
   `<view>-perspectives.xml`.
6. **[V] Latent hang in `RideMetric::computeMetrics`.** If a dependency symbol is not
   registered, the dependency is dropped (`continue`), but the metric that needs it re-queues it
   forever. Nothing triggers this today; it would need a dependency that is compiled out or
   misspelt. There is no cycle guard either.
7. **[V] Wrong file list.** `src/src.pro` lists `Train/Fortius.cpp` under `HEADERS`; it should be
   `Fortius.h`. Harmless today.
8. **[R]** `DataProcessorFactory::autoProcess` always returns false, because `changed` is never
   set.
9. **[R]** The manual data-processor dialog calls `processor->name()` after `reject()` on a NULL
   processor.
10. **[R]** `RideFileFactory::openRideFile` dereferences `context->athlete` before the point
    where it null-checks `context`.
11. **[R]** A `Q_OS_MAX` typo in `XDataDialog.cpp` means that macOS branch is never compiled.
12. **[R]** `protect()` in `JsonRideFile.y` appends a trailing space to every string it writes.
13. **[R]** `RideMetricFactory::removeUserMetrics` drops hash entries without deleting the
    metrics, so they leak.
14. **[R]** `Estimator` holds raw `RideItem*` pointers across ride deletion (the source carries
    the comment "XXX what about deleting rides?"), and `stop()` busy-waits on a non-atomic `bool`.
15. **[R]** `RideCache::refresh` reads `refreshThreads` without taking the lock.
    `RideCacheLoader` is never deleted. `garbageCollect` runs on a worker thread.
16. **[R]** Planned and actual activities: `RideItem::setFrom`, `checkStale` and `refresh` always
    use `activities/` paths, which may break planned items restored from `rideDB.json`. Also,
    `RideCache::find` matches on start time alone. Not reproduced.

## B. Build, CI and documentation drift

1. **[V]** CI (GitHub Actions and AppVeyor) does not run the unit tests or the `util/` static
   checks.
2. **[R]** CI turns on the developer-only Robot device in shipped snapshot builds
   (`.github/scripts/before_build.sh`, `appveyor/macos/before_build.sh`).
3. **[R]** CI `sed` edits target `LMFIT_INSTALL` and `GC_HAVE_LION`, neither of which exists any
   more.
4. **[R]** `src/gcconfig.pri.in` is out of date in two places. Its R section says Rcpp/RInside and
   a `util/` script are required, but the code loads libR through `QLibrary` and the script does
   not exist. Its `HTPATH` option is dead, because `src.pro` hard-sets it.
5. **[V]** `INSTALL-MAC` gives libical as `-L/usr/local/lib`, which is stale for arm64 Homebrew
   (`/opt/homebrew`).
6. **[R]** `util/bundle_fixup.sh` hard-codes a Qt 5.9.4 path from an old developer machine.
7. **[R]** `GC_HAVE_MUMODEL` and `GC_HAVE_MODEL_LABS` are tested but never defined.
   `PlanningWindow` is dead code, and the `SeasonPlan` factory case has no registry entry.
8. **[R]** The unit tests build as C++11 while `src` builds as C++20. Comments in
   `testTreeSafety` are stale ("19 existing issues", "returns 0").

## C. Build observations

Clean macOS build, Qt 6.11.3, minimal `gcconfig.pri`, CI warning flags.

1. **[V]** The build produces 0 errors and 151 warnings:
   - 81 are `-Wdelete-non-abstract-non-virtual-dtor` on `Season` (40) and `Phase` (41). Both
     classes are polymorphic, have no virtual destructor, and are held by value in Qt containers.
     That is benign today, but deleting one through a base pointer would be undefined behaviour.
   - 28 are `-Wunused-result`.
   - 3 are bison shift/reduce conflicts.
2. **[V]** `GoldenCheetah --version` prints `QObject::connect(QObject, Unknown): invalid nullptr
   parameter` at startup. Something early in `main()` calls `connect` on a null object. Not yet
   traced.
3. Qt 6.11.3 is tested only against macOS SDK 26. Builds against SDK 27 warn that the
   configuration is unsupported.

## D. Process

1. **[V]** `master` has no branch protection and no rulesets.
2. **[V]** `CONTRIBUTING.md` and the issue template ask contributors to discuss an issue on the
   forum before opening it, while `AGENTS.md` requires an issue for every agent change. Decide
   whether to reconcile the two.
