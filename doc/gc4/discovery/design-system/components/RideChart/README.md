# RideChart

Anything with time or distance along the bottom: a ride, a workout, a season. This one works: point, click, drag, and press the legend.

## When to use it

- Together to see how things move with each other, lanes when they get in the way, rows for a long ride. It is one setting on the chart.

## How it behaves

- **Point** and a line follows, with a dot on each series, the time under it, and the values in the legend.
- **Click** pins that moment. Then the legend shows how far everything is from it. Where you click on a ride or an interval, that opens instead.
- **Drag** picks a part. It keeps its colour, the rest turns grey, and the legend shows its averages. Nothing is added to the ride until you press *Keep as interval*.
- **Zoom in** from there, or double click. A strip of the whole ride shows where you are. Drag it to move along. It goes when you see everything again.
- **Esc** lets go of one thing at a time: the pin, what you picked, the series kept in front, then the zoom.
- Together, there is one axis on the left. It belongs to the first series in the legend, or the one you point at there, and shows its unit. Each lane has its own.
- Altitude is an area at the back, and never counts as the series in front.
- What you point at, pin or pick is shared with every chart on the page and the map.
- The bar for what you picked has its own row over the plot, and the strip its own under it. Each is there only when there is a use for it, once you let go of the mouse.

## Keyboard and screen reader

- **Keyboard:** Left and right move along, Shift with them picks a part, up and down change the series in front, Enter pins or zooms, K keeps an interval, H hides, A goes to the axis, Esc lets go.
- **Screen reader:** The sentence under the title, then each legend entry as you stop.

## In Qt

`ChartScene` and `ChartGroup`. Pins, picking, lanes and rows are built, in M9a. Only the legend changes.

## Takes the place of

AllPlot with its stacks and slider, and the User Chart’s line chart.
