# Progress

Says work is going on, and how much is left.

## When to use it

- A thin line at the top of the page for the app’s own work, such as metrics.
- A bar with words and Stop for something the user started.

## How it behaves

- Nothing is shown for less than half a second.
- Never blocks the app. You can go somewhere else and it carries on.
- Says what it is doing and how many are left. A time only once it can be guessed.
- Stop keeps what is done so far, and says so.
- If it can’t tell how far, the line moves from side to side.

## Keyboard and screen reader

- **Keyboard:** Stop is a button.
- **Screen reader:** Said when it starts, at each quarter, and when it ends.

## In Qt

Two painted widgets, fed by one list of running jobs.

## Takes the place of

Five: a bar, a progress window, the thin line under chart tabs, the wait cursor, and words on the startup screen.
