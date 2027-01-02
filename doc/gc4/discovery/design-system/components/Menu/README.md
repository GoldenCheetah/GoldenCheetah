# Menu

What you can do with one thing, or a short list to pick one from.

## When to use it

- The same menu whether you right-click, press ⋯ or use the keyboard.
- Up to about nine lines. More than that is a picker, which has a search box.

## How it behaves

- Opens beside what was pressed and never covers it.
- Named after the thing it acts on.
- Order: what you do most, then what changes it, then what destroys it, after a line.
- A line that can’t be used is left out. If people will look for it, it stays and says why.
- No menus inside menus. Pick a line and it asks in place.
- Delete happens at once, with Undo.

## Keyboard and screen reader

- **Keyboard:** Up and down move, Enter picks, Esc closes and goes back to where you were. Typing jumps to a line. Shift+F10 opens it.
- **Screen reader:** A menu, with its name and how many lines it has.

## In Qt

A `QMenu` painted by the shared style. The menu bar stays the system’s.

## Takes the place of

33 menus in 13 files, with capitals and three dots used differently in each.
