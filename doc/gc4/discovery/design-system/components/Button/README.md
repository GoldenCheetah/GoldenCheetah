# Button

Does something, now. The words say what.

## When to use it

- Any command. Pick the kind by what it means: main for the one thing this place is for, outlined for the rest, plain for Back and Skip, harm for what can’t be undone.
- One main button in a place, and often none. Changes are kept as you make them, so there is no Save, OK or Apply.

## How it behaves

- 36 px tall. 44 where a page asks one thing, as on Home. 64 in Train, once the ride has started.
- Words are a verb, or the verb and what it acts on: “Import”, “Delete athlete”. Never OK, Yes or No.
- A button that opens something keeps its words. No three dots at the end.
- While it works, the words say how far it has got, and it can’t be pressed twice.
- If it can’t be used, say why next to it. Don’t leave a grey button to be worked out.

## Keyboard and screen reader

- **Keyboard:** Tab reaches it. Space or Enter presses it. In a window that stops the user, Enter presses the main button, unless that button destroys something.
- **Screen reader:** Its words. An icon is not read out.

## In Qt

A `QPushButton` painted by the shared style. The kind is a property, not a style sheet.

## Takes the place of

269 push buttons, most with the system’s look, and rows of buttons made by hand: 30 Cancel, 18 Close, 14 OK.
