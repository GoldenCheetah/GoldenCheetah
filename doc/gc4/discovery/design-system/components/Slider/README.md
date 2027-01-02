# Slider

Feels for the right value while the picture changes.

## When to use it

- Analytic tools, where you want to see what a change does.
- If the user knows the number, a number field is enough.

## How it behaves

- Always has its number beside it, which can be dragged or typed.
- The chart follows as you drag, and the change is one step of Undo when you let go.
- Ends are what is possible. What is likely is marked.

## Keyboard and screen reader

- **Keyboard:** Arrows move one step, Shift and arrows ten, Home and End go to the ends.
- **Screen reader:** Its name, value and unit.

## In Qt

`QSlider`, painted by the shared style. Tells its owner “changing” while it moves and “changed” when it stops.

## Takes the place of

20 sliders, some with a number beside them and some without.
