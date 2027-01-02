> **DRAFT.** This is a proposal, and not a plan. Nothing here is final, and most of it isn’t built.

GC4 is for people who coach themselves. The screen is quiet, the athlete’s own numbers are the loudest thing on it, and the app says plainly what it thinks.

**This is where the look, the parts and the shared behaviour of GC4 are decided, charts included.**

|  | What it decides |
| --- | --- |
| **GC4 design** | What the app is, who it’s for, what it believes, what people do in it, and how each view and app looks and works |
| **GC4 design system** (this) | How everything looks, moves and answers: values, words, parts, charts, tiles, and the behaviour every view shares |
| **GC4 prototype** | Both of them, working. If it and a document disagree, the prototype is right, and the document is out of date |

## What is here

- **The sections** are the rules: behaviour, words, charts, tiles, apps that work something out, where each old dialog goes, and what to build first.
- **The components** are the parts, each with when to use it, how it behaves, its keys, and how to make it in Qt.
- **The groups that begin *Charts:*, and *Tiles*,** are whole working examples. Point, click and drag in them.

## What it stands on

- **The data comes first.** Controls are outlines and hairlines. The one solid thing on a page is what is picked, or what to do.
- **Change it where it stands.** Names, numbers and answers change in place. Anything bigger opens beside it, never over it.
- **You pick at the left, and the page follows.** Never the other way round: nothing in the page, and no tab, changes the list. See *Behaviour every view shares*.
- **At once, and undone.** There is no Save, OK or Apply. Every change is made as you make it, and Undo takes it back.
- **Nothing stops you, five times aside.** See `StopWindow`.
- **Charts say what happened. Home says what to do.** Keep the two voices apart.
- **Say how sure.** “Can’t tell yet” and “not known” are proper answers.
- **One of each.** If a part here does the job, use it. If none does, add one here first.

## Colour

- `page` is behind everything. `panel` holds the rail, the list and the side panel. `tile` groups things on the page, and `raised` floats over it.
- Words are `text`. Labels and help are `text-soft`. Axis numbers, dates and examples are `text-quiet`, and nothing goes quieter.
- **Picked is solid:** a `text` fill with `on-text` words. It is the same for a row, a tab in a segmented control, a chip and the rail. It isn’t a colour, so it works in any theme.
- `edge` outlines every control. `line` only separates, and is too faint to say “press me”.
- `done` is what was done. It fills shapes and bars, and is never used for words.
- `event` and `phase` are for those two things and nothing else.
- `good`, `warn` and `bad` say how something stands: a sensor, a file, a target. They always have a word or a shape with them. **Never colour a rise in Fitness, or any training number, as good.**
- Zone palettes, trace colours and what is compared belong to the user. `compare-…`, `trace-…` and `zone-…` are where they start.

### Themes

- Dark and Light here are GC’s own Modern themes with the gaps filled in. The page, panel and tile colours come from the theme.
- For any other theme, work out the strengths of text, edges and lines from its page and text colours. Then check that text is 4.5 to 1 against every ground, and `edge` 3 to 1.
- If a theme’s own colour fails that, move it toward the text until it passes. Don’t refuse the theme.

## Type

- One family, and it is the user’s choice. Inter is used in these pictures.
- Every size here is a share of the user’s size, where 15 is normal. Rows and controls grow with it.
- Weight does the work, not size: 400 for reading, 500 for controls, 600 for names and numbers.
- Figures are all as wide as each other, so columns line up and live numbers don’t jump.
- `display` is only for Home. `live` and `live-main` are only for Train.
- Nothing is smaller than `small`. No capitals for headings, and no wide letters.

## Space and shape

- Space goes in steps: `space-4`, `8`, `12`, `16`, `24`, `32`, `48`. Group with space first, then a hairline, and only then a box.
- Four corners: `radius-mark`, `radius-control`, `radius-card` and round. What sits inside something rounded uses `radius-inner`.
- One control height, `height-control`. The others each have one place, given in their notes.
- Only things that float have a shadow: menus, tooltips, the line with Undo, and what you are dragging.

## States

| State | How it looks |
| --- | --- |
| Rest | An outline, or nothing until you point |
| Pointed at | `hover` behind it, or a stronger underline |
| Picked, or on | Solid `text` |
| Has the keyboard | A 2 px `text` outline, 2 px away. Never taken off |
| Wrong | A `bad` outline, and a sentence under it that says what to do |
| Can’t be used | Faded, with the reason beside it. Better still, not there |
| Not known | Says “not known” or “not said”. Never nought, never blank |

## Keyboard and screen reader

- Everything can be done without a mouse, from the first control built.
- Tab goes between things, and arrows go within one. The order follows the page.
- Every control has a name when it is made. A picture button takes it from its tooltip.
- **Ctrl+Z** undoes anywhere. **Ctrl+F** finds. **E** edits what is picked. **Esc** backs out one step. **F1** explains.
- On a Mac, Ctrl is Cmd.

## Movement

- 0.15 s to point, 0.2 to open a line, 0.3 for a panel or new data, 0.6 to zoom the calendar. See `Motion`.
- On by default. One setting turns it off, and so does the system’s own.

## Icons

- One set, drawn as lines, in the colour of the words beside them. See `Icons`.
- Only about a dozen actions may go without words.
- There is no new logo here. The cheetah stays as it is.

## How it is built

- Qt widgets. One shared style, a `QProxyStyle`, paints the ordinary ones. The rest are small widgets of our own.
- **One set of values**, filled from `GCColor` and the user’s settings, as `ChartEngine::Theme` is today. The engine takes its part from the same set.
- Three layers: *options* know nothing of widgets, *controls* know one option and its value, *panels* know which options go together.
- Every control tells its owner “changing” while it moves and “changed” when it stops. Undo has one step for each “changed”.
- No style sheet, colour, size or font in a screen. If one is needed, it is missing here.
- Menus of the menu bar, file choosers, printing and the window’s own frame stay the system’s.

---
