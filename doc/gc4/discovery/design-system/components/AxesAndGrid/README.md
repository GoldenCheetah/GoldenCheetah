# AxesAndGrid

How a chart is measured.

## When to use it

- Every chart but a donut.

## How it behaves

- Lines across only, in `line`, and never up and down. At most five.
- Numbers are in `text-quiet`, on the left. The unit is written once, beside the highest.
- At rest the lines are at round numbers. Point at the axis and they move to where something changes for the athlete: zones, or where each month begins. Point away and they go back.
- Pointing at the axis also shows how long you spent at each value, as bars that grow out of it.
- One axis on the left. When series share a plot, it belongs to the one in front. A second axis on the right is a setting, off to start with.
- Bars begin at zero. Lines may not, and then the lowest number is shown.
- Times are 0:45 or 1:30, dates are 14 Nov, and neither is ever at an angle.

## Keyboard and screen reader

Nothing of its own.

## In Qt

`ChartScene`. Lines at values that a chart supplies are new.

## Takes the place of

Up to four axes on AllPlot and LTM, and gridlines from the first of them.
