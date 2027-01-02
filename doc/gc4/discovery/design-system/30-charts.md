# Charts

> **DRAFT.** Nothing here is final.

What is inside a chart follows the same values as the rest of the app. The parts are in the *Charts* group. `RideChart` works, so try it: point, click, drag, and press the legend.

## A chart, from the top

1. **Its name**, 17 px and 600.
2. **What it shows**, in one sentence of 13 px. At rest it says what the ride was. When something is picked, it says what was found. A rule writes it from the numbers, and it never says what to do.
3. **The legend**, when there is more than one series: a big number for each, over a gauge in its colour.
4. **What a model worked out**, if there is a model: its numbers on one line, and how well it fits. See `ModelLine`.
5. **What you can do with what you picked**, only once something is.
6. **The plot**, the full width.
7. **The whole ride in a strip**, only while zoomed in.

Up to three controls sit at the right of the name, and are plain words until the pointer is there.

## Colour does one job at a time

| When | Colour means | The rest |
| --- | --- | --- |
| At rest | What it is: power, heart rate | – |
| Pointing at an entry in the legend | The same | Grey |
| Something is picked | The same, inside what was picked | Grey |
| Comparing | Whose it is, or which | The line’s style says what it is |
| Coloured by zone | How hard | A line over it goes neutral |

- Grey is `unlit` for curves that have stepped back.
- Trace colours and zone palettes belong to the user. `trace-…` and `zone-…` are where they start.
- Never write words in a trace colour. Put the colour in the gauge, under the words.

## Weights and sizes

Text follows the user’s font and its size, so these are multiples of the label size. It is 13 px to start with, and nothing is smaller.

| Part | Size | Strength |
| --- | --- | --- |
| Name of the chart | 1.3, semibold | `text` |
| The sentence, the numbers on axes | 1 | `text-soft`, `text-quiet` |
| Legend: name, number | 1, and 1.85 semibold | `text-soft`, `text` |
| Values written on the plot | 1 to 1.1, semibold, edged in `page` | `text` |
| The number on a tile | 2.3, semibold | `text` |

| Line | Width, against the user’s setting |
| --- | --- |
| A series at rest | 1 |
| Picked, or in front | 1.3 |
| Stepped back | 0.7 |
| Reference | 0.9, dashed, `text-quiet` |
| Planned | 1, dashed, in its own colour |
| Gridline, pointer | 1 px |

An area is at half strength, and a band at a fifth. Bars have corners of 2 px, and 1 to 3 px between them. There are 10 px between lanes.

## How it moves

| What you do | What you see | Takes |
| --- | --- | --- |
| Point, pick, or hide a series | It fades to grey, or away | 0.15 s |
| Pin | The pin drops | 0.2 s |
| Zoom, new dates, a new value | The axis slides with its data. Bars and slices grow or shrink from where they were | 0.3 s |
| Point at an axis | Time at each value grows out of it | 0.3 s |
| The same data, arranged another way | Each piece travels: stacked to side by side, weeks to months | 0.6 s |
| A different ride | One fades into the other. It never morphs, as the shapes between were never ridden | 0.3 s |
| Drag anything | It follows your hand | None |

A change made halfway starts from what is on screen. With *Movement* off, nothing moves.

## Which chart

| To show | Use |
| --- | --- |
| How something changed over a ride or a season | `RideChart` |
| How much, each week or in each zone | `BarChart` |
| If one thing goes with another | `ScatterChart` |
| Shares of a whole, up to five | `DonutChart` |
| One number | `ChartTile`, or `Stat` on a page |
| An answer that was worked out | `QuestionFrame` |

## Strengths of the text colour

The named colours were worked out from these. Use the names.

| Used for | Strength |
| --- | --- |
| Text | 92% |
| Labels | 72% |
| Axis text | 58% |
| What has stepped back | 42% |
| Axis line | 26% |
| Altitude | 18% |
| Grid | 9% |
| Behind what is picked | 6% |

## Four things a chart never does

- **It never writes a name on a curve.** That was built, and looked strange. The legend does it.
- **It never lays a panel or a box over the data.** What a model worked out has a line of its own above the plot.
- **It never makes a target of Fitness or Form.** They are load, and not ability.
- **It never says what a ride did for your event.** Only a real performance does that, and only Home says so.

## Read next

| For | Read |
| --- | --- |
| How one behaves, and the four states of colour | *Charts: how one behaves* |
| Pointing, clicking, dragging, and what you can keep | *Charts: pointing, picking and keeping* |
| The three layouts | *Charts: together, in lanes, or in rows* |
| What moves, and for how long | *Charts: movement* |
| Zones, normal bands, scatters and donuts | *Charts: gridlines and marks* |
| The panel | *Charts: settings* |
| Nothing recorded, or not enough | *Charts: when there is little to show* |
| CP, W′, Banister and the like: where a model’s numbers go | *Charts: what a model worked out* |
| What the engine needs | *Charts: what they need underneath* |
| Charts on a dashboard | *Tiles on a dashboard*, *Settings of a tile* |

Each has a working example among the components, in the groups that begin *Charts:* and *Tiles*.
