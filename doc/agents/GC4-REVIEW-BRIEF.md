# Review of GC4 discovery: the brief

For whoever reviews `doc/gc4/discovery`, in a session that had no part in writing it. Read `AGENTS.md` and `doc/agents/ARCHITECTURE.md` first.

**Report, and don't rewrite.** Change nothing in `doc/gc4`. Write what you find in `doc/agents/GC4-REVIEW.md`, and nowhere else. Mark decides what is done about each.

## What you are looking at

A first draft of a new interface for GoldenCheetah. Three things that should agree and not overlap: a design, a design system and a prototype. What each one decides is in `doc/gc4/discovery/README.md`. Where a document and the prototype disagree, the prototype is meant to be right, and it is still a finding.

**How to read it.** The pages are big, so don't read them as they are:

- The design is made by `build/make.py` from `build/c_*.py` (the chapters) and `build/*_data.py` (the tables). Read those, or take the tags out of `design/index.html`: about 100,000 words, in 116 `<section class="x-ch">`.
- The design system is the `.md` files in `design-system/`, and a `README.md` and `preview.html` for each part.
- The prototype is `prototype/app.html`. Open it in a browser and use it, in the dark and the light look. Don't judge it by its code: it is a picture that moves, and none of it is to be reused.
- Pages open straight from the disk. No server is needed.

## What to find out

Most important first. If you run short of time, leave the last ones and say so.

1. **Do the three agree?** The same thing with two names, two numbers, two behaviours or two homes. Something drawn that no chapter describes, or described and nowhere in the prototype.
2. **Does it live up to what it believes?** *What GC4 is for* and the chapters after it make promises: honest, open, nothing hidden, yours, the athlete decides, it says how sure it is. Hold every app and every line the coach says against them. Look hardest at what the coach does without being asked, what is stored, and what leaves the computer.
3. **Could it hurt anybody?** What it says to someone who is ill, injured, worn out, losing weight, coming back, very new or very old. Whether any path adds load when it should take it away.
4. **Is every use case answered?** *Where each use case is answered* says where. Take at least thirty, spread over all the apps, and walk each one through the prototype or the chapter. Say which you took.
5. **Is what it says about GC true?** It was read from the code on the charting branch, without running it. Take at least fifty claims, and more where the design says something in GC is unused, missing or wrong, or will be taken away. Give the file and line.
6. **Can it be built, in that order?** With Qt Widgets, this code, and files that older releases still open. What is missing from *The order of work*, what depends on something later, and what is much bigger than it looks.
7. **What would a self-coached athlete ask that nobody has answered?** Be one: a runner after a first marathon, a cyclist of sixty with fifteen years of files, a triathlete with a family and seven hours a week, somebody who uses a screen reader, somebody who only wants the charts.
8. **Does the science say what the design says it does?** *Where each default comes from* and the References. They were found with help from an AI, and have not been checked by the team. Look for a claim stronger than its source, a guess that isn't marked as one, and a study of one group used for another.

## What is settled

Say so if one of these causes a problem, and don't argue the taste of it.

- It is for people who coach themselves, and is opinionated about it. Some things that people use will go.
- Desktop first, in Qt Widgets, with a small companion on the phone. No account, and no server with anybody's training on it.
- Colours of zones and traces, and the font, belong to the user.
- Python and R charts stay. The Python charts that run in a web page are deprecated, and shown in a tab of their own.
- The charting engine, and its plan.
- The words are plain British English. Scientific ones are those on goldencheetah.org.
- A draft has gaps. *What isn't settled* lists those we know: don't report them again, unless one is worse than it says.

## How to write it down

As in the charting reviews. At the top: what you read, which commit, what you ran, and **what you didn't read**. Then a table for each question above:

| | Finding | How bad | Looked up | Status |
|---|---|---|---|---|
| G1 | What is wrong, where (chapter id, or file and line), and what somebody would see | High, Medium or Low | Yes, In part or No | Open, and what you propose |

- **High:** it could hurt somebody, lose their work, break a promise, or make a later step impossible. **Medium:** two parts disagree, or a use case fails. **Low:** the rest.
- *Looked up* is whether you went back and checked it a second time, in the source and not in your notes. Do that for everything High.
- One finding for one cause, with all the places it shows.
- Something you only suspect is worth having. Say that it is a suspicion.
- End with the five to settle before anything is built, and three things that should on no account be lost.

If you split the work between several reviewers, give each a question and not a folder: most of what matters is between the parts.
