# IMPOSEVEL

**Ten levels that hate you.**

A troll platformer in the "the floor lied to me" tradition. Level 1 is completely
honest — one spike, one door, one friendly narrator — and it exists only so that
levels 2–10 can spend the trust it earns. The floor leaves, spikes arrive, doors
run away, the controls mirror, and one of the doors is a paid actor.

Everything is one C++ file with **no assets at all**: every tile, spike, door and
particle is drawn by code with EasyX.

![Menu](shots/menu.png)

| | |
|---|---|
| ![Level 6](shots/level06.png) | ![Trap tell](shots/level02_tell.png) |
| Level 6: a vertical climb of ledges that leave | A trap "tell": the floor flashes and shakes before it goes |

## Features

- **10 hand-built levels**, each introducing exactly one lie (and later breaking
  the rules the earlier levels taught).
- **A trigger system**: any zone, tile step or frame can fire a tile vanish, a
  spike pop (floor, wall or ceiling), a fake wall, a falling block, a mirrored
  control scheme, a moving door, a prank screen, a **rolling ball** or a **flying
  arrow**. Projectiles warn you for 24 frames (	une::PROJ_TELL) with a lane line
  and a flashing marker at the edge they come from. Traps can be **sequenced**:
  `TR_AFTER` and the `parent` field let one trap arm only once another has fired,
  and the `trap / trapAt / after / doorTo / say / needs` builders keep level code
  short.
- **Every delayed trap has a visible tell**: for `tune::TELL_FRAMES` frames the
  affected tiles shake and flash red before anything happens. The trap is still
  mean, but it is never invisible.
- **A narrator who lies**, typed out under the HUD. Any key skips the typing;
  the text never blocks gameplay.
- **Death messages that escalate** with your total death count.
- **Fake screens**: a fake *LEVEL COMPLETE*, a fake crash and a fake win screen.
  Each one plays **once per level per session** — after a restart the game skips
  the screen and just fires the trap, so retrying is never slowed down.
- **A fake difficulty menu**: EASY, NORMAL and SUFFER all start the same game,
  and picking one is answered with "Difficulty: yes."
- **Levels use the whole screen**: terraces, ledges, shafts, drop-offs, ceilings
  and walls — not just a flat corridor.
- **Fair-impossible**: every level is beatable once you know the order of the
  traps. Verified mechanically — see [PLAYTEST.md](PLAYTEST.md).
- One flat palette, 60 fps frame limiter, particles and a small screen shake.
- Top-bar progress pips instead of a number counter, and a soft vignette on every
  backdrop.
- A stick-figure hero built from two-segment limbs (knees and elbows), with
  afterimages, landing dust, jump / land shockwave rings, jump streaks and a
  power-up aura after ~0.7 s of running. The figure has a
  dedicated rising pose, falling pose and idle pose, and a fat dark pass under
  the body gives it an outline. All of it is drawn over the exact same 18x40
  hitbox the simulation uses; drawHero() / updateHero() only read player
  state, they never write it.

## Controls

| Key | Action |
|---|---|
| `A` / `D` or `←` / `→` | run |
| `W` / `↑` / `SPACE` | jump — tap for a short hop, hold for a full jump |
| `R` | restart the level |
| `ESC` | quit |
| `ENTER` / mouse | menus |
| any key | skip the narrator's typing |

Hidden debug keys, not shown in game: `N` next level, `P` previous level.
They exist so the game can be demonstrated without dying 200 times first.

## Build

Requirements:

- **Visual Studio 2019 / 2022 / 2026** with the *Desktop development with C++*
  workload (we need `cl.exe`).
- **EasyX for Visual Studio** (headers `graphics.h` + `easyx.h`, library
  `EasyXw.lib`).

Then just run:

```
build.bat
```

It locates `vcvars64.bat`, points the compiler at the EasyX include/lib folders
and produces `Imposevel.exe` next to the source:

```
cl /nologo /W3 /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE
   Imposevel.cpp /Fe:Imposevel.exe
   /link /LIBPATH:<VS>\VC\Auxiliary\VS\lib\x64 EasyXw.lib
         user32.lib gdi32.lib ole32.lib shell32.lib
   /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup
```

> The teacher's old note `g++ -leasyx` will not work: plain MinGW has no EasyX
> port. Build with MSVC.

Developer flags, compiled in and harmless:

```
Imposevel.exe --frames 120            run 120 frames then exit (smoke test)
Imposevel.exe --shot 5 shot.png 60    render level 6 after 60 frames, save PNG
Imposevel.exe --menushot menu.png     render the title screen
```

## Project layout

```
Imposevel.cpp        the whole game (tuning, levels, simulation, rendering, menus)
build.bat            one-click MSVC build
tools/verify.cpp     headless playability prover (learning bot)
tools/verify_report.txt  its output
PLAYTEST.md          what the prover proved, and what it did not
shots/               screenshots taken from the real build
```

The source is split the same way as the lecture examples:

```
TUNING            every gameplay number, in one namespace at the top
Level / Trigger   level data: tile grid, triggers, falling blocks
buildAllLevels()  the ten levels
SIMULATION        resetLevel / simUpdate / triggers / collisions  (no drawing)
RENDERING         EasyX: tiles, tells, blocks, particles, narrator, HUD
SHELL             menu, pranks, death flow, level flow
```

The simulation compiles without EasyX (`#define IMPOSEVEL_HEADLESS`), which is
how the verifier reuses the exact same physics instead of a copy.

## The levels

| # | Level | The lie | Shape |
|---|---|---|---|
| 1 | A NORMAL LEVEL | none — this one is honest | flat, one spike |
| 2 | THE FLOOR IS A SUGGESTION | the floor leaves when you get close | flat, then the door runs |
| 3 | MIND THE GAP. AND THE OTHER THING. | a floor you fall through, a wall you walk through | two terraces + ceiling |
| 4 | REVERSE PSYCHOLOGY | left is the new right | staircase climb |
| 5 | THE CEILING HAS OPINIONS | the bright ceiling tile is the one that drops | terraces under a low ceiling |
| 6 | PLATFORMS WITH ANXIETY | ledges leave 0.5 s after you land | vertical shaft over a pit |
| 7 | THE HONEST LEVEL (LIES) | a fake *LEVEL COMPLETE*, then the floor goes | two terraces |
| 8 | HOLD THE DOOR | fake crash, and an exit that keeps running | raised middle section |
| 9 | EVERYTHING YOU LEARNED IS WRONG | spikes are safe, the floor is lethal | a climb, one island at a time |
| 10 | THE FINAL BETRAYAL | all of it, then a fake victory | full vertical finale |

## About the fake crash

Level 8 briefly draws an in-window "PLAYER SKILL NOT FOUND" panel. It is drawn
by the game itself, it is not a real error, the game never stops running, and
any key dismisses it after about a second.

## License

MIT — see [LICENSE](LICENSE).
