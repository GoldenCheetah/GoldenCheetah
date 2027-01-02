# CalendarItem

One activity on a day.

## When to use it

- The calendar, at every zoom. The shape gets longer or shorter with the time.

## How it behaves

- Sport, time, shape, name, in that order. As room runs out the name goes first, then the shape.
- What is written in bold and under it is the user’s choice.
- Pressing picks it across the app. E edits it. Dragging moves it, and Ctrl while dragging copies it.
- Any type of activity fits: without a picture of its own, it shows its first two letters.

## Keyboard and screen reader

- **Keyboard:** Arrows move between days, M picks it up, arrows carry it, Enter puts it down.
- **Screen reader:** “3 × 12 threshold, bike, 1 hour 26, planned, Wednesday 30”.

## In Qt

Painted by the calendar’s own surface, not a widget for each.

## Takes the place of

GcCalendarModel’s cells, drawn differently in day, week, month and the mini calendar.
