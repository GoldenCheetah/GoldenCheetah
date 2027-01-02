# TrainingList

Your training, and the one place to say which part of it you are looking at.

## When to use it

- Beside Plan, Activities and Trends. It is the same list in each.
- Never for things to pick from, such as charts or workouts. Those are in the Library.

## How it behaves

- Three ways to look: the latest first, by season and phase, or by dates.
- 36 px a row, 28 if the user asks for a closer list.
- Weeks and phases open in place.
- With Compare on, rows get a tick and up to five can be picked.
- Intervals sit under it when an activity is picked.

## Keyboard and screen reader

- **Keyboard:** Arrows move and pick, Left and Right close and open, typing jumps. F3 hides the list.
- **Screen reader:** A tree: “3 × 12 threshold, bike, Wednesday 30, planned”.

## In Qt

One `QTreeView` with one delegate and one model.

## Takes the place of

Seven sections in the two sidebars, the activity list in two sizes, and the mini calendar.
