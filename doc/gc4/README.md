<picture>
  <source media="(prefers-color-scheme: dark)" srcset="cover-dark.svg">
  <img src="cover-light.svg" alt="A season of weekly power curves, with today's in front and what might come next dotted" width="960">
</picture>

# GC4

> **DRAFT.** A proposal, and not a plan. Nothing here is final, and most of it isn't built. Say what you think is wrong: this is the best time.

GC4 is a new GoldenCheetah for people who coach themselves. This folder is where it is worked out.

**To look at it, get a copy of the repository and open [`discovery/index.html`](discovery/index.html) in a browser.** GitHub shows the code of a web page, and not the page. Nothing needs to be installed, and nothing is fetched from the web.

## What is here

Folders go by the stage of the work, so that it is plain which papers are live and which are history.

| Folder | What it is | State |
| --- | --- | --- |
| [`discovery/`](discovery/) | What it is for, what it believes, what people do in it, how it looks and behaves, and a prototype to click | Draft, and being reviewed |

More folders come when there is something to put in them, and not before:

| Later | For |
| --- | --- |
| `decisions/` | One short page for each thing that is settled: what, why, and what was turned down |
| `research/` | Studies checked by the team, and ideas tried on real training |
| `specs/` | What a step of the work has to do, written just before it is built |
| `design-system/` | Moves up out of `discovery/` once it is agreed. From then on it is kept up to date with the app |

## Rules

- **Discovery is a record.** Once it is agreed it is left alone. What changes after that is written in `decisions/`, and discovery isn't rewritten to match.
- **One place for each thing.** Link to it, and don't say it again.
- **Nobody's own training.** No names, files or numbers of real athletes, unless they said so. Those in the pictures are made up.
- **Say how you know.** Read in the code, measured, published, or a guess.
- Documents written for agents are in [`doc/agents/`](../agents/), as for the rest of the project.
