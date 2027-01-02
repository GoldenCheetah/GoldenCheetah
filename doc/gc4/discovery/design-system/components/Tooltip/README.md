# Tooltip

A few words about what you point at.

## When to use it

- The name of a picture button, what a term means, and text that was cut short.
- Never the only place something is said. Not everyone has a pointer.

## How it behaves

- After half a second. At once, if another was just showing.
- At most three lines, and nothing to press in it.
- On a chart, the `Legend` has the values, and there is no tooltip.

## Keyboard and screen reader

- **Keyboard:** Shows when the thing gets the keyboard. Esc hides it. F1 opens the help page for it.
- **Screen reader:** Read as a description, after the name.

## In Qt

`QToolTip`, painted by the shared style. What’s This? stays, on F1, opening the wiki.

## Takes the place of

Qt’s tooltips, and our own on charts.
