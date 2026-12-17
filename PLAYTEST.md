# Playability report — IMPOSEVEL

Two bots:

- **Sighted bot** — learns: replays what worked, remembers where it died, sees the
  dynamic tiles and the door. Answers *"is it fair once you know it"*.
- **Blind bot** — sees only the base layout as drawn (fake `'x'` floors look solid,
  safe `'s'` spikes look lethal). Never learns. Answers *"does the trap catch a
  naive run"*.

## Sighted bot (45 attempts per level)

| # | Level | First win | Post-learning | Tape delay |
|---|---|---|---|---|
| 1 | A NORMAL LEVEL | attempt 1 | 100% | 0–14 |
| 2 | THE FLOOR IS A SUGGESTION | attempt 1 | 100% | 0–14 |
| 3 | MIND THE GAP. AND THE OTHER THING. | attempt 1 | 100% | 0–14 |
| 4 | REVERSE PSYCHOLOGY | attempt 20 | 100% | 0–14 |
| 5 | THE CEILING HAS OPINIONS | attempt 1 | 100% | 0–14 |
| 6 | PLATFORMS WITH ANXIETY | attempt 1 | 100% | 0–14 |
| 7 | THE HONEST LEVEL (LIES) | attempt 14 | 100% | 0–14 |
| 8 | HOLD THE DOOR | attempt 5 | 100% | 0–14 |
| 9 | EVERYTHING YOU LEARNED IS WRONG | attempt 2 | 100% | 0–14 |
| 10 | THE FINAL BETRAYAL | attempt 20 | 100% | 0–14 |

All targets met (≤ 25 attempts, ≥ 80% after learning). **No level tuning was
needed: no landing widened, no delay changed.**

**Level 10 delay test:** the winning tape still finishes with **every input
delayed by 1–14 frames** (~0.23 s). Not frame-perfect.

## Blind bot (base layout only, 5 look-ahead variants)

| # | Level | Result | Verdict |
|---|---|---|---|
| 1 | A NORMAL LEVEL | **won** 171f | correct — the honest level must be winnable blind |
| 2 | THE FLOOR IS A SUGGESTION | died x=474 | correct |
| 3 | MIND THE GAP… | died x=254 | correct |
| 4 | REVERSE PSYCHOLOGY | died x=308 | correct |
| 5 | THE CEILING HAS OPINIONS | died x=213 | correct |
| 6 | PLATFORMS WITH ANXIETY | **won** 146f | accepted — skill level (timed ledges), you said a blind win here is fine |
| 7 | THE HONEST LEVEL (LIES) | died x=209 | correct |
| 8 | HOLD THE DOOR | died x=249 | correct |
| 9 | EVERYTHING YOU LEARNED… | died x=105 | correct |
| 10 | THE FINAL BETRAYAL | died x=174 | correct |

Level 6 is the only blind win, and it is the one you flagged as acceptable: the
ledges vanish 14 frames after the zone is entered, but a runner crossing a 2-tile
ledge in ~10 frames and jumping immediately can stay ahead of the vanish. It is a
timing skill, not a knowledge check.

## Changes made this round

### Level code

| Level | Change | Why |
|---|---|---|
| 2–9 | Replaced with your Part B code, verbatim | as instructed |
| 1 | Untouched | as instructed |
| 10 | Replaced with your Part B code, verbatim (sent in the follow-up) | as instructed |

### Tool changes (`tools/verify.cpp` only — no game code, no level tuning)

| Change | Why |
|---|---|
| Sighted bot is now direction-aware: it walks toward the door, including backwards | levels 2 and 8 teleport the door behind the player; a right-only bot can never finish them |
| Direction is re-aimed only while grounded | the bot was reversing mid-jump (level 2: a jump over the spikes at 28–30 turned into a landing on them at x=585) |
| Wall jumps no longer require "nothing solid above" | level 8's raised section is 3 tiles tall; the old check refused to climb it, so the door chain was never reached |

### Earlier fix still in place

Standing exactly on a lethal `'l'` tile is now lethal (the feet rest on the tile
boundary, so the body box never overlapped it). Without this, level 9's lava
floor was harmless.

## Honest limitations

- The blind bot models *what is drawn*, not human memory.
- The sighted bot probes ~40 px ahead, so "attempt 1" means the route exists and
  the trap is readable, not that a person wins first try.
- Both bots drive the simulation directly; the Windows input layer, menu hover,
  fake crash and typewriter were only checked by running the real `.exe`.
