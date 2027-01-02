# Charts: movement

> **DRAFT.** Nothing here is final.

Movement shows what changed, and nothing else. Whatever is still there after a change travels to its new place, so your eye can follow it.

## Every change is a transition

> **Try it:** `ChartTransitions`, among the components. Press one to play it, in slow motion if you like. Or use the chart yourself.

## The same data, put another way

> **Try it:** `ChartMorphs`, among the components. Change *Stacked* to *Side by side*, *Weeks* to *Months*, or the donut to bars. *Morph rides* shows what must not be done.

| What happens | What you see | Takes |
| --- | --- | --- |
| You point, pick, hide or clear | Colour fades to grey and back | 0.15 s |
| You pin a moment | The pin drops, and its line runs down | 0.2 s |
| You drag | What you drag follows at once. Colour drains from outside it | None, and 0.15 s |
| You zoom, or the dates change | The axis slides with its data. A stretch widens to fill the plot, and narrows back | 0.3 s |
| A value changes | Bars and slices grow or shrink from where they were | 0.3 s |
| You point at an axis | Time at each value grows out of it | 0.3 s |
| The settings open | The panel slides in, and the chart narrows | 0.3 s |
| A tile fills the page | It grows from its place | 0.3 s |
| The same data, arranged another way | Each piece travels: weeks to months, stacked to side by side, donut to bars. Stacked bars spread out first, then drop to the line | 0.6 s |
| A different ride | One fades into the other. It never morphs, as the shapes between were never ridden | 0.3 s |
| You drag a slider | It follows your hand | None |

## Four rules

- **Your hand comes first.** What you drag or point at follows at once. Only what reacts to it animates.
- **It starts from now.** A change made halfway sets off from what is on screen. Nothing waits its turn.
- **Things keep their identity.** A curve slides, fades or widens. It is never swapped for another.
- **Quick, and never needed.** One setting turns it all off, and nothing else is then different. It is on to begin with.

The engine slides axes, fades, and morphs bars and slices. Rearranging is new. The rest of the app uses the same times: see `Motion`.
