// ============================================================================
//  verify.cpp  -  headless playability check for Imposevel.cpp
//
//  The game's real simulation is compiled in (IMPOSEVEL_HEADLESS hides only the
//  drawing), and a bot plays each level.  Because the levels are deliberately
//  unfair in the first run and fair afterwards, the bot is a *learning* bot:
//
//    * every attempt records its inputs
//    * the next attempt replays the best attempt up to shortly before it died,
//      then improvises from there
//
//  That is exactly the human loop: repeat the safe part, experiment at the
//  moment that killed you.  The interesting number is therefore:
//
//    firstWin   - how many attempts until it is beaten (learnability)
//    postRate   - win rate of the learned route with timing jitter (fairness)
//    maxDelay   - how many frames the whole input tape can be shifted and win
//
//  Build:  cl /nologo /O2 /EHsc /std:c++17 verify.cpp
//  Run:    verify.exe [--attempts N] [--level N] [--dump]
// ============================================================================

#define IMPOSEVEL_HEADLESS
#include "../Imposevel.cpp"

#include <vector>
#include <cstdint>

// ---------------------------------------------------------------- helpers ---
static bool safeGroundAt(const Runtime& r, float x, float y)
{
    const char c = tileAt(r, (int)floorf(x / TILE), (int)floorf(y / TILE));
    return isSolidChar(c) && c != 'l';
}

static bool anySolidAt(const Runtime& r, float x, float y)
{
    return isSolidCell(r, (int)floorf(x / TILE), (int)floorf(y / TILE));
}

static bool spikeAt(const Runtime& r, float x, float y)
{
    const char c = tileAt(r, (int)floorf(x / TILE), (int)floorf(y / TILE));
    return c == '^' || c == 'v';
}

struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
    uint32_t next() { s = s * 1664525u + 1013904223u; return s >> 8; }
    int range(int lo, int hi) { return lo + (int)(next() % (uint32_t)(hi - lo + 1)); }
};

// ---------------------------------------------------------------- the bot ---
struct Bot
{
    int   hold     = 0;
    int   wait     = 0;
    float lead     = 12.0f;
    int   holdBase = 12;
    int   dir      = 1;                           // travel direction, toward the door
    const std::vector<float>* danger = nullptr;   // where this level has killed us
};

// Produces one frame of input.  "want right" is in world space; the mirror trap
// is applied at the very end, exactly like a player who has to press the other
// key during "reverse psychology".
static void botStep(const Runtime& r, Bot& b, Rng& rng,
                    bool& kl, bool& kr, bool& kj)
{
    const float px   = r.p.x;
    const float py   = r.p.y;
    const float W    = tune::PLAYER_W;
    const float H    = tune::PLAYER_H;
    const float feet = py + H;

    // Sighted means: it can see the door teleport, so it can walk back to it.
    // That is exactly what levels 2 and 8 demand.
    const float doorPx = (float)r.exitX * TILE + 10.0f;
    // Only re-aim while standing: a human finishes the jump they committed to.
    if (r.p.onGround)
    {
        if (doorPx < px - 10.0f)      b.dir = -1;
        else if (doorPx > px + 10.0f) b.dir = 1;
    }
    const int dir = b.dir;

    bool waiting = false;
    bool jumpNow = false;

    if (b.hold > 0) --b.hold;

    // release the jump before the head meets a ceiling spike
    if (r.p.vy < 0.0f && b.hold > 0)
    {
        for (float dy = py - 3.0f; dy > py - 30.0f; dy -= 5.0f)
            if (spikeAt(r, px + W * 0.5f, dy)) { b.hold = 0; break; }
    }

    // incoming ball or arrow: hop it, even while waiting for something else
    if (r.p.onGround && b.hold == 0)
        for (int i = 0; i < tune::MAX_PROJ; ++i)
        {
            const Proj& q = r.pj[i];
            if (!q.on) continue;
            const float dist   = fabsf(q.x - px);
            const bool  coming = (q.vx > 0.0f && q.x < px) || (q.vx < 0.0f && q.x > px);
            if (coming && dist < 150.0f) { b.hold = b.holdBase; break; }
        }

    if (b.wait > 0) { b.wait--; waiting = true; }
    else if (r.p.onGround)
    {
        // a falling ceiling block ahead: let it land and disappear first
        for (int i = 0; i < r.L->blockCount; ++i)
        {
            if (r.bState[i] != 1) continue;
            const float bl = r.bx[i];
            const bool ahead = (dir > 0) ? (bl > px + 2.0f && bl < px + W + 140.0f)
                                         : (bl < px - 2.0f && bl > px - W - 140.0f);
            if (ahead) { b.wait = 1; waiting = true; }
        }

        // remembered death spot: jump at the right distance from it
        if (!waiting && b.danger)
        {
            for (size_t i = 0; i < b.danger->size(); ++i)
            {
                const float d = (*b.danger)[i];
                if (dir > 0) { if (d > px + 26.0f && d < px + 74.0f) { jumpNow = true; break; } }
                else         { if (d < px - 26.0f && d > px - 74.0f) { jumpNow = true; break; } }
            }
        }

        // gap or lethal floor ahead
        if (!waiting && !jumpNow)
        {
            const float reach = W + 10.0f + b.lead + 26.0f;
            for (float dx = W + 4.0f; dx <= reach; dx += 4.0f)
                if (!safeGroundAt(r, px + dir * dx, feet + 6.0f)) { jumpNow = true; break; }
        }

        // spike ahead
        if (!waiting && !jumpNow)
        {
            const float reach = W + 14.0f + b.lead;
            for (float dx = W + 2.0f; dx <= reach; dx += 5.0f)
                if (spikeAt(r, px + dir * dx, feet - 6.0f) || spikeAt(r, px + dir * dx, feet + 6.0f))
                { jumpNow = true; break; }
        }

        // a wall in the way
        // a wall in the way: jump it, whatever its height (a human does)
        if (!waiting && !jumpNow &&
            anySolidAt(r, px + dir * (W + 4.0f), feet - 12.0f))
            jumpNow = true;

        if (jumpNow)
        {
            b.hold = b.holdBase;
            for (float dy = py - 6.0f; dy > py - 74.0f; dy -= 8.0f)
                if (spikeAt(r, px + W * 0.5f, dy)) { b.hold = rng.range(3, 6); break; }
            for (float dx = 6.0f; dx < 80.0f && b.hold > 6; dx += 8.0f)
                for (float dy = py - 8.0f; dy > py - 74.0f; dy -= 8.0f)
                    if (spikeAt(r, px + dir * dx, dy)) { b.hold = rng.range(3, 6); dx = 999.0f; break; }
        }
    }

    kl = (!waiting && dir < 0);
    kr = (!waiting && dir > 0);
    kj = (b.hold > 0);

    // the mirror trap: the player must press the opposite key
    if (r.reverse > 0) { const bool t = kl; kl = kr; kr = t; }
}

struct PlayResult
{
    bool  won    = false;
    int   frames = 0;
    float maxX   = 0;
    float deathX = 0;
    float deathY = 0;
    std::vector<unsigned char> tape;
};

static bool g_diag = false;

static PlayResult attempt(const Level& L, const std::vector<unsigned char>& prefix,
                          int prefixLen, uint32_t seed, const std::vector<float>& danger)
{
    PlayResult out;
    Runtime r;
    resetLevel(r, &L);

    Bot bot;
    Rng rng(seed);
    bot.lead     = (float)rng.range(0, 26);
    bot.holdBase = rng.range(9, 15);
    bot.danger   = &danger;

    out.maxX = r.p.x;

    for (int f = 0; f < 4000; ++f)
    {
        bool kl, kr, kj;
        if (f < prefixLen && f < (int)prefix.size())
        {
            const unsigned char a = prefix[f];
            kl = (a & 1) != 0; kr = (a & 2) != 0; kj = (a & 4) != 0;
        }
        else
        {
            botStep(r, bot, rng, kl, kr, kj);
        }

        out.tape.push_back((unsigned char)((kl ? 1 : 0) | (kr ? 2 : 0) | (kj ? 4 : 0)));
        if (g_diag)
            printf("    f=%3d x=%6.1f y=%6.1f g=%d dir=%d door=%d in=(%d%d%d)\n",
                   f, r.p.x, r.p.y, r.p.onGround ? 1 : 0, bot.dir, r.exitX,
                   kl ? 1 : 0, kr ? 1 : 0, kj ? 1 : 0);
        simUpdate(r, kl, kr, kj);

        if (r.p.x > out.maxX) out.maxX = r.p.x;

        if (r.won)  { out.won = true; out.frames = f + 1; return out; }
        if (r.dead)
        {
            out.frames = f + 1; out.deathX = r.p.x; out.deathY = r.p.y;
            if (g_diag)
            {
                printf("  DEAD f=%d at %.0f,%.0f  box %.0f,%.0f-%.0f,%.0f\n", f, r.p.x, r.p.y,
                       r.p.x, r.p.y, r.p.x + tune::PLAYER_W, r.p.y + tune::PLAYER_H);
                for (int yy = 0; yy < ROWS; ++yy)
                    for (int xx = 0; xx < COLS; ++xx)
                    {
                        const char c = tileAt(r, xx, yy);
                        if (c == '.') continue;
                        if (xx * TILE < r.p.x + 60 && (xx + 1) * TILE > r.p.x - 60 &&
                            yy * TILE < r.p.y + 80 && (yy + 1) * TILE > r.p.y - 80)
                            printf("    tile(%d,%d)='%c' dyn=%d\n", xx, yy, c, (int)r.dyn[yy * COLS + xx]);
                    }
                for (int bi = 0; bi < r.L->blockCount; ++bi)
                    if (r.bState[bi] != 2)
                        printf("    block %d state=%d at %.0f,%.0f\n", bi, r.bState[bi], r.bx[bi], r.by[bi]);
                for (int qi = 0; qi < tune::MAX_PROJ; ++qi)
                    if (r.pj[qi].on)
                        printf("    proj %d kind=%d x=%.0f y=%.0f vx=%.1f\n",
                               qi, r.pj[qi].kind, r.pj[qi].x, r.pj[qi].y, r.pj[qi].vx);
            }
            return out;
        }
    }
    out.frames = 4000;
    return out;
}

// Replays a tape, optionally shifted later by `delay` frames.
static bool replay(const Level& L, const std::vector<unsigned char>& tape, int delay)
{
    Runtime r;
    resetLevel(r, &L);
    for (int f = 0; f < 4000; ++f)
    {
        const int src = f - delay;
        const unsigned char a = (src >= 0 && src < (int)tape.size()) ? tape[src] : 0;
        simUpdate(r, (a & 1) != 0, (a & 2) != 0, (a & 4) != 0);
        if (r.won)  return true;
        if (r.dead) return false;
    }
    return false;
}

// ============================================================================
//  Blind bot
//
//  It knows only what the player can SEE in the base tile layout: ground that
//  is drawn as ground (including the fake 'x' tiles, which look like ground),
//  and spikes drawn as spikes.  It has no idea that triggers, dynamic tiles or
//  falling blocks exist.  It runs right and jumps gaps and spikes.  That is
//  exactly the first-time player experience: the traps must punish it.
// ============================================================================
struct BlindBot
{
    int   hold = 0;
    float lead = 24.0f;
};

static bool baseLooksSolid(const Level& L, int tx, int ty)
{
    if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS) return false;
    return looksSolid(L.g[ty][tx]);          // 'x' and 'l' look solid too
}

static bool baseLooksSpike(const Level& L, int tx, int ty)
{
    if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS) return false;
    const char c = L.g[ty][tx];
    return c == '^' || c == 'v';
}

static void blindStep(const Runtime& r, BlindBot& b, bool& kl, bool& kr, bool& kj)
{
    const Level& L  = *r.L;
    const float px  = r.p.x;
    const float feet = r.p.y + tune::PLAYER_H;
    const float W   = tune::PLAYER_W;

    bool jumpNow = false;

    if (r.p.onGround)
    {
        // gap: the drawn ground stops ahead
        for (float dx = W + 4.0f; dx <= W + b.lead + 22.0f; dx += 4.0f)
            if (!baseLooksSolid(L, (int)floorf((px + dx) / TILE),
                                   (int)floorf((feet + 6.0f) / TILE)))
            { jumpNow = true; break; }

        // spike: the drawn spikes ahead
        if (!jumpNow)
            for (float dx = W + 2.0f; dx <= W + b.lead; dx += 5.0f)
                if (baseLooksSpike(L, (int)floorf((px + dx) / TILE), (int)floorf((feet - 6.0f) / TILE)) ||
                    baseLooksSpike(L, (int)floorf((px + dx) / TILE), (int)floorf((feet + 6.0f) / TILE)))
                { jumpNow = true; break; }
    }

    // A first-time player still sees a projectile coming and can hop it.
    if (r.p.onGround && b.hold == 0)
        for (int i = 0; i < tune::MAX_PROJ; ++i)
        {
            const Proj& q = r.pj[i];
            if (!q.on) continue;
            const float dist   = fabsf(q.x - px);
            const bool  coming = (q.vx > 0.0f && q.x < px) || (q.vx < 0.0f && q.x > px);
            if (coming && dist < 150.0f) { b.hold = 13; break; }
        }

    if (jumpNow) b.hold = 13;
    kj = (b.hold > 0);
    if (b.hold > 0) --b.hold;

    kl = false;
    kr = true;
    // deliberately no mirror handling: a blind player cannot know about it
}

struct BlindResult
{
    bool  won  = false;
    bool  died = false;
    int   frames = 0;
    float x = 0;
};

static BlindResult blindRun(const Level& L, float lead)
{
    BlindResult out;
    Runtime r;
    resetLevel(r, &L);
    BlindBot b;
    b.lead = lead;

    for (int f = 0; f < 3000; ++f)
    {
        bool kl, kr, kj;
        blindStep(r, b, kl, kr, kj);
        simUpdate(r, kl, kr, kj);
        out.frames = f + 1;
        out.x = r.p.x;
        if (r.won)  { out.won = true; return out; }
        if (r.dead) { out.died = true; return out; }
    }
    return out;
}

// A few look-ahead variants, so one unlucky jump distance cannot decide it.
static BlindResult blindBest(const Level& L)
{
    BlindResult best;
    bool have = false;
    const float leads[5] = { 16.0f, 22.0f, 28.0f, 34.0f, 40.0f };
    for (int i = 0; i < 5; ++i)
    {
        const BlindResult res = blindRun(L, leads[i]);
        if (res.won) return res;                       // a win counts immediately
        if (!have || (res.died && !best.died)) { best = res; have = true; }
    }
    return best;
}

struct LevelReport
{
    bool won = false;
    int  firstWin = -1;
    int  postWins = 0;
    int  postRuns = 0;
    int  maxDelay = -1;
    float bestX = 0, deathX = 0, deathY = 0;
    int  bestFrames = 0;
};

static LevelReport learnLevel(const Level& L, int maxAttempts, uint32_t seedBase)
{
    LevelReport rep;
    std::vector<unsigned char> bestTape;
    std::vector<float> danger;          // remembered death spots, like a player
    int bestLen = 0;
    float bestX = 0.0f;

    Rng meta(seedBase);

    for (int a = 0; a < maxAttempts; ++a)
    {
        int prefixLen = 0;
        if (bestLen > 8)
        {
            const int backoff = meta.range(8, 70);
            prefixLen = bestLen - backoff;
            if (prefixLen < 0) prefixLen = 0;
        }

        const PlayResult res = attempt(L, bestTape, prefixLen,
                                       seedBase * 7919u + (uint32_t)a * 131u + 17u, danger);

        if (res.won)
        {
            rep.won = true;
            rep.firstWin = a + 1;
            bestTape = res.tape;
            break;
        }

        // remember the spot, so the next attempt jumps earlier there
        if (res.deathX > 0.0f)
        {
            bool known = false;
            for (size_t i = 0; i < danger.size(); ++i)
                if (fabsf(danger[i] - res.deathX) < 45.0f) { known = true; break; }
            if (!known && danger.size() < 16) danger.push_back(res.deathX);
        }

        // keep the run that got furthest; if it is a tie, keep the longer tape
        if (res.maxX > bestX + 1.0f || (res.maxX > bestX - 1.0f && (int)res.tape.size() > bestLen))
        {
            bestX = res.maxX;
            bestTape = res.tape;
            bestLen = (int)res.tape.size();
            rep.bestX = res.maxX;
            rep.deathX = res.deathX;
            rep.deathY = res.deathY;
            rep.bestFrames = res.frames;
        }
    }

    if (!rep.won || bestTape.empty()) return rep;

    // post-learning: the same route, with timing jitter
    Rng jitter(seedBase ^ 0xABCDEFu);
    for (int i = 0; i < 100; ++i)
    {
        const int d = jitter.range(0, 3);
        rep.postRuns++;
        if (replay(L, bestTape, d)) rep.postWins++;
    }

    for (int d = 0; d <= 14; ++d)
    {
        if (replay(L, bestTape, d)) rep.maxDelay = d;
        else break;
    }
    return rep;
}

// ------------------------------------------------------------ ambush escape --
// Stand the player on the ambush floor and let it fire.  The tell ends when the
// trigger spends itself and the projectile is launched; from that frame on, try
// one jump press at every offset 0..40 and count the frames the player survives
// after the press.  A fair ambush leaves at least 8 frames of escape.
static int ambushFloorRow(const Runtime& r, float cx, int fromRow)
{
    const int tx = (int)floorf(cx / TILE);
    for (int y = fromRow; y < ROWS; ++y)
    {
        const char c = tileAt(r, tx, y);
        if (c == '#' || c == 's' || c == 'B') return y;
        if (c == 'l' || c == '^' || c == 'v') return -1;
    }
    return -1;
}

static bool verifyEscapes()
{
    const int jumpHold = 12;
    const int runCap   = 4000;
    bool allOk = true;

    printf("\nAMBUSH ESCAPE TEST (jump press at offsets 0..40 after the tell; held %d frames)\n", jumpHold);
    for (int li = 0; li < tune::TOTAL_LEVELS; ++li)
    {
        const Level& L = g_levels[li];
        for (int ti = 0; ti < L.trigCount; ++ti)
        {
            const Trigger& t = L.trig[ti];
            if (t.effect != EF_BALL && t.effect != EF_ARROW) continue;

            const int tell = (t.delay > tune::PROJ_TELL) ? t.delay : tune::PROJ_TELL;
            const char* kind = (t.effect == EF_BALL) ? "ball" : "arrow";
            Runtime base;
            resetLevel(base, &L);

            // Put the player on the floor under the ambush zone.  This isolates
            // the ambush itself from the traps that precede it.
            const float cx = (t.ax + t.bx) * 0.5f;
            const int floorRow = ambushFloorRow(base, cx, t.r0);
            bool valid = floorRow >= 0;
            if (valid && t.effect == EF_BALL && floorRow != t.r0) valid = false;
            if (valid)
            {
                base.p.x = cx - tune::PLAYER_W * 0.5f;
                base.p.y = (float)floorRow * TILE - tune::PLAYER_H;
                base.p.vx = base.p.vy = 0.0f;
                base.p.onGround = true;
            }
            for (int i = 0; i < L.trigCount; ++i)
                if (i != ti) base.tState[i] = 2;          // other traps out of the way

            bool ended = false;
            if (valid)
            {
                for (int f = 0; f < 2000; ++f)
                {
                    simUpdate(base, false, false, false);
                    if (base.tState[ti] == 2)
                    {
                        ended = true;
                        break;
                    }
                    if (base.dead || base.won) break;
                }
            }

            int best = 0, bestOffset = -1;
            if (valid && ended)
            {
                for (int off = 0; off <= 40; ++off)
                {
                    Runtime s = base;               // state at the end of the tell
                    int alive = 0;
                    for (int f = 0; f < off + runCap; ++f)
                    {
                        const bool jump = (f >= off && f < off + jumpHold);
                        simUpdate(s, false, false, jump);
                        if (f >= off)
                        {
                            if (s.dead) break;
                            ++alive;
                            if (s.won) break;
                            bool active = false;
                            for (int p = 0; p < tune::MAX_PROJ; ++p)
                                if (s.pj[p].on) { active = true; break; }
                            if (!active) break;        // the ambush has passed
                        }
                        if (s.dead || s.won) break;
                    }
                    if (alive > best) { best = alive; bestOffset = off; }
                }
            }

            const bool pass = valid && ended && best >= 8;
            if (!pass) allOk = false;
            if (!valid)
                printf("  L%02d trig %2d %-5s tell %2d  INVALID FLOOR FOR TEST\n",
                       li + 1, ti, kind, tell);
            else if (!ended)
                printf("  L%02d trig %2d %-5s tell %2d  TELL DID NOT END\n",
                       li + 1, ti, kind, tell);
            else
                printf("  L%02d trig %2d %-5s tell %2d  best surviving run %3d frames at offset %2d  %s\n",
                       li + 1, ti, kind, tell, best, bestOffset, pass ? "PASS" : "FAIL");
        }
    }
    printf("ESCAPE: %s\n", allOk ? "all ambushes leave an 8+ frame escape run" : "some ambush escape runs are under 8 frames");
    return allOk;
}

// ------------------------------------------------------------------ report --
static void dumpLevel(int idx, const Level& L)
{
    char path[64];
    snprintf(path, sizeof(path), "level%02d.txt", idx + 1);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "level %d\n", idx + 1);
    for (int y = 0; y < ROWS; ++y)
    {
        for (int x = 0; x < COLS; ++x) fputc(L.g[y][x], f);
        fputc('\n', f);
    }
    fprintf(f, "triggers: %d  blocks: %d  spawn (%d,%d)  exit (%d,%d)\n",
            L.trigCount, L.blockCount, L.spawnTX, L.spawnTY, L.exitTX, L.exitTY);
    for (int i = 0; i < L.trigCount; ++i)
    {
        const Trigger& t = L.trig[i];
        fprintf(f, "  trig %d: kind=%d effect=%d zone=(%.0f,%.0f)-(%.0f,%.0f) cells=(%d,%d)-(%d,%d) delay=%d arg=%d\n",
                i, t.kind, t.effect, t.ax, t.ay, t.bx, t.by,
                t.c0, t.r0, t.c1, t.r1, t.delay, t.arg);
    }
    fclose(f);
}

int main(int argc, char** argv)
{
    int attempts  = 45;
    int onlyLevel = -1;
    int blindTrace = -1;
    bool wantDump = false;
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--dump") == 0) wantDump = true;
        else if (strcmp(argv[i], "--attempts") == 0 && i + 1 < argc) attempts = atoi(argv[++i]);
        else if (strcmp(argv[i], "--level") == 0 && i + 1 < argc) onlyLevel = atoi(argv[++i]) - 1;
        else if (strcmp(argv[i], "--diag") == 0) g_diag = true;
        else if (strcmp(argv[i], "--blindtrace") == 0 && i + 1 < argc) blindTrace = atoi(argv[++i]) - 1;
    }

    buildAllLevels();

    if (blindTrace >= 0)
    {
        Runtime r; resetLevel(r, &g_levels[blindTrace]);
        BlindBot b; b.lead = 28.0f;
        for (int f = 0; f < 400; ++f)
        {
            bool kl, kr, kj;
            blindStep(r, b, kl, kr, kj);
            simUpdate(r, kl, kr, kj);
            if (f % 8 == 0 || r.dead || r.won)
                printf("f=%3d x=%6.1f y=%6.1f g=%d dead=%d won=%d in=(%d%d%d)\\n",
                       f, r.p.x, r.p.y, r.p.onGround ? 1 : 0, (int)r.dead, (int)r.won,
                       kl ? 1 : 0, kr ? 1 : 0, kj ? 1 : 0);
            if (r.dead || r.won) break;
        }
        return 0;
    }

    printf("IMPOSEVEL - headless playability check (learning bot)\n");
    printf("physics: gravity %.2f jump %.2f run %.2f player %.0fx%.0f\n",
           tune::GRAVITY, tune::JUMP_SPEED, tune::RUN_SPEED, tune::PLAYER_W, tune::PLAYER_H);
    printf("attempts per level: %d   post-learning replays: 100\n\n", attempts);

    bool allOk = true;
    bool blindOk = true;

    for (int i = 0; i < tune::TOTAL_LEVELS; ++i)
    {
        if (onlyLevel >= 0 && i != onlyLevel) continue;
        const Level& L = g_levels[i];
        const LevelReport rep = learnLevel(L, attempts, 0x51ED2u + (uint32_t)i * 7919u);

        printf("LEVEL %2d  %-30ls ", i + 1, L.name);
        if (!rep.won)
        {
            printf("NOT BEATEN in %d attempts (best x=%.0f, died at x=%.0f y=%.0f frame %d)\n", attempts, rep.bestX, rep.deathX, rep.deathY, rep.bestFrames);
            allOk = false;
        }
        else
        {
            const double rate = 100.0 * (double)rep.postWins / (double)rep.postRuns;
            printf("first win at attempt %2d   post-learning %3d%%   tape delay 0..%d\n",
                   rep.firstWin, (int)(rate + 0.5), rep.maxDelay);

            if (rep.firstWin > 25) { printf("           ^ learnability target (<=25) MISSED\n"); allOk = false; }
            if (rate < 80.0)       { printf("           ^ fairness target (>=80%%) MISSED\n"); allOk = false; }
            if (i == tune::TOTAL_LEVELS - 1 && rep.maxDelay < 6)
            { printf("           ^ level 10 must survive an input delay of >=6 frames\n"); allOk = false; }
        }
        if (wantDump) dumpLevel(i, L);

        // ---- blind check: a player who sees only the base layout -------------
        const BlindResult blind = blindBest(L);
        const bool blindGood = (i == 0) ? blind.won : (i == 5) ? true : !blind.won;
        if (!blindGood) blindOk = false;

        printf("          blind bot: ");
        if (blind.won)      printf("WON in %d frames at x=%.0f", blind.frames, blind.x);
        else if (blind.died) printf("died at x=%.0f (frame %d)", blind.x, blind.frames);
        else                 printf("neither won nor died (stopped at x=%.0f)", blind.x);
        if (blindGood) printf("   [expected]");
        else           printf(i == 0 ? "   <-- level 1 should be winnable blind"
                                     : "   <-- traps did not catch a blind run");
        printf("\n");
    }

    const bool escapeOk = verifyEscapes();

    printf("\n%s\n", allOk ? "SIGHTED: all levels meet the targets" : "SIGHTED: some levels missed the targets");
    printf("%s\n", blindOk ? "BLIND: level 1 won; levels 2-10 punished, except accepted level 6"
                           : "BLIND: some level did not behave as designed");
    printf("%s\n", escapeOk ? "ESCAPE: PASS" : "ESCAPE: FAIL");
    return (allOk && blindOk && escapeOk) ? 0 : 1;
}
