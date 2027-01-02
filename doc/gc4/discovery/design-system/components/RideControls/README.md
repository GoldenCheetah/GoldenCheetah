# RideControls

What you press while you are riding.

## When to use it

- Train, once a ride has started.

## How it behaves

- 64 px tall with words, so a wet hand finds them.
- The same place on every riding screen.
- They fade while you ride and come back when the pointer moves or a key is pressed.
- Nothing that ends or loses a ride is one press.

## Keyboard and screen reader

- **Keyboard:** Space pauses, L marks a lap, + and − change how hard, Esc asks about ending. The buttons on a remote do the same.
- **Screen reader:** Buttons, by name.

## In Qt

`TrainBottom`, with the same signals and the shared buttons.

## Takes the place of

Eleven buttons and a slider in the control bar, two of them on the same media key.
