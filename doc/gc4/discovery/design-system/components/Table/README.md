# Table

Rows and columns that you can sort, choose and act on.

## When to use it

- When people compare numbers down a column. If they read across one thing at a time, a list is better.

## How it behaves

- 40 px a row. 32 in the data editor, where there are thousands.
- Numbers line up on the right, in one unit, which is in the heading or beside each.
- Press a heading to sort. The arrow shows which way.
- Right-click a heading, or ⋯, to choose columns. The picker finds them.
- Hairlines, no stripes, no grid.
- Picked rows are solid. An action on several says how many.
- A cell that can be changed shows an underline when you point at it, and opens in place.

## Keyboard and screen reader

- **Keyboard:** Arrows move, Space picks, Shift extends. Enter edits a cell. Ctrl+C copies with headings.
- **Screen reader:** A table, with each cell’s heading.

## In Qt

One `QTableView` subclass with one delegate for each kind of value.

## Takes the place of

Six kinds of data table, about 50 lists in settings and wizards, and 31 classes that draw or edit cells.
