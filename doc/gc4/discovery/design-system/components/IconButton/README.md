# IconButton

A button with a picture in place of words, for the few actions everyone knows.

## When to use it

- Back, forward, add, close, search, filter, more. Nothing else goes without words.
- If you need to explain the picture, use a button with words.

## How it behaves

- 36 px square, or 28 inside a row. Quiet until you point at it.
- Its name shows after half a second, and at once if another was just showing.
- On is shown as a solid fill.

## Keyboard and screen reader

- **Keyboard:** As a button.
- **Screen reader:** Its name, and “on” or “off” if it stays pressed.

## In Qt

A `QToolButton` with a drawn icon. The name is set once, and gives both the tooltip and `setAccessibleName`.

## Takes the place of

18 tool buttons, the icon rows on sidebars, and the custom buttons on tiles and the athlete page.
