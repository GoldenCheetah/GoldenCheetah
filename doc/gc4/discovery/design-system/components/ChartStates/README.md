# ChartStates

What a chart says when there is little to show. A blank chart looks broken.

## When to use it

- Every chart. The words for each come from the chart, and the look from here.

## How it behaves

- Say what happened under the title, and offer the one thing that would put it right.
- **Working** shows only after a second. The last answer stays, in grey.
- **Nothing matches:** the axes stay, so you know which chart it is.
- **Not recorded:** draw what there is. The missing series isn’t in the legend.
- **Not enough yet:** show what there is, and where the next one should be.
- **A gap** is a gap. It isn’t zero, and isn’t a straight line.
- **Looks wrong:** it is left out of the scale, so one bad second doesn’t flatten a ride. Nothing is changed until you say so.

## Keyboard and screen reader

- **Keyboard:** The button comes after the chart.
- **Screen reader:** The sentence under the title.

## In Qt

A state on `ChartSpec`. `Empty` does the same for lists and pages.

## Takes the place of

“No data available”, or an empty chart.
