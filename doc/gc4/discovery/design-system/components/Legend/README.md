# Legend

What each curve, bar or dot is, and its value where you point. A number over a gauge in the curve’s colour, in one row above the plot. The gauge stands still.

## When to use it

- Every chart with two or more series. With one, the title says what it is, and there is no legend.
- **Never write a name on a curve, at its end or beside a lane.** It was tried in M9a. It looked strange, and took up to three tenths of the width.
- A donut has its legend on the right, a line for each slice. There the gauge is the share.

## How it behaves

- **Where:** one row, from the left edge of the plot, under the title. It takes no width from the plot and never covers data.
- **An entry** is a name, a number and a gauge. Name and number are in the ordinary text colours, as some curves are too pale to read.
- **The gauge is the key, and it stands still.** It has the colour of the curve, and is as full as its number at rest is high on its own axis: the average of a whole ride, or the latest along dates. Pointing, picking, pinning and zooming don’t change it. Two curves on one axis have gauges you can compare. In a stack it is the share of the whole.
- **A tick shows where you are.** It is at the value of the number above it, and it is the only part of a gauge that moves. At rest there is none.
- **Where an average means nothing,** as along durations, in a histogram or in a scatter, the gauge is full and has no tick. It is only a key.
- **It looks like the mark:** thin for a line, dashed for a dashed one, thick for bars and areas, with a dot at its end for dots.
- **At rest** a ride shows averages, and a chart of dates shows the latest. **Point,** and the numbers and ticks follow your hand. **Pick a part,** and they are the averages of that. **Pin,** and the number is how far from the pin you are, with a paler tick at the pin.
- **At the right end** is what the numbers are of: “At 0:52:30”, “Average of 1:45”, “From 0:43:45”.
- Each number keeps room for its longest, and entries are as wide as each other, so nothing moves sideways as you point.
- **Quiet by design:** numbers change at most 12 times a second as you move, and are always right when you stop. Nothing slides or fades.
- **Rest on an entry** for a quarter of a second and the others go grey, its curve comes to the front, and the axis on the left becomes its own. An eye appears beside the name.
- **Click the eye** to hide. A hidden one stays in its place, grey, with an empty gauge and a line through the eye, and a click anywhere on it brings it back. **Click the name or number** to keep it in front, and again to let go. It has a fill behind it for as long as it is kept.
- **Marks** such as tests, or efforts that weren’t used, have no value. They get a small key and a name after the gauges.
- **Comparing:** a gauge for each person, ride or season, in its colour, with the value of the series in front. With several series, a small key for each says which style of line it is. Click that to bring it to the front. Its eye hides it for all.
- **Lanes and rows** have one legend over them all, which stays when they scroll. A hidden lane gives its room to the others.
- **When there is less room,** in this order: narrower entries, down to 96 px. Then the low form, with a smaller number beside the name over a thinner gauge. Then two rows of that. Then as many as fit, the one in front first and hidden ones next, with “3 more”, which a click goes through. A plot under 240 px high and any tile start with the low form.
- **Shown or not** is a setting. Top, bottom, left and right from Python, R and saved charts all mean here.
- Reference lines, events and phases are not in the legend. They are named where they stand: see `ChartMarks`. The text of a trend line, and what a model worked out, are on a row of their own under the gauges: see `ModelLine`.

## Keyboard and screen reader

- **Keyboard:** As in M9a: up and down change the series in front, H hides it, and Shift and H bring all of them back.
- **Screen reader:** “0:52:30: Power 289 W, heart rate 158 bpm. Cadence is hidden.” The gauge says nothing of its own.

## In Qt

`ChartScene::layoutNames()` and `drawNames()`. `placeNames()` goes. A gauge is two rounded `Shape`s, and a tick.

## Takes the place of

The names at the ends of curves in M9a, the User Chart’s legend, and the boxed legends of qwt.
