# ModelLine

What a model worked out, on a line of its own between the legend and the plot. It takes the place of anything that lay over a chart.

## When to use it

- Any chart with a model on it: CP, W′ and P-max, Banister, a trend line, a fit of heart rate to power.
- For a number at the pointer, use the `Legend`. It changes as you move, and these don’t.
- In the Critical Power and Aerolab apps, an `AnswerLine` takes this line’s place once the engine can draw one. Until then they use this.

## How it behaves

- **Nothing lies over the data.** Not a panel, not a box, and not text in a corner of the plot.
- **In this order:** the key and name of the model, its numbers, and at the right how well it fits and what from.
- **A number** is a name, a value and how sure it is. The name and the doubt are `text-soft`, and the value is `text`, 1.15 of the label size and 600. At most four. The rest are in the panel.
- **“Set”** in place of the doubt means that you chose the number, or that it’s a usual one. It wasn’t worked out.
- **Say it in words if there are some.** “Gains fade over 50 days”, and not t1. The symbol is in the tip, for those who know it.
- **If a number has a place on the plot, mark it there,** by name only: CP is a dashed line, P-max a ring at the start, and a peak is a mark on its day. The value is said once, on the line.
- **Rest on a number,** and its mark comes forward. W′ has no place of its own, so the part of the curve above CP is shaded. Rest on the fit, and you see the efforts it came from. Click to keep it there.
- **Well, fairly well, not well,** in a word, by the limits in *Apps that work something out*. Never a bare R² or CV. Those are in the tip.
- **Two or more to compare** make a table, a line for each with its colour, so that the numbers stand under each other. Three lines at most, and then “2 more”.
- **When nothing fits,** the line says why, and what would help. It is never left out, and never shows a number it doesn’t believe.
- **It keeps its height** while it works, so the plot doesn’t jump. New numbers fade in, in 0.15 s.
- **With less room:** first the doubt goes, then what it was fitted from, then the numbers from the right. On a tile, the first two.

## Keyboard and screen reader

- **Keyboard:** Tab to the line, then left and right. Enter keeps one.
- **Screen reader:** “3 parameter model. CP 262 watts, give or take 8. W prime 18.4 kilojoules, give or take 2.1. P-max 980 watts. Fits well, from four bests.”

## In Qt

`ChartScene` has rows under the legend already, for the text of a trend line and of `annotate(label, …)`. This is one of those rows, laid out as entries and not as one string. What to change, step by step, is in *Charts: what a model worked out*.

## Takes the place of

The *Model* panel that slides over Critical Power, the *Banister Model* panel, and the text that `annotate(topright, …)` writes over the plot in the charts of durations.
