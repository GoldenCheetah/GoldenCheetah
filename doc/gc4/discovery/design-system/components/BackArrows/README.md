# BackArrows

The way back. Two arrows that never move, and a line that names where you came from.

## When to use it

- The arrows: always, in every view but the ride.
- The line: when a button or the coach took you to another view. It sits at the top of the list.

## How it behaves

- They go through where you’ve been, as in a browser.
- You come back to the same tab, what you’d picked, and how far down you were.
- The line stays for as long as you stay, and not when you chose the view yourself.
- **Back is never Undo.** It changes what you look at, and not what you did.
- The trail above a ride goes up, and not back.

## Keyboard and screen reader

- **Keyboard:** Alt and the left or right arrow. The side buttons of a mouse do the same.
- **Screen reader:** “Back to The plan, button.”

## In Qt

One list of places kept by the main window: view, tab, what is picked, and the scroll of each part. Two `QAction`s with the `QKeySequence::Back` and `Forward` keys.

## Takes the place of

Nothing. Each view remembered its own.
