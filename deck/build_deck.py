"""Build a 6-slide deck about IMPOSEVEL's internals."""
from pptx import Presentation
from pptx.util import Inches, Pt, Emu
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE

PROJ = r"D:\AI_Work\Projects\imposevel"
BG      = RGBColor(0x12, 0x16, 0x1F)
PANEL   = RGBColor(0x1B, 0x21, 0x2E)
PANEL2  = RGBColor(0x22, 0x29, 0x38)
ACCENT  = RGBColor(0xE8, 0x54, 0x6A)
GOLD    = RGBColor(0xFA, 0xCE, 0x5C)
GREEN   = RGBColor(0x60, 0xC4, 0x8E)
TEXT    = RGBColor(0xEC, 0xF1, 0xFA)
DIM     = RGBColor(0x96, 0xA3, 0xBE)
MONO    = "Consolas"
UI      = "Segoe UI"

W, H = Inches(13.333), Inches(7.5)
TOTAL = 7

prs = Presentation()
prs.slide_width = W
prs.slide_height = H
BLANK = prs.slide_layouts[6]


def bg(slide):
    fill = slide.background.fill
    fill.solid()
    fill.fore_color.rgb = BG


def tx(slide, x, y, w, h, text, size=18, color=TEXT, font=UI, bold=False,
       align=PP_ALIGN.LEFT, anchor=MSO_ANCHOR.TOP, spacing=1.0):
    box = slide.shapes.add_textbox(x, y, w, h)
    tf = box.text_frame
    tf.word_wrap = True
    tf.vertical_anchor = anchor
    tf.margin_left = tf.margin_right = 0
    tf.margin_top = tf.margin_bottom = 0
    lines = text.split("\n")
    for i, line in enumerate(lines):
        p = tf.paragraphs[0] if i == 0 else tf.add_paragraph()
        p.alignment = align
        p.line_spacing = spacing
        r = p.add_run()
        r.text = line
        r.font.size = Pt(size)
        r.font.color.rgb = color
        r.font.name = font
        r.font.bold = bold
    return box


def panel(slide, x, y, w, h, color=PANEL, line=None):
    shp = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE, x, y, w, h)
    shp.adjustments[0] = 0.05
    shp.fill.solid()
    shp.fill.fore_color.rgb = color
    if line is None:
        shp.line.fill.background()
    else:
        shp.line.color.rgb = line
        shp.line.width = Pt(1)
    shp.shadow.inherit = False
    return shp


def bar(slide, x, y, w, h, color):
    shp = slide.shapes.add_shape(MSO_SHAPE.RECTANGLE, x, y, w, h)
    shp.fill.solid()
    shp.fill.fore_color.rgb = color
    shp.line.fill.background()
    shp.shadow.inherit = False
    return shp


def footer(slide, n, label="IMPOSEVEL  ·  engine internals"):
    tx(slide, Inches(0.7), Inches(7.02), Inches(9), Inches(0.3), label, 10, DIM, MONO)
    tx(slide, Inches(11.9), Inches(7.02), Inches(0.8), Inches(0.3), f"{n} / {TOTAL}", 10, DIM,
       MONO, align=PP_ALIGN.RIGHT)


# ----------------------------------------------------------------- slide 1
s = prs.slides.add_slide(BLANK)
bg(s)
bar(s, Inches(0), Inches(0), Inches(0.12), H, ACCENT)

tx(s, Inches(0.9), Inches(1.15), Inches(11.5), Inches(0.4), "COURSE PROJECT  ·  PRACTICES IN SOFTWARE DEVELOPMENT", 13, DIM, MONO)
tx(s, Inches(0.9), Inches(1.6), Inches(11.8), Inches(1.3), "IMPOSEVEL", 76, TEXT, UI, bold=True)
tx(s, Inches(0.9), Inches(2.85), Inches(11.8), Inches(0.6), "Complex inside. Simple outside.", 30, ACCENT, UI)
tx(s, Inches(0.9), Inches(3.55), Inches(9.6), Inches(1.2),
   "Ten levels that lie to you — and the engine that makes every lie\nprovable, repeatable and fair.", 19, DIM, UI, spacing=1.25)

# hero strip
s.shapes.add_picture(f"{PROJ}\\shots\\hero_sheet.png", Inches(0.9), Inches(4.85), width=Inches(8.6))

panel(s, Inches(9.8), Inches(4.75), Inches(2.7), Inches(1.5), PANEL)
tx(s, Inches(9.98), Inches(4.9), Inches(2.4), Inches(0.4), "ONE FILE", 11, DIM, MONO)
tx(s, Inches(9.98), Inches(5.15), Inches(2.4), Inches(0.5), "1 957 lines", 22, TEXT, UI, bold=True)
tx(s, Inches(9.98), Inches(5.6), Inches(2.4), Inches(0.4), "0 image assets", 13, GOLD, MONO)
tx(s, Inches(9.98), Inches(5.85), Inches(2.4), Inches(0.4), "0 sound files", 13, GOLD, MONO)

footer(s, 1)

# ----------------------------------------------------------------- slide 2
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.55), Inches(11.9), Inches(0.7), "Two very different jobs", 40, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.25), Inches(11.9), Inches(0.4),
   "The player should never feel the machinery. The machinery should never be simplified away.", 17, DIM)

# left panel
panel(s, Inches(0.7), Inches(1.95), Inches(5.7), Inches(4.5), PANEL)
bar(s, Inches(0.7), Inches(1.95), Inches(5.7), Inches(0.07), GREEN)
tx(s, Inches(1.0), Inches(2.2), Inches(5.1), Inches(0.4), "WHAT THE PLAYER SEES", 12, GREEN, MONO)
for i, (big, small) in enumerate([
        ("4 keys", "run · jump · restart · quit"),
        ("1 screen", "each level fits in one frame — no camera, no minimap"),
        ("~30 s", "per level, dies in 2 s, retries instantly"),
        ("One rule", "if it looks safe, it has been reviewed by the narrator")]):
    y = 2.7 + i * 0.92
    tx(s, Inches(1.0), Inches(y), Inches(5.0), Inches(0.45), big, 24, TEXT, UI, bold=True)
    tx(s, Inches(1.0), Inches(y + 0.42), Inches(5.0), Inches(0.4), small, 13, DIM, UI)

# right panel
panel(s, Inches(6.9), Inches(1.95), Inches(5.7), Inches(4.5), PANEL)
bar(s, Inches(6.9), Inches(1.95), Inches(5.7), Inches(0.07), ACCENT)
tx(s, Inches(7.2), Inches(2.2), Inches(5.1), Inches(0.4), "WHAT ACTUALLY RUNS", 12, ACCENT, MONO)
for i, (big, small) in enumerate([
        ("Trigger engine", "24 slots · 4 activation kinds · 19 effects"),
        ("Deterministic sim", "62 Hz, fixed step, no floating-point ties to the renderer"),
        ("Dynamic tile layer", "base grid + per-cell overrides, so lies can be stateful"),
        ("Two verifier bots", "one learns, one is blind — the test suite is a player")]):
    y = 2.7 + i * 0.92
    tx(s, Inches(7.2), Inches(y), Inches(5.0), Inches(0.45), big, 24, TEXT, UI, bold=True)
    tx(s, Inches(7.2), Inches(y + 0.42), Inches(5.2), Inches(0.4), small, 13, DIM, UI)

tx(s, Inches(0.7), Inches(6.55), Inches(11.9), Inches(0.4),
   "The complexity is real — it is just spent where the player cannot see it, and where a machine can check it.", 15, GOLD, UI)
footer(s, 2)

# ----------------------------------------------------------------- slide 3
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.55), Inches(11.9), Inches(0.7), "Four layers, one direction", 40, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.25), Inches(11.9), Inches(0.4),
   "Data flows down. Nothing above knows how the layer below is drawn.", 17, DIM)

layers = [
    ("TUNING", "namespace tune — gravity, jump, run, tells, projectile speed", "one place to balance the whole game", GOLD),
    ("LEVEL DATA", "char grid 40 × 30  +  Trigger[24]  +  Block[6]", "a level is data, not code", GREEN),
    ("SIMULATION", "updateTriggers · updateBlocks · updateProjectiles · collisions", "headless: compiles without EasyX", ACCENT),
    ("RENDER + SHELL", "EasyX drawing · narrator · pranks · menus", "reads state, never writes it", DIM),
]
for i, (name, body, note, col) in enumerate(layers):
    y = 1.85 + i * 1.12
    panel(s, Inches(0.7), Inches(y), Inches(11.9), Inches(0.97), PANEL)
    bar(s, Inches(0.7), Inches(y), Inches(0.08), Inches(0.97), col)
    tx(s, Inches(1.0), Inches(y + 0.14), Inches(2.5), Inches(0.35), name, 15, col, MONO, bold=True)
    tx(s, Inches(1.0), Inches(y + 0.5), Inches(8.2), Inches(0.35), body, 13, TEXT, UI)
    tx(s, Inches(9.4), Inches(y + 0.3), Inches(3.0), Inches(0.4), note, 11, DIM, UI, align=PP_ALIGN.RIGHT)

panel(s, Inches(0.7), Inches(6.35), Inches(11.9), Inches(0.55), PANEL2, ACCENT)
tx(s, Inches(0.95), Inches(6.46), Inches(11.4), Inches(0.35),
   "#define IMPOSEVEL_HEADLESS   →   the simulation compiles on its own, and the bots replay the real thing", 13, TEXT, MONO)
footer(s, 3)

# ----------------------------------------------------------------- slide 4
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.55), Inches(11.9), Inches(0.7), "The trigger engine is the game", 40, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.25), Inches(11.9), Inches(0.4),
   "Every trap, every joke, every lie is a row of data with a condition and an effect.", 17, DIM)

# left column: activation + effects
panel(s, Inches(0.7), Inches(1.9), Inches(6.0), Inches(4.15), PANEL)
tx(s, Inches(0.95), Inches(2.08), Inches(5.5), Inches(0.35), "4 WAYS TO FIRE", 12, ACCENT, MONO)
for i, (k, d) in enumerate([
        ("TR_ZONE", "the player enters a rectangle"),
        ("TR_TILE", "the player steps on one tile"),
        ("TR_TIMER", "an absolute frame count"),
        ("TR_AFTER", "another trigger has already fired (chaining)")]):
    y = 2.45 + i * 0.52
    tx(s, Inches(0.95), Inches(y), Inches(1.7), Inches(0.35), k, 13, GOLD, MONO, bold=True)
    tx(s, Inches(2.7), Inches(y), Inches(3.8), Inches(0.35), d, 12, TEXT, UI)

tx(s, Inches(0.95), Inches(4.62), Inches(5.5), Inches(0.35), "19 EFFECTS, ONE ENUM", 12, ACCENT, MONO)
tx(s, Inches(0.95), Inches(4.95), Inches(5.5), Inches(1.0),
   "vanish · pop up · pop down · fake solid · solid · safe · lethal\n"
   "drop · reverse controls · move exit · hide/show exit · say\n"
   "fake complete · fake crash · fake win · shake · ball · arrow",
   11, DIM, MONO, spacing=1.15)

# right column: tell + snippet + image
panel(s, Inches(6.95), Inches(1.9), Inches(5.65), Inches(2.2), PANEL)
tx(s, Inches(7.2), Inches(2.08), Inches(5.2), Inches(0.35), "EVERY TRAP HAS A TELL", 12, GREEN, MONO)
tx(s, Inches(7.2), Inches(2.45), Inches(5.2), Inches(0.4), "tile traps   ≥ 6 frames of shake + a flashing outline", 13, TEXT, UI)
tx(s, Inches(7.2), Inches(2.8), Inches(5.2), Inches(0.4), "projectiles ≥ 24 frames of lane line + marker", 13, TEXT, UI)
tx(s, Inches(7.2), Inches(3.2), Inches(5.2), Inches(0.6), "Hard is allowed. Invisible is not.", 12, GOLD, UI)

panel(s, Inches(6.95), Inches(4.25), Inches(5.65), Inches(1.75), PANEL)
tx(s, Inches(7.2), Inches(4.4), Inches(5.2), Inches(0.35), "A TRAP IS ONE LINE OF DATA", 12, GOLD, MONO)
tx(s, Inches(7.2), Inches(4.75), Inches(5.3), Inches(0.9),
   'ambush(L, 10, 11, EF_BALL, -1, 40, 26, 24);\n'
   '  → columns 10-11 fire it · ball · rolls left\n'
   '  → speed 4.0 px/frame · floor row 26 · 24-frame tell',
   10.5, TEXT, MONO, spacing=1.2)

tx(s, Inches(6.95), Inches(6.2), Inches(5.65), Inches(0.5),
   "the lane line and the marker are drawn from the same data the hit test uses", 11, DIM, UI)
footer(s, 4)

# ----------------------------------------------------------------- slide 5
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.5), Inches(12.0), Inches(0.7), "Proving it is unfair — and still fair", 38, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.18), Inches(12.0), Inches(0.4),
   "A level that cannot be beaten is a bug. A level that cannot be learned is a worse bug.", 16, DIM)

# bots
panel(s, Inches(0.7), Inches(1.75), Inches(5.8), Inches(1.2), PANEL)
tx(s, Inches(0.95), Inches(1.9), Inches(5.3), Inches(0.35), "SIGHTED BOT", 12, ACCENT, MONO)
tx(s, Inches(0.95), Inches(2.25), Inches(5.3), Inches(0.9),
   "replays what worked, remembers where it died, sees\ndynamic tiles, doors and projectiles", 12, TEXT, UI)

panel(s, Inches(6.75), Inches(1.75), Inches(5.85), Inches(1.2), PANEL)
tx(s, Inches(7.0), Inches(1.9), Inches(5.3), Inches(0.35), "BLIND BOT", 12, GOLD, MONO)
tx(s, Inches(7.0), Inches(2.25), Inches(5.4), Inches(0.9),
   "sees only the drawn base layout — fake floors look\nsolid, safe spikes look deadly — and never learns", 12, TEXT, UI)

# table
rows = [
    ("#", "LEVEL", "FIRST WIN", "AFTER LEARNING", "INPUT DELAY", "BLIND"),
    ("1", "A normal level", "1", "100%", "0-14", "won"),
    ("2", "The floor is a suggestion", "1", "100%", "0-14", "died"),
    ("3", "Mind the gap", "1", "100%", "0-14", "died"),
    ("4", "Reverse psychology", "25", "100%", "0-14", "died"),
    ("7", "The honest level (lies)", "14", "100%", "0-14", "died"),
    ("10", "The final betrayal", "20", "100%", "0-14", "died"),
]
x0, y0 = Inches(0.7), Inches(3.15)
colw = [Inches(0.6), Inches(4.5), Inches(1.6), Inches(2.2), Inches(1.9), Inches(1.4)]
for r, row in enumerate(rows):
    x = x0
    for c, cell in enumerate(row):
        col = DIM if r == 0 else TEXT
        if r == 0: col = DIM
        elif c == 5: col = GREEN if cell == "died" else GOLD
        elif c == 2 and cell == "25": col = GOLD
        tx(s, x, y0 + Inches(0.42) * r, colw[c], Inches(0.35), cell,
           10 if r else 10, col, MONO, bold=(r == 0))
        x += colw[c]
bar(s, x0, y0 + Inches(0.33), Inches(12.2), Inches(0.012), RGBColor(0x3A, 0x44, 0x5A))

tx(s, Inches(0.7), Inches(6.5), Inches(12.0), Inches(0.5),
   "Targets: first win ≤ 25 attempts · ≥ 80% after learning · level 10 not frame-perfect.   All met — L4 sits exactly on the limit.",
   12, GOLD, UI)
footer(s, 5)

# ----------------------------------------------------------------- slide 6
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.55), Inches(11.9), Inches(0.7), "Why this complexity pays for itself", 40, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.25), Inches(11.9), Inches(0.4),
   "The player gets a simple game. The project gets a system that can be tested, tuned and extended.", 17, DIM)

items = [
    ("Traps are data", "a new lie is one line in buildAllLevels(), not a new code path", GREEN),
    ("The sim is the truth", "same code runs in the game and in the bots — no second implementation to drift", ACCENT),
    ("Numbers live once", "one tuning namespace; balance passes touch one file section", GOLD),
    ("Warnings are systemic", "tells are clamped by the engine, so a designer cannot ship an invisible trap", DIM),
]
for i, (h, b, col) in enumerate(items):
    y = 1.95 + i * 0.95
    bar(s, Inches(0.7), Inches(y), Inches(0.08), Inches(0.75), col)
    tx(s, Inches(1.0), Inches(y), Inches(4.6), Inches(0.4), h, 18, TEXT, UI, bold=True)
    tx(s, Inches(1.0), Inches(y + 0.38), Inches(6.2), Inches(0.4), b, 12, DIM, UI)

panel(s, Inches(7.9), Inches(1.85), Inches(4.75), Inches(3.85), PANEL)
tx(s, Inches(8.15), Inches(2.0), Inches(4.3), Inches(0.35), "WHAT STAYS SIMPLE", 12, GREEN, MONO)
for i, line in enumerate([
        "4 keys, no combos, no inventory",
        "one screen per level",
        "readable tells before every trap",
        "level 1 is completely honest",
        "die → restart in the same second",
        "the narrator never blocks play"]):
    tx(s, Inches(8.15), Inches(2.4) + Inches(0.45) * i, Inches(4.3), Inches(0.35),
       "·  " + line, 12, TEXT, UI)

tx(s, Inches(0.7), Inches(6.5), Inches(11.9), Inches(0.4),
   "Frontend: a stick figure, four keys and a liar.   Backend: 1 957 lines, 19 effects, 10 levels, 2 bots.",
   13, GOLD, MONO)
footer(s, 6)


# ----------------------------------------------------------------- slide 7
s = prs.slides.add_slide(BLANK)
bg(s)
tx(s, Inches(0.7), Inches(0.55), Inches(11.9), Inches(0.7), "From here to the final presentation", 40, TEXT, UI, bold=True)
tx(s, Inches(0.7), Inches(1.25), Inches(11.9), Inches(0.4),
   "Every next step adds machinery. The player-facing surface does not move.", 17, DIM)

panel(s, Inches(0.7), Inches(1.8), Inches(11.93), Inches(0.62), PANEL2, ACCENT)
tx(s, Inches(0.95), Inches(1.93), Inches(11.5), Inches(0.35),
   "RULE FOR THE REST OF THE PROJECT:   new work goes into the backend. 4 keys · 1 screen · same rules for the player.",
   12, GOLD, MONO)

cards = [
    ("CONTENT", GREEN, ["a 2nd and 3rd ambush per level", "level select after level 3", "one boss room on level 10"]),
    ("SYSTEMS", ACCENT, ["save best deaths and times to a file", "per-level stats screen", "difficulty curve from bot data"]),
    ("PROOF", GOLD, ["bot run inside build.bat", "regression: every level still beatable", "60 s recorded demo"]),
]
for i, (h, col, items) in enumerate(cards):
    x = 0.7 + i * 4.05
    panel(s, Inches(x), Inches(2.65), Inches(3.85), Inches(2.55), PANEL)
    bar(s, Inches(x), Inches(2.65), Inches(3.85), Inches(0.06), col)
    tx(s, Inches(x + 0.25), Inches(2.85), Inches(3.3), Inches(0.35), h, 12, col, MONO, bold=True)
    for j, it in enumerate(items):
        tx(s, Inches(x + 0.25), Inches(3.32) + Inches(0.58) * j, Inches(3.4), Inches(0.5),
           "·  " + it, 12, TEXT, UI)

panel(s, Inches(0.7), Inches(5.35), Inches(11.93), Inches(1.05), PANEL)
tx(s, Inches(0.95), Inches(5.47), Inches(11.4), Inches(0.35), "DELIVERED AT THE FINAL PRESENTATION", 12, ACCENT, MONO)
tx(s, Inches(0.95), Inches(5.85), Inches(11.5), Inches(0.45),
   "written report   ·   final deck   ·   60-second demo video   ·   repo tagged v1.0 with the verifier output",
   14, TEXT, UI)

tx(s, Inches(0.7), Inches(6.6), Inches(11.9), Inches(0.4),
   "Simple game. Complex engine. That is the whole argument.", 13, GOLD, UI)
footer(s, 7)

notes = [
    # 1 - opening, ~40 s
    "Say: 'Good morning. Our project is IMPOSEVEL - ten short levels that lie to you.' "
    "Then the thesis sentence, slowly: 'The game is simple. The backend behind it is not.' "
    "Point at the strip of animation: 'This is everything the player controls - a stick figure, four keys, "
    "ten levels that each fit on one screen.' Then point at the panel: 'This is everything under it: one C++ "
    "file, 1 957 lines, no images, no sound files, no engine - and two bots that play the game to prove it "
    "can be finished.' Do not start with the code. Start with the contrast.",

    # 2 - the two jobs, ~70 s
    "Left column first: 'What the player sees - four keys, no combos; one screen per level, no camera; thirty "
    "seconds per attempt, death and retry in the same second; and one rule: anything that looks safe has been "
    "reviewed by the narrator.' Then the right column: 'What actually runs - a trigger engine with twenty-four "
    "slots, four activation kinds and nineteen effects; a 62 Hz fixed-step simulation; a dynamic tile layer so a "
    "lie can change state; and two verifier bots.' Land the bottom line: 'The complexity is real. We did not "
    "delete it - we moved it where the player cannot see it, and where a machine can check it.'",

    # 3 - the layers, ~60 s
    "Walk down the four bars with your hand. 'Tuning: every number in one namespace - gravity, jump, run, tells, "
    "projectile speed. One place to balance the whole game.' 'Level data: a 40 by 30 character grid plus a list of "
    "triggers. A level is data, not code.' 'Simulation: triggers, falling blocks, projectiles, collisions - and it "
    "is deterministic.' 'Render and shell: EasyX, narrator, pranks, menus - it reads state, it never writes it.' "
    "Then the red strip: 'The simulation compiles without the renderer. That single define is why our tests can "
    "replay the real game instead of a copy of it.'",

    # 4 - triggers, ~90 s
    "This is the slide to slow down on. 'A trap in this game is not code - it is a row of data: who fires it, what "
    "it does, to which cells, after how many frames.' Name the four kinds: zone, tile step, timer, and chained "
    "after another trap. 'Nineteen effects - the floor vanishes, spikes pop out of a wall, a door moves, the "
    "controls mirror, a fake crash screen, a rolling ball, a flying arrow.' Then the tell rule: 'Six frames of "
    "shake for tile traps, twenty-four frames of lane line for projectiles - and it is clamped by the engine, so a "
    "designer cannot ship an invisible trap.' Read the code line out loud and translate it: columns 10 to 11 fire "
    "it, a ball, rolling left, four pixels per frame, on floor row 26, with a 24-frame warning.",

    # 5 - verification, ~90 s
    "'Why should you believe these levels can be finished? Because we wrote bots that play them.' Sighted bot: it "
    "records its inputs, replays the best run up to shortly before it died, and remembers the places that killed "
    "it - that is the human loop, repeat the safe part, experiment at the failure. Blind bot: it sees only what is "
    "drawn - a fake floor looks solid, a safe spike looks deadly - and it never learns. 'If the blind bot wins a "
    "level, the traps did not catch a naive player.' Read three numbers from the table: level 4 needs 25 attempts, "
    "level 10 needs 20, every level is 100% after learning and survives a 14-frame input delay. Then the honest "
    "caveat: 'Level 4 sits exactly on our own 25-attempt limit - one more trap there and we would have to tune it.'",

    # 6 - payoff, ~60 s
    "'Why is this the right kind of complex?' Four reasons. 'Traps are data - a new lie is one line in the level "
    "builder, not a new code path. The simulation is the truth - the same code runs in the game and in the bots, "
    "so there is no second implementation to drift. The numbers live once. And warnings are systemic.' Then switch "
    "to what we protected: four keys, one screen, readable tells, an honest first level. 'The player never pays for "
    "the engine. That is the design contract.'",

    # 7 - next steps, ~70 s
    "'There is one more presentation, so here is exactly what happens between now and then.' The rule first: 'All "
    "of the new work is backend. The four keys and the one screen do not move.' Content: a second and third ambush "
    "per level, a level select, one boss room at the end. Systems: a save file for best deaths and times, a "
    "per-level stats screen, and a difficulty curve generated from the bot data. Proof: the bot run moves into the "
    "build script, so every build proves every level is still beatable, plus a sixty-second recorded demo. Close: "
    "'Deliverables for the final are the report, this deck, the demo video and a tagged repository with the "
    "verifier output. Simple game, complex engine - and the engine is where every remaining hour goes.'",
]
for slide, text in zip(prs.slides, notes):
    slide.notes_slide.notes_text_frame.text = text

prs.save(rf"{PROJ}\IMPOSEVEL_engine_internals.pptx")
print("saved")
