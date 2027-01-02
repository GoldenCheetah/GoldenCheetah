# TextField

Types words.

## When to use it

- Names, notes, addresses. One line, or as many as it needs.
- A name on the page is changed where it stands: click it, or press F2.

## How it behaves

- The label is above and stays there. Pale words inside are an example, never the label.
- Kept when you leave it. Esc puts back what was there.
- If something is wrong, it says what to do, under the field, once you have left it. What you typed stays.

## Keyboard and screen reader

- **Keyboard:** Enter keeps it and moves on. In several lines, Ctrl+Enter.
- **Screen reader:** Its label, what it holds, and what is wrong.

## In Qt

`QLineEdit` and `QTextEdit` with the shared style. The label and the message are part of the control.

## Takes the place of

117 text boxes, and three ways to show an error.
