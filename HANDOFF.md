# IMPOSEVEL - handoff (step 2 checkpoint)
## Rules
- C++17 / EasyX / MSVC; single source Imposevel.cpp (tools\verify.cpp is the headless verifier).
- No JavaScript. Everything is code-drawn; no image or sound assets.
- Hero look is final: no hair, headband, tails or scarf. Hitbox 18x40 and physics stay unchanged.
- Do not apply "Part F" / harder values. Do not touch level data or verifier logic for UI/background work.
- Level 6 may be won by the blind bot - accepted.
## Done
- Levels 1-10, hero animation and 9 projectile ambushes are in place.
- Verifier: learning sighted bot, blind bot, and per-ambush escape test (jump offsets 0-40, held 12 frames, best run >=8). Blind bot hops visible projectiles; accepted level 6 win handled.
- Level select: main-menu LEVELS, 5x4 grid, locked 11-20 with 2 s "LEVELS 11-20 - COMING SOON" banner, session cleared ticks, arrow/mouse/Enter/Space/Esc flow; in-game Esc returns there; final win returns there; clear screen auto-advances or Esc returns.
- Added --levelselectshot path and shots\level_select.png.
- Themed backgrounds: kBg[10] themes in Imposevel.cpp; drawFrame calls drawThemeBackground(g_level, r.frame) before tiles/hero/projectiles. Old buildBackground no longer called; menu/level-select backgrounds unchanged. Theme 9 toned down for arrow contrast. Shots: shots\theme01/03/05/07/09/10.png.
- Latest verify: SIGHTED all targets, BLIND expected (L1 won, L6 accepted, rest died), ESCAPE PASS. L4 first win 25 (limit); all post-learning 100%, delay 0-14.
## Next
- Manual GUI playtest: level-select mouse/keyboard/locked banner/win routing, theme motion across levels.
- Refresh README screenshots and tools\verify_report.txt when asked; no new feature requested.
## Build / verify
- Build: `build.bat` in root (VS x64 tools + EasyXw.lib).
- Verify: `tools\verify.exe` (45 attempts/level + 100 replays).
- Rebuild verifier: `cl /nologo /W3 /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE tools\verify.cpp /Fe:tools\verify.exe /Fo:tools\`
- Shots: `Imposevel.exe --shot 0 shots\theme01.png 8` (level arg is 0-based); `--menushot path`; `--levelselectshot path`.
- Smoke: `Imposevel.exe --frames 240` exits 0.
## Known issues / notes
- No git repo. Checkpoint backup: D:\AI_Work\Projects\backup_step2.
- DSH workspace sandbox: GUI screenshot/smoke launches hang; run them with full access. tools folder writes may need full access.
- tools\verify_report.txt is stale; current console verify is green.
- Level 4 first win is exactly 25 attempts. Blind level 6 win accepted.
- Level-select screenshot seeds tile 2 selected and cleared ticks 01/05 only for preview; live g_cleared starts empty per session.
- Interactive level-select flow was not automated; code reviewed, shot + smoke passed.
