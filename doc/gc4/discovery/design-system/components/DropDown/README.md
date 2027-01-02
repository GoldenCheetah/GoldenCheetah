# DropDown

Picks one from six or more, in little room.

## When to use it

- Choices that people know by name: a model, a language, a device.
- More than about twelve: use the picker, which has a search box.

## How it behaves

- Shows what is picked, never “Select…”. If nothing is, it says “None” or “Not set”.
- Opens over itself so the picked line stays put.

## Keyboard and screen reader

- **Keyboard:** Space or Down opens it. Typing jumps. Enter picks, Esc leaves it as it was.
- **Screen reader:** Its label, what is picked, and “4 choices”.

## In Qt

`QComboBox` with the shared style and popup.

## Takes the place of

The longer ones of 123 drop-down lists.
