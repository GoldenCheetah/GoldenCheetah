# SearchField

Narrows a list as you type.

## When to use it

- At the top of every long list, and in the Library and Settings.
- The filter button beside it holds chips for the common cases. A formula is there for the rest.

## How it behaves

- Filters as you type and shows how many are left.
- Esc clears it, and Esc again leaves it.
- A filter that is on stays in view as a chip, so nobody wonders where their rides went.

## Keyboard and screen reader

- **Keyboard:** Ctrl+F goes to it. Down goes into the list.
- **Screen reader:** After you stop typing, “12 found”.

## In Qt

`QLineEdit` with the shared style. The formula mode keeps `DataFilter` underneath.

## Takes the place of

SearchFilterBox with two modes, WorkoutFilterBox, and the search boxes in chart settings and tiles.
