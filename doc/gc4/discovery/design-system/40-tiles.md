# Tiles on a dashboard

> **DRAFT.** Nothing here is final.

A small tile has one number, one mark and one comparison. Only a large one has a sentence.

> **Try it:** `TileControls`, among the components. Move over the four tiles at the foot.

- **At rest, no controls.** The corner has the caption, such as “6 weeks”.
- **Over the tile, dots** take the place of the caption. They open a menu: edit value, settings, fill the page, remove tile.
- **A pencil sits beside the value,** only where a value can be changed: metrics and details, in Activities.
- **Drawn at 26 px, with 40 to press.** Right-click opens the same menu, and Tab reaches both.
- **A chart’s own controls are words on its tile:** “By week”. They are controls when it fills the page.

## Three sizes

| Size | What it has | For example |
| --- | --- | --- |
| **Small** | A name, a number, one mark, one comparison | Fitness 71, a small line, “up 11 in six weeks” |
| **Medium** | A chart with no axis to read, and its low legend | Hours by zone, 10 weeks |
| **Large** | A chart, with its sentence, its legend and all that a chart can do | Heart rate v power, “6 bpm lower at 180 W than in summer” |

## Every kind of tile

GC has thirteen. Each is made from parts that are here already.

| Tile today | What it says | Made from | Drawn |
| --- | --- | --- | --- |
| Metric | A number, its recent run, and how it compares | `Stat` and a small line | Yes |
| KPI | How far along to a goal | `Progress` | Yes |
| Donut | Shares of a whole | `DonutChart` | Yes |
| Zones | How long in each | `BarChart`, or `DonutChart` | Yes |
| User Chart | Any chart | All of *Charts* | Yes |
| Metadata | Notes, or any detail of an activity | `PropertyList` | Notes only |
| Activities, Intervals | A dot for each, with its size as a third measure | `ScatterChart` | As a scatter |
| Bests | A ranked list | `Table` | No |
| Table | Rows and columns from a formula | `Table` | No |
| Route | Where it went | `RouteMap` | No |
| RPE | How hard it felt, beside what is usual. One press changes it | `EffortField` | No |
| PMC | Load, and what you are used to, on that day | `Stat` | No |

The five marked *No* still have to be drawn as tiles. The parts exist, and nobody has yet fitted them to a small space.

## Arranging them

- **They stay where you put them,** on a grid that may have gaps. Nothing closes up by itself.
- **Drag a tile by its name.** It lifts, and an outline shows where it will land. The others make way when you pause, and not while you move.
- **Its bottom edge, right edge and corner** set its size. The gap between two columns sets their widths.
- **Tiles that touch are a stack.** Make one taller and those resting on it go down, and come back up with it. One with a gap above it stays.
- **Esc puts a drag back.** *Undo* takes back the last move, and *Tidy tiles* closes the gaps when you ask.
- **Fill the page** by double clicking its name. Again, or Esc, puts it back.

## When there is more room, or less

- **Text keeps its size, and columns stretch** to fill the width. The page shrinks only when they would be too narrow to be useful.
- **Comparing people or rides,** tiles with one number grow to show everyone, and those below move down. Tables keep their size. Your layout isn’t changed by it.

## How they move

- **Numbers and charts change together** when you pick something else.
- **A tile glides to its place,** and fades in when it’s new.
- **It grows from where it is** to fill the page, and goes back there.

## What a page of them never does

- **No scores that add things up.** A page of answers isn’t a mark out of ten.
- **Fitness is a tile like any other.** It’s never green for going up.
- **One key for zones,** at the top of the page, if several tiles use them.
- **Every tile opens what it stands for:** the chart, the ride, or the list behind it.
