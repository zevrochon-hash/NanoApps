/*
 * game.c - Flying Gorilla (fan clone): rules, flight physics, jungle pillar
 * pairs, scoring, crash flow and the best-score save file.
 *
 * Tap to flap: each press sets the gorilla's upward speed. Gravity pulls it
 * down. Pillar pairs scroll left with a gap to fly through; passing a pair
 * scores one point and makes the next gaps a little tighter and faster.
 * Hitting a pillar or the ground crashes the gorilla: the best score is
 * saved and a tap restarts the run.
 */
#include "hb_sdk.h"
#include "game.h"
#include "sfx.h"
#include "music.h"

FgGame g_game;
static int s_down;                       /* finger was down on the last frame */

/* ---------- save file: 'F' 'G' 1, best score LE32, checksum ---------- */
static uint8_t save_checksum(const uint8_t *b)
{
    uint8_t s = 0x5au;
    for (int i = 0; i < SAVE_BYTES - 1; i++)
        s = (uint8_t)((s + (uint8_t)(b[i] ^ (uint8_t)(i * 29))) * 5u + 11u);
    return s;
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void game_save_best(void)
{
    uint8_t b[SAVE_BYTES];
    b[0] = 'F';
    b[1] = 'G';
    b[2] = 1;
    put_u32(b + 3, (uint32_t)g_game.best);
    b[SAVE_BYTES - 1] = save_checksum(b);
    hb_fs_write(SAVE_PATH, b, SAVE_BYTES);
}

static void load_best(void)
{
    uint8_t b[SAVE_BYTES];
    if (hb_fs_size(SAVE_PATH) != SAVE_BYTES) return;
    if (hb_fs_read(SAVE_PATH, b, SAVE_BYTES) != SAVE_BYTES) return;
    if (b[0] != 'F' || b[1] != 'G' || b[2] != 1) return;
    if (b[SAVE_BYTES - 1] != save_checksum(b)) return;
    uint32_t v = get_u32(b + 3);
    if (v > 999999u) return;
    g_game.best = (int)v;
}

/* ---------- helper math ---------- */
static int circle_rect(float cx, float cy, float r, float x0, float y0, float x1, float y1)
{
    float nx = cx < x0 ? x0 : (cx > x1 ? x1 : cx);
    float ny = cy < y0 ? y0 : (cy > y1 ? y1 : cy);
    float dx = cx - nx, dy = cy - ny;
    return dx * dx + dy * dy < r * r;
}

static uint32_t rng_next(void)
{
    uint32_t x = g_game.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_game.rng = x;
    return x;
}

/* ---------- obstacles ---------- */
static void spawn_obstacle(void)
{
    int slot = -1;
    for (int i = 0; i < MAX_OBST; i++)
        if (!g_game.ob[i].active) { slot = i; break; }
    if (slot < 0) return;
    float gap = g_game.gap;
    float lo = gap * 0.5f + GAP_MARGIN;
    float hi = (float)GROUND_Y - gap * 0.5f - GAP_MARGIN;
    float span = hi - lo;
    if (span < 1.0f) span = 1.0f;
    FgObstacle *o = &g_game.ob[slot];
    o->x = g_game.spawn_x;
    o->gap = gap;
    o->gap_y = lo + (float)(rng_next() % (uint32_t)span);
    o->scored = 0;
    o->active = 1;
}

/* ---------- flow ---------- */
void game_start_run(void)
{
    g_game.state = G_PLAY;
    g_game.gy = START_GY;
    g_game.vy = 0.0f;
    g_game.flap_ms = FLAP_ANIM_MS;
    g_game.speed = SPEED_START;
    g_game.gap = GAP_START;
    g_game.spawn_x = (float)FIRST_X;
    g_game.rng = 0x1a2b3c4du;
    g_game.score = 0;
    g_game.new_best = 0;
    g_game.dead_ms = 0;
    g_game.flash_ms = 0;
    for (int i = 0; i < MAX_OBST; i++) {
        g_game.ob[i].active = 0;
        g_game.ob[i].scored = 0;
    }
    music_play();
}

static void game_die(int on_ground)
{
    g_game.state = G_DEAD;
    g_game.dead_ms = 0;
    g_game.flash_ms = HIT_FLASH_MS;
    if (on_ground) {
        g_game.gy = (float)REST_GY;
        g_game.vy = 0.0f;
    }
    sfx_play(SFX_CRASH);
    if (g_game.score > g_game.best) {
        g_game.best = g_game.score;
        g_game.new_best = 1;
        game_save_best();
    } else {
        g_game.new_best = 0;
    }
    music_stop();
}

static void update_play(float dt, uint32_t dt_ms)
{
    g_game.flap_ms += dt_ms;
    if (g_game.flap_ms > FLAP_ANIM_MS) g_game.flap_ms = FLAP_ANIM_MS;

    /* flight */
    g_game.vy += GRAVITY * dt;
    if (g_game.vy > MAX_FALL) g_game.vy = MAX_FALL;
    g_game.gy += g_game.vy * dt;
    if (g_game.gy < CEIL_Y) {
        g_game.gy = CEIL_Y;
        if (g_game.vy < 0.0f) g_game.vy = 0.0f;
    }

    /* the world scrolls left */
    float step = g_game.speed * dt;
    g_game.scroll += step;
    g_game.spawn_x -= step;
    for (int i = 0; i < MAX_OBST; i++) {
        FgObstacle *o = &g_game.ob[i];
        if (!o->active) continue;
        o->x -= step;
        if (o->x + (float)PILLAR_W < -8.0f) { o->active = 0; continue; }
        if (!o->scored && o->x + (float)PILLAR_W < (float)GORILLA_X - GORILLA_HIT_R) {
            o->scored = 1;
            g_game.score++;
            g_game.speed = SPEED_START + (float)g_game.score * SPEED_ACC;
            if (g_game.speed > SPEED_MAX) g_game.speed = SPEED_MAX;
            g_game.gap = GAP_START - (float)g_game.score * GAP_SHRINK;
            if (g_game.gap < GAP_MIN) g_game.gap = GAP_MIN;
            sfx_play(SFX_POINT);
        }
    }
    if (g_game.spawn_x <= (float)FIRST_X) {
        spawn_obstacle();
        g_game.spawn_x += OBST_SPACING;
    }

    /* ground */
    if (g_game.gy + GORILLA_HIT_R >= (float)GROUND_Y) {
        game_die(1);
        return;
    }
    /* pillar pairs */
    float gx = (float)GORILLA_X, gy = g_game.gy, r = GORILLA_HIT_R;
    for (int i = 0; i < MAX_OBST; i++) {
        FgObstacle *o = &g_game.ob[i];
        if (!o->active) continue;
        float x0 = o->x, x1 = o->x + (float)PILLAR_W;
        if (gx + r <= x0 || gx - r >= x1) continue;
        float top = o->gap_y - o->gap * 0.5f;
        float bot = o->gap_y + o->gap * 0.5f;
        if (circle_rect(gx, gy, r, x0, 0.0f, x1, top) ||
            circle_rect(gx, gy, r, x0, bot, x1, (float)GROUND_Y)) {
            game_die(0);
            return;
        }
    }
}

static void update_dead(float dt, uint32_t dt_ms)
{
    g_game.dead_ms += dt_ms;
    if (g_game.flash_ms > dt_ms) g_game.flash_ms -= dt_ms; else g_game.flash_ms = 0;
    /* the gorilla drops to the ground and rests there */
    if (g_game.gy < (float)REST_GY) {
        g_game.vy += GRAVITY * dt;
        if (g_game.vy > MAX_FALL) g_game.vy = MAX_FALL;
        g_game.gy += g_game.vy * dt;
        if (g_game.gy >= (float)REST_GY) {
            g_game.gy = (float)REST_GY;
            g_game.vy = 0.0f;
        }
    }
}

void game_init(void)
{
    uint8_t *p = (uint8_t *)&g_game;
    for (unsigned i = 0; i < sizeof g_game; i++) p[i] = 0;
    g_game.state = G_TITLE;
    g_game.gy = 206.0f;
    g_game.last_ms = hb_time_uptime_ms();
    hb_fs_mkdir(DATA_DIR);
    load_best();
    s_down = 0;
}

/* One flap: set the upward speed and start the arm stroke. */
static void flap(void)
{
    g_game.vy = FLAP_V;
    g_game.flap_ms = 0;
    sfx_play(SFX_FLAP);
}

void game_touch(int down, int x, int y)
{
    (void)x;
    (void)y;
    int was = s_down;
    s_down = down ? 1 : 0;
    if (!down || was) return;            /* only a fresh press acts: no auto-repeat */
    if (g_game.state == G_TITLE) {
        game_start_run();
        flap();                          /* a run never starts in free fall */
    } else if (g_game.state == G_PLAY) {
        flap();
    } else if (g_game.dead_ms >= DEAD_PANEL_MS) {
        game_start_run();
        flap();
    }
}

void game_update(uint32_t now_ms)
{
    uint32_t dt_ms = now_ms - g_game.last_ms;
    g_game.last_ms = now_ms;
    if (dt_ms > 33u) dt_ms = 33u;
    float dt = (float)dt_ms * 0.001f;
    if (g_game.state == G_PLAY) {
        update_play(dt, dt_ms);
    } else if (g_game.state == G_DEAD) {
        update_dead(dt, dt_ms);
    } else {
        /* title screen: drift the scenery */
        g_game.scroll += 26.0f * dt;
        g_game.flash_ms = 0;
    }
}
