# Picker

Finds one thing among hundreds by typing part of its name.

## When to use it

- Metrics, sports, fields, charts, athletes, files, icons. One picker for all of them.
- To choose several, the picked ones are a list you can reorder, and Add opens the picker.

## How it behaves

- Opens where it is needed, beside the field.
- Before you type, it shows what you used lately, then groups.
- Matches any part of the name and the plain description, so “effort” finds RPE.
- Each line says what it is in a few words, and its unit.
- Nothing found: says so, and offers to make one if that is possible.

## Keyboard and screen reader

- **Keyboard:** Type at once. Up and down move, Enter picks, Esc closes.
- **Screen reader:** A search box, then “4 found”, then each line as you move.

## In Qt

A `QLineEdit` over a list view with a filter model. The charting plan’s DataPicker is the start of it, and moves out of src/Charts.

## Takes the place of

Five metric pickers: type a name, two lists, search, drag a column, and a plain list. And the icon picker.
