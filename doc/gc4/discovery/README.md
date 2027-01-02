# Discovery

> **DRAFT.** Nothing here is final.

Open [`index.html`](index.html) in a browser. There are three things, and they don't overlap:

| | What it decides |
| --- | --- |
| [`design/`](design/) | What the app is, who it's for, what it believes, what people do in it, and how each view and app works. The sources for the science are at the end of *What is known* |
| [`design-system/`](design-system/) | How everything looks, moves and answers: values, words, parts, charts, tiles, and the behaviour every view shares. The rules are plain `.md` files, so GitHub shows them too |
| [`prototype/`](prototype/) | Both of them, working. If it and a document disagree, the prototype is right |

The other two are there to serve them: `shared/` has the font and the script that the working pictures run on, and `build/` makes the pages.

## Changing it

| To change | Change this | Then |
| --- | --- | --- |
| A chapter of the design | `build/c_*.py`, or `build/*_data.py` for the tables | `python3 build/make.py` |
| A rule or a part of the design system | The `.md` and `preview.html` files in `design-system/` | `python3 build/ds_page.py` (needs `pip install markdown`), then `make.py`, as the design uses some of them |
| A value, such as a colour | `design-system/tokens.json` **and** `tokens.css` | Both of the above |
| The prototype | `prototype/app.html`, and `app-light.html` the same | Nothing |

Don't edit `design/index.html`, `design/model.js`, `design/parts.css` or `design-system/index.html`. They are written over.

`build/inventory/` is what was read from GC's code on the charting branch, on 31 December 2026: every action in it, and the use cases.

## Who made `shared/`

| File | From | Licence |
| --- | --- | --- |
| `inter-*.woff2` | [The Inter project](https://github.com/rsms/inter) | SIL Open Font License 1.1, in `inter-LICENSE.txt` |
| `support.js`, in part | React and ReactDOM | MIT, in `react-LICENSE.txt` |
| `support.js`, the rest | The script that Claude's design tool puts with the pages it makes (`dc-runtime`), unchanged | None stated. It is Anthropic's, and **not** under GoldenCheetah's GPL |

`support.js` is only here so that the drafts run. Don't use it, or the code of the prototype, in GoldenCheetah itself. It goes when the prototype does.
