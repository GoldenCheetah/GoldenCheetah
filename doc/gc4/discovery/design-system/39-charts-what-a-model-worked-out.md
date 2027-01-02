# Charts: what a model worked out

> **DRAFT.** Nothing here is final.

CP, W′, P-max, the two decays of Banister, the slope of a trend line. They are the model’s numbers and not the value where you point, so they don’t belong in the legend. They’re the answer, so they don’t belong in a panel on top of the plot.

**They go on a line of their own, between the legend and the plot.** The part is `ModelLine`, and it works, so try it: rest on a number, and the chart shows you where it is.

## What it takes the place of

| Today | What it shows | In GC4 |
| --- | --- | --- |
| The *Model* panel that slides over Critical Power | CP, W′, P-max, endurance index, and a rank for each | The first three on the line. The index and the ranks go beside the plot, under *Next to what you use* |
| The *Banister Model* panel, dropped in M8 | The peak, the error of the fit, and the two decays | All four on the line. The decays are changed in the chart’s settings |
| `annotate(topright, …)` in the charts of durations | CP or CV, W′ or D′, P-max or Vmax, and why there is no fit | The line |
| `annotate(label, …)` in anybody’s chart | Whatever its author wrote | The line, an entry for each, in the author’s words |
| The text of a trend line | The sum, and how well it fits | The line, one for each trend line |
| `annotate(topleft, …)` and the rest, in Pedal force v velocity | The share of the ride in each quarter of the plot | **They stay.** They say something about that corner, and not about a model |

## Each model

| Model | On the line | On the plot | At the right |
| --- | --- | --- | --- |
| 2 parameter | CP, W′ | CP as a dashed line | Fits well. From 4 bests |
| 3 parameter, Extended | CP, W′, P-max | CP, and a ring at P-max | The same |
| For runners and swimmers | CV as a pace, D′, Vmax | CV | The same |
| Banister | Peak and its day, gains fade over, tiredness over | The peak, and the tests | Within 4 W. From 8 tests |
| Trend line | A week, and the change over all of it | The line itself | How well it fits |
| Heart rate to power | Power at 150 bpm, and the delay | The line itself | How well it fits |

- Banister fits each season apart. The line has the latest one in the dates you picked, and says from when if there are others: “Since 14 February”.
- Its two decays say *set*, because they are the usual 50 and 11 days until you change them. They aren’t worked out.
- A number from bests and not from tests says so at the right: “From 4 bests, and no tests”.

## For the charting PR

These are the changes, in an order that leaves every chart working after each one. The names of functions and types are suggestions.

1. **A kind of marker for one number.** Name, value as text, how sure, and the id of the mark on the plot that goes with it, if it has one. `MarkerSpec::Note` stays, for whole strings.
2. **A way for a formula to say it:** `annotate(estimate, "CP", round(cp), "W", 8)`, where the last is how sure and can be left out. And one for the right-hand end: `annotate(fit, "Fits well", "4 bests")`. `annotate(label, …)` stays, and is one entry, as written.
3. **Lay it out in `ChartScene`**, where the legend already has rows under it for the text of trend lines and labels. This is such a row, of entries and not of one string. With two or more subjects the entries are in columns, a row for each.
4. **Change the programs we ship.** Power Duration, for Activities and for Trends, use `annotate(topright, …)`: each becomes an estimate. “No model fits these bests” becomes the line’s own text, with what would help.
5. **Add Banister’s numbers to its curve,** from `Banister::getPeakPerf()` and the fit. They have been nowhere since its panel went.
6. **Linking a number with its mark** uses what the legend has: rest to bring it forward, click to keep it. It can come after the rest.
7. **With M10a, `helper` goes** from `CriticalPowerWindow`, and the one for the *Motor Unit Model* with it. Critical Power has this line over its plot, and a column beside the plot with how well it fits, what it’s fitted to, and *Next to what you use*.
8. **The sentence comes later.** The design for Critical Power has a sentence with the numbers in it, which you drag. It needs the engine to draw words with a real control over them, which is the part to try first. Until then the line does the job, and when the sentence comes it takes the line’s place.

## How to know it’s right

- Nothing but data, marks and their names is inside the plot.
- The plot has the same height before and after a fit, and when there isn’t one.
- Saved charts that use `annotate(label, …)` or a corner look no worse than they did.
- It reads properly in the largest font, in German, and in a tile.
- Comparing two seasons, you can read down a column.
