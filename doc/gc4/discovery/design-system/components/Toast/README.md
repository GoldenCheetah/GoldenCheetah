# Toast

Says what was just done, and lets you take it back.

## When to use it

- After a change you can’t see, or that you might regret. A delete always gets one.

## How it behaves

- At the foot of the page, for 4 seconds, or 9 if it has Undo. It waits while you point at it.
- One at a time. A new one takes the place of the last.
- Past tense, naming the thing: “3 activities deleted”.
- Undo in the menu, and Ctrl+Z, work long after it has gone.

## Keyboard and screen reader

- **Keyboard:** Ctrl+Z undoes.
- **Screen reader:** Read out, without moving the keyboard.

## In Qt

One widget owned by the window, over a `QUndoStack`.

## Takes the place of

Nothing, or a message box. And the “are you sure” before a delete.
