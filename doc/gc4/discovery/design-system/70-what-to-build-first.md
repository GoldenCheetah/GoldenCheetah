# What to build first

> **DRAFT.** Nothing here is final.

The charting plan builds Critical Power and Aerolab in **M10a**, after M9a is signed off. They are the first to need controls on the screen, so these come first.

## Before M10: the legend

`Legend`, on every chart that is converted. It is **M9b** in the charting plan. The engine already has a row of names over bars and histograms to start from.

The rest of the *Charts* group comes with the charting plan: `ChartMarks`, `HowSure`, `ChartStates`, `AxesAndGrid`, `ChartTile` and `ChartSettings` in M13, and `QuestionFrame` later.

## With the legend, or right after it: what a model worked out

`ModelLine`, for every chart with a model on it. Critical Power and Banister had panels over the plot, and Banister’s has gone already, so its numbers are nowhere. The steps are in *Charts: what a model worked out*.

## For Critical Power and Aerolab

| Build | Used for |
| --- | --- |
| The one set of values, and the shared style | Everything after it |
| `NumberField` | CP, W′, CdA, Crr, wind |
| `Slider` | CdA and Crr, while the plot follows |
| `DropDown` and `Segmented` | The model, units, how to show it |
| `Switch` | Showing Power Profile, exhaustion points and the like |
| `Button`, `IconButton`, `Menu` | Save to my zones, ⋯ |
| `Picker` | Moving DataPicker out of `src/Charts` and into `src/Gui` |
| `Toast`, with Undo | Saving a result |

Later, `AnswerLine` needs the engine to draw words with a real control over them. That is the part to try first.

## After that

1. **The panel:** `SidePanel`, `RowActions`, `TextField`, `DateField`, `ColourPicker`, `FileField`. Chart settings (M13) and Settings can both be built from these.
2. **The frame:** `Rail`, `TrainingList`, `PageHeader`, `Tabs`, `Divider`, `SearchField`, `Chip`. With it, the toolbar and the old sidebars go.
3. **Messages:** `Notice`, `Empty`, `Progress`, `StopWindow`. Then the message boxes can go, file by file.
4. **Plan and Home:** `CalendarItem`, `PhaseAndEvent`, `EffortShape`, `EffortField`, `Question`, `Status`, `Stat`.
5. **The pages:** `Table`, `Steps`, `PreviewBar`, `FormulaEditor`, `PropertyList` and the six assembled screens.
6. **Train:** `RideControls`, `LiveNumber`, `SensorRow`, `RouteMap`, once M11 has moved its plots.

## How to know a control is done

- It takes an option and a value, and knows nothing about charts, rides or athletes.
- It says “changing” and “changed”, and Undo has one step for each “changed”.
- Every state here is there: rest, pointed at, on, keyboard, wrong, can’t be used.
- It works with no mouse, and has a name for a screen reader.
- It is right in Dark, in Light and in one theme a user made, at normal size and at one and a half times.
- With Motion off, nothing moves.
- No colour, size or font is written in the file. Swapping it for another control of the same kind changes no file in `src/Charts`.

## Still to be tried in Qt

These are a judgement from reading the code, and nothing has been built.

- **Real controls over a chart.** `ChartPage` draws its own tiles and holds no widgets.
- **One style on all three systems.** Windows 11 falls back to an old style today because of a Qt bug.
- **One list for everything.** The training list has to stay quick with ten thousand activities.
- **Undo for everything.** Today it covers the data in an activity. Seasons, events and settings would need it too.
