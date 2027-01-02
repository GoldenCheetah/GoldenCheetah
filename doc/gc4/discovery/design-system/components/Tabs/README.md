# Tabs

Changes which part of a page you see.

## When to use it

- Charts and apps in a perspective, and the parts of Plan.
- Not in panels or settings, where a long page with headings and a search box is easier.
- Never tabs inside tabs.
- Never for something that changes the list at the left. That’s a choice in the list: see the kinds in the Library, and the pages in Settings.

## How it behaves

- Two to about seven. If there is no room, the rest go in a menu at the end.
- Which one is picked is kept when you choose another activity.
- Chart tabs can be dragged into another order. A right-click has Settings, Rename and Take off.

## Keyboard and screen reader

- **Keyboard:** Ctrl+Tab and Ctrl+Shift+Tab. Left and right when one has the keyboard.
- **Screen reader:** “Overview, tab, 1 of 4, picked”.

## In Qt

`ChartBar`, repainted. A `QTabBar` elsewhere, with the shared style.

## Takes the place of

23 sets of tabs in 17 files, some three deep, and ChartBar.
