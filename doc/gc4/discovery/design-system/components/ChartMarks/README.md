# ChartMarks

What helps you read the data, and isn’t data itself.

## When to use it

- No more than three kinds on one chart. The rest come when you point.

## How it behaves

- **A reference line** is dashed and grey, with its name at one end: CP, a target, an average. It is a setting, so it never looks measured.
- **An event** is a flag in `event`. **A phase** is a thin bar over the plot in `phase`. **An illness or a rest** is a grey band.
- **A usual range** is a grey band behind the line. It is the middle half of what you did before, at the same power or on the same day of the week.
- **A best** is a filled dot with its date. After 90 days it is hollow.
- **An interval** is a bar over the plot, with its average. Press it to pick it.
- **A pin** is a line with a small triangle at the top.
- These carry their own names where they stand, because a line at 262 W says nothing without one. Series never do: their names are in the `Legend`.
- A name on the plot has an edge of the page’s colour, and steps aside for another. If there is no room it goes, and comes back when you point.

## Keyboard and screen reader

- **Keyboard:** Marks you can press come after the legend with Tab.
- **Screen reader:** After the sentence: “CP, 262 watts. Race, Sunday 7 March.”

## In Qt

`MarkerSpec`, with an event, a span and a pin added.

## Takes the place of

Event lines, phases and reference lines, each drawn its own way in AllPlot and LTM.
