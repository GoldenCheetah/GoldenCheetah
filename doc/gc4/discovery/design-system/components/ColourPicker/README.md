# ColourPicker

Picks a colour, and says if it will be hard to see.

## When to use it

- Colours the user owns: zones, traces, intervals, what is compared.
- The app’s own colours are set by the theme, not one by one.

## How it behaves

- Twelve that work on light and dark, then any other by number, or taken from the screen.
- The chart changes as you pick.
- If it is hard to see on the page, it says so and offers the nearest that isn’t.
- “As the theme” is always one of the choices, and is what you start with.

## Keyboard and screen reader

- **Keyboard:** Arrows move between colours, Enter picks.
- **Screen reader:** The name of the colour, not its number.

## In Qt

One popup used by every colour button. The contrast check is a few lines of arithmetic.

## Takes the place of

Three: our own dialog, a colour button that opens Qt’s, and Qt’s dialog direct.
