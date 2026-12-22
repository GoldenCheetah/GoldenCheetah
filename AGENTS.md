# Agent guide for GoldenCheetah

Instructions for LLM coding agents working in this repository. Human contributors
should read `CONTRIBUTING.md`.

## Read first
- **Before starting any task, read `doc/agents/ARCHITECTURE.md` in full.** It is
  the map of the codebase, the patterns to follow and the hazards to avoid.
- `doc/agents/` holds all documents written for agents. Check it for anything
  relevant to your task.
- Treat those documents as a snapshot. Verify claims against the source before
  relying on them, and fix the document in the same PR if it is wrong.

## Ground rules
- **Every change needs a GitHub issue and a pull request.** Never commit or push
  to `master`. Work on a branch and open a PR that references its issue
  (`Fixes #NNNN`).
- **Never claim attribution.** Do not add `Co-Authored-By` trailers, "Generated
  with …" lines, or any mention of an agent or tool to commits, PRs, issues or
  code comments.
- PRs are reviewed by the lead developer and by a second agentic reviewer. Keep
  each PR to one concern, and explain the problem, the change and how it was
  verified.
- **Never put `[publish binaries]` in a commit message.** CI publishes a snapshot
  release when it sees it.
- Cosmetic-only changes (whitespace, reformatting) are not accepted. Do not
  reformat code you are not otherwise changing.

## Building
- qmake project: `build.pro` builds `qwt`, then `src`, then `unittests`. Qt ≥ 6.8.3
  with QtWebEngine is required. Other mandatory dependencies are GSL, libical,
  flex and bison ≥ 3.
- Copy `src/gcconfig.pri.in` to `src/gcconfig.pri` and `qwt/qwtconfig.pri.in` to
  `qwt/qwtconfig.pri`, then edit them. Both copies are git-ignored; never commit them.
- Platform notes: `INSTALL-MAC`, `INSTALL-LINUX`, `INSTALL-WINDOWS`.
- **Do not run the CI scripts in a working tree you commit from.**
  `.github/scripts/*.sh` installs system packages and patches
  `src/FileIO/D2XX.cpp` in place. `util/add_secrets.ps1` writes secrets into
  the tracked `src/Core/Secrets.h`.
- Smoke test: `src/GoldenCheetah.app/Contents/MacOS/GoldenCheetah --version`
  on macOS, or the equivalent binary elsewhere.

## Verifying a change
- CI (GitHub Actions on macOS, AppVeyor on Windows, Linux and macOS) only proves
  that the app builds, and on GitHub Actions that it starts. It does not run tests.
- Unit tests (QtTest) are opt-in: copy `unittests/unittests.pri.in` to
  `unittests/unittests.pri`, rebuild, and run the test binaries. Add a test
  under `unittests/` when a change is testable without the GUI.
- Run the static checks before opening a PR:
  - `python3 util/check_unsafe_connects.py src`
  - `python3 util/check_unsafe_tree_child.py src`
- Do not open a user's real athlete data to test. Use a throwaway athlete
  folder and the sample files under `test/`.

## Code conventions
- Follow the patterns in `doc/agents/ARCHITECTURE.md` §6. The most important:
  - Register metrics, file readers, data processors and cloud services through
    the existing static-initialiser pattern.
  - Append to positional tables (`DataFilterFunctions[]`, `GcWinID`, colour
    slots, `configChanged` flags). Never reorder or reuse an entry.
  - Persist chart settings as `Q_PROPERTY(... USER true)`.
  - Every `connect()` to a lambda must pass a context object.
  - Bump the metric schema version when a metric's computation changes.
- Match the style of the file you are editing. For new files, prefer an SPDX
  licence header (`SPDX-License-Identifier: GPL-2.0-or-later`), as recent files
  do.
- User-visible strings go through `tr()`.
