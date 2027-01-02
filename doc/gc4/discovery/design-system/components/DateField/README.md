# DateField

Picks a day, a run of days, or a time.

## When to use it

- Seasons, phases, events, downloads, birthdays.
- For “the last 28 days”, use the date list, which has that as a number.

## How it behaves

- One small calendar, everywhere: a dot for a day with training, and a flag for an event.
- Understands words: today, next tue, 17 jan, 3 weeks.
- The week starts where the user’s setting says.
- Written the same way in the whole app: Sunday 17 January, Sun 17 Jan, 17 Jan.

## Keyboard and screen reader

- **Keyboard:** Arrows move a day and a week, Page Up and Page Down a month. Enter picks.
- **Screen reader:** The full date as you move.

## In Qt

A small widget of ours. `QCalendarWidget` can’t show the dots. Dates are written with `QLocale` in one helper.

## Takes the place of

50 date fields with Qt’s calendar, a date range control, the mini calendar in the sidebar, the month picker in the day view, and 27 date formats.
