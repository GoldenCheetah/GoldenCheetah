# Steps

A job done in order, on a page of its own.

## When to use it

- Only when each step depends on the last: bringing rides from a device, adding an account, splitting or joining activities, a first athlete.
- If the order doesn’t matter, it is a side panel.

## How it behaves

- Two to four steps, named at the top. You can go back to any that is done.
- It is a page, not a window. The rail still works, and the job waits.
- The last button says what will happen, with the number.
- Skip steps with only one answer.
- Ends where the result is: the rides you brought in, picked in the list.

## Keyboard and screen reader

- **Keyboard:** Enter goes on, Alt+Left goes back.
- **Screen reader:** “Step 2 of 3, which rides?” when it changes.

## In Qt

A `QStackedWidget` on a page. The logic of the `QWizardPage` classes can stay behind it.

## Takes the place of

11 wizards with 51 page classes.
