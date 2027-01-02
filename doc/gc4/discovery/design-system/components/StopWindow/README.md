# StopWindow

Stops everything for a question that can’t wait.

## When to use it

- Five times only: closing with changes that aren’t saved, saving to a file that can’t hold them, upgrading an athlete’s files, deleting an athlete, and moving the athlete library.
- Anything that can be undone uses Undo. Anything that went wrong is said where it went wrong.

## How it behaves

- The question is the title. The words say what will happen, with numbers.
- Buttons say what they do. The safe one has the keyboard.
- Never “Are you sure?”, never Yes and No, and never two in a row.
- If it is waiting for something, it goes on by itself when that is done, and offers “Close anyway”.

## Keyboard and screen reader

- **Keyboard:** Tab stays inside. Esc is Cancel.
- **Screen reader:** Read out as soon as it opens.

## In Qt

One `QDialog` subclass. File choosers, printing and signing in to a website stay as the system has them.

## Takes the place of

About 240 message boxes, in 152 one-line calls and about 90 built by hand.
