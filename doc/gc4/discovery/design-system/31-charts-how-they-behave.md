# Charts: how one behaves

> **DRAFT.** Nothing here is final.

Try it. Point, click, drag, and press the legend. Everything here but the legend is built, on the charting branch.

- **Point** and the numbers follow your hand. The gauges stand still, and a small tick shows where you are.
- **Click a moment to pin it,** and every number becomes the difference from there.
- **Drag to pick a part,** and see its averages. Keeping it as an interval is a choice you are offered.
- **Zoom** to the part you picked, and a strip under the plot shows where you are in the whole.
- **Rest on a name** and the others go grey. Click it to keep it in front. The eye hides it.
- **Together, Lanes or Rows:** all on one plot, one above the other, or each with room of its own.
- What you pick on one chart shows on the others.

**GC today.** A legend in a box, a tip that floats over the data, and an interval added every time you drag.

## The legend is a row of gauges

A number for each curve, over a gauge in its colour. The gauges stand still.

- **The gauge is the key.** It is as full as the average of the whole ride is high on its own axis, or the latest value along dates. Pointing, picking and zooming don’t change it.
- **A tick shows where you are.** It is the only part that moves, and at rest there is none.
- **Numbers change at most 12 times a second,** and are right when you stop. Nothing goes grey until you rest on a name.
- **It takes no width** and never covers data.
- **It works for anything:** thin for a line, dashed for a dashed one, thick for bars and areas, a dot for dots. In a donut, it is the share.
- **Never a name on a curve.** It was tried, and it looked strange and took up to three tenths of the width.
- **Gauges that follow your hand** were tried too, and were too noisy.

In full under `Legend`.

## A new engine

QtCharts has gone, and qwt goes when the last charts have moved.

| One redraw, typical ride, ms | Large chart | Small tile |
| --- | --- | --- |
| qwt | 26.5 | 12.1 |
| QtCharts | 34.3 | 23.7 |
| **The engine, every point** | **0.9** | **0.9** |

| An Overview of four, ms | Before | After |
| --- | --- | --- |
| Select a 2 h ride | 259 | 17 |
| Select a 5 h ride | 988 | 21 |
| Move the mouse | 25 | 2.3 |

Typical is 2 hours, 7 series, noisy data, 50,400 points. A frame is 16.7 ms. Apple M4. The first table is a test program, and the second is GC when the engine went in.

- **Every point is drawn,** faster than qwt drew a few.
- **Built-in charts are User Charts now.** Open one, see its formula, and change it. Authors declare options and get controls.
- **Any User Chart can compare,** with no extra work by whoever wrote it.

## Four states

Colour does one job at a time. The rule is the same for every kind of chart.

> **Try it:** `FourStates`, among the components. Down the side, four kinds of chart. Across, what colour means.

| State | What colour means | What else changes |
| --- | --- | --- |
| At rest | Which measure it is | All curves have equal weight. A setting such as CP is dashed, so it never looks measured |
| Picked | The same, for what is picked | The rest goes grey. Each interval gains its average, and the legend has the average of them all |
| Compared | Whose it is, and nothing else | Donuts sit side by side, and keep the colours of their slices |
| By zone | How hard, in your zone colours, at three quarters of their strength | The line over them goes neutral |

## Pick, and the chart answers

> **Try it:** `PickIntervals`, among the components. Press an interval above the plot, or change what the colour stands for. The sentence is worked out from what is picked.

- **Averages where you look:** on the interval itself, with the combined one in the legend.
- **The sentence says what was found.** A rule writes it from numbers that the chart shows. With nothing to say, it isn’t there.
- **The title stays yours.** The sentence never takes its place.
