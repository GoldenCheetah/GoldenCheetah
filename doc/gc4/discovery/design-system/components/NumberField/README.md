# NumberField

A number with its unit, that you type or drag.

## When to use it

- Every number in the app. In a sentence or on a chart it is underlined and dragged. In a form it is a box.

## How it behaves

- The unit is always there, in the user’s own units.
- Typing 1:30, 90 or 1h30 all mean the same time.
- Dragging sideways changes it by one step, and Shift by ten.
- An unlikely number is questioned, not refused. An impossible one is refused.
- No up and down arrows to click.

## Keyboard and screen reader

- **Keyboard:** Up and Down change it by a step, Page Up and Page Down by ten.
- **Screen reader:** Its name, number and unit.

## In Qt

One class over `QAbstractSpinBox`, with the buttons off and dragging added. Whole numbers, decimals, time, pace and percent are formats of it.

## Takes the place of

190 number boxes, each with its own steps, limits and unit.
