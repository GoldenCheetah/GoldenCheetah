# ScreenImport

Bringing in activities, whether from files, a device or an account.

## When to use it

- Dropping files on the window, Add in the list, or a device. If everything is new and clear, this page is skipped: they come in, and a line says so with Undo.

## How it behaves

- Made of: page header, table, tick boxes, drop-downs, notice.
- Asks only about files that need an answer, and says why.
- A file you already have is left out unless you say otherwise.
- It can run while you do something else.
- When it is done, the new activities are picked in the list.

## Keyboard and screen reader

- **Keyboard:** As a table. Space takes a file in or out.
- **Screen reader:** A table, with what happens to each file.

## In Qt

The logic of `RideImportWizard`, behind a page.

## Takes the place of

Import Files, and its message boxes. The same page serves devices and accounts.
