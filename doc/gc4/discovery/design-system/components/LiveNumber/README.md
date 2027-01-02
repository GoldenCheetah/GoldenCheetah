# LiveNumber

A number you can read from two metres, half way up a climb.

## When to use it

- Train, and over video.

## How it behaves

- 76 px or more, and 112 or more for the one you are riding to. With only two on the screen they grow to fill it, up to 236. The smaller ones in a row of six are 58.
- The target is a strip with a mark, so you see how far off you are without reading.
- Its colour is the text’s. Zone colours, if wanted, go on the strip.
- If a sensor goes, the number becomes a dash at once. An old number is never left there.
- Over video it has a dark ground behind it.

## Keyboard and screen reader

- **Keyboard:** Not a stop.
- **Screen reader:** Read out on request, or every minute if that is set.

## In Qt

`DialWindow`’s place. `ScalingLabel` already fits text to the room.

## Takes the place of

Telemetry charts, and six kinds of meter over video.
