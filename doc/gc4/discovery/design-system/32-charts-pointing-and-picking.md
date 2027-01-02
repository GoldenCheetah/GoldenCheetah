# Charts: pointing, picking and keeping

> **DRAFT.** Nothing here is final.

Point to ask, click to keep, drag to pick a part, Esc to let go. It is the same on every chart.

| You | On a ride | On a trend | On a scatter | On a donut |
| --- | --- | --- | --- | --- |
| **Point at a name** in the legend | The others go grey, and the axis becomes its own | The same | The same, for a group and its line | The slice |
| **Click a name** | It stays in front | The same | The same | Adds the slice to a total |
| **Point at the plot** | A line, a dot on each curve, and the values in the legend | The week, compared with now | The nearest ride, and how far it is from its line | The slice |
| **Click the plot** | **Pins** the moment. Every value becomes the difference from it | **Opens** the week: its rides are listed | **Opens** the ride | Adds the slice to a total |
| **Drag** | Picks a stretch | Picks dates, and says the change between them | Picks a box | Sweeps round the ring |
| **Double click** what you picked | Zooms to it | The same | The same |  |
| **Point at an axis** | Time at each value grows out of it, and the parts above your pointer light up | The same | Rides pile up along it |  |
| **Click or drag along an axis** | Keeps a level or a range. It settles on a zone edge when close | The same | The same |  |
| **Esc** | Lets go of the last thing, then zooms out | The same | The same | The same |

**One rule for a click:** if it is a ride, it opens. If it is only a moment, it pins.

## On a trend

> **Try it:** `PointAtATrend`, among the components. Point at a week, click it for its rides, or drag across a few.

## On a scatter and a donut

> **Try it:** `PickFromDots`, among the components. Pull a box round some dots, click a slice, or hide a group with its eye.

## What you can do with a stretch

Dragging only picks. It never adds an interval, and never marks the ride as changed.

> **Try it:** `KeepAStretch`, among the components. Drag along the ride. Then keep it, or zoom in and pull the strip.

- **The bar** sits above the plot and never on the data. It offers *Keep as interval* and *Zoom in*.
- **Click an interval’s name** to pick it, rename it or remove it.
- **The strip** is there only while you are zoomed in. Drag it to move along, drag an end to see more or less, or click elsewhere to jump. It takes the place of the full plot and slider.

| Key | What it does |
| --- | --- |
| Left, right | Move along |
| Shift with left, right | Pick a stretch |
| Up, down | Change the curve in front |
| Enter | Pin, or zoom to what is picked |
| H | Hide the curve in front. Shift and H bring all back |
| Esc | Let go, then zoom out |

The sentence above the chart is also what a screen reader says.

## What you can keep, and what is linked

Point at one chart and the others follow: every chart of the ride, its tiles and the map.

> **Try it:** `KeepAndLink`, among the components. Point at any of the three. Click the ride, drag it, or click its axis, then keep what you found. Press **W** for W/kg.

|  | How you make one | On the bar | Kept as |
| --- | --- | --- | --- |
| **A moment** | Click the plot | *Keep with a note*, *Exhausted here* | A note, or an exhaustion point |
| **A stretch** | Drag | *Keep as interval*, *Zoom in* | An interval |
| **A level** | Click an axis | *Keep this level* | A reference line, with a name |

- **It goes when you let go,** unless you keep it with the ride.
- **Kept things look the same everywhere:** a flag for a moment, a bar above the plot for an interval, a dotted line for a level. Click one to hold it again, rename it or remove it.
- **An exhaustion point answers back.** “W′bal says you had 1.3 kJ left. It would agree if W′ came back at 96% speed.” *Use that speed* draws it again, for this ride only.
- **So does a level:** the time at or above it.
- **It works from the map or a scatter too.** A chart with no such axis shows what it can: a moment is one dot.
- **The unit is a button.** Press W on the axis for W/kg. Axis, legend, sentence and levels all change. Levels are saved in W.
- **Copy as picture, and Copy the values,** are in the chart’s menu. The picture has the sentence, the ride and its date with it.

**Built:** pointing, pins, the bar, the strip, time at each value, keeping an interval, and stretches linked between charts. **Settled while building:** no bar on a scatter, and a click on an axis doesn’t keep a level yet. **Not built:** notes, levels and exhaustion points kept this way, the map, and W/kg.
