# ScreenDataEditor

The recording itself, second by second, and what looks wrong with it.

## When to use it

- From ⋯ on an activity. For most people the notice at the top is all they need.

## How it behaves

- Made of: page header, notice, chart, table.
- What looks wrong comes first, with a fix you can take back.
- The chart and the table go together: press one and the other follows.
- Find is Ctrl+F, in the table, not a window. Paste asks which columns to use, in the side panel.
- Extra data, such as laps from a pool, are tabs of the same table.
- What came from the device is always kept, and one press puts it back.

## Keyboard and screen reader

- **Keyboard:** As a table. F8 goes to the next thing that looks wrong.
- **Screen reader:** A table. Cells that look wrong say why.

## In Qt

`RideEditor`’s model and commands, with the shared table and the chart engine.

## Takes the place of

The ride editor and its toolbar, and six dialogs: Search, Anomalies, Paste Special, and three for XData.
