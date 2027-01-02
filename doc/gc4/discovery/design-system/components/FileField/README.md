# FileField

Says where files are, and lets you change it.

## When to use it

- Folders in Settings, backups, exports, and pictures.

## How it behaves

- Shows the last parts of the path, and the whole of it when you point.
- Change opens the system’s own chooser.
- Anywhere that takes a file also takes one dropped on it.
- If the place has gone, it says so where it is set, not in a message box.

## Keyboard and screen reader

- **Keyboard:** As a button. Ctrl+V pastes a path.
- **Screen reader:** Its label and the whole path.

## In Qt

`DirectoryPathWidget`, restyled, over `QFileDialog`.

## Takes the place of

DirectoryPathWidget, and text boxes with a Browse button. The 41 calls to the system’s chooser stay.
