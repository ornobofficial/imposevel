// ============================================================================
//  I M P O S E V E L  -  ten levels that hate you.
//
//  A troll platformer in the spirit of the "the floor lied to me" genre.
//  Level 1 is completely honest: it teaches you to trust the game.  Every
//  level after that spends that trust.  All ten are beatable once you know the
//  order of the traps - nothing here needs frame-perfect timing.
//
//  C++ / EasyX (graphics.h) / MSVC.  Every pixel is drawn by code;
//  sound files are loaded from sounds/.
//
//  Controls
//      A / D  or  LEFT / RIGHT ....... run
//      W / UP / SPACE ................ jump  (tap = short hop)
//      R ............................. restart the level
//      M ............................. mute / unmute all sound
//      ESC ........................... quit
//      any key during narrator text .. skip the typing
//      ENTER / mouse ................. menus
//  Hidden debug keys (not advertised in game)
//      N ............................. next level
//      P ............................. previous level
//
//  Build: build.bat   (cl / EHsc / UNICODE + EasyXw.lib)
// ============================================================================

#define _CRT_SECURE_NO_WARNINGS

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <cstdint>
#include <vector>

// ============================================================================
//  TUNING  -  every gameplay number lives here.
// ============================================================================
namespace tune
{
    // timing
    constexpr int   FRAME_MS        = 16;      // target frame time
    constexpr int   DEATH_FREEZE    = 36;      // frames between death and respawn
    constexpr int   CLEAR_FREEZE    = 70;      // real "level clear" screen
    constexpr int   TOTAL_LEVELS    = 10;

    // player
    constexpr float GRAVITY         = 0.80f;
    constexpr float JUMP_SPEED      = 12.50f;  // apex ~97 px
    constexpr float JUMP_CUT_SPEED  = 4.00f;   // after an early release
    constexpr float RUN_SPEED       = 4.00f;
    constexpr float MAX_FALL        = 16.00f;
    constexpr float PLAYER_W        = 18.0f;
    constexpr float PLAYER_H        = 40.0f;
    constexpr int   COYOTE_FRAMES   = 6;

    // traps
    constexpr int   TELL_FRAMES     = 6;       // default delay before an effect
    constexpr float BLOCK_FALL_SPD  = 7.00f;   // falling ceiling block

    // presentation
    constexpr int   SHAKE_MAX       = 10;

    // projectiles
    constexpr int   PROJ_TELL = 24;      // minimum warning frames, never scaled
    constexpr float BALL_R    = 24.0f;
    constexpr int   MAX_PROJ  = 4;
    constexpr int   PARTICLE_MAX    = 260;
    constexpr int   NARRATOR_CPS    = 2;       // typewriter characters per frame
}

// ============================================================================
//  World: 40 x 30 tiles of 20 px = 800 x 600.
// ============================================================================
constexpr int TILE     = 20;
constexpr int COLS     = 40;
constexpr int ROWS     = 30;
constexpr int SCREEN_W = COLS * TILE;
constexpr int SCREEN_H = ROWS * TILE;

// Tile alphabet.  Note the deliberate lies:
//   'x' looks solid but you walk through it
//   's' looks lethal but you can stand on it
//   'l' looks like floor but it kills you
//   '.' air
//   '#' solid ground
//   'B' bright ceiling block  (in this game: the one that drops)
//   '^' floor spike           (lethal)
//   'v' ceiling spike         (lethal)
//   's' safe spike            (harmless, solid)
//   'l' lethal floor          (solid, kills on touch)
//   'D' decoy door            (looks like the exit, opens nothing)
enum Effect
{
    EF_NONE = 0,
    EF_VANISH,          // tiles become air
    EF_POP_UP,          // tiles become floor spikes
    EF_POP_DOWN,        // tiles become ceiling spikes
    EF_FAKE,            // tiles become walk-through (visual unchanged)
    EF_SOLID,           // tiles become solid
    EF_SAFE,            // tiles become safe ground
    EF_LETHAL,          // tiles become lethal floor
    EF_DROP,            // release a hanging ceiling block
    EF_REVERSE,         // mirror the controls for `arg` frames
    EF_MOVE_EXIT,       // move the real door to (arg, arg2)
    EF_HIDE_EXIT,
    EF_SHOW_EXIT,
    EF_SAY,             // show narrator line `arg`
    EF_PRANK_COMPLETE,  // fake "LEVEL COMPLETE"
    EF_PRANK_CRASH,     // fake crash
    EF_PRANK_WIN,       // fake win screen
    EF_SHAKE,
    EF_BALL,    // arg = direction (+1 moves right from the left edge, -1 moves left), arg2 = speed x10,
                // r0 = floor row the ball rolls on
    EF_ARROW    // same params; r0 = lane row (centre of the arrow = middle of that row)
};

enum TrigKind
{
    TR_ZONE,    // player enters a rectangle
    TR_TIMER,   // absolute frame number
    TR_TILE,    // player steps on one tile
    TR_AFTER    // fires when its parent trigger has fired
};

struct Trigger
{
    int   kind;
    float ax, ay, bx, by;   // activation rectangle (pixels)
    int   frameOn;          // TR_TIMER only
    int   effect;
    int   c0, r0, c1, r1;   // affected tile rectangle (inclusive)
    int   delay;            // frames between activation and effect
    int   arg, arg2;        // effect parameters
    int   parent;           // parent trigger index + 1, 0 = none
};

struct Block
{
    float x, y;             // top-left, in pixels
    float w, h;
};

constexpr int MAX_TRIG  = 24;
constexpr int MAX_BLOCK = 6;

struct Level
{
    const wchar_t* name;
    const wchar_t* intro;       // narrator line when the level starts
    const wchar_t* say[4];      // extra lines, referenced by EF_SAY
    int            sayCount;
    const wchar_t* deathLine;   // the first time you die here

    char    g[ROWS][COLS];
    Trigger trig[MAX_TRIG];
    int     trigCount;
    Block   block[MAX_BLOCK];
    int     blockCount;

    int  spawnTX, spawnTY;
    int  exitTX, exitTY;
    int  decoyTX, decoyTY;     // a door-shaped prop that opens nothing (-1 = none)
    bool hideExitAtStart;      // the real door stays invisible until a trap shows it
};

// ============================================================================
//  Level construction helpers
// ============================================================================
static Level g_levels[tune::TOTAL_LEVELS];

static bool inBounds(int x, int y) { return x >= 0 && x < COLS && y >= 0 && y < ROWS; }

static void blankLevel(Level& L, const wchar_t* name, const wchar_t* intro,
                       const wchar_t* deathLine)
{
    memset(&L, 0, sizeof(L));
    memset(L.g, '.', sizeof(L.g));
    L.name       = name;
    L.intro      = intro;
    L.deathLine  = deathLine;
    L.sayCount   = 0;
    L.trigCount  = 0;
    L.blockCount = 0;
    L.spawnTX = 2;  L.spawnTY = 26;
    L.exitTX  = 37; L.exitTY  = 26;
    L.decoyTX = -1; L.decoyTY = -1;
    L.hideExitAtStart = false;
}

static void fill(Level& L, int x0, int y0, int x1, int y1, char c)
{
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (inBounds(x, y)) L.g[y][x] = c;
}

static void rowFill(Level& L, int y, int x0, int x1, char c) { fill(L, x0, y, x1, y, c); }

static Trigger& newTrig(Level& L, int kind)
{
    Trigger& t = L.trig[L.trigCount++];
    memset(&t, 0, sizeof(t));
    t.kind = kind;
    return t;
}

static void zoneCols(Trigger& t, int c0, int c1)
{
    t.ax = (float)(c0 * TILE);
    t.bx = (float)((c1 + 1) * TILE);
    t.ay = 0.0f;
    t.by = (float)SCREEN_H;
}

static void cells(Trigger& t, int c0, int r0, int c1, int r1)
{
    t.c0 = c0; t.r0 = r0; t.c1 = c1; t.r1 = r1;
}

static void addBlock(Level& L, int tx, int ty)
{
    Block& b = L.block[L.blockCount++];
    b.x = (float)(tx * TILE);
    b.y = (float)(ty * TILE);
    b.w = 40.0f;
    b.h = 40.0f;
}

static void addSay(Level& L, const wchar_t* line)
{
    if (L.sayCount < 4) L.say[L.sayCount++] = line;
}

// ---- compact trap builders ------------------------------------------------
// All of them return the trigger index so traps can be sequenced with `needs`.

static void zoneRect(Trigger& t, int c0, int r0, int c1, int r1)
{
    t.ax = (float)(c0 * TILE); t.ay = (float)(r0 * TILE);
    t.bx = (float)((c1 + 1) * TILE); t.by = (float)((r1 + 1) * TILE);
}

static int trap(Level& L, int zc0, int zc1, int ef, int c0, int r0, int c1, int r1, int delay)
{
    Trigger& t = newTrig(L, TR_ZONE);
    zoneCols(t, zc0, zc1);
    t.effect = ef;
    cells(t, c0, r0, c1, r1);
    t.delay = delay;
    return L.trigCount - 1;
}

static int trapAt(Level& L, int zc0, int zr0, int zc1, int zr1, int ef,
                  int c0, int r0, int c1, int r1, int delay)
{
    Trigger& t = newTrig(L, TR_ZONE);
    zoneRect(t, zc0, zr0, zc1, zr1);
    t.effect = ef;
    cells(t, c0, r0, c1, r1);
    t.delay = delay;
    return L.trigCount - 1;
}

static int after(Level& L, int parent, int ef, int c0, int r0, int c1, int r1, int delay)
{
    Trigger& t = newTrig(L, TR_AFTER);
    t.parent = parent + 1;
    t.effect = ef;
    cells(t, c0, r0, c1, r1);
    t.delay = delay;
    return L.trigCount - 1;
}

static int doorTo(Level& L, int zc0, int zc1, int tx, int ty)
{
    const int i = trap(L, zc0, zc1, EF_MOVE_EXIT, 0, 0, 0, 0, 0);
    L.trig[i].arg = tx;
    L.trig[i].arg2 = ty;
    return i;
}

static int say(Level& L, int zc0, int zc1, int line, int delay)
{
    const int i = trap(L, zc0, zc1, EF_SAY, 0, 0, 0, 0, delay);
    L.trig[i].arg = line;
    return i;
}

static void needs(Level& L, int idx, int parent)
{
    L.trig[idx].parent = parent + 1;
}

static int ambush(Level& L, int zc0, int zc1, int effect, int dir, int speedTenths, int row, int tell)
{
    int i = trap(L, zc0, zc1, effect, 0, row, 0, 0, tell);
    L.trig[i].arg = dir; L.trig[i].arg2 = speedTenths;
    return i;
}

// ----------------------------------------------------------------------------
//  The ten levels.  Each one is a small list of triggers on a tile grid.
// ----------------------------------------------------------------------------
static void buildAllLevels()
{
    // ---------------------------------------------------------------- 1 ----
    // Completely honest. One spike, one door, one friendly narrator.
    {
        Level& L = g_levels[0];
        blankLevel(L, L"A NORMAL LEVEL",
                   L"See? Easy. You're a natural.",
                   L"That was the tutorial spike. It has a family.");
        fill(L, 0, 26, COLS - 1, 29, '#');
        rowFill(L, 25, 20, 21, '^');
        addSay(L, L"Nothing weird here. Just a door.");
        Trigger& t = newTrig(L, TR_ZONE);
        zoneCols(t, 30, 31);
        t.effect = EF_SAY; t.arg = 0;
        L.exitTX = 37; L.exitTY = 26;
        ambush(L, 14, 15, EF_BALL, -1, 20, 26, 45);      // slow ball, right to left
    }


    // ---- levels 2-9: pasted verbatim from Part B ------------------------
// ---- 2: bunny-hop gauntlet; the door runs back to the start, then returns ----
{ Level& L = g_levels[1];
  blankLevel(L, L"THE FLOOR IS A SUGGESTION", L"Perfectly safe. I checked.",
             L"The floor left. You should too.");
  fill(L, 0, 26, 39, 29, '#');  rowFill(L, 25, 13, 14, '^');
  addSay(L, L"Almost. Almost.");  addSay(L, L"Fine. Take it.");
  trap(L, 17, 18, EF_VANISH, 20, 26, 23, 29, 6);
  trap(L, 25, 26, EF_POP_UP, 28, 25, 30, 25, 6);
  int a = doorTo(L, 31, 32, 11, 26);  say(L, 31, 32, 0, 0);
  int b = doorTo(L, 15, 16, 36, 26);  needs(L, b, a);  say(L, 15, 16, 1, 0);
  trap(L, 33, 34, EF_POP_UP, 35, 25, 35, 25, 6);
  ambush(L, 19, 20, EF_ARROW, -1, 80, 24, 24);     // after the vanished floor is cleared
  L.exitTX = 36; L.exitTY = 26; }

// ---- 3: fake floor, bait door, a block that punishes running ----
{ Level& L = g_levels[2];
  blankLevel(L, L"MIND THE GAP. AND THE OTHER THING.", L"The door is real. Probably.",
             L"That door was a paid actor.");
  fill(L, 0, 26, 9, 29, '#');  fill(L, 10, 26, 12, 29, 'x');  fill(L, 13, 26, 19, 29, '#');
  fill(L, 20, 23, 25, 29, '#');  fill(L, 28, 20, 39, 29, '#');  fill(L, 0, 0, 39, 5, '#');
  L.decoyTX = 24; L.decoyTY = 23;  L.hideExitAtStart = true;
  L.exitTX = 38;  L.exitTY = 20;
  addSay(L, L"That door was a paid actor.");
  addBlock(L, 35, 12);
  trap(L, 14, 15, EF_POP_UP, 17, 25, 18, 25, 6);
  trap(L, 24, 24, EF_SHOW_EXIT, 0, 0, 0, 0, 6);
  trap(L, 24, 24, EF_VANISH, 20, 23, 25, 29, 30);
  say(L, 24, 24, 0, 8);
  trap(L, 31, 32, EF_DROP, 0, 0, 0, 0, 6);
  ambush(L, 28, 29, EF_ARROW, -1, 80, 18, 24);     // after landing past the vanished platform
}

// ---- 4: reversed controls, un-reversed at the worst moment ----
{ Level& L = g_levels[3];
  blankLevel(L, L"REVERSE PSYCHOLOGY", L"Left is the new right. You'll be fine.",
             L"You held the correct button and died anyway.");
  fill(L, 0, 26, 9, 29, '#');  fill(L, 13, 24, 22, 29, '#');  fill(L, 26, 22, 39, 29, '#');
  L.exitTX = 38; L.exitTY = 22;
  L.trig[trap(L, 8, 9, EF_REVERSE, 0, 0, 0, 0, 0)].arg = 120;
  trap(L, 13, 14, EF_POP_UP, 16, 23, 17, 23, 14);
  L.trig[trap(L, 21, 22, EF_REVERSE, 0, 0, 0, 0, 0)].arg = 0;
  trap(L, 27, 28, EF_POP_UP, 29, 21, 30, 21, 10);
  L.trig[trap(L, 33, 34, EF_REVERSE, 0, 0, 0, 0, 0)].arg = 80;
  trap(L, 33, 34, EF_POP_UP, 36, 21, 36, 21, 8);
  ambush(L, 2, 3, EF_ARROW, +1, 45, 25, 24);       // arrow, left to right
}

// ---- 5: falling blocks + spikes that punish standing still ----
{ Level& L = g_levels[4];
  blankLevel(L, L"THE CEILING HAS OPINIONS", L"Stand still. It helps. (It doesn't.)",
             L"The ceiling was closer than it looked. It always is.");
  fill(L, 0, 26, 39, 29, '#');  fill(L, 0, 0, 39, 5, '#');
  addBlock(L, 14, 6);  addBlock(L, 24, 6);
  L.exitTX = 38; L.exitTY = 26;
  int t0 = trap(L, 4, 5, EF_DROP, 0, 0, 0, 0, 6);
  after(L, t0, EF_POP_UP, 10, 25, 12, 25, 30);
  int t1 = trap(L, 14, 15, EF_DROP, 0, 0, 0, 0, 6);  L.trig[t1].arg = 1;
  needs(L, t1, t0);
  after(L, t1, EF_POP_UP, 26, 25, 27, 25, 30);
  trap(L, 33, 34, EF_VANISH, 35, 26, 36, 29, 10);
  ambush(L, 13, 14, EF_ARROW, -1, 80, 24, 24);     // after clearing the first spike pop
}

// ---- 6: ledges that leave 0.25 s after you land ----
{ Level& L = g_levels[5];
  blankLevel(L, L"PLATFORMS WITH ANXIETY", L"They're shy. Be gentle.",
             L"The platform left. Take the hint.");
  fill(L, 0, 26, 5, 29, '#');
  fill(L, 8, 23, 9, 23, '#');   fill(L, 13, 20, 14, 20, '#');
  fill(L, 18, 17, 19, 17, '#'); fill(L, 23, 14, 24, 14, '#');
  fill(L, 29, 14, 34, 14, '#');
  L.exitTX = 32; L.exitTY = 14;
  trapAt(L, 8, 21, 9, 22,   EF_VANISH, 8, 23, 9, 23, 14);
  trapAt(L, 13, 18, 14, 19, EF_VANISH, 13, 20, 14, 20, 14);
  trapAt(L, 18, 15, 19, 16, EF_VANISH, 18, 17, 19, 17, 14);
  trapAt(L, 23, 12, 24, 13, EF_VANISH, 23, 14, 24, 14, 14); }

// ---- 7: fake LEVEL COMPLETE; the floor under it goes ----
{ Level& L = g_levels[6];
  blankLevel(L, L"THE HONEST LEVEL (LIES)", L"This one is honest. I promise. Look, I even wrote it down.",
             L"You trusted the level complete screen. In this economy?");
  fill(L, 0, 26, 17, 29, '#');  fill(L, 21, 24, 26, 29, '#');  fill(L, 30, 22, 39, 29, '#');
  L.decoyTX = 7; L.decoyTY = 26;  L.hideExitAtStart = true;
  L.exitTX = 38; L.exitTY = 22;
  addSay(L, L"Ha. No.");  addBlock(L, 25, 16);
  trap(L, 7, 7, EF_PRANK_COMPLETE, 0, 0, 0, 0, 0);
  trap(L, 7, 7, EF_SHOW_EXIT, 0, 0, 0, 0, 20);
  trap(L, 7, 7, EF_VANISH, 4, 26, 10, 29, 96);
  say(L, 7, 7, 0, 80);
  trap(L, 9, 10, EF_POP_UP, 11, 25, 12, 25, 8);
  trap(L, 22, 23, EF_DROP, 0, 0, 0, 0, 6);
  trap(L, 32, 33, EF_POP_UP, 35, 21, 36, 21, 8);
  ambush(L, 10, 11, EF_BALL, -1, 40, 26, 24);      // rolling ball, right to left
}

// ---- 8: the door runs across the whole level, three times ----
{ Level& L = g_levels[7];
  blankLevel(L, L"HOLD THE DOOR", L"It's shy. It'll come back. It won't.",
             L"The door has commitment issues. You do not.");
  fill(L, 0, 26, 39, 29, '#');  fill(L, 16, 23, 23, 29, '#');
  L.exitTX = 9; L.exitTY = 26;
  addSay(L, L"It's shy.");  addSay(L, L"Fine. Take it.");
  trap(L, 3, 4, EF_PRANK_CRASH, 0, 0, 0, 0, 0);
  int a = doorTo(L, 7, 8, 21, 23);   say(L, 7, 8, 0, 0);
  after(L, a, EF_POP_UP, 12, 25, 13, 25, 30);
  int b = doorTo(L, 18, 19, 31, 26); needs(L, b, a);
  after(L, b, EF_POP_UP, 20, 22, 21, 22, 20);
  int c = doorTo(L, 27, 28, 5, 26);  needs(L, c, b);
  after(L, c, EF_POP_UP, 25, 25, 26, 25, 20);
  int d = doorTo(L, 8, 9, 36, 26);   needs(L, d, c);  say(L, 8, 9, 1, 0);
  ambush(L, 14, 15, EF_ARROW, -1, 80, 24, 24);     // after the first spike pop is cleared
}

// ---- 9: the inversion: spikes are the ground, the floor is lava, islands betray you ----
{ Level& L = g_levels[8];
  blankLevel(L, L"EVERYTHING YOU LEARNED IS WRONG", L"The spikes are off today. The floor is not.",
             L"You dodged a spike and fell through the floor. That's art.");
  fill(L, 0, 26, 39, 29, 'l');
  fill(L, 3, 26, 5, 29, 's');   fill(L, 9, 24, 11, 29, 's');  fill(L, 15, 22, 17, 29, 's');
  fill(L, 21, 20, 23, 29, 's'); fill(L, 27, 18, 29, 29, 's'); fill(L, 33, 16, 39, 29, 's');
  L.spawnTX = 3; L.spawnTY = 26;  L.exitTX = 37; L.exitTY = 16;
  trapAt(L, 9, 22, 11, 23,  EF_LETHAL, 9, 24, 11, 24, 24);
  trapAt(L, 21, 18, 23, 19, EF_VANISH, 21, 20, 23, 29, 24);
  trapAt(L, 27, 16, 29, 17, EF_VANISH, 27, 18, 29, 29, 24);
  trapAt(L, 33, 14, 34, 15, EF_POP_UP, 35, 15, 36, 15, 10);
  ambush(L, 15, 16, EF_ARROW, -1, 80, 20, 72);     // after the lethal island is escaped
}

    // ---- 10: everything, a fake win, and a spike between the fake door and the real one ----
{ Level& L = g_levels[9];
  blankLevel(L, L"THE FINAL BETRAYAL", L"You've earned this. (You haven't.)",
             L"You made it to the end. That was the trap.");
  fill(L, 0, 26, 5, 29, '#');  fill(L, 6, 26, 8, 29, 'x');  fill(L, 9, 26, 14, 29, '#');
  fill(L, 18, 23, 22, 29, '#'); fill(L, 26, 20, 27, 20, '#');
  fill(L, 31, 17, 32, 17, '#'); fill(L, 36, 14, 39, 29, '#');
  L.decoyTX = 37; L.decoyTY = 14;  L.hideExitAtStart = true;
  L.exitTX = 39;  L.exitTY = 14;
  addSay(L, L"Just kidding.");
  L.trig[trap(L, 11, 12, EF_REVERSE, 0, 0, 0, 0, 0)].arg = 100;
  trapAt(L, 18, 21, 22, 22, EF_VANISH, 18, 23, 22, 29, 30);
  trapAt(L, 26, 18, 27, 19, EF_VANISH, 26, 20, 27, 20, 16);
  trapAt(L, 31, 15, 32, 16, EF_VANISH, 31, 17, 32, 17, 16);
  int w = trap(L, 37, 37, EF_PRANK_WIN, 0, 0, 0, 0, 0);
  trap(L, 37, 37, EF_SHOW_EXIT, 0, 0, 0, 0, 20);
  after(L, w, EF_POP_UP, 38, 13, 38, 13, 30);
  ambush(L, 10, 11, EF_BALL, +1, 50, 26, 24);      // rolling ball, left to right
}
}

// ============================================================================
//  Simulation.  Pure logic: no drawing, no OS calls.  The verifier reuses it
//  verbatim, so whatever it proves about a level is true of the real game.
// ============================================================================
struct Player
{
    float x, y;
    float vx, vy;
    bool  onGround, jumping;
    int   jumpT, coyote, face;
};

struct Proj { bool on; int kind; float x, y, vx, spin; };   // kind 0 ball, 1 arrow

struct Runtime
{
    const Level* L;
    Player p;

    unsigned char  dyn[ROWS * COLS];      // 0 = base tile, else override
    unsigned char  tState[MAX_TRIG];      // 0 idle, 1 pending, 2 spent
    unsigned short tTimer[MAX_TRIG];
    Proj           pj[tune::MAX_PROJ];
    unsigned char  bState[MAX_BLOCK];     // 0 hanging, 1 falling, 2 gone
    float          bx[MAX_BLOCK], by[MAX_BLOCK];

    int  frame;
    bool dead, won;
    bool prevJump;
    int  exitX, exitY;
    bool exitHidden;
    int  reverse;         // frames left with mirrored controls
    int  prank;           // requested prank this frame (0 = none)
    int  say;             // requested narrator line (-1 = none)
    int  shake;
};

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static char tileAt(const Runtime& r, int tx, int ty)
{
    if (!inBounds(tx, ty)) return '.';
    const unsigned char d = r.dyn[ty * COLS + tx];
    return d ? (char)d : r.L->g[ty][tx];
}

static bool isSolidChar(char c)
{
    return c == '#' || c == 'B' || c == 's' || c == 'l';
}

// Used by the renderer only: a fake tile still looks like a solid one, so the
// tiles around it must not draw an exposed edge.
static bool looksSolid(char c)
{
    return isSolidChar(c) || c == 'x';
}

static bool isSolidCell(const Runtime& r, int tx, int ty)
{
    if (tx < 0 || tx >= COLS) return true;      // side walls
    if (ty < 0) return false;                   // open sky
    if (ty >= ROWS) return false;               // falling out is death
    return isSolidChar(tileAt(r, tx, ty));
}

static bool solidBox(const Runtime& r, float l, float t, float rr, float b)
{
    const int x0 = (int)floorf(l / TILE);
    const int x1 = (int)floorf((rr - 0.001f) / TILE);
    const int y0 = (int)floorf(t / TILE);
    const int y1 = (int)floorf((b - 0.001f) / TILE);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (isSolidCell(r, x, y)) return true;
    return false;
}

static void resetLevel(Runtime& r, const Level* L)
{
    memset(&r, 0, sizeof(r));
    r.L = L;
    r.p.x = (float)L->spawnTX * TILE + 1.0f;
    r.p.y = (float)L->spawnTY * TILE - tune::PLAYER_H;
    r.p.face = 1;
    r.exitX = L->exitTX;
    r.exitY = L->exitTY;
    r.exitHidden = L->hideExitAtStart;
    r.say = -1;
    for (int i = 0; i < L->blockCount; ++i)
    {
        r.bx[i] = L->block[i].x;
        r.by[i] = L->block[i].y;
    }
}

static void moveX(Runtime& r, float dx)
{
    const int steps = (int)ceilf(fabsf(dx));
    if (steps <= 0) return;
    const float step = dx / (float)steps;
    for (int i = 0; i < steps; ++i)
    {
        const float nx = r.p.x + step;
        if (solidBox(r, nx, r.p.y, nx + tune::PLAYER_W, r.p.y + tune::PLAYER_H))
        {
            r.p.vx = 0.0f;
            return;
        }
        r.p.x = nx;
    }
}

static void moveY(Runtime& r, float dy)
{
    const int steps = (int)ceilf(fabsf(dy));
    if (steps <= 0) return;
    const float step = dy / (float)steps;
    for (int i = 0; i < steps; ++i)
    {
        const float ny = r.p.y + step;
        if (solidBox(r, r.p.x, ny, r.p.x + tune::PLAYER_W, ny + tune::PLAYER_H))
        {
            if (step > 0.0f) r.p.onGround = true;
            r.p.vy = 0.0f;
            return;
        }
        r.p.y = ny;
    }
}

// ---- trap effects ----------------------------------------------------------
static void paint(Runtime& r, int c0, int r0, int c1, int r1, char ch)
{
    if (c0 > c1) { const int t = c0; c0 = c1; c1 = t; }
    if (r0 > r1) { const int t = r0; r0 = r1; r1 = t; }
    for (int y = r0; y <= r1; ++y)
        for (int x = c0; x <= c1; ++x)
            if (inBounds(x, y)) r.dyn[y * COLS + x] = (unsigned char)ch;
}

static void applyEffect(Runtime& r, const Trigger& t)
{
    switch (t.effect)
    {
    case EF_VANISH:   paint(r, t.c0, t.r0, t.c1, t.r1, '.'); r.shake = tune::SHAKE_MAX; break;
    case EF_POP_UP:   paint(r, t.c0, t.r0, t.c1, t.r1, '^'); r.shake = tune::SHAKE_MAX; break;
    case EF_POP_DOWN: paint(r, t.c0, t.r0, t.c1, t.r1, 'v'); r.shake = tune::SHAKE_MAX; break;
    case EF_FAKE:     paint(r, t.c0, t.r0, t.c1, t.r1, 'x'); break;
    case EF_SOLID:    paint(r, t.c0, t.r0, t.c1, t.r1, '#'); r.shake = tune::SHAKE_MAX; break;
    case EF_SAFE:     paint(r, t.c0, t.r0, t.c1, t.r1, 's'); break;
    case EF_LETHAL:   paint(r, t.c0, t.r0, t.c1, t.r1, 'l'); break;
    case EF_DROP:
        if (t.arg >= 0 && t.arg < r.L->blockCount && r.bState[t.arg] == 0)
            r.bState[t.arg] = 1;
        break;
    case EF_REVERSE:  r.reverse = t.arg; break;
    case EF_MOVE_EXIT: r.exitX = t.arg; r.exitY = t.arg2; break;
    case EF_HIDE_EXIT: r.exitHidden = true; break;
    case EF_SHOW_EXIT: r.exitHidden = false; break;
    case EF_SAY:      r.say = t.arg; break;
    case EF_PRANK_COMPLETE: r.prank = 1; break;
    case EF_PRANK_CRASH:    r.prank = 2; break;
    case EF_PRANK_WIN:      r.prank = 3; break;
    case EF_SHAKE:    r.shake = tune::SHAKE_MAX; break;
    case EF_BALL:
    case EF_ARROW:
        for (int i = 0; i < tune::MAX_PROJ; ++i)
            if (!r.pj[i].on)
            {
                Proj& q = r.pj[i];
                q.on   = true;
                q.kind = (t.effect == EF_BALL) ? 0 : 1;
                q.vx   = (float)t.arg * (float)t.arg2 * 0.1f;
                q.x    = (t.arg > 0) ? -60.0f : (float)SCREEN_W + 60.0f;
                q.y    = (q.kind == 0) ? (float)(t.r0 * TILE) - tune::BALL_R
                                       : (float)(t.r0 * TILE) + 10.0f;
                q.spin = 0.0f;
                break;
            }
        break;
    default: break;
    }
}

static bool overlapsRect(const Player& p, float ax, float ay, float bx, float by)
{
    return p.x < bx && ax < p.x + tune::PLAYER_W &&
           p.y < by && ay < p.y + tune::PLAYER_H;
}

static bool isTileEffect(int e)
{
    return e == EF_VANISH || e == EF_POP_UP || e == EF_POP_DOWN || e == EF_FAKE ||
           e == EF_SOLID || e == EF_SAFE || e == EF_LETHAL;
}

static void updateTriggers(Runtime& r)
{
    const Level& L = *r.L;
    for (int i = 0; i < L.trigCount; ++i)
    {
        const Trigger& t = L.trig[i];
        unsigned char& st = r.tState[i];

        if (st == 0)
        {
            bool fire = false;
            if (t.kind == TR_AFTER)        fire = (t.parent > 0 && r.tState[t.parent - 1] == 2);
            else
            {
                if (t.parent > 0 && r.tState[t.parent - 1] != 2) continue;   // sequenced zone
                if (t.kind == TR_TIMER)      fire = (r.frame >= t.frameOn);
                else if (t.kind == TR_ZONE)  fire = overlapsRect(r.p, t.ax, t.ay, t.bx, t.by);
                else if (t.kind == TR_TILE)
                    fire = overlapsRect(r.p, (float)t.c0 * TILE, (float)t.r0 * TILE,
                                        (float)(t.c0 + 1) * TILE, (float)(t.r0 + 1) * TILE);
            }
            if (!fire) continue;

            // Every trap that rewrites tiles gets a visible tell: the affected
            // tiles shake and flash for at least tune::TELL_FRAMES frames.
            int d = t.delay;
            if ((isTileEffect(t.effect) || t.effect == EF_DROP) && d < tune::TELL_FRAMES)
                d = tune::TELL_FRAMES;
            if (t.effect == EF_BALL || t.effect == EF_ARROW)
                d = (t.delay > tune::PROJ_TELL) ? t.delay : tune::PROJ_TELL;     // fixed warning, not scaled

            if (d <= 0) { applyEffect(r, t); st = 2; }
            else { r.tTimer[i] = (unsigned short)d; st = 1; }
        }
        else if (st == 1)
        {
            if (r.tTimer[i] > 0) --r.tTimer[i];
            if (r.tTimer[i] == 0) { applyEffect(r, t); st = 2; }
        }
    }
}

static void updateBlocks(Runtime& r)
{
    const Level& L = *r.L;
    for (int i = 0; i < L.blockCount; ++i)
    {
        if (r.bState[i] != 1) continue;
        r.by[i] += tune::BLOCK_FALL_SPD;

        const float bottom = r.by[i] + L.block[i].h;
        const float midY   = bottom;
        const float midX   = L.block[i].x + L.block[i].w * 0.5f;
        const int   tx     = (int)floorf(midX / TILE);
        const int   ty     = (int)floorf(midY / TILE);

        if (isSolidCell(r, tx, ty) || bottom >= (float)SCREEN_H) r.bState[i] = 2;
    }
}

static void updateProjectiles(Runtime& r)
{
    for (int i = 0; i < tune::MAX_PROJ; ++i)
    {
        Proj& q = r.pj[i];
        if (!q.on) continue;
        q.x += q.vx;
        q.spin += q.vx / tune::BALL_R;
        if (q.x < -90.0f || q.x > (float)SCREEN_W + 90.0f) q.on = false;
    }
}

static bool playerTouchesLethal(const Runtime& r)
{
    const float l = r.p.x, t = r.p.y;
    const float rr = l + tune::PLAYER_W, bb = t + tune::PLAYER_H;
    const int x0 = (int)floorf(l / TILE), x1 = (int)floorf((rr - 0.001f) / TILE);
    const int y0 = (int)floorf(t / TILE), y1 = (int)floorf((bb - 0.001f) / TILE);

    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
        {
            const char c = tileAt(r, x, y);
            const float px = (float)x * TILE, py = (float)y * TILE;
            if (c == '^')
            {
                if (l < px + 17 && px + 3 < rr && t < py + 20 && py + 9 < bb) return true;
            }
            else if (c == 'v')
            {
                if (l < px + 17 && px + 3 < rr && t < py + 11 && py < bb) return true;
            }
            else if (c == 'l')
            {
                if (l < px + 20 && px < rr && t < py + 20 && py < bb) return true;
            }
        }

    // The player rests with the feet exactly on the tile boundary, so the tile
    // they are STANDING on is never part of the body box.  Check it explicitly:
    // this is what makes "the floor is lava" actually work.
    {
        const int fy  = (int)floorf(bb / TILE);
        const int fx0 = (int)floorf((l + 2.0f) / TILE);
        const int fx1 = (int)floorf((rr - 2.0f) / TILE);
        for (int x = fx0; x <= fx1; ++x)
            if (tileAt(r, x, fy) == 'l') return true;
    }

    for (int i = 0; i < r.L->blockCount; ++i)
    {
        if (r.bState[i] != 1) continue;
        const float bl = r.bx[i], bt = r.by[i];
        const float br = bl + r.L->block[i].w, bb2 = bt + r.L->block[i].h;
        if (l < br && bl < rr && t < bb2 && bt < bb) return true;
    }

    for (int i = 0; i < tune::MAX_PROJ; ++i)
    {
        const Proj& q = r.pj[i];
        if (!q.on) continue;
        if (q.kind == 0)
        {
            const float nx = clampf(q.x, l, rr), ny = clampf(q.y, t, bb);
            const float dx = q.x - nx, dy = q.y - ny;
            const float rad = tune::BALL_R - 3.0f;                  // 3 px of mercy
            if (dx * dx + dy * dy < rad * rad) return true;
        }
        else if (l < q.x + 22.0f && q.x - 22.0f < rr && t < q.y + 4.0f && q.y - 4.0f < bb) return true;
    }
    return false;
}

// One frame.  Deterministic: same state + same keys = same result, always.
static void simUpdate(Runtime& r, bool keyLeft, bool keyRight, bool keyJump)
{
    if (r.dead || r.won) return;
    Player& p = r.p;

    updateBlocks(r);
    updateProjectiles(r);
    updateTriggers(r);

    // horizontal movement (mirrored while the trap is active)
    float dir = (keyRight ? 1.0f : 0.0f) - (keyLeft ? 1.0f : 0.0f);
    if (r.reverse > 0) { dir = -dir; --r.reverse; }
    p.vx = dir * tune::RUN_SPEED;
    if (dir > 0.0f) p.face = 1;
    if (dir < 0.0f) p.face = -1;
    if (p.vx != 0.0f) moveX(r, p.vx);

    // jump: rising edge, coyote time, release-to-cut
    const bool pressed = keyJump && !r.prevJump;
    if (pressed && (p.onGround || p.coyote > 0))
    {
        p.vy = -tune::JUMP_SPEED;
        p.onGround = false;
        p.jumping = true;
        p.jumpT = 0;
        p.coyote = 0;
    }
    if (p.jumping)
    {
        p.jumpT++;
        if (!keyJump && p.vy < -tune::JUMP_CUT_SPEED) p.vy = -tune::JUMP_CUT_SPEED;
        if (p.vy >= 0.0f || p.jumpT > 40) p.jumping = false;
    }

    p.vy += tune::GRAVITY;
    if (p.vy > tune::MAX_FALL) p.vy = tune::MAX_FALL;
    p.onGround = false;
    moveY(r, p.vy);

    if (p.onGround) p.coyote = tune::COYOTE_FRAMES;
    else if (p.coyote > 0) --p.coyote;

    if (playerTouchesLethal(r)) r.dead = true;
    if (p.y > (float)SCREEN_H + 40.0f) r.dead = true;

    // the door
    const float dl = (float)r.exitX * TILE + 1.0f;
    const float dr = (float)r.exitX * TILE + 19.0f;
    const float dt = (float)r.exitY * TILE - 180.0f;   // tall trigger: never fly over the goal
    const float db = (float)r.exitY * TILE;
    if (!r.exitHidden && overlapsRect(p, dl, dt, dr, db)) r.won = true;

    r.prevJump = keyJump;
    r.frame++;
}

#ifndef IMPOSEVEL_HEADLESS
// ============================================================================
//  Rendering + game shell (EasyX)
// ============================================================================
#include <graphics.h>
#include <windows.h>

// ---- one flat palette ------------------------------------------------------
static const COLORREF C_BG_TOP   = RGB(14, 18, 32);
static const COLORREF C_BG_BOT   = RGB(24, 30, 48);
static const COLORREF C_GRID     = RGB(28, 34, 54);
static const COLORREF C_GROUND   = RGB(48, 56, 82);
static const COLORREF C_GROUND_T = RGB(92, 104, 146);
static const COLORREF C_BRIGHT   = RGB(214, 196, 132);
static const COLORREF C_SPIKE    = RGB(232, 84, 106);
static const COLORREF C_SPIKE_D  = RGB(150, 40, 56);
static const COLORREF C_SAFE     = RGB(96, 196, 142);
static const COLORREF C_LAVA     = RGB(196, 74, 66);
static const COLORREF C_PLAYER   = RGB(140, 224, 255);
static const COLORREF C_PLAYER_D = RGB(52, 116, 150);
static const COLORREF C_EXIT     = RGB(250, 206, 92);
static const COLORREF C_DECOY    = RGB(196, 160, 84);
static const COLORREF C_TEXT     = RGB(234, 240, 252);
static const COLORREF C_DIM      = RGB(126, 140, 170);
static const COLORREF C_ACCENT   = RGB(240, 96, 112);

static IMAGE g_bg;
static int   g_shakeX = 0, g_shakeY = 0;

// ---- frame limiter (same idea as the course's FrameTimer.h) ----------------
class FrameLimiter
{
    LARGE_INTEGER counter;
    LONGLONG      nextFrameTick;
    LONGLONG      ticksPerMs;
public:
    FrameLimiter()
    {
        QueryPerformanceFrequency(&counter);
        ticksPerMs = counter.QuadPart / 1000;
        nextFrameTick = 0;
    }
    void wait(int ms)
    {
        if (nextFrameTick == 0)
        {
            QueryPerformanceCounter(&counter);
            nextFrameTick = counter.QuadPart;
        }
        nextFrameTick += ms * ticksPerMs;
        QueryPerformanceCounter(&counter);
        if (counter.QuadPart > nextFrameTick) { nextFrameTick = counter.QuadPart; return; }
        do { ::Sleep(1); QueryPerformanceCounter(&counter); } while (counter.QuadPart < nextFrameTick);
    }
};

static void drawText(int x, int y, const wchar_t* s, COLORREF col, int size,
                     const wchar_t* face = L"Consolas", bool centered = false)
{
    settextstyle(size, 0, face);
    settextcolor(col);
    if (centered) x -= textwidth(s) / 2;
    outtextxy(x, y, s);
}

static void buildBackground(IMAGE* img)
{
    Resize(img, SCREEN_W, SCREEN_H);
    SetWorkingImage(img);
    for (int y = 0; y < SCREEN_H; ++y)
    {
        const float k = (float)y / (float)(SCREEN_H - 1);
        const int r = (int)(GetRValue(C_BG_TOP) + k * (GetRValue(C_BG_BOT) - GetRValue(C_BG_TOP)));
        const int g = (int)(GetGValue(C_BG_TOP) + k * (GetGValue(C_BG_BOT) - GetGValue(C_BG_TOP)));
        const int b = (int)(GetBValue(C_BG_TOP) + k * (GetBValue(C_BG_BOT) - GetBValue(C_BG_TOP)));
        setlinecolor(RGB(r, g, b));
        line(0, y, SCREEN_W, y);
    }
    setlinecolor(C_GRID);
    for (int x = 0; x < SCREEN_W; x += 40) line(x, 0, x, SCREEN_H);
    for (int y = 0; y < SCREEN_H; y += 40) line(0, y, SCREEN_W, y);
    SetWorkingImage(NULL);

    // soft vignette, applied straight to the image buffer
    DWORD* px = GetImageBuffer(img);
    for (int y = 0; y < SCREEN_H; ++y)
        for (int x = 0; x < SCREEN_W; ++x)
        {
            const float dx = (x - SCREEN_W * 0.5f) / (SCREEN_W * 0.5f);
            const float dy = (y - SCREEN_H * 0.5f) / (SCREEN_H * 0.5f);
            const float k  = 1.0f - 0.30f * clampf((dx * dx + dy * dy) * 0.5f, 0.0f, 1.0f);
            const DWORD c  = px[y * SCREEN_W + x];
            const DWORD rr = (DWORD)(((c >> 16) & 255) * k);
            const DWORD gg = (DWORD)(((c >> 8) & 255) * k);
            const DWORD bb = (DWORD)((c & 255) * k);
            px[y * SCREEN_W + x] = (rr << 16) | (gg << 8) | bb;
        }
}

// Set on the first death of a level: after that, the lies are labelled.
static bool g_revealed = false;

struct TellRect { int c0, r0, c1, r1; };
static TellRect g_tell[MAX_TRIG];
static int      g_tellCount = 0;
static int      g_tellDX = 0;

// A pending trap makes its tiles shake; the outline flashes in drawFrame().
static void collectTells(const Runtime& r)
{
    g_tellCount = 0;
    const Level& L = *r.L;
    for (int i = 0; i < L.trigCount; ++i)
    {
        const Trigger& t = L.trig[i];
        if (r.tState[i] != 1 || !isTileEffect(t.effect)) continue;
        if (g_tellCount >= MAX_TRIG) break;
        TellRect& tr = g_tell[g_tellCount++];
        tr.c0 = t.c0; tr.r0 = t.r0; tr.c1 = t.c1; tr.r1 = t.r1;
    }
    g_tellDX = ((r.frame / 3) % 2) ? 2 : -2;
}

static bool inTell(int tx, int ty)
{
    for (int i = 0; i < g_tellCount; ++i)
    {
        const TellRect& r = g_tell[i];
        if (tx >= r.c0 && tx <= r.c1 && ty >= r.r0 && ty <= r.r1) return true;
    }
    return false;
}

static void drawSolidTile(int x, int y, COLORREF body, COLORREF highlight,
                          COLORREF shade, bool openTop)
{
    setfillcolor(body);
    solidrectangle(x, y, x + TILE - 1, y + TILE - 1);
    setfillcolor(shade);
    solidrectangle(x + TILE - 3, y + 2, x + TILE - 2, y + TILE - 2);
    solidrectangle(x + 2, y + TILE - 3, x + TILE - 3, y + TILE - 2);
    setlinecolor(RGB(30, 36, 54));
    rectangle(x, y, x + TILE - 1, y + TILE - 1);
    if (openTop)
    {
        setlinecolor(highlight);
        line(x + 1, y + 1, x + TILE - 2, y + 1);
    }
}

static void drawTile(int tx, int ty, char c, const Runtime& r)
{
    const bool told = inTell(tx, ty);
    const int x = tx * TILE + g_shakeX + (told ? g_tellDX : 0);
    const int y = ty * TILE + g_shakeY;

    switch (c)
    {
    case '#':
    case 'B':
    case 'l':
    {
        const char above = (ty > 0) ? tileAt(r, tx, ty - 1) : '.';
        const bool openTop = !looksSolid(above);
        COLORREF body = C_GROUND;
        if (c == 'B') body = C_BRIGHT;
        if (c == 'l' && g_revealed) body = C_LAVA;
        const COLORREF highlight = (c == 'B') ? RGB(255, 232, 174)
                                    : (c == 'l' && g_revealed) ? RGB(250, 142, 128)
                                    : RGB(112, 128, 170);
        const COLORREF shade = (c == 'B') ? RGB(148, 129, 83)
                               : (c == 'l' && g_revealed) ? RGB(126, 48, 48)
                               : RGB(31, 38, 58);
        drawSolidTile(x, y, body, highlight, shade, openTop);
        break;
    }
    case 's':
    {
        // Looks exactly like a floor spike.  In this level it is the only
        // ground that will not kill you - which is the whole joke.
        const bool  top  = !looksSolid(tileAt(r, tx, ty - 1));
        const COLORREF body = g_revealed ? C_SAFE : C_GROUND;
        drawSolidTile(x, y, body, RGB(150, 230, 186), RGB(32, 54, 54), top);
        if (top)
        {
            setfillcolor(C_SPIKE);
            setlinecolor(C_SPIKE_D);
            POINT p[6] = {
                {x + 1,  y + 14}, {x + 6,  y + 2},  {x + 10, y + 14},
                {x + 10, y + 14}, {x + 15, y + 2},  {x + 19, y + 14}
            };
            fillpolygon(p, 3);
            fillpolygon(p + 3, 3);
            setlinecolor(RGB(255, 164, 174));
            line(x + 2, y + 13, x + 6, y + 3);
            line(x + 11, y + 13, x + 15, y + 3);
        }
        break;
    }
    case 'x':   // fake solid: drawn exactly like ground
    {
        const char above = (ty > 0) ? tileAt(r, tx, ty - 1) : '.';
        drawSolidTile(x, y, C_GROUND, RGB(112, 128, 170), RGB(31, 38, 58),
                      !looksSolid(above));
        break;
    }
    case '^':
    {
        setfillcolor(C_SPIKE);
        setlinecolor(C_SPIKE_D);
        POINT p[3] = { {x + 1, y + TILE - 1}, {x + TILE - 1, y + TILE - 1}, {x + TILE / 2, y + 3} };
        fillpolygon(p, 3);
        setlinecolor(RGB(255, 164, 174));
        line(x + 2, y + TILE - 2, x + TILE / 2, y + 4);
        line(x + TILE / 2, y + 4, x + TILE - 3, y + TILE - 2);
        break;
    }
    case 'v':
    {
        setfillcolor(C_SPIKE);
        setlinecolor(C_SPIKE_D);
        POINT p[3] = { {x + 1, y + 1}, {x + TILE - 1, y + 1}, {x + TILE / 2, y + TILE - 3} };
        fillpolygon(p, 3);
        setlinecolor(RGB(255, 164, 174));
        line(x + 2, y + 2, x + TILE / 2, y + TILE - 4);
        line(x + TILE / 2, y + TILE - 4, x + TILE - 3, y + 2);
        break;
    }
    case 'D':
        setfillcolor(C_DECOY);
        setlinecolor(RGB(120, 92, 40));
        solidrectangle(x + 1, y - 40 + TILE, x + TILE - 1, y + TILE - 1);
        setfillcolor(RGB(160, 120, 50));
        solidcircle(x + TILE - 6, y - 8, 2);
        break;
    default:
        break;
    }
}

static void drawDoor(int tx, int ty, bool real)
{
    const int x = tx * TILE + g_shakeX;
    const int y = ty * TILE + g_shakeY;
    if (real)
    {
        setlinecolor(RGB(114, 83, 37));
        roundrect(x - 4, y - 44, x + TILE + 3, y + 3, 7, 7);
        setlinecolor(RGB(164, 125, 53));
        roundrect(x - 2, y - 42, x + TILE + 1, y + 1, 6, 6);
    }
    setfillcolor(real ? RGB(255, 220, 122) : C_DECOY);
    setlinecolor(real ? RGB(255, 240, 180) : RGB(110, 86, 36));
    solidrectangle(x + 1, y - 40, x + TILE - 1, y - 1);
    setlinecolor(real ? RGB(158, 116, 46) : RGB(110, 86, 36));
    rectangle(x + 1, y - 40, x + TILE - 1, y - 1);
    setfillcolor(real ? RGB(255, 244, 200) : RGB(150, 116, 50));
    solidcircle(x + TILE - 6, y - 20, 2);
}

static void drawPlayVignette()
{
    const COLORREF bands[4] = {
        RGB(9, 12, 22), RGB(12, 16, 28), RGB(15, 20, 34), RGB(18, 24, 40)
    };
    for (int i = 0; i < 4; ++i)
    {
        const int a = i * 4, b = a + 3;
        setfillcolor(bands[i]);
        solidrectangle(a, 54, b, SCREEN_H - 1);
        solidrectangle(SCREEN_W - 1 - b, 54, SCREEN_W - 1 - a, SCREEN_H - 1);
        solidrectangle(0, SCREEN_H - 1 - b, SCREEN_W - 1, SCREEN_H - 1 - a);
        solidrectangle(0, 54 + a, SCREEN_W - 1, 54 + b);
    }
}

static void spawnBurst(float x, float y, COLORREF base, int count);   // defined below

// ---- hero state (render only; the simulation never reads any of this) ----
static float   g_walk = 0.0f;
static bool    g_prevGround = false;
static float   g_prevVy = 0.0f;

struct Ring { float x, y, r; int life; };
static Ring g_rings[8];
static int  g_ringN = 0, g_runT = 0;
static void addRing(float x, float y, float r0)
{ if (g_ringN < 8) g_rings[g_ringN++] = { x, y, r0, 14 }; }

static void updateHero(const Runtime& r)
{
    const Player& p = r.p;
    const float cx = p.x + tune::PLAYER_W * 0.5f;

    if (p.onGround && fabsf(p.vx) > 0.1f) g_walk += 0.38f;

    // dust: landing and take-off
    if (p.onGround && !g_prevGround && g_prevVy > 6.0f)
        spawnBurst(cx, p.y + tune::PLAYER_H, RGB(180, 200, 230), 8);
    if (!p.onGround && g_prevGround && p.vy < 0.0f)
        spawnBurst(cx, p.y + tune::PLAYER_H, RGB(150, 170, 200), 4);

    // shockwaves + run timer (render only)
    const float feetY = p.y + tune::PLAYER_H;
    if (p.onGround && fabsf(p.vx) > 3.0f) ++g_runT; else g_runT = 0;
    if (!p.onGround && g_prevGround && p.vy < 0.0f)      addRing(cx, feetY, 6.0f);   // jump shockwave
    if (p.onGround && !g_prevGround && g_prevVy > 6.0f)  addRing(cx, feetY, 10.0f);  // landing shockwave
    for (int i = 0; i < g_ringN; ++i) { g_rings[i].r += 2.2f; g_rings[i].life--; }
    for (int i = g_ringN - 1; i >= 0; --i)
        if (g_rings[i].life <= 0) g_rings[i] = g_rings[--g_ringN];

    g_prevGround = p.onGround;
    g_prevVy = p.vy;
}

static void thickLine(int x0, int y0, int x1, int y1, COLORREF c, int w)
{
    setlinestyle(PS_SOLID | PS_ENDCAP_ROUND, w);
    setlinecolor(c);
    line(x0, y0, x1, y1);
}

static void limb(int x, int y, float a1, int l1, float a2, int l2, int f, COLORREF c, int w)
{
    const int kx = x + (int)(f * sinf(a1) * l1), ky = y + (int)(cosf(a1) * l1);
    const int ex = kx + (int)(f * sinf(a2) * l2), ey = ky + (int)(cosf(a2) * l2);
    thickLine(x, y, kx, ky, c, w);
    thickLine(kx, ky, ex, ey, c, w);
}

// Draws one full stickman. Two passes: a fat dark "glow" pass, then the body on top.
static void figure(int cx, int y, const Player& p, float walk, bool glowPass,
                   COLORREF nearC, COLORREF farC, COLORREF glowC, int& hx, int& hy)
{
    const int   f    = p.face;
    const bool  gnd  = p.onGround;
    const float run  = gnd ? clampf(fabsf(p.vx) / tune::RUN_SPEED, 0.0f, 1.0f) : 0.0f;
    const float lean = gnd ? 0.30f * run : clampf(p.vy * 0.02f, -0.15f, 0.25f);
    const int   bob  = gnd ? (int)(fabsf(sinf(walk)) * 3.0f * run) : 0;   // body dips when legs spread
    const int   hipX = cx, hipY = y + 24 + bob;
    const int   shX  = hipX + (int)(f * sinf(lean) * 10.0f);
    const int   shY  = hipY - (int)(cosf(lean) * 10.0f);
    const int   w    = glowPass ? 7 : 3;
    auto col = [&](int i) { return glowPass ? glowC : (i ? farC : nearC); };

    float th[2], sh[2], ua[2], fa[2];                 // thigh, shin, upper arm, forearm angles
    for (int i = 0; i < 2; ++i)
    {
        const float a = walk + i * 3.14159f;
        if (gnd)
        {
            th[i] = sinf(a) * 0.70f * run;
            sh[i] = th[i] - (0.12f + 0.95f * fmaxf(0.0f, cosf(a))) * run;   // knee folds on the swing
            ua[i] = -sinf(a) * 0.90f * run;                                 // arms opposite the legs
            fa[i] = ua[i] + 0.25f + 1.0f * run;                             // elbows bent forward
        }
        else if (p.vy < 0.0f)      // rising: lead knee up, front arm up, back arm trailing
        {
            th[i] = i ? -0.5f : 0.9f;   sh[i] = i ? -0.9f : -0.6f;
            ua[i] = i ? -0.9f : 2.4f;   fa[i] = i ? -0.5f : 2.7f;
        }
        else                       // falling: arms out, legs reaching
        {
            th[i] = i ? -0.35f : 0.35f; sh[i] = i ? -0.5f : 0.2f;
            ua[i] = i ? -1.4f : 1.6f;   fa[i] = i ? -1.7f : 1.9f;
        }
    }

    // far limbs first, then torso and head, then near limbs (gives depth)
    limb(hipX, hipY,     th[1], 8, sh[1], 8, f, col(1), w);
    limb(shX,  shY + 2,  ua[1], 6, fa[1], 6, f, col(1), w);
    thickLine(hipX, hipY, shX, shY, col(0), w);
    hx = shX + (int)(f * sinf(lean) * 5.0f);
    hy = shY - 7;
    setfillcolor(glowPass ? glowC : nearC);
    solidcircle(hx, hy, glowPass ? 9 : 7);
    limb(hipX, hipY,     th[0], 8, sh[0], 8, f, col(0), w);
    limb(shX,  shY + 2,  ua[0], 6, fa[0], 6, f, col(0), w);
}

static void drawHero(const Runtime& r, bool dead)
{
    const Player& p = r.p;
    const int   cx    = (int)(p.x + tune::PLAYER_W * 0.5f) + g_shakeX;
    const int   y     = (int)p.y + g_shakeY;
    const int   feetY = y + (int)tune::PLAYER_H;
    const COLORREF body    = dead ? RGB(255, 140, 140) : RGB(226, 244, 255);
    const COLORREF farBody = dead ? RGB(190, 90, 90)   : RGB(150, 190, 215);
    const COLORREF glow    = dead ? RGB(150, 40, 40)   : C_PLAYER_D;

    // shockwave rings, drawn behind everything else
    for (int i = 0; i < g_ringN; ++i)
    {
        const Ring& g = g_rings[i];
        const int k = 40 + g.life * 12;
        setlinecolor(RGB(k / 2, k, 255 > k + 60 ? k + 60 : 255));
        ellipse((int)(g.x - g.r) + g_shakeX, (int)(g.y - g.r * 0.28f) + g_shakeY,
                (int)(g.x + g.r) + g_shakeX, (int)(g.y + g.r * 0.28f) + g_shakeY);
    }

    // power-up aura after ~0.7 s of running: flame-like streaks rising off the body
    if (g_runT > 40)
        for (int i = 0; i < 7; ++i)
        {
            const int xo = (int)((r.frame * 3 + i * 17) % 24) - 12;
            const int yo = (int)((r.frame * 5 + i * 11) % 34);
            thickLine(cx + xo, feetY - yo, cx + xo, feetY - yo - 8,
                      (i % 2) ? RGB(150, 230, 255) : RGB(255, 255, 255), 2);
        }

    // two passes: fat dark glow/outline first, then the body on top
    int hx = cx, hy = y + 8;
    figure(cx, y, p, g_walk, true,  body, farBody, glow, hx, hy);
    figure(cx, y, p, g_walk, false, body, farBody, glow, hx, hy);

    // anime eye, anchored to the head the figure just reported
    const int ex = hx + p.face * 2;
    if (dead)
    {
        thickLine(ex - 3, hy - 2, ex + 1, hy + 2, RGB(150, 40, 40), 2);
        thickLine(ex - 3, hy + 2, ex + 1, hy - 2, RGB(150, 40, 40), 2);
    }
    else
    {
        thickLine(ex - 2, hy, ex + 3, hy, RGB(20, 26, 40), 3);
        setfillcolor(RGB(140, 235, 255));
        solidcircle(ex + 1, hy, 1);
    }

    setlinestyle(PS_SOLID, 1);   // restore for everything else
}

static void drawProjectiles(const Runtime& r)
{
    for (int i = 0; i < tune::MAX_PROJ; ++i)
    {
        const Proj& q = r.pj[i];
        if (!q.on) continue;
        const int x = (int)q.x + g_shakeX, y = (int)q.y + g_shakeY;
        if (q.kind == 0)
        {
            setlinestyle(PS_SOLID, 3);
            setfillcolor(RGB(150, 36, 52));  setlinecolor(RGB(240, 110, 120));
            solidcircle(x, y, 24);  circle(x, y, 24);
            for (int k = 0; k < 4; ++k)
            {
                const float a = q.spin + k * 1.5708f;
                line(x, y, x + (int)(cosf(a) * 20.0f), y + (int)(sinf(a) * 20.0f));
            }
            setfillcolor(RGB(240, 110, 120));  solidcircle(x, y, 5);
            setlinestyle(PS_SOLID, 1);
        }
        else
        {
            const int d = (q.vx > 0.0f) ? 1 : -1;
            setlinestyle(PS_SOLID, 3);  setlinecolor(RGB(230, 226, 210));
            line(x - 22 * d, y, x + 14 * d, y);
            setlinestyle(PS_SOLID, 2);  setlinecolor(C_ACCENT);
            line(x - 22 * d, y, x - 28 * d, y - 6);
            line(x - 22 * d, y, x - 28 * d, y + 6);
            setlinestyle(PS_SOLID, 1);
            setfillcolor(C_ACCENT);
            POINT h[3] = { {x + 22 * d, y}, {x + 10 * d, y - 6}, {x + 10 * d, y + 6} };
            fillpolygon(h, 3);
        }
    }
}

static void drawBlocks(const Runtime& r)
{
    const Level& L = *r.L;
    for (int i = 0; i < L.blockCount; ++i)
    {
        if (r.bState[i] == 2) continue;

        // a block whose drop is armed shakes before it falls
        bool armed = false;
        for (int k = 0; k < L.trigCount; ++k)
            if (L.trig[k].effect == EF_DROP && L.trig[k].arg == i && r.tState[k] == 1)
                armed = true;

        const int x = (int)r.bx[i] + g_shakeX + (armed ? g_tellDX : 0);
        const int y = (int)r.by[i] + g_shakeY;
        const int w = (int)L.block[i].w;
        const int h = (int)L.block[i].h;
        const bool falling = (r.bState[i] == 1);

        setfillcolor((falling || armed) ? RGB(120, 96, 96) : RGB(78, 84, 108));
        setlinecolor((falling || armed) ? RGB(232, 120, 110) : RGB(40, 46, 66));
        solidrectangle(x, y, x + w, y + h);
        setlinecolor((falling || armed) ? RGB(255, 190, 180) : RGB(110, 120, 156));
        for (int k = 0; k < 3; ++k)
            line(x + 6 + k * 12, y + 6, x + 12 + k * 12, y + h - 6);
    }
}

// ---- particles -------------------------------------------------------------
struct Particle { float x, y, vx, vy; int life; float r; COLORREF c; };
static Particle g_ps[tune::PARTICLE_MAX];
static int      g_psCount = 0;

static void spawnBurst(float x, float y, COLORREF base, int count)
{
    for (int i = 0; i < count; ++i)
    {
        if (g_psCount >= tune::PARTICLE_MAX) return;
        Particle& p = g_ps[g_psCount++];
        const float a = 6.2831853f * (float)rand() / (float)RAND_MAX;
        const float s = 1.5f + 5.0f * (float)rand() / (float)RAND_MAX;
        p.x = x; p.y = y;
        p.vx = cosf(a) * s;
        p.vy = sinf(a) * s - 2.0f;
        p.life = 20 + rand() % 20;
        p.r = 1.5f + 2.5f * (float)rand() / (float)RAND_MAX;
        const int t = rand() % 3;
        p.c = (t == 0) ? RGB(255, 240, 200) : (t == 1) ? base : RGB(255, 150, 100);
    }
}

static void updateParticles()
{
    for (int i = 0; i < g_psCount; ++i)
    {
        Particle& p = g_ps[i];
        p.x += p.vx; p.y += p.vy;
        p.vy += 0.22f; p.vx *= 0.985f;
        p.life--;
    }
    int w = 0;
    for (int i = 0; i < g_psCount; ++i)
        if (g_ps[i].life > 0) g_ps[w++] = g_ps[i];
    g_psCount = w;
}

static void drawParticles()
{
    for (int i = 0; i < g_psCount; ++i)
    {
        const Particle& p = g_ps[i];
        setfillcolor(p.c);
        setlinecolor(p.c);
        solidcircle((int)p.x + g_shakeX, (int)p.y + g_shakeY, (int)p.r);
    }
}

// ---- narrator --------------------------------------------------------------
struct Narrator
{
    wchar_t text[220];
    int  shown = 0;
    int  hold  = 0;
    int  age   = 0;
    int  fadeOut = 0;
    bool active = false;
};

static Narrator g_narr;
static wchar_t  g_narrNext[220];
static bool     g_narrHasNext = false;

static void narratorQueue(const wchar_t* line)
{
    if (!line) return;
    wcsncpy(g_narrNext, line, 219);
    g_narrNext[219] = 0;
    g_narrHasNext = true;
}

static void narratorSay(const wchar_t* line)
{
    if (!line) return;
    wcsncpy(g_narr.text, line, 219);
    g_narr.text[219] = 0;
    g_narr.shown  = 0;
    g_narr.hold   = 220 + (int)wcslen(g_narr.text) * 4;
    g_narr.age    = 0;
    g_narr.fadeOut = 0;
    g_narr.active = true;
}

static void narratorTick()
{
    if (!g_narr.active) return;
    ++g_narr.age;
    const int len = (int)wcslen(g_narr.text);
    if (g_narr.shown < len) g_narr.shown += tune::NARRATOR_CPS;
    else if (g_narr.hold > 0) --g_narr.hold;
    else if (g_narr.fadeOut < 8) ++g_narr.fadeOut;
    else
    {
        g_narr.active = false;
        if (g_narrHasNext) { g_narrHasNext = false; narratorSay(g_narrNext); }
    }
}

static COLORREF fadeColor(COLORREF color, COLORREF background, int opacity)
{
    const int inverse = 8 - opacity;
    return RGB((GetRValue(color) * opacity + GetRValue(background) * inverse) / 8,
               (GetGValue(color) * opacity + GetGValue(background) * inverse) / 8,
               (GetBValue(color) * opacity + GetBValue(background) * inverse) / 8);
}

static void drawNarrator()
{
    if (!g_narr.active) return;
    const int len = (int)wcslen(g_narr.text);
    wchar_t buf[220];
    const int n = (g_narr.shown < len) ? g_narr.shown : len;
    wcsncpy(buf, g_narr.text, n);
    buf[n] = 0;

    settextstyle(19, 0, L"Consolas");
    const int w = textwidth(buf);
    const int x = SCREEN_W / 2 - w / 2;
    const int y = SCREEN_H - 48;
    int opacity = g_narr.age < 8 ? g_narr.age : 8;
    if (g_narr.fadeOut > 0 && opacity > 8 - g_narr.fadeOut)
        opacity = 8 - g_narr.fadeOut;
    const COLORREF background = RGB(8, 10, 18);
    const COLORREF panel = fadeColor(RGB(18, 24, 38), background, opacity);
    setfillcolor(panel);
    setlinecolor(panel);
    solidroundrect(x - 18, y - 10, x + w + 18, y + 29, 10, 10);
    setlinecolor(fadeColor(C_ACCENT, panel, opacity));
    roundrect(x - 18, y - 10, x + w + 18, y + 29, 10, 10);
    drawText(x, y, buf, fadeColor(C_TEXT, panel, opacity), 19);
}


// ---------------------------------------------------------------------------
//  --herosheet <file>  : one contact sheet for reviewing the animation.
//  8 run-cycle frames, rising, falling, idle - in a row, upscaled 3x.
// ---------------------------------------------------------------------------
static void renderHeroSheet(const char* path)
{
    const int n  = 11;
    const int cw = 72, ch = 80;
    const int sc = 3;

    IMAGE sheet;
    Resize(&sheet, n * cw, ch);

    const int savedShakeX = g_shakeX, savedShakeY = g_shakeY;
    const int savedRingN  = g_ringN;
    g_shakeX = g_shakeY = 0;

    SetWorkingImage(&sheet);
    setbkcolor(RGB(14, 18, 32));
    cleardevice();
    SetWorkingImage(NULL);

    Runtime r;
    resetLevel(r, &g_levels[0]);

    for (int i = 0; i < n; ++i)
    {
        SetWorkingImage(&sheet);
        setfillcolor((i % 2) ? RGB(18, 22, 38) : RGB(14, 18, 32));
        solidrectangle(i * cw, 0, (i + 1) * cw - 1, ch - 1);

        Player& p = r.p;
        p.face = 1;
        p.x = (float)(i * cw) + (cw - tune::PLAYER_W) * 0.5f;
        p.y = (float)(ch - 24) - tune::PLAYER_H;
        r.frame = 30 + i * 3;

        if (i < 8)          { p.onGround = true;  p.vx = tune::RUN_SPEED; p.vy = 0.0f; g_walk = i * 3.14159f / 4.0f; }
        else if (i == 8)    { p.onGround = false; p.vx = tune::RUN_SPEED; p.vy = -8.0f; }
        else if (i == 9)    { p.onGround = false; p.vx = tune::RUN_SPEED; p.vy = 8.0f;  }
        else                { p.onGround = true;  p.vx = 0.0f;            p.vy = 0.0f;  g_walk = 0.0f; }

        // let the scarf settle for this pose before drawing it
        g_prevGround = p.onGround;
        g_prevVy     = p.vy;
        for (int k = 0; k < 12; ++k) updateHero(r);

        if (i < 8) g_walk = i * 3.14159f / 4.0f;   // updateHero advances the cycle; pin the phase
        g_ringN = 0;

        drawHero(r, false);
        SetWorkingImage(NULL);
    }

    // nearest-neighbour 3x upscale
    IMAGE big;
    Resize(&big, n * cw * sc, ch * sc);
    DWORD* s = GetImageBuffer(&sheet);
    DWORD* d = GetImageBuffer(&big);
    for (int y = 0; y < ch * sc; ++y)
        for (int x = 0; x < n * cw * sc; ++x)
            d[y * (n * cw * sc) + x] = s[(y / sc) * (n * cw) + (x / sc)];

    wchar_t wpath[512];
    MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, 512);
    saveimage(wpath, &big);

    g_shakeX = savedShakeX;
    g_shakeY = savedShakeY;
    g_ringN  = savedRingN;
}

// ---- game shell ------------------------------------------------------------
enum GameState { ST_MENU, ST_HOW, ST_SETTINGS, ST_LEVELS, ST_PLAY, ST_CLEAR, ST_WIN, ST_QUIT };

static GameState g_state = ST_MENU;
static Runtime   g_rt;
static int       g_level = 0;
static int       g_levelSel = 0;
static int       g_comingSoon = 0;
static bool      g_cleared[tune::TOTAL_LEVELS] = {false};
static int       g_lsMouseX = -1, g_lsMouseY = -1;
static int       g_deaths = 0;
static int       g_levelDeaths = 0;
static int       g_freeze = 0;
static int       g_totalFrames = 0;
static int       g_frame = 0;
static int       g_menuSel = 0;
static int       g_difficulty = 1;
static int       g_settingsSel = 0;
static bool      g_musicEnabled = true;
static bool      g_effectsEnabled = true;
static bool      g_muted = false;
static int       g_soundVolume = 0;
static int       g_exitAfterFrames = -1;
static int       g_shotLevel = -1;
static const char* g_shotPath = NULL;
static int       g_shotFrames = 40;   // how long --shot runs before taking the picture
static int       g_jumpAt = -1;       // --jumpshot: frame at which the hero jumps
static const char* g_sheetPath = NULL;   // --herosheet: animation contact sheet
static bool      g_menuShot = false;  // --menushot: capture the title screen instead
static bool      g_levelSelectShot = false;  // --levelselectshot: capture level select
static bool      g_winShot = false;  // --winshot: capture the final win screen
static int       g_transitionFrames = 0;
static bool      g_hasDeathMarker = false;
static float     g_deathMarkerX = 0.0f, g_deathMarkerY = 0.0f;
static bool      g_level1Airborne = false;
static bool      g_level1TapHintShown = false;
static bool      g_moveTapHeld = false, g_moveTapStartedAirborne = false;
static int       g_moveTapFrames = 0, g_shortMoveTapStreak = 0;

static int   g_mouseX = SCREEN_W / 2;
static int   g_mouseY = SCREEN_H / 2;
static bool  g_prevR = false, g_prevN = false, g_prevP = false;
static bool  g_prevKey[256] = {false};

// pranks
static int   g_prank = 0;          // 1 complete, 2 crash, 3 win
static bool  g_prankSeen[4] = {false, false, false, false};   // once per level, per run
static int   g_prankT = 0;
static bool  g_prankJoke = false;  // "just kidding" phase of the fake win
static int   g_crashInputLock = 0;

// death toast
static wchar_t g_deathMsg[160] = {0};
static int     g_deathMsgT = 0;

// hover animation for menu buttons
static float g_hover[8] = {0, 0, 0, 0, 0, 0, 0, 0};
static int   g_uiFrame = 0;
enum DemoKind { DEMO_MENU, DEMO_LEVEL_SELECT, DEMO_PLAY, DEMO_WIN };
struct DemoSegment { DemoKind kind; int level; int frames; const wchar_t* caption; };
static const DemoSegment g_demoSegments[] = {
    { DEMO_MENU,        0,  124, L"Menu: choose your route" },
    { DEMO_LEVEL_SELECT,0,  186, L"Level select: ten bad ideas" },
    { DEMO_PLAY,        1,  620, L"Level 1: honest" },
    { DEMO_PLAY,        2, 1050, L"Level 2: the floor leaves" },
    { DEMO_PLAY,        3, 1050, L"Level 3: fake door, falling block" },
    { DEMO_PLAY,        4, 1050, L"Level 4: controls reverse" },
    { DEMO_PLAY,        7, 1050, L"Level 7: fake win, floor disappears" },
    { DEMO_PLAY,       10, 1050, L"Level 10: final betrayal" },
    { DEMO_WIN,         0,  620, L"All ten levels cleared" }
};
static bool  g_demoMode = false, g_demoStarted = false, g_demoComplete = false;
static int   g_demoSegment = 0, g_demoSegmentFrame = 0;
static int   g_demoPause = 0, g_demoJumpHold = 0, g_demoEventCaptionFrames = 0;
static bool  g_demoClearScreen = false;
static const wchar_t* g_demoEventCaption = NULL;

static void beginTransition()
{
    g_transitionFrames = 20;
}

static void drawTransition()
{
    if (g_transitionFrames <= 0) return;
    if (g_transitionFrames > 1)
    {
        const int half = (g_transitionFrames - 1) * (SCREEN_W / 2) / 19;
        setfillcolor(RGB(5, 7, 13));
        setlinecolor(RGB(5, 7, 13));
        solidrectangle(SCREEN_W / 2 - half, 0, SCREEN_W / 2 + half, SCREEN_H);
    }
    --g_transitionFrames;
}

static const wchar_t* deathLineFor(int deaths, const Level& L)
{
    if (deaths == 1 && L.deathLine) return L.deathLine;
    if (deaths <= 3)  return L"Try holding the other direction. Or any direction.";
    if (deaths <= 6)  return L"That one was free. You paid anyway.";
    if (deaths <= 9)  return L"The spikes have started taking notes.";
    if (deaths <= 14) return L"Persistence is a personality, technically.";
    if (deaths <= 24) return L"I'm not laughing at you. I'm laughing near you.";
    if (deaths <= 49) return L"The level has not changed. You have not changed.";
    if (deaths <= 74) return L"Your cousin passed this on the first try.";
    if (deaths <= 99) return L"I'm not angry. I'm disappointed. Also amused.";
    return L"You have died more times than the level has pixels.";
}

static void resetLevelOneTapHintRun()
{
    g_level1Airborne = false;
    g_level1TapHintShown = false;
    g_moveTapHeld = false;
    g_moveTapStartedAirborne = false;
    g_moveTapFrames = 0;
    g_shortMoveTapStreak = 0;
}

static void trackLevelOneMoveTaps(bool leftDown, bool rightDown)
{
    if (g_level != 0 || g_level1TapHintShown) return;
    if (!g_rt.p.onGround) g_level1Airborne = true;

    const bool moveHeld = leftDown || rightDown;
    if (moveHeld)
    {
        if (!g_moveTapHeld)
        {
            g_moveTapFrames = 1;
            g_moveTapStartedAirborne = g_level1Airborne;
        }
        else if (g_moveTapFrames < 6) ++g_moveTapFrames;
    }
    else if (g_moveTapHeld)
    {
        if (g_moveTapStartedAirborne && g_level1Airborne)
        {
            if (g_moveTapFrames < 6) ++g_shortMoveTapStreak;
            else g_shortMoveTapStreak = 0;
            if (g_shortMoveTapStreak >= 3)
            {
                g_level1TapHintShown = true;
                narratorSay(L"Tapping is not walking.");
            }
        }
        g_moveTapFrames = 0;
        g_moveTapStartedAirborne = false;
    }
    g_moveTapHeld = moveHeld;
}

static void showLevelIntro()
{
    if (g_level == 0)
    {
        narratorSay(L"Hold the arrow. I'm not carrying you.");
        narratorQueue(g_levels[g_level].intro);
    }
    else narratorSay(g_levels[g_level].intro);
}

static void startLevel(int idx)
{
    g_level = (idx + tune::TOTAL_LEVELS) % tune::TOTAL_LEVELS;
    if (g_level == 0)
    {
        g_level1Airborne = false;
        g_moveTapHeld = false;
        g_moveTapStartedAirborne = false;
        g_moveTapFrames = 0;
        g_shortMoveTapStreak = 0;
    }
    g_hasDeathMarker = false;
    beginTransition();
    resetLevel(g_rt, &g_levels[g_level]);
    g_freeze = 0;
    g_psCount = 0;
    g_shakeX = g_shakeY = 0;
    g_revealed = false;
    g_levelDeaths = 0;
    g_runT = 0;
    g_ringN = 0;
    g_prank = 0;
    g_prankT = 0;
    g_prankJoke = false;
    g_prankSeen[1] = g_prankSeen[2] = g_prankSeen[3] = false;   // new level, new pranks
    g_deathMsgT = 0;
    g_state = ST_PLAY;
    showLevelIntro();
}

static void restartLevel()
{
    beginTransition();
    resetLevel(g_rt, &g_levels[g_level]);
    g_freeze = 0;
    g_psCount = 0;
    g_shakeX = g_shakeY = 0;
    g_runT = 0;
    g_ringN = 0;
    // deliberately NOT resetting g_revealed: once a level has killed you, its
    // lying tiles stay labelled for the rest of the level.
    g_prank = 0;
    g_prankT = 0;
    g_prankJoke = false;
}

static const int SOUND_ICON_CX = SCREEN_W - 28;
static const int SOUND_ICON_CY = 24;

static bool soundIconHit(int x, int y)
{
    return x >= SOUND_ICON_CX - 20 && x <= SOUND_ICON_CX + 20 &&
           y >= SOUND_ICON_CY - 18 && y <= SOUND_ICON_CY + 18;
}

static void drawSoundIcon()
{
    const COLORREF color = g_muted ? RGB(255, 112, 126) : C_ACCENT;
    POINT speaker[6] = {
        { SOUND_ICON_CX - 12, SOUND_ICON_CY - 5 },
        { SOUND_ICON_CX - 6,  SOUND_ICON_CY - 5 },
        { SOUND_ICON_CX + 2,  SOUND_ICON_CY - 11 },
        { SOUND_ICON_CX + 2,  SOUND_ICON_CY + 11 },
        { SOUND_ICON_CX - 6,  SOUND_ICON_CY + 5 },
        { SOUND_ICON_CX - 12, SOUND_ICON_CY + 5 }
    };
    setfillcolor(color);
    setlinecolor(color);
    fillpolygon(speaker, 6);
    if (g_muted)
    {
        line(SOUND_ICON_CX + 6, SOUND_ICON_CY - 6,
             SOUND_ICON_CX + 13, SOUND_ICON_CY + 6);
        line(SOUND_ICON_CX + 13, SOUND_ICON_CY - 6,
             SOUND_ICON_CX + 6, SOUND_ICON_CY + 6);
        drawText(SOUND_ICON_CX - 40, SOUND_ICON_CY + 12, L"MUTED",
                 color, 11, L"Consolas", true);
    }
    else
    {
        line(SOUND_ICON_CX + 6, SOUND_ICON_CY - 6,
             SOUND_ICON_CX + 10, SOUND_ICON_CY - 2);
        line(SOUND_ICON_CX + 10, SOUND_ICON_CY - 2,
             SOUND_ICON_CX + 10, SOUND_ICON_CY + 2);
        line(SOUND_ICON_CX + 10, SOUND_ICON_CY + 2,
             SOUND_ICON_CX + 6, SOUND_ICON_CY + 6);
    }
}

static void drawHud()
{
    wchar_t buf[128];
    setfillcolor(RGB(10, 14, 24));
    setlinecolor(RGB(58, 68, 94));
    solidroundrect(8, 5, SCREEN_W - 8, 48, 9, 9);
    roundrect(8, 5, SCREEN_W - 8, 48, 9, 9);
    setfillcolor(C_ACCENT);
    solidroundrect(13, 10, 17, 43, 3, 3);

    swprintf(buf, 128, L"LEVEL %02d/%02d", g_level + 1, tune::TOTAL_LEVELS);
    drawText(25, 9, buf, C_ACCENT, 16);
    drawText(25, 29, g_levels[g_level].name, C_DIM, 12);

    const int pipX = SCREEN_W / 2 - (tune::TOTAL_LEVELS * 14) / 2;
    for (int i = 0; i < tune::TOTAL_LEVELS; ++i)
    {
        setfillcolor(i == g_level ? C_EXIT : (i < g_level ? C_SAFE : RGB(48, 56, 82)));
        solidroundrect(pipX + i * 14, 15, pipX + i * 14 + 9, 24, 3, 3);
    }

    swprintf(buf, 128, L"TRY %02d  DEATHS %d", g_levelDeaths + 1, g_deaths);
    drawText(500, 16, buf, C_TEXT, 13);
    const int seconds = g_totalFrames / 62;
    swprintf(buf, 128, L"TIME %02d:%02d", seconds / 60, seconds % 60);
    settextstyle(13, 0, L"Consolas");
    settextcolor(C_TEXT);
    outtextxy(SCREEN_W - 92 - textwidth(buf), 16, buf);
    drawSoundIcon();

    drawText(14, SCREEN_H - 22, L"R restart     ESC level select", RGB(84, 96, 124), 14);
}

// ---- themed backgrounds ----
struct BgTheme { COLORREF top, bot, mountCol; int stars, moon, mount, dust, sun; };
static const BgTheme kBg[10] = {
  { RGB(60,110,170),  RGB(170,205,230), RGB(70,100,140), 0,  0, 2, 0, 1 },  // 1 calm day
  { RGB(70,50,110),   RGB(230,140,110), RGB(60,40,90),   0,  0, 2, 0, 1 },  // 2 dusk
  { RGB(10,14,40),    RGB(40,50,100),   RGB(22,28,60),   70, 1, 1, 0, 0 },  // 3 night
  { RGB(20,40,70),    RGB(90,130,160),  RGB(30,55,85),   0,  0, 2, 1, 0 },  // 4 cold
  { RGB(30,16,24),    RGB(70,34,40),    RGB(40,20,28),   0,  0, 1, 1, 0 },  // 5 cave
  { RGB(12,40,36),    RGB(40,90,80),    RGB(18,56,50),   40, 1, 1, 0, 0 },  // 6 green night
  { RGB(35,35,50),    RGB(90,90,110),   RGB(50,50,70),   0,  0, 2, 1, 0 },  // 7 storm
  { RGB(30,14,50),    RGB(90,40,100),   RGB(44,20,70),   50, 1, 1, 0, 0 },  // 8 purple night
  { RGB(64,22,28),    RGB(168,88,50),   RGB(88,38,34),   0,  0, 2, 1, 1 },  // 9 red desert (toned down for arrow contrast)
  { RGB(8,4,14),      RGB(70,10,30),    RGB(30,8,20),    90, 1, 2, 1, 0 }   // 10 finale
};

static unsigned bgHash(unsigned n) { n ^= n << 13; n ^= n >> 17; n ^= n << 5; return n * 2654435761u; }

static void bgMountains(const BgTheme& T, int frame, int base, int amp, float ph, float speed, float shade)
{
    const int W = SCREEN_W, H = SCREEN_H;
    POINT p[80];  int n = 0;
    const float off = frame * speed;
    for (int x = 0; x <= W + 40 && n < 77; x += 40)
    {
        const float fx = (float)x + off;
        const float y = (float)base - amp * (sinf(fx * 0.012f + ph) + 0.5f * sinf(fx * 0.031f + ph * 2.0f));
        p[n].x = x; p[n].y = (int)y; ++n;
    }
    p[n].x = W + 40; p[n].y = H; ++n;
    p[n].x = 0;      p[n].y = H; ++n;
    const int r = (int)(GetRValue(T.mountCol) * shade), g = (int)(GetGValue(T.mountCol) * shade), b = (int)(GetBValue(T.mountCol) * shade);
    setfillcolor(RGB(r, g, b)); setlinecolor(RGB(r, g, b));
    fillpolygon(p, n);
}

static void drawThemeBackground(int lv, int frame)
{
    const BgTheme& T = kBg[lv < 0 ? 0 : (lv > 9 ? 9 : lv)];
    const int W = SCREEN_W, H = SCREEN_H;
    const int BANDS = 32;
    for (int i = 0; i < BANDS; ++i)
    {
        const int y0 = H * i / BANDS, y1 = H * (i + 1) / BANDS + 1;
        const int r = GetRValue(T.top) + (GetRValue(T.bot) - GetRValue(T.top)) * i / (BANDS - 1);
        const int g = GetGValue(T.top) + (GetGValue(T.bot) - GetGValue(T.top)) * i / (BANDS - 1);
        const int b = GetBValue(T.top) + (GetBValue(T.bot) - GetBValue(T.top)) * i / (BANDS - 1);
        setfillcolor(RGB(r, g, b)); solidrectangle(0, y0, W, y1);
    }
    for (int k = 0; k < T.stars; ++k)
    {
        const int x = (int)(bgHash(k * 7 + 1) % (unsigned)W), y = (int)(bgHash(k * 13 + 5) % (unsigned)(H * 2 / 3));
        const int s = (((frame / 20) + k) % 5 == 0) ? 3 : 2;
        const int v = 170 + (int)(bgHash(k * 3 + 2) % 70);
        setfillcolor(RGB(v, v, 255)); solidrectangle(x, y, x + s, y + s);
    }
    if (T.moon)
    {
        const int mx = W * 78 / 100, my = H * 20 / 100;
        setfillcolor(RGB(235, 235, 215)); setlinecolor(RGB(235, 235, 215)); solidcircle(mx, my, 38);
        setfillcolor(T.top); setlinecolor(T.top); solidcircle(mx + 16, my - 8, 34);   // crescent
    }
    if (T.sun)
    {
        const int sx = W * 25 / 100, sy = H * 62 / 100;
        const bool darkSun = (lv == 8);
        const COLORREF outer = darkSun ? RGB(130, 68, 34) : RGB(255, 190, 110);
        const COLORREF inner = darkSun ? RGB(180, 100, 46) : RGB(255, 225, 150);
        setfillcolor(outer); setlinecolor(outer); solidcircle(sx, sy, 78);
        setfillcolor(inner); setlinecolor(inner); solidcircle(sx, sy, 56);
    }
    if (T.mount >= 1) bgMountains(T, frame, H * 70 / 100, 70, 1.3f, 0.10f, 0.80f);
    if (T.mount >= 2) bgMountains(T, frame, H * 82 / 100, 55, 4.1f, 0.25f, 1.00f);
    for (int k = 0; k < (T.dust ? 40 : 0); ++k)
    {
        const int x = (int)((bgHash(k * 17 + 3) % (unsigned)W + (unsigned)(frame * (1 + k % 3))) % (unsigned)W);
        const int y = (int)((bgHash(k * 31 + 9) % (unsigned)H + (unsigned)H - (unsigned)(frame * (1 + k % 3) / 2) % (unsigned)H) % (unsigned)H);
        setfillcolor(RGB(190, 180, 170)); solidrectangle(x, y, x + 2, y + 2);
    }
}

// ---- sound ----
static wchar_t g_settingsPath[MAX_PATH] = L"settings.ini";
static wchar_t g_appDirectory[MAX_PATH] = L"";

static void initializeSoundPaths()
{
    wchar_t exePath[MAX_PATH] = {0};
    const DWORD length = GetModuleFileNameW(NULL, exePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(exePath, L'\\');
    if (!slash) return;
    slash[1] = L'\0';
    wcscpy_s(g_appDirectory, MAX_PATH, exePath);
    wcscpy_s(g_settingsPath, MAX_PATH, exePath);
    wcscat_s(g_settingsPath, MAX_PATH, L"settings.ini");
}

static void loadSoundSettings()
{
    g_musicEnabled = GetPrivateProfileIntW(L"Sound", L"Music", 1, g_settingsPath) != 0;
    g_effectsEnabled = GetPrivateProfileIntW(L"Sound", L"Effects", 1, g_settingsPath) != 0;
    g_soundVolume = GetPrivateProfileIntW(L"Sound", L"Volume", 0, g_settingsPath);
    if (g_soundVolume < 0 || g_soundVolume > 2) g_soundVolume = 0;
}

static bool saveSoundSettings()
{
    wchar_t value[8];
    swprintf(value, 8, L"%d", g_musicEnabled ? 1 : 0);
    if (!WritePrivateProfileStringW(L"Sound", L"Music", value, g_settingsPath)) return false;
    swprintf(value, 8, L"%d", g_effectsEnabled ? 1 : 0);
    if (!WritePrivateProfileStringW(L"Sound", L"Effects", value, g_settingsPath)) return false;
    swprintf(value, 8, L"%d", g_soundVolume);
    return WritePrivateProfileStringW(L"Sound", L"Volume", value, g_settingsPath) != FALSE;
}

#ifndef IMPOSEVEL_HEADLESS
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

static std::vector<unsigned char> g_sfxBuffers[4][3];
static bool g_musicOpen = false;
static bool g_musicPlaying = false;
static bool g_musicPaused = false;

static bool scaleWave(const std::vector<unsigned char>& source, float gain,
                      std::vector<unsigned char>& result)
{
    if (source.size() < 12 || memcmp(source.data(), "RIFF", 4) != 0 ||
        memcmp(source.data() + 8, "WAVE", 4) != 0) return false;

    unsigned short format = 0, bitsPerSample = 0;
    size_t dataOffset = 0, dataLength = 0;
    for (size_t offset = 12; offset + 8 <= source.size();)
    {
        unsigned int chunkLength = 0;
        memcpy(&chunkLength, source.data() + offset + 4, sizeof(chunkLength));
        if (chunkLength > source.size() - offset - 8) return false;
        if (memcmp(source.data() + offset, "fmt ", 4) == 0 && chunkLength >= 16)
        {
            memcpy(&format, source.data() + offset + 8, sizeof(format));
            memcpy(&bitsPerSample, source.data() + offset + 22, sizeof(bitsPerSample));
        }
        else if (memcmp(source.data() + offset, "data", 4) == 0)
        {
            dataOffset = offset + 8;
            dataLength = chunkLength;
        }
        offset += 8 + chunkLength + (chunkLength & 1);
    }
    if (format != 1 || bitsPerSample != 16 || dataLength == 0) return false;

    result = source;
    for (size_t i = dataOffset; i + 1 < dataOffset + dataLength; i += 2)
    {
        short sample = 0;
        memcpy(&sample, source.data() + i, sizeof(sample));
        int scaled = (int)(sample * gain);
        if (scaled > 32767) scaled = 32767;
        if (scaled < -32768) scaled = -32768;
        sample = (short)scaled;
        memcpy(result.data() + i, &sample, sizeof(sample));
    }
    return true;
}

static bool loadSoundEffects()
{
    static const wchar_t* names[4] = { L"jump", L"death", L"trap", L"win" };
    static const float gains[3] = { 0.28f, 0.55f, 1.0f };
    for (int i = 0; i < 4; ++i)
    {
        wchar_t path[MAX_PATH];
        _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%ssounds\\%s.wav", g_appDirectory, names[i]);
        FILE* file = NULL;
        if (_wfopen_s(&file, path, L"rb") != 0 || !file) return false;
        if (fseek(file, 0, SEEK_END) != 0)
        {
            fclose(file);
            return false;
        }
        const long length = ftell(file);
        if (length <= 0 || fseek(file, 0, SEEK_SET) != 0)
        {
            fclose(file);
            return false;
        }
        std::vector<unsigned char> source((size_t)length);
        const size_t read = fread(source.data(), 1, source.size(), file);
        fclose(file);
        if (read != source.size()) return false;
        for (int volume = 0; volume < 3; ++volume)
            if (!scaleWave(source, gains[volume], g_sfxBuffers[i][volume])) return false;
    }
    return true;
}

static void stopSfx()
{
    PlaySoundW(NULL, NULL, 0);
}

static void applyAudioSettings()
{
    static const int volumes[3] = { 250, 550, 1000 };
    if (g_musicOpen)
    {
        wchar_t command[64];
        swprintf(command, 64, L"setaudio bgm volume to %d", volumes[g_soundVolume]);
        mciSendStringW(command, NULL, 0, NULL);
        const bool shouldPlay = g_musicEnabled && !g_muted;
        if (shouldPlay && !g_musicPlaying)
        {
            MCIERROR error = mciSendStringW(g_musicPaused ? L"resume bgm" : L"play bgm repeat",
                                             NULL, 0, NULL);
            if (error != 0 && g_musicPaused)
                error = mciSendStringW(L"play bgm repeat", NULL, 0, NULL);
            g_musicPlaying = error == 0;
            g_musicPaused = !g_musicPlaying;
        }
        else if (!shouldPlay && g_musicPlaying)
        {
            mciSendStringW(L"pause bgm", NULL, 0, NULL);
            g_musicPlaying = false;
            g_musicPaused = true;
        }
    }
    if (g_muted || !g_effectsEnabled) stopSfx();
}

static void sfx(const wchar_t* name)
{
    if (g_muted || !g_effectsEnabled) return;
    int index = -1;
    if (wcscmp(name, L"jump") == 0) index = 0;
    else if (wcscmp(name, L"death") == 0) index = 1;
    else if (wcscmp(name, L"trap") == 0) index = 2;
    else if (wcscmp(name, L"win") == 0) index = 3;
    if (index < 0 || g_sfxBuffers[index][g_soundVolume].empty()) return;
    PlaySoundW(NULL, NULL, 0);
    PlaySoundW(reinterpret_cast<LPCWSTR>(g_sfxBuffers[index][g_soundVolume].data()),
               NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

static void musicStart()
{
    wchar_t path[MAX_PATH], command[MAX_PATH + 80], errorText[256];
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%ssounds\\loop.wav", g_appDirectory);
    _snwprintf_s(command, _countof(command), _TRUNCATE,
                 L"open \"%s\" type waveaudio alias bgm", path);
    const MCIERROR error = mciSendStringW(command, NULL, 0, NULL);
    if (error != 0)
    {
        if (mciGetErrorStringW(error, errorText, _countof(errorText)))
            MessageBoxW(GetHWnd(), errorText, L"IMPOSEVEL audio", MB_OK | MB_ICONWARNING);
        return;
    }
    g_musicOpen = true;
    applyAudioSettings();
}

static void toggleMasterMute()
{
    g_muted = !g_muted;
    applyAudioSettings();
}
#else
static void sfx(const wchar_t*) {}
static void musicStart() {}
static void stopSfx() {}
static void applyAudioSettings() {}
static void toggleMasterMute() { g_muted = !g_muted; }
static bool loadSoundEffects() { return true; }
#endif

static void applySoundPreference(int row, int direction)
{
    if (row == 0) g_musicEnabled = !g_musicEnabled;
    else if (row == 1) g_effectsEnabled = !g_effectsEnabled;
    else if (row == 2) g_soundVolume = (g_soundVolume + (direction >= 0 ? 1 : 2)) % 3;
    else return;

    applyAudioSettings();
    if (!saveSoundSettings())
        MessageBoxW(GetHWnd(), L"Could not save sound settings to settings.ini.",
                    L"IMPOSEVEL", MB_OK | MB_ICONWARNING);
}

static void gameSimUpdate(Runtime& r, bool keyLeft, bool keyRight, bool keyJump)
{
    const bool wasJumping = r.p.jumping;
    const bool wasDead = r.dead;
    const bool wasWon = r.won;
    unsigned char previousTState[MAX_TRIG];
    for (int i = 0; i < r.L->trigCount; ++i)
        previousTState[i] = r.tState[i];

    simUpdate(r, keyLeft, keyRight, keyJump);

    if (!wasJumping && r.p.jumping) sfx(L"jump");
    if (!wasDead && r.dead) sfx(L"death");
    for (int i = 0; i < r.L->trigCount; ++i)
        if (previousTState[i] == 0 && r.tState[i] == 1) sfx(L"trap");
    if (!wasWon && r.won) sfx(L"win");
}

static void drawDeathMarker()
{
    if (!g_hasDeathMarker) return;
    const int x = (int)g_deathMarkerX + g_shakeX;
    const int y = (int)g_deathMarkerY + g_shakeY;
    thickLine(x - 5, y - 5, x + 5, y + 5, RGB(255, 104, 112), 2);
    thickLine(x - 5, y + 5, x + 5, y - 5, RGB(255, 104, 112), 2);
    setlinestyle(PS_SOLID, 1);
}

static void drawFrame()
{
    const Runtime& r = g_rt;
    const Level&   L = *r.L;

    drawThemeBackground(g_level, r.frame);

    collectTells(r);

    for (int y = 0; y < ROWS; ++y)
        for (int x = 0; x < COLS; ++x)
        {
            const char c = tileAt(r, x, y);
            if (c == '.') continue;
            drawTile(x, y, c, r);
        }

    drawPlayVignette();

    // projectile lanes: warning marker + lane line while the ambush is armed
    for (int i = 0; i < L.trigCount; ++i)
    {
        const Trigger& t = L.trig[i];
        if (r.tState[i] != 1 || (t.effect != EF_BALL && t.effect != EF_ARROW)) continue;
        const int dirx = (t.arg > 0) ? 1 : -1;
        const int ex = (dirx > 0) ? 8 : SCREEN_W - 8;
        const int ey = ((t.effect == EF_BALL) ? t.r0 * TILE - 24 : t.r0 * TILE + 10) + g_shakeY;
        const bool hot = ((r.frame / 4) % 2) != 0;
        const COLORREF c = hot ? RGB(255, 86, 96) : RGB(255, 216, 168);
        setlinecolor(RGB(70, 34, 44));  line(0, ey, SCREEN_W, ey);              // lane line
        POINT p[3] = { {ex, ey - 14}, {ex, ey + 14}, {ex + dirx * 22, ey} };
        setfillcolor(c);  setlinecolor(c);  fillpolygon(p, 3);
        drawText(ex + dirx * 30 - (dirx < 0 ? 10 : 0), ey - 12, L"!", c, 22);
    }

    // flashing outline + bright cap on every armed trap
    for (int i = 0; i < g_tellCount; ++i)
    {
        const TellRect& tr = g_tell[i];
        const bool hot = ((g_rt.frame / 2) % 2) != 0;
        const int x0 = tr.c0 * TILE + g_shakeX, y0 = tr.r0 * TILE + g_shakeY;
        const int x1 = (tr.c1 + 1) * TILE + g_shakeX, y1 = (tr.r1 + 1) * TILE + g_shakeY;
        setlinecolor(hot ? RGB(255, 86, 96) : RGB(255, 216, 168));
        rectangle(x0 - 1, y0 - 1, x1 + 1, y1 + 1);
        rectangle(x0 - 2, y0 - 2, x1 + 2, y1 + 2);
        setfillcolor(hot ? RGB(255, 110, 110) : RGB(255, 226, 178));
        solidrectangle(x0, y0, x1, y0 + 2);
    }

    if (L.decoyTX >= 0) drawDoor(L.decoyTX, L.decoyTY, false);
    if (!r.exitHidden) drawDoor(r.exitX, r.exitY, true);
    drawBlocks(r);
    drawProjectiles(r);
    drawParticles();
    drawHero(r, g_freeze > 0);
    drawDeathMarker();
    drawHud();
    drawNarrator();

    if (g_deathMsgT > 0)
    {
        settextstyle(22, 0, L"Consolas");
        const int w = textwidth(g_deathMsg);
        const int x = SCREEN_W / 2 - w / 2;
        const int y = SCREEN_H / 2 - 70;
        setfillcolor(RGB(14, 18, 30));
        setlinecolor(RGB(60, 30, 36));
        solidrectangle(x - 16, y - 10, x + w + 16, y + 32);
        drawText(x, y, g_deathMsg, RGB(250, 150, 160), 22);
    }

    
}

// ---- pranks ----------------------------------------------------------------
static void drawPrankComplete()
{
    const int cx = SCREEN_W / 2, cy = SCREEN_H / 2 - 40;
    setfillcolor(RGB(18, 24, 38));
    setlinecolor(RGB(70, 84, 120));
    solidrectangle(cx - 220, cy - 60, cx + 220, cy + 70);
    drawText(cx, cy - 40, L"LEVEL COMPLETE", C_EXIT, 40, L"Consolas", true);
    drawText(cx, cy + 12, L"press SPACE to continue", C_DIM, 18, L"Consolas", true);
}

static void drawPrankCrash()
{
    setfillcolor(RGB(6, 8, 14));
    solidrectangle(0, 0, SCREEN_W, SCREEN_H);
    const int cx = SCREEN_W / 2, cy = SCREEN_H / 2;
    setfillcolor(RGB(28, 32, 44));
    setlinecolor(RGB(120, 130, 160));
    solidrectangle(cx - 250, cy - 90, cx + 250, cy + 90);
    setfillcolor(RGB(44, 50, 68));
    solidrectangle(cx - 250, cy - 90, cx + 250, cy - 56);
    drawText(cx - 236, cy - 84, L"imposevel.exe", C_TEXT, 18);
    drawText(cx, cy - 24, L"PLAYER SKILL NOT FOUND", C_ACCENT, 26, L"Consolas", true);
    drawText(cx, cy + 14, L"do not close this window", C_DIM, 16, L"Consolas", true);
    drawText(cx, cy + 52, L"press any key to continue", C_TEXT, 16, L"Consolas", true);
}

static void drawPrankWin()
{
    setbkcolor(RGB(8, 10, 16));
    cleardevice();
    for (int i = 0; i < 64; ++i)
    {
        setlinecolor(RGB(30 + (i * 7) % 36, 20, 18));
        line(0, i * 11, SCREEN_W, i * 11 - 140);
    }
    if (!g_prankJoke)
    {
        drawText(SCREEN_W / 2, 110, L"YOU WIN", C_EXIT, 76, L"Consolas", true);
        drawText(SCREEN_W / 2, 210, L"congratulations, you are the best at this game",
                 C_DIM, 20, L"Consolas", true);
        wchar_t buf[128];
        swprintf(buf, 128, L"DEATHS   %d", g_deaths);
        drawText(SCREEN_W / 2, 300, buf, C_TEXT, 34, L"Consolas", true);
        drawText(SCREEN_W / 2, 400, L"thank you for playing", C_DIM, 18, L"Consolas", true);
    }
    else
    {
        drawText(SCREEN_W / 2, 250, L"just kidding.", C_TEXT, 52, L"Consolas", true);
        drawText(SCREEN_W / 2, 330, L"there is one more room.", C_DIM, 22, L"Consolas", true);
    }
}

// ---- menu ------------------------------------------------------------------
static bool button(int cx, int cy, int w, int h, const wchar_t* label, bool selected, int slot)
{
    const bool hover = g_mouseX >= cx - w / 2 && g_mouseX <= cx + w / 2 &&
                       g_mouseY >= cy - h / 2 && g_mouseY <= cy + h / 2;
    const float target = (hover || selected) ? 1.0f : 0.0f;
    g_hover[slot] += (target - g_hover[slot]) * 0.25f;
    const float k = g_hover[slot];

    const int bgR = (int)(24 + k * 30), bgG = (int)(30 + k * 40), bgB = (int)(48 + k * 70);
    const int bdR = (int)(60 + k * 70), bdG = (int)(70 + k * 110), bdB = (int)(100 + k * 155);
    setfillcolor(RGB(bgR, bgG, bgB));
    setlinecolor(RGB(bdR, bdG, bdB));
    solidroundrect(cx - w / 2, (int)(cy - h / 2 - k * 2), cx + w / 2,
                   (int)(cy + h / 2 - k * 2), 10, 10);
    drawText(cx, (int)(cy - 14 - k * 2), label,
             (k > 0.35f) ? RGB(240, 248, 255) : C_DIM, 22, L"Consolas", true);
    return hover;
}

// ---- level select ----------------------------------------------------------
static const int LS_COLS = 5, LS_ROWS = 4;
static const int LS_TW = 140, LS_TH = 86, LS_GAP = 12;
static const int LS_X0 = (SCREEN_W - (LS_COLS * LS_TW + (LS_COLS - 1) * LS_GAP)) / 2;
static const int LS_Y0 = 82;

static const wchar_t* shortLevelName(int idx)
{
    static const wchar_t* names[tune::TOTAL_LEVELS] = {
        L"A NORMAL LEVEL", L"FLOOR IS A LIE", L"MIND THE GAP", L"REVERSE",
        L"THE CEILING", L"ANXIETY", L"HONEST LIES", L"HOLD THE DOOR",
        L"INVERSION", L"FINAL BETRAYAL"
    };
    return (idx >= 0 && idx < tune::TOTAL_LEVELS) ? names[idx] : L"";
}

static int levelSelectHit(int mx, int my)
{
    for (int i = 0; i < LS_COLS * LS_ROWS; ++i)
    {
        const int x = LS_X0 + (i % LS_COLS) * (LS_TW + LS_GAP);
        const int y = LS_Y0 + (i / LS_COLS) * (LS_TH + LS_GAP);
        if (mx >= x && mx <= x + LS_TW && my >= y && my <= y + LS_TH) return i;
    }
    return -1;
}

static void drawLevelSelect()
{
    setbkcolor(RGB(12, 16, 28));
    cleardevice();
    for (int i = 0; i < 46; ++i)
    {
        setlinecolor(RGB(22, 27, 42));
        line(i * 22, 0, i * 22 - 200, 240);
    }

    drawText(SCREEN_W / 2, 18, L"LEVEL SELECT", C_ACCENT, 36, L"Consolas", true);

    for (int i = 0; i < LS_COLS * LS_ROWS; ++i)
    {
        const int x = LS_X0 + (i % LS_COLS) * (LS_TW + LS_GAP);
        const int y = LS_Y0 + (i / LS_COLS) * (LS_TH + LS_GAP);
        const bool unlocked = i < tune::TOTAL_LEVELS;
        const bool hot = (i == g_levelSel);
        const COLORREF bg = !unlocked ? RGB(16, 20, 31)
                            : hot ? RGB(26, 34, 54) : RGB(20, 26, 44);
        const COLORREF border = hot ? C_ACCENT
                                : !unlocked ? RGB(42, 48, 66) : RGB(56, 66, 94);

        if (hot)
        {
            setfillcolor(!unlocked ? RGB(24, 28, 42) : RGB(36, 44, 68));
            setlinecolor(!unlocked ? RGB(54, 62, 84) : RGB(76, 88, 120));
            solidroundrect(x - 4, y - 4, x + LS_TW + 4, y + LS_TH + 4, 14, 14);
            setfillcolor(!unlocked ? RGB(28, 32, 48) : RGB(42, 52, 78));
            solidroundrect(x - 2, y - 2, x + LS_TW + 2, y + LS_TH + 2, 12, 12);
        }
        setfillcolor(bg);
        setlinecolor(border);
        setlinestyle(PS_SOLID, hot ? 2 : 1);
        solidroundrect(x, y, x + LS_TW, y + LS_TH, 10, 10);
        setlinestyle(PS_SOLID, 1);

        wchar_t num[8];
        swprintf(num, 8, L"%02d", i + 1);
        const COLORREF numCol = !unlocked ? RGB(58, 66, 86)
                                : hot ? RGB(245, 248, 255) : C_TEXT;
        drawText(x + 14, y + 10, num, numCol, 27, L"Consolas");

        if (unlocked)
        {
            drawText(x + 14, y + 49, shortLevelName(i), hot ? C_TEXT : C_DIM,
                     14, L"Consolas");
            if (g_cleared[i])
            {
                const int bx = x + LS_TW - 21, by = y + 21;
                setfillcolor(RGB(20, 44, 40));
                setlinecolor(C_SAFE);
                solidcircle(bx, by, 10);
                circle(bx, by, 10);
                setlinecolor(RGB(150, 236, 190));
                setlinestyle(PS_SOLID, 2);
                line(bx - 5, by, bx - 1, by + 4);
                line(bx - 1, by + 4, bx + 5, by - 3);
                setlinestyle(PS_SOLID, 1);
            }
        }
        else
        {
            const int lx = x + LS_TW / 2, ly = y + 56;
            setlinecolor(RGB(150, 164, 192));
            setlinestyle(PS_SOLID, 2);
            circle(lx, ly - 9, 7);
            setlinestyle(PS_SOLID, 1);
            setfillcolor(RGB(82, 98, 130));
            setlinecolor(RGB(168, 182, 208));
            solidroundrect(lx - 12, ly - 3, lx + 12, ly + 14, 4, 4);
            setfillcolor(RGB(30, 36, 54));
            solidcircle(lx, ly + 4, 2);
            solidrectangle(lx - 1, ly + 5, lx + 1, ly + 11);
        }
    }

    if (g_comingSoon > 0)
    {
        setfillcolor(RGB(36, 20, 30));
        setlinecolor(C_ACCENT);
        solidroundrect(SCREEN_W / 2 - 250, 474, SCREEN_W / 2 + 250, 514, 10, 10);
        drawText(SCREEN_W / 2, 482, L"LEVELS 11-20 - COMING SOON",
                 RGB(255, 196, 198), 21, L"Consolas", true);
    }

    drawText(SCREEN_W / 2, 522, L"ARROWS - move    ENTER / SPACE - select    ESC - menu",
             RGB(84, 94, 122), 14, L"Consolas", true);
    drawText(SCREEN_W / 2, 550, L"Pick your suffering.", C_DIM, 18,
             L"Consolas", true);
    drawText(SCREEN_W / 2, 578, L"HOLD <- -> to move | UP/SPACE jump | M mute | ESC back",
             C_DIM, 12, L"Consolas", true);
    drawSoundIcon();
}

static const int MENU_ITEM_Y[5] = { 270, 322, 374, 426, 478 };

static void drawMenu()
{
    setbkcolor(RGB(12, 16, 28));
    cleardevice();
    for (int i = 0; i < 46; ++i)
    {
        setlinecolor(RGB(22, 27, 42));
        line(i * 22, 0, i * 22 - 200, 240);
    }

    const int titleY = 64 + (int)(sinf(g_uiFrame * 0.035f) * 3.0f);
    drawText(SCREEN_W / 2, titleY - 2, L"IMPOSEVEL", RGB(108, 48, 70), 72, L"Consolas", true);
    drawText(SCREEN_W / 2, titleY, L"IMPOSEVEL", RGB(240, 92, 108), 70, L"Consolas", true);
    drawText(SCREEN_W / 2, 146, L"ten levels that hate you", C_DIM, 20, L"Consolas", true);
    drawSoundIcon();

    // fake difficulty row: all three start the same game
    const wchar_t* diff[3] = { L"EASY", L"NORMAL", L"SUFFER" };
    for (int i = 0; i < 3; ++i)
    {
        const int cx = SCREEN_W / 2 - 170 + i * 170;
        button(cx, 206, 150, 40, diff[i], g_difficulty == i, i);
    }
    static const wchar_t* labels[5] = {
        L"PLAY", L"LEVELS", L"HOW TO PLAY", L"SETTINGS", L"QUIT"
    };
    for (int i = 0; i < 5; ++i)
        button(SCREEN_W / 2, MENU_ITEM_Y[i], 260, 44, labels[i], g_menuSel == i, 3 + i);

    drawText(SCREEN_W / 2, 520, L"up / down + ENTER,  or click", RGB(84, 94, 122), 15,
             L"Consolas", true);
    drawText(SCREEN_W / 2, 540, L"A game by Md Asiful Alam Ornob", C_DIM, 13,
             L"Consolas", true);
    drawText(SCREEN_W / 2, 565, L"HOLD <- -> to move | UP/SPACE jump | M mute | ESC back",
             C_DIM, 12, L"Consolas", true);
}

static int settingsRowHit(int mx, int my)
{
    const int x = 150, y0 = 204, w = 500, h = 62, gap = 18;
    for (int i = 0; i < 3; ++i)
    {
        const int y = y0 + i * (h + gap);
        if (mx >= x && mx <= x + w && my >= y && my <= y + h) return i;
    }
    return -1;
}

static void drawSettings()
{
    setbkcolor(RGB(12, 16, 28));
    cleardevice();
    for (int i = 0; i < 46; ++i)
    {
        setlinecolor(RGB(22, 27, 42));
        line(i * 22, 0, i * 22 - 200, 240);
    }

    drawText(SCREEN_W / 2, 80, L"SOUND SETTINGS", C_ACCENT, 38, L"Consolas", true);
    static const wchar_t* labels[3] = { L"Music", L"Effects", L"Volume" };
    static const wchar_t* volumes[3] = { L"LOW", L"MEDIUM", L"HIGH" };
    const int x = 150, y0 = 204, w = 500, h = 62, gap = 18;
    for (int i = 0; i < 3; ++i)
    {
        const int y = y0 + i * (h + gap);
        const bool selected = i == g_settingsSel;
        setfillcolor(selected ? RGB(34, 44, 68) : RGB(20, 26, 44));
        setlinecolor(selected ? C_ACCENT : RGB(56, 66, 94));
        solidroundrect(x, y, x + w, y + h, 12, 12);
        drawText(x + 24, y + 19, labels[i], C_TEXT, 20, L"Consolas");
        const wchar_t* value = i == 0 ? (g_musicEnabled ? L"ON" : L"OFF")
                              : i == 1 ? (g_effectsEnabled ? L"ON" : L"OFF")
                                       : volumes[g_soundVolume];
        drawText(x + w - 80, y + 19, value, selected ? C_ACCENT : C_DIM,
                 20, L"Consolas", true);
    }
    drawText(SCREEN_W / 2, 472, L"UP / DOWN select    LEFT / RIGHT change    ENTER toggle",
             C_DIM, 15, L"Consolas", true);
    drawText(SCREEN_W / 2, 514, L"ESC - back", RGB(84, 94, 122), 15,
             L"Consolas", true);
}

static void drawHowTo()
{
    setbkcolor(RGB(12, 16, 28));
    cleardevice();
    const wchar_t* lines[] = {
        L"MOVE ......... A / D   or   LEFT / RIGHT",
        L"JUMP ......... W / UP / SPACE",
        L"               tap = short hop,  hold = full jump",
        L"",
        L"One touch kills you.  The level restarts instantly.",
        L"Every level is beatable.  Every level is a liar.",
        L"",
        L"Level 1 is honest.  It is the only honest thing here.",
        L"Anything that looks safe has been reviewed by me personally.",
    };
    drawText(SCREEN_W / 2, 74, L"HOW TO PLAY", C_TEXT, 40, L"Consolas", true);
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i)
        drawText(96, 160 + i * 34, lines[i], i == 4 ? C_ACCENT : C_DIM, 18);
    drawText(SCREEN_W / 2, 520, L"ENTER / ESC  -  back", RGB(84, 94, 122), 16,
             L"Consolas", true);
}

static void drawClearScreen()
{
    wchar_t buf[128];
    setfillcolor(RGB(16, 20, 30));
    solidrectangle(0, SCREEN_H / 2 - 90, SCREEN_W, SCREEN_H / 2 + 56);
    drawText(SCREEN_W / 2, SCREEN_H / 2 - 70, L"LEVEL CLEAR", C_EXIT, 50, L"Consolas", true);
    swprintf(buf, 128, L"this one was real. deaths so far: %d", g_deaths);
    drawText(SCREEN_W / 2, SCREEN_H / 2 - 6, buf, C_TEXT, 19, L"Consolas", true);
    drawText(SCREEN_W / 2, SCREEN_H / 2 + 24, L"ESC - level select",
             RGB(84, 94, 122), 15, L"Consolas", true);
}

static void drawWinScreen()
{
    wchar_t buf[128];
    setbkcolor(RGB(8, 10, 16));
    cleardevice();
    for (int i = 0; i < 64; ++i)
    {
        setlinecolor(RGB(30 + (i * 7) % 40, 20, 18));
        line(0, i * 11, SCREEN_W, i * 11 - 140);
    }
    setfillcolor(RGB(16, 22, 36));
    setlinecolor(RGB(76, 91, 124));
    solidroundrect(72, 48, SCREEN_W - 72, SCREEN_H - 48, 24, 24);
    setlinestyle(PS_SOLID, 2);
    setlinecolor(C_EXIT);
    roundrect(72, 48, SCREEN_W - 72, SCREEN_H - 48, 24, 24);
    setlinestyle(PS_SOLID, 1);

    drawText(SCREEN_W / 2, 78, L"FINAL VICTORY", C_ACCENT, 18, L"Consolas", true);
    drawText(SCREEN_W / 2, 112, L"YOU ACTUALLY WON", C_EXIT, 48, L"Consolas", true);
    drawText(SCREEN_W / 2, 174, L"ALL 10 LEVELS CLEARED", C_SAFE, 24, L"Consolas", true);
    drawText(SCREEN_W / 2, 210, L"You outlasted every lie. I owe you an apology.",
             C_DIM, 18, L"Consolas", true);

    swprintf(buf, 128, L"DEATHS   %d", g_deaths);
    drawText(SCREEN_W / 2, 278, buf, C_TEXT, 28, L"Consolas", true);

    const int secs = g_totalFrames / 62;
    swprintf(buf, 128, L"TIME     %d:%02d", secs / 60, secs % 60);
    drawText(SCREEN_W / 2, 318, buf, C_TEXT, 28, L"Consolas", true);

    const wchar_t* rank = (g_deaths < 60)   ? L"RANK:  SUSPICIOUSLY GOOD"
                        : (g_deaths < 200)  ? L"RANK:  STURDY"
                        : (g_deaths < 600)  ? L"RANK:  DEVOTED"
                        : (g_deaths < 1500) ? L"RANK:  IT'S A LIFESTYLE"
                                            : L"RANK:  THE LEVELS RESPECT YOU NOW";
    drawText(SCREEN_W / 2, 372, rank, C_ACCENT, 22, L"Consolas", true);
    drawText(SCREEN_W / 2, 462, L"ENTER / ESC - LEVEL SELECT      R - PLAY AGAIN", RGB(146, 158, 188), 16,
             L"Consolas", true);
}

static bool pollMouseClick()
{
    bool clicked = false;
    ExMessage m;
    while (peekmessage(&m, EX_MOUSE))
    {
        g_mouseX = m.x;
        g_mouseY = m.y;
        if (m.message == WM_LBUTTONDOWN) clicked = true;
    }
    return clicked;
}

static bool keyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

static bool demoAnyKeyDown()
{
    ExMessage m;
    while (peekmessage(&m, EX_KEY))
        if (m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) return true;
    return false;
}

static void beginDemoSegment()
{
    const DemoSegment& segment = g_demoSegments[g_demoSegment];
    g_demoSegmentFrame = 0;
    g_demoPause = 0;
    g_demoJumpHold = 0;
    g_demoEventCaptionFrames = 0;
    g_demoEventCaption = NULL;
    g_demoClearScreen = false;

    if (segment.kind == DEMO_MENU)
    {
        g_state = ST_MENU;
        g_menuSel = 0;
        g_narr.active = false;
        g_narrHasNext = false;
    }
    else if (segment.kind == DEMO_LEVEL_SELECT)
    {
        g_state = ST_LEVELS;
        g_levelSel = 1;
        g_narr.active = false;
        g_narrHasNext = false;
    }
    else if (segment.kind == DEMO_PLAY)
    {
        startLevel(segment.level - 1);
        g_narr.active = false;
        g_narrHasNext = false;
    }
    else
    {
        g_state = ST_WIN;
        g_narr.active = false;
        g_narrHasNext = false;
    }
}

static void demoInput(bool& keyLeft, bool& keyRight, bool& keyJump)
{
    keyLeft = g_rt.reverse > 0;
    keyRight = !keyLeft;
    keyJump = false;

    const int level = g_demoSegments[g_demoSegment].level;
    const float x = g_rt.p.x;
    bool jumpWindow = false;
    if (level == 1) jumpWindow = x >= 332.0f && x <= 352.0f;
    else if (level == 2) jumpWindow = x >= 292.0f && x <= 312.0f;
    else if (level == 3)
        jumpWindow = (x >= 158.0f && x <= 178.0f) ||
                     (x >= 262.0f && x <= 284.0f) ||
                     (x >= 445.0f && x <= 465.0f);
    else if (level == 4)
        jumpWindow = (x >= 150.0f && x <= 170.0f) ||
                     (x >= 265.0f && x <= 285.0f);
    else if (level == 7)
        jumpWindow = (x >= 62.0f && x <= 82.0f) ||
                     (x >= 330.0f && x <= 350.0f);
    else if (level == 10)
        jumpWindow = (x >= 72.0f && x <= 92.0f) ||
                     (x >= 250.0f && x <= 270.0f) ||
                     (x >= 450.0f && x <= 470.0f);

    if (g_rt.p.onGround && jumpWindow) g_demoJumpHold = 12;
    if (g_rt.p.onGround && g_demoJumpHold == 0)
    {
        for (int i = 0; i < g_rt.L->trigCount; ++i)
        {
            const Trigger& t = g_rt.L->trig[i];
            if (g_rt.tState[i] == 1 && (t.effect == EF_BALL || t.effect == EF_ARROW))
            {
                g_demoJumpHold = 12;
                break;
            }
        }
        for (int i = 0; i < tune::MAX_PROJ && g_demoJumpHold == 0; ++i)
        {
            const Proj& q = g_rt.pj[i];
            const bool coming = (q.vx > 0.0f && q.x < x) || (q.vx < 0.0f && q.x > x);
            if (q.on && coming && fabsf(q.x - x) < 140.0f) g_demoJumpHold = 12;
        }
    }
    if (g_demoJumpHold > 0)
    {
        keyJump = true;
        --g_demoJumpHold;
    }
}

static void drawDemoCaption()
{
    const wchar_t* caption = (g_demoEventCaptionFrames > 0 && g_demoEventCaption)
                           ? g_demoEventCaption
                           : g_demoSegments[g_demoSegment].caption;
    settextstyle(14, 0, L"Consolas");
    const int w = textwidth(caption);
    const int x = (SCREEN_W - w) / 2;
    const int y = SCREEN_H - 31;
    setfillcolor(RGB(8, 11, 20));
    setlinecolor(RGB(92, 104, 138));
    solidroundrect(x - 15, y - 5, x + w + 15, y + 21, 8, 8);
    drawText(SCREEN_W / 2, y, caption, C_TEXT, 14, L"Consolas", true);
}

static void demoPlayFrame()
{
    if (g_demoEventCaptionFrames > 0) --g_demoEventCaptionFrames;
    if (g_demoPause > 0)
    {
        --g_demoPause;
        g_freeze = g_demoPause;
        updateParticles();
        if (g_shakeX > 0) --g_shakeX; else if (g_shakeX < 0) ++g_shakeX;
        if (g_shakeY > 0) --g_shakeY; else if (g_shakeY < 0) ++g_shakeY;
        if (g_demoPause == 0)
        {
            g_demoClearScreen = false;
            restartLevel();
            g_narr.active = false;
            g_narrHasNext = false;
            g_demoJumpHold = 0;
        }
    }
    else if (g_prank == 3)
    {
        ++g_prankT;
        if (!g_prankJoke && g_prankT > 150)
        {
            g_prankJoke = true;
            narratorSay(L"Just kidding.");
        }
        if (g_prankT > 320) { g_prank = 0; g_prankT = 0; g_prankJoke = false; }
        gameSimUpdate(g_rt, false, false, false);
        ++g_totalFrames;
        updateParticles();
    }
    else
    {
        bool keyLeft, keyRight, keyJump;
        demoInput(keyLeft, keyRight, keyJump);
        unsigned char previousTState[MAX_TRIG];
        for (int i = 0; i < g_rt.L->trigCount; ++i)
            previousTState[i] = g_rt.tState[i];

        gameSimUpdate(g_rt, keyLeft, keyRight, keyJump);
        updateHero(g_rt);
        ++g_totalFrames;
        updateParticles();

        if (g_rt.shake > 0)
        {
            g_shakeX = (rand() % 2) ? g_rt.shake : -g_rt.shake;
            g_shakeY = (rand() % 2) ? g_rt.shake / 2 : -g_rt.shake / 2;
            g_rt.shake = 0;
        }
        if (g_rt.say >= 0)
        {
            if (g_rt.say < g_levels[g_level].sayCount)
                narratorSay(g_levels[g_level].say[g_rt.say]);
            g_rt.say = -1;
        }
        if (g_rt.prank > 0)
        {
            const int id = g_rt.prank;
            if (id >= 1 && id <= 3 && !g_prankSeen[id])
            {
                g_prank = id;
                g_prankT = 0;
                g_prankJoke = false;
                g_prankSeen[id] = true;
            }
            g_rt.prank = 0;
        }
        for (int i = 0; i < g_rt.L->trigCount; ++i)
        {
            const Trigger& trigger = g_rt.L->trig[i];
            if (previousTState[i] == 0 && g_rt.tState[i] == 1 &&
                (trigger.effect == EF_BALL || trigger.effect == EF_ARROW))
            {
                g_demoEventCaption = L"Ambush: warning, then escape";
                g_demoEventCaptionFrames = 120;
            }
        }

        if (g_rt.dead)
        {
            g_hasDeathMarker = true;
            g_deathMarkerX = g_rt.p.x + tune::PLAYER_W * 0.5f;
            g_deathMarkerY = g_rt.p.y + tune::PLAYER_H * 0.5f;
            g_shakeX = (rand() % 2) ? 3 : -3;
            g_shakeY = (rand() % 2) ? 2 : -2;
            ++g_deaths;
            ++g_levelDeaths;
            g_revealed = true;
            spawnBurst(g_rt.p.x + tune::PLAYER_W * 0.5f,
                       g_rt.p.y + tune::PLAYER_H * 0.5f, C_PLAYER, 14);
            wcsncpy(g_deathMsg, deathLineFor(g_deaths, g_levels[g_level]), 159);
            g_deathMsg[159] = 0;
            g_deathMsgT = 130;
            g_demoPause = tune::DEATH_FREEZE;
            g_freeze = g_demoPause;
        }
        else if (g_rt.won)
        {
            g_cleared[g_level] = true;
            g_demoClearScreen = true;
            g_demoPause = tune::CLEAR_FREEZE;
            g_freeze = g_demoPause;
        }
    }

    if (g_demoClearScreen)
    {
        drawFrame();
        drawClearScreen();
    }
    else if (g_prank == 3)
        drawPrankWin();
    else
    {
        drawFrame();
        if (g_prank == 1) drawPrankComplete();
    }
}

static void demoFrame()
{
    if (!g_demoStarted)
    {
        g_demoStarted = true;
        g_demoSegment = 0;
        g_deaths = 0;
        g_totalFrames = 0;
        memset(g_cleared, 0, sizeof(g_cleared));
        beginDemoSegment();
    }
    else if (!g_demoComplete &&
             g_demoSegmentFrame >= g_demoSegments[g_demoSegment].frames)
    {
        if (g_demoSegment + 1 < (int)(sizeof(g_demoSegments) / sizeof(g_demoSegments[0])))
        {
            ++g_demoSegment;
            beginDemoSegment();
        }
        else
            g_demoComplete = true;
    }

    const DemoSegment& segment = g_demoSegments[g_demoSegment];
    if (segment.kind == DEMO_MENU) drawMenu();
    else if (segment.kind == DEMO_LEVEL_SELECT) drawLevelSelect();
    else if (segment.kind == DEMO_PLAY) demoPlayFrame();
    else drawWinScreen();

    drawDemoCaption();
    drawTransition();
    if (!g_demoComplete) ++g_demoSegmentFrame;
}

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--demo") == 0) g_demoMode = true;
        else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) g_exitAfterFrames = atoi(argv[++i]);
        else if (strcmp(argv[i], "--shot") == 0 && i + 2 < argc)
        {
            g_shotLevel = atoi(argv[++i]);
            g_shotPath  = argv[++i];
            if (i + 1 < argc) g_shotFrames = atoi(argv[i + 1]);
        }
        else if (strcmp(argv[i], "--jumpshot") == 0 && i + 4 < argc)
        {
            g_shotLevel  = atoi(argv[++i]);
            g_shotPath   = argv[++i];
            g_shotFrames = atoi(argv[++i]);
            g_jumpAt     = atoi(argv[++i]);
        }
        else if (strcmp(argv[i], "--herosheet") == 0 && i + 1 < argc)
            g_sheetPath = argv[++i];
        else if (strcmp(argv[i], "--menushot") == 0 && i + 1 < argc)
        {
            g_menuShot = true;
            g_shotPath = argv[++i];
        }
        else if (strcmp(argv[i], "--levelselectshot") == 0 && i + 1 < argc)
        {
            g_levelSelectShot = true;
            g_shotPath = argv[++i];
        }
        else if (strcmp(argv[i], "--winshot") == 0 && i + 1 < argc)
        {
            g_winShot = true;
            g_shotPath = argv[++i];
        }
    }

    initializeSoundPaths();
    loadSoundSettings();
    if (g_demoMode) g_muted = true;
    srand((unsigned)time(NULL));
    buildAllLevels();
    resetLevel(g_rt, &g_levels[0]);

    initgraph(SCREEN_W, SCREEN_H);
    SetWindowText(GetHWnd(), L"IMPOSEVEL");
    if (!saveSoundSettings())
        MessageBoxW(GetHWnd(), L"Could not save sound settings to settings.ini.",
                    L"IMPOSEVEL", MB_OK | MB_ICONWARNING);
    if (!loadSoundEffects())
        MessageBoxW(GetHWnd(), L"Could not load one or more sound effects from sounds\\.",
                    L"IMPOSEVEL audio", MB_OK | MB_ICONWARNING);
    musicStart();
    setbkmode(TRANSPARENT);
    BeginBatchDraw();

    // Hero animation contact sheet.
    if (g_sheetPath)
    {
        renderHeroSheet(g_sheetPath);
        EndBatchDraw();
        closegraph();
        return 0;
    }

    // Menu capture for the README.
    if (g_menuShot)
    {
        g_mouseX = SCREEN_W / 2 - 170;   // hover on EASY so the hover effect shows
        g_mouseY = 206;
        drawMenu();
        FlushBatchDraw();
        wchar_t wpath[512];
        MultiByteToWideChar(CP_ACP, 0, g_shotPath, -1, wpath, 512);
        saveimage(wpath);
        EndBatchDraw();
        closegraph();
        return 0;
    }

    if (g_levelSelectShot)
    {
        g_state = ST_LEVELS;
        g_levelSel = 1;
        g_mouseX = g_mouseY = -1;
        g_cleared[0] = true;
        g_cleared[4] = true;
        drawLevelSelect();
        FlushBatchDraw();
        wchar_t wpath[512];
        MultiByteToWideChar(CP_ACP, 0, g_shotPath, -1, wpath, 512);
        saveimage(wpath);
        EndBatchDraw();
        closegraph();
        return 0;
    }

    if (g_winShot)
    {
        g_state = ST_WIN;
        g_deaths = 42;
        g_totalFrames = 62 * (6 * 60 + 17);
        drawWinScreen();
        FlushBatchDraw();
        wchar_t wpath[512];
        MultiByteToWideChar(CP_ACP, 0, g_shotPath, -1, wpath, 512);
        saveimage(wpath);
        EndBatchDraw();
        closegraph();
        return 0;
    }

    // Rendering-only mode used by the build script to make screenshots.
    if (g_shotLevel >= 0)
    {
        startLevel(g_shotLevel);
        for (int f = 0; f < g_shotFrames; ++f)
        {
            const bool jump = (g_jumpAt >= 0 && f >= g_jumpAt && f < g_jumpAt + 12);
            simUpdate(g_rt, false, true, jump);
            updateHero(g_rt);
        }
        g_narr.shown = (int)wcslen(g_narr.text);   // fully typed for screenshots
        g_narr.age = 8;
        drawFrame();
        FlushBatchDraw();
        wchar_t wpath[512];
        MultiByteToWideChar(CP_ACP, 0, g_shotPath, -1, wpath, 512);
        saveimage(wpath);
        EndBatchDraw();
        closegraph();
        return 0;
    }

    FrameLimiter limiter;
    bool running = true;

    while (running && IsWindow(GetHWnd()))
    {
        bool clicked = pollMouseClick();
        if (clicked && (g_state == ST_MENU || g_state == ST_LEVELS || g_state == ST_PLAY) &&
            soundIconHit(g_mouseX, g_mouseY))
        {
            toggleMasterMute();
            clicked = false;
        }
        const bool anyKey = keyDown(VK_RETURN) || keyDown(VK_SPACE) || keyDown(VK_ESCAPE) ||
                            keyDown('W') || keyDown('A') || keyDown('S') || keyDown('D');
        bool pressed[256] = {};
        const int tracked[] = { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT,
                                VK_RETURN, VK_SPACE, VK_ESCAPE, 'M' };
        for (int k : tracked)
        {
            const bool down = keyDown(k);
            pressed[k] = down && !g_prevKey[k];
            g_prevKey[k] = down;
        }

        if (g_demoMode)
        {
            if (demoAnyKeyDown()) { running = false; break; }
            if (g_exitAfterFrames > 0 && --g_exitAfterFrames == 0)
            {
                running = false;
                break;
            }
            ++g_uiFrame;
            demoFrame();
            FlushBatchDraw();
            limiter.wait(tune::FRAME_MS);
            continue;
        }

        if (pressed['M']) toggleMasterMute();

        if (g_exitAfterFrames > 0 && --g_exitAfterFrames == 0) running = false;
        ++g_uiFrame;

        // ---- menus ---------------------------------------------------------
        if (g_state == ST_MENU)
        {
            if (pressed[VK_UP])   g_menuSel = (g_menuSel + 4) % 5;
            if (pressed[VK_DOWN]) g_menuSel = (g_menuSel + 1) % 5;

            if (pressed[VK_RETURN] || clicked)
            {
                int choice = g_menuSel;
                if (clicked)
                {
                    choice = -1;
                    for (int b = 0; b < 3; ++b)
                    {
                        const int cx = SCREEN_W / 2 - 170 + b * 170;
                        if (g_mouseX > cx - 75 && g_mouseX < cx + 75 &&
                            g_mouseY > 186 && g_mouseY < 226) { g_difficulty = b; choice = 0; }
                    }
                    for (int b = 0; b < 5; ++b)
                    {
                        const int cy = MENU_ITEM_Y[b];
                        if (g_mouseX > SCREEN_W / 2 - 130 && g_mouseX < SCREEN_W / 2 + 130 &&
                            g_mouseY > cy - 22 && g_mouseY < cy + 22) choice = b;
                    }
                }
                if (choice == 0)
                {
                    g_deaths = 0; g_totalFrames = 0;
                    resetLevelOneTapHintRun();
                    startLevel(0);
                    g_deathMsgT = 0;
                }
                else if (choice == 1)
                {
                    g_state = ST_LEVELS;
                    g_comingSoon = 0;
                    g_lsMouseX = g_mouseX;
                    g_lsMouseY = g_mouseY;
                }
                else if (choice == 2) g_state = ST_HOW;
                else if (choice == 3)
                {
                    g_state = ST_SETTINGS;
                    g_settingsSel = 0;
                }
                else if (choice == 4) running = false;
            }
            drawMenu();
        }
        else if (g_state == ST_SETTINGS)
        {
            if (pressed[VK_ESCAPE])
            {
                g_state = ST_MENU;
                g_menuSel = 3;
            }
            else
            {
                if (pressed[VK_UP]) g_settingsSel = (g_settingsSel + 2) % 3;
                if (pressed[VK_DOWN]) g_settingsSel = (g_settingsSel + 1) % 3;
                if (pressed[VK_LEFT]) applySoundPreference(g_settingsSel, -1);
                if (pressed[VK_RIGHT]) applySoundPreference(g_settingsSel, 1);
                if (pressed[VK_RETURN] || pressed[VK_SPACE])
                    applySoundPreference(g_settingsSel, 1);
                if (clicked)
                {
                    const int row = settingsRowHit(g_mouseX, g_mouseY);
                    if (row >= 0)
                    {
                        g_settingsSel = row;
                        applySoundPreference(row, 1);
                    }
                }
            }
            drawSettings();
        }
        else if (g_state == ST_HOW)
        {
            if (pressed[VK_RETURN] || pressed[VK_ESCAPE] || clicked) g_state = ST_MENU;
            drawHowTo();
        }
        else if (g_state == ST_LEVELS)
        {
            if (g_comingSoon > 0) --g_comingSoon;
            if (g_mouseX != g_lsMouseX || g_mouseY != g_lsMouseY)
            {
                g_lsMouseX = g_mouseX;
                g_lsMouseY = g_mouseY;
                const int hit = levelSelectHit(g_mouseX, g_mouseY);
                if (hit >= 0) g_levelSel = hit;
            }

            if (pressed[VK_LEFT])  g_levelSel = (g_levelSel + 19) % 20;
            if (pressed[VK_RIGHT]) g_levelSel = (g_levelSel + 1) % 20;
            if (pressed[VK_UP])    g_levelSel = (g_levelSel + 15) % 20;
            if (pressed[VK_DOWN])  g_levelSel = (g_levelSel + 5) % 20;

            bool choose = pressed[VK_RETURN] || pressed[VK_SPACE];
            if (clicked)
            {
                const int hit = levelSelectHit(g_mouseX, g_mouseY);
                if (hit >= 0) { g_levelSel = hit; choose = true; }
            }

            if (pressed[VK_ESCAPE])
            {
                g_state = ST_MENU;
                g_menuSel = 1;
                g_comingSoon = 0;
            }
            else if (choose)
            {
                if (g_levelSel < tune::TOTAL_LEVELS)
                {
                    g_deaths = 0;
                    g_totalFrames = 0;
                    resetLevelOneTapHintRun();
                    startLevel(g_levelSel);
                    // Space / W / Up selected the level, not a jump.
                    g_rt.prevJump = keyDown(VK_SPACE) || keyDown(VK_UP) || keyDown('W');
                }
                else g_comingSoon = 120;
            }
            if (g_state == ST_LEVELS) drawLevelSelect();
        }
        // ---- playing -------------------------------------------------------
        else if (g_state == ST_PLAY)
        {
            if (pressed[VK_ESCAPE])
            {
                g_state = ST_LEVELS;
                g_levelSel = g_level;
                g_comingSoon = 0;
                g_lsMouseX = g_mouseX;
                g_lsMouseY = g_mouseY;
                drawLevelSelect();
                FlushBatchDraw();
                limiter.wait(tune::FRAME_MS);
                continue;
            }

            if (g_narr.active && (anyKey || clicked) && g_narr.shown < (int)wcslen(g_narr.text))
                g_narr.shown = (int)wcslen(g_narr.text);

            const bool rDown = keyDown('R'), nDown = keyDown('N'), pDown = keyDown('P');
            bool consumed = false;
            if (rDown && !g_prevR) { restartLevel(); showLevelIntro(); consumed = true; }
            if (nDown && !g_prevN) { startLevel(g_level + 1); consumed = true; }
            if (pDown && !g_prevP) { startLevel(g_level - 1); consumed = true; }
            g_prevR = rDown; g_prevN = nDown; g_prevP = pDown;
            if (consumed) { drawFrame(); FlushBatchDraw(); limiter.wait(tune::FRAME_MS); continue; }

            g_frame++;
            narratorTick();

            if (g_prank == 3)
            {
                g_prankT++;
                if (!g_prankJoke && g_prankT > 150) { g_prankJoke = true; narratorSay(L"Just kidding."); }
                if (g_prankT > 320) { g_prank = 0; g_prankT = 0; g_prankJoke = false; }
                gameSimUpdate(g_rt, false, false, false);   // the world keeps running
                g_totalFrames++;
                updateParticles();
                drawPrankWin();
                FlushBatchDraw();
                limiter.wait(tune::FRAME_MS);
                continue;
            }
            if (g_prank == 2)
            {
                g_prankT++;
                if ((anyKey && g_prankT > 30) || g_prankT > 200) { g_prank = 0; g_prankT = 0; }
                gameSimUpdate(g_rt, false, false, false);   // input is locked, physics is not
                g_totalFrames++;
                updateParticles();
                drawPrankCrash();
                FlushBatchDraw();
                limiter.wait(tune::FRAME_MS);
                continue;
            }

            if (g_freeze > 0)
            {
                g_freeze--;
                updateParticles();
                if (g_shakeX > 0) --g_shakeX; else if (g_shakeX < 0) ++g_shakeX;
                if (g_shakeY > 0) --g_shakeY; else if (g_shakeY < 0) ++g_shakeY;
                if (g_deathMsgT > 0) --g_deathMsgT;
                if (g_freeze == 0) { restartLevel(); showLevelIntro(); }
            }
            else
            {
                bool kl = keyDown(VK_LEFT)  || keyDown('A');
                bool kr = keyDown(VK_RIGHT) || keyDown('D');
                bool kj = keyDown(VK_UP)    || keyDown('W') || keyDown(VK_SPACE);

                gameSimUpdate(g_rt, kl, kr, kj);
                trackLevelOneMoveTaps(kl, kr);
                updateHero(g_rt);          // render-only hero animation and effects
                g_totalFrames++;
                updateParticles();

                // trap requests
                if (g_rt.shake > 0)
                {
                    g_shakeX = (rand() % 2) ? g_rt.shake : -g_rt.shake;
                    g_shakeY = (rand() % 2) ? g_rt.shake / 2 : -g_rt.shake / 2;
                    g_rt.shake = 0;
                }
                if (g_rt.say >= 0)
                {
                    if (g_rt.say < g_levels[g_level].sayCount)
                        narratorSay(g_levels[g_level].say[g_rt.say]);
                    g_rt.say = -1;
                }
                if (g_rt.prank > 0)
                {
                    const int id = g_rt.prank;
                    if (id >= 1 && id <= 3 && g_prankSeen[id])
                    {
                        // already shown on this level this session: skip the
                        // show, keep the trap that came with it
                    }
                    else
                    {
                        g_prank = id;
                        g_prankT = 0;
                        g_prankJoke = false;
                        if (id >= 1 && id <= 3) g_prankSeen[id] = true;
                    }
                    g_rt.prank = 0;
                }

                if (g_rt.dead)
                {
                    g_hasDeathMarker = true;
                    g_deathMarkerX = g_rt.p.x + tune::PLAYER_W * 0.5f;
                    g_deathMarkerY = g_rt.p.y + tune::PLAYER_H * 0.5f;
                    g_shakeX = (rand() % 2) ? 3 : -3;
                    g_shakeY = (rand() % 2) ? 2 : -2;
                    g_deaths++;
                    g_levelDeaths++;
                    if (!g_revealed) g_revealed = true;
                    spawnBurst(g_rt.p.x + tune::PLAYER_W / 2,
                               g_rt.p.y + tune::PLAYER_H / 2, C_PLAYER, 14);
                    wcsncpy(g_deathMsg, deathLineFor(g_deaths, g_levels[g_level]), 159);
                    g_deathMsgT = 130;
                    g_freeze = tune::DEATH_FREEZE;
                }
                else if (g_rt.won)
                {
                    beginTransition();
                    g_cleared[g_level] = true;
                    g_state = ST_CLEAR;
                    g_freeze = tune::CLEAR_FREEZE;
                }
            }
            drawFrame();
            if (g_prank == 1)   // fake "LEVEL COMPLETE" banner over live gameplay
            {
                g_prankT++;
                if (g_prankT > 150) { g_prank = 0; g_prankT = 0; }
                drawPrankComplete();
            }
        }
        // ---- level clear / win --------------------------------------------
        else if (g_state == ST_CLEAR)
        {
            if (pressed[VK_ESCAPE])
            {
                g_state = ST_LEVELS;
                g_levelSel = (g_level + 1 < tune::TOTAL_LEVELS) ? g_level + 1 : g_level;
                g_comingSoon = 0;
                g_lsMouseX = g_mouseX;
                g_lsMouseY = g_mouseY;
            }
            else
            {
                if (g_freeze > 0) --g_freeze;
                updateParticles();
                drawFrame();
                drawClearScreen();
                if (g_freeze == 0)
                {
                    if (g_level >= tune::TOTAL_LEVELS - 1)
                    {
                        g_state = ST_WIN;
                        beginTransition();
                    }
                    else startLevel(g_level + 1);
                }
            }
        }
        else if (g_state == ST_WIN)
        {
            if (keyDown('R'))
            {
                g_deaths = 0; g_totalFrames = 0;
                resetLevelOneTapHintRun();
                startLevel(0);
            }
            else if (pressed[VK_RETURN] || pressed[VK_ESCAPE])
            {
                g_state = ST_LEVELS;
                g_levelSel = g_level;
                g_comingSoon = 0;
                g_lsMouseX = g_mouseX;
                g_lsMouseY = g_mouseY;
            }
            if (g_state == ST_WIN) drawWinScreen();
        }

        drawTransition();
        FlushBatchDraw();
        limiter.wait(tune::FRAME_MS);
    }

    EndBatchDraw();
    closegraph();
    return 0;
}
#endif  // IMPOSEVEL_HEADLESS
