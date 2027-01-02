# Motion

Shows where something went, and never makes you wait for it.

## When to use it

- When something moves, opens or changes to new data.

## How it behaves

- Four lengths, all easing out: fast at first, then settling.
- What stays the same moves to its new place. What is new fades in.
- You can press the next thing before it has finished.
- Nothing moves by itself, apart from progress and the sign for looking.
- One setting, Motion, on by default. The system’s own “reduce motion” turns it off.

## Keyboard and screen reader

Nothing of its own.

## In Qt

`QVariantAnimation` through one helper that knows the setting. The chart engine keeps its own clock.

## Takes the place of

One setting that covers charts and tiles only, and other movement that ignores it.
