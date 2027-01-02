# ChartSettings

Everything about a chart, in the side panel. Each line says what it is set to, so you can read a chart’s settings without opening any.

## When to use it

- From *Settings* in a chart’s menu. The chart moves over to make room, and is never covered.

## How it behaves

- It changes as you go. There is no Apply or OK, only Undo.
- Click a series on the chart or in the legend while the panel is open, and its settings open.
- **On the chart, or in here?** What you change while reading stays on the chart: at most three, such as *Group by*. What you set once is here. *Put on the chart* moves an option, and it keeps one value wherever you change it.
- Options on the chart are plain words until the pointer is there.
- An option that can’t apply stays, and says why: “Not for cadence”.
- One search finds metrics, bests, estimates and measures when you add a series.
- The formula is the last line, for those who want it.

## Keyboard and screen reader

- **Keyboard:** As `SidePanel`. Esc closes it.
- **Screen reader:** “Legend, shown, button.”

## In Qt

`UiOption` and `SidePanel`, filled from the chart’s declared parameters. M13 in the charting plan.

## Takes the place of

The settings tabs of LTM and the User Chart, and the dialog for each curve.
