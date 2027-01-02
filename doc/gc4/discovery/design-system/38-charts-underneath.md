# Charts: what they need underneath

> **DRAFT.** Nothing here is final.

For whoever builds it: where today’s marks are kept, what mustn’t break, and how to know it is done.

## Where things are kept now

|  | Where | To know |
| --- | --- | --- |
| Exhaustion points and reference lines | `RideFile::referencePoints()`, and `REFERENCES` in the file | `SECS` is an exhaustion point. `WATTS`, `HR` or `CAD` is a line |
| What uses them | `CPSolver`, *To Exhaustion*, *Exhaustion Best R* | The solver has no other input. Lose the way to mark one and it stops working |
| Linked intervals | `Context::intervalHover`, `intervalZoom`, `intervalSelected` | Sent by AllPlot, the map, the list and tiles |

## Four traps

- **A note must not be saved as `SECS`.** The solver counts every reference over 0 as exhaustion.
- **A name can’t be added beside the value.** The grammar takes one entry for each reference, so an older release would fail to read the file. Where names and notes go is open.
- **The reference line window lists exhaustion points too,** as empty rows, and *delete* there removes them.
- **AllPlot stops sending what you point at while an interval is selected.** Linking must not stop there.

## Done when

- Dragging on a ride leaves it unchanged, and adds no interval. *Keep as interval* adds one.
- An exhaustion point or line saved by the old version is there in the new one, and the other way round.
- A note changes nothing that the solver or the exhaustion metrics give.
- Pointing at an interval in the list lights it up on every chart of the ride, also while another is picked.
- Everything can be done with the keyboard, and the sentence reaches a screen reader.
- With the pointer still, no frames are drawn.
- A hidden curve can be brought back from where it was hidden.
- Every saved chart opens with its colours, and looks right in a dark and a light theme.
- With *Movement* off nothing moves, and nothing else is different.
- All eight of AllPlot’s stack widths can be had.
