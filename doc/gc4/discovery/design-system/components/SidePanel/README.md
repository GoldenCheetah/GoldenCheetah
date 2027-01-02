# SidePanel

Changes one thing, beside the thing itself.

## When to use it

- Activities, events, phases, seasons, charts, tiles, intervals. Anything with more than two things to set.

## How it behaves

- 344 px, on the right. The page gets narrower and is never covered. The list folds away if there isn’t room.
- A change is made at once. Undo goes back one step, as far as when it was opened.
- Pressing another activity while it is open edits that one.
- About eight lines at most in view. The rest are under “More”.
- Where trying things out matters, as in moving a plan, the page shows a preview and the panel has Use this and Put it back.

## Keyboard and screen reader

- **Keyboard:** E opens it. Tab goes down the lines, Enter opens one. Esc closes a line, then the panel.
- **Screen reader:** A region with its name. Each line says its name and value.

## In Qt

One panel in the window, fed with a list of options. It slides in over 0.3 s.

## Takes the place of

About 30 of the 83 dialogs and wizards, and the three kinds of panel over a chart.
