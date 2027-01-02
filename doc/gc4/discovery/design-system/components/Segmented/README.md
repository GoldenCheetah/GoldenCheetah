# Segmented

Picks one of a few, with all of them in view.

## When to use it

- Two to five short choices: units, zoom, how a list is ordered.
- More than five, or long words: a drop-down.

## How it behaves

- Something is always picked.
- Takes effect at once.
- The picked one is solid. Colour is not needed to see it.

## Keyboard and screen reader

- **Keyboard:** One Tab stop. Left and right move and pick.
- **Screen reader:** A group with its name, then “Month, 2 of 4, picked”.

## In Qt

One widget that paints its segments, on a `QButtonGroup`.

## Takes the place of

Many short drop-down lists and pairs of radio buttons.
