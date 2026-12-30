/*
 * game.c - Super Monkey Ball (fan clone): rules, ball physics, stage flow,
 * joystick input and the best-score save file.
 *
 * The ball rolls on a floating tile stage. Drag on the screen to tilt: the
 * ball speeds up in the drag direction, slows with drag, bounces off the
 * bumper pillars and falls when its center leaves the floor. Bananas give
 * 10 points each; the goal ring gives 50 (+20 for every banana). A fall puts
 * the ball back at the start and returns the bananas of that attempt.
 */
#include "hb_sdk.h"
#include "game.h"
#include "stage.h"
#include "sfx.h"
#include "music.h"

MbGame g_game;

static uint32_t s_last_bump;

/* Newton square root for the few places that need one. */
static float fsqrt(float x)
{
    if (x <= 0.0f) return 0.0f;
    float y = x;
    for (int i = 0; i < 10; i++) y = 0.5f * (y + x / y);
    return y;
}

static void copy_str(char *dst, int cap, const char *src)
{
    int i = 0;
    while (i < cap - 1 && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

/* ---------- save file: 'M' 'B' 1, best score LE32, checksum ---------- */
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

void game_save_best(void)
{
    uint8_t b[SAVE_BYTES];
    b[0] = 'M';
    b[1] = 'B';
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
    if (b[0] != 'M' || b[1] != 'B' || b[2] != 1) return;
    if (b[SAVE_BYTES - 1] != save_checksum(b)) return;
    uint32_t v = get_u32(b + 3);
    if (v > 999999u) return;
    g_game.best = (int)v;
}

/* ---------- stage setup ---------- */
void game_setup_stage(int idx)
{
    if (idx < 0) idx = 0;
    if (idx >= STAGE_COUNT) idx = STAGE_COUNT - 1;
    const MbStage *s = stage_get(idx);
    g_game.stage = idx;
    g_game.nb = 0;
    g_game.np = 0;
    g_game.bananas_taken = 0;
    g_game.attempt_score = 0;
    g_game.falling = 0;
    g_game.cleared = 0;
    g_game.cleared_ms = 0;
    g_game.vx = 0;
    g_game.vy = 0;
    g_game.z = 0;
    g_game.vz = 0;
    g_game.start_x = 0;
    g_game.start_y = 0;
    g_game.goal_x = 0;
    g_game.goal_y = -100;
    g_game.has_goal = 0;
    for (int gy = 0; gy < s->rows; gy++) {
        for (int gx = 0; gx < STAGE_COLS; gx++) {
            char ch = stage_cell(s, gx, gy);
            float wx = stage_cx(s, gx);
            float wy = (float)gy;
            if (ch == 'S') {
                g_game.start_x = wx;
                g_game.start_y = wy;
            } else if (ch == 'G') {
                g_game.goal_x = wx;
                g_game.goal_y = wy;
                g_game.has_goal = 1;
            } else if (ch == 'B') {
                if (g_game.nb < MAX_BANANAS) {
                    g_game.banana[g_game.nb].x = wx;
                    g_game.banana[g_game.nb].y = wy;
                    g_game.banana[g_game.nb].taken = 0;
                    g_game.nb++;
                }
            } else if (ch == 'P') {
                if (g_game.np < MAX_PILLARS) {
                    g_game.pillar[g_game.np].x = wx;
                    g_game.pillar[g_game.np].y = wy;
                    g_game.np++;
                }
            }
        }
    }
    g_game.banana_total = g_game.nb;
    g_game.px = g_game.start_x;
    g_game.py = g_game.start_y;
    copy_str(g_game.popup, (int)sizeof g_game.popup, s->name);
    g_game.popup_until = g_game.now_ms + 1400u;
}

void game_init(void)
{
    uint8_t *p = (uint8_t *)&g_game;
    for (unsigned i = 0; i < sizeof g_game; i++) p[i] = 0;
    s_last_bump = 0;
    g_game.state = G_TITLE;
    g_game.now_ms = hb_time_uptime_ms();
    g_game.last_ms = g_game.now_ms;
    hb_fs_mkdir(DATA_DIR);
    load_best();
    game_setup_stage(0);
    g_game.popup_until = 0;
}

void game_start_run(void)
{
    g_game.score = 0;
    g_game.run_ms = 0;
    g_game.new_best = 0;
    g_game.toast[0] = 0;
    g_game.joy_active = 0;
    g_game.joy_dx = 0;
    g_game.joy_dy = 0;
    g_game.state = G_PLAY;
    game_setup_stage(0);
    music_play();
}

static void finish_run(void)
{
    g_game.state = G_DONE;
    g_game.popup[0] = 0;
    g_game.toast[0] = 0;
    if (g_game.score > g_game.best) {
        g_game.best = g_game.score;
        g_game.new_best = 1;
        game_save_best();
    } else {
        g_game.new_best = 0;
    }
    music_stop();
}

static void start_fall(void)
{
    g_game.falling = 1;
    g_game.z = 0;
    g_game.vz = 0;
    copy_str(g_game.toast, (int)sizeof g_game.toast, "FALL!");
    g_game.toast_until = g_game.now_ms + 950u;
    sfx_play(SFX_FALL);
}

static void respawn(void)
{
    g_game.falling = 0;
    g_game.px = g_game.start_x;
    g_game.py = g_game.start_y;
    g_game.vx = 0;
    g_game.vy = 0;
    g_game.z = 0;
    g_game.vz = 0;
    g_game.score -= g_game.attempt_score;
    g_game.attempt_score = 0;
    g_game.bananas_taken = 0;
    for (int i = 0; i < g_game.nb; i++) g_game.banana[i].taken = 0;
    copy_str(g_game.toast, (int)sizeof g_game.toast, "TRY AGAIN!");
    g_game.toast_until = g_game.now_ms + 950u;
}

static void on_goal(void)
{
    int all = g_game.bananas_taken >= g_game.banana_total;
    g_game.cleared = 1;
    g_game.cleared_ms = 0;
    g_game.vx = 0;
    g_game.vy = 0;
    g_game.z = 0;
    g_game.vz = 0;
    g_game.score += all ? 70 : 50;
    copy_str(g_game.popup, (int)sizeof g_game.popup, all ? "ALL BANANAS! +70" : "GOAL! +50");
    g_game.popup_until = g_game.now_ms + 1100u;
    copy_str(g_game.toast, (int)sizeof g_game.toast, "");
    sfx_play(SFX_GOAL);
}

/* ---------- input ---------- */
void game_touch(int down, int x, int y)
{
    if (g_game.state == G_TITLE) {
        if (down) game_start_run();
        return;
    }
    if (g_game.state == G_DONE) {
        if (down) game_start_run();
        return;
    }
    /* G_PLAY: drag anywhere to tilt the stage */
    if (down) {
        if (!g_game.joy_active) {
            /* keep the stick ring on screen (and below the HUD) so that full
               tilt is reachable from a press near any screen edge */
            if (x < JOY_R + 2) x = JOY_R + 2;
            if (x > SCREEN_W - JOY_R - 2) x = SCREEN_W - JOY_R - 2;
            if (y < JOY_R + 24) y = JOY_R + 24;
            if (y > SCREEN_H - JOY_R - 2) y = SCREEN_H - JOY_R - 2;
            g_game.joy_active = 1;
            g_game.joy_x0 = x;
            g_game.joy_y0 = y;
            g_game.joy_dx = 0;
            g_game.joy_dy = 0;
        } else {
            int dx = x - g_game.joy_x0;
            int dy = y - g_game.joy_y0;
            int r2 = dx * dx + dy * dy;
            if (r2 > JOY_R * JOY_R) {
                float s = (float)JOY_R / fsqrt((float)r2);
                dx = (int)((float)dx * s + (dx >= 0 ? 0.5f : -0.5f));
                dy = (int)((float)dy * s + (dy >= 0 ? 0.5f : -0.5f));
            }
            g_game.joy_dx = dx;
            g_game.joy_dy = dy;
        }
    } else {
        g_game.joy_active = 0;
        g_game.joy_dx = 0;
        g_game.joy_dy = 0;
    }
}

/* ---------- update ---------- */
void game_update(uint32_t now_ms)
{
    uint32_t dt_ms = now_ms - g_game.last_ms;
    g_game.last_ms = now_ms;
    g_game.now_ms = now_ms;
    if (dt_ms > 33u) dt_ms = 33u;
    if (g_game.state != G_PLAY) return;
    float dt = (float)dt_ms * 0.001f;
    g_game.run_ms += dt_ms;

    if (g_game.cleared) {
        /* drop into the goal ring, then advance */
        g_game.cleared_ms += dt_ms;
        g_game.z -= 1.5f * dt;
        if (g_game.z < -1.3f) g_game.z = -1.3f;
        if (g_game.cleared_ms >= CLEAR_MS) {
            if (g_game.stage + 1 >= STAGE_COUNT) finish_run();
            else game_setup_stage(g_game.stage + 1);
        }
        return;
    }

    if (g_game.falling) {
        g_game.vz -= GRAVITY * dt;
        g_game.z += g_game.vz * dt;
        g_game.px += g_game.vx * dt * 0.25f;
        g_game.py += g_game.vy * dt * 0.25f;
        if (g_game.z < FALL_Z) respawn();
        return;
    }

    /* tilt from the joystick */
    float jx = 0.0f, jy = 0.0f;
    if (g_game.joy_active) {
        jx = (float)g_game.joy_dx / (float)JOY_R;
        jy = -(float)g_game.joy_dy / (float)JOY_R;
    }
    g_game.vx += jx * BALL_ACC * dt;
    g_game.vy += jy * BALL_ACC * dt;
    g_game.vx -= g_game.vx * BALL_DRAG * dt;
    g_game.vy -= g_game.vy * BALL_DRAG * dt;
    float s2 = g_game.vx * g_game.vx + g_game.vy * g_game.vy;
    if (jx == 0.0f && jy == 0.0f && s2 < 0.04f) {
        g_game.vx = 0;
        g_game.vy = 0;
        s2 = 0;
    }
    if (s2 > BALL_MAXV2) {
        float k = 5.0f / fsqrt(s2);
        g_game.vx *= k;
        g_game.vy *= k;
    }
    g_game.px += g_game.vx * dt;
    g_game.py += g_game.vy * dt;

    /* bumper pillars: push out and bounce */
    for (int i = 0; i < g_game.np; i++) {
        float dx = g_game.px - g_game.pillar[i].x;
        float dy = g_game.py - g_game.pillar[i].y;
        float rr = BALL_R + PILLAR_R;
        float d2 = dx * dx + dy * dy;
        if (d2 >= rr * rr) continue;
        float d = fsqrt(d2);
        float nx, ny;
        if (d < 0.001f) { nx = 1.0f; ny = 0.0f; }
        else { nx = dx / d; ny = dy / d; }
        g_game.px = g_game.pillar[i].x + nx * rr;
        g_game.py = g_game.pillar[i].y + ny * rr;
        float vn = g_game.vx * nx + g_game.vy * ny;
        if (vn < 0.0f) {
            g_game.vx -= 1.55f * vn * nx;
            g_game.vy -= 1.55f * vn * ny;
            if (g_game.now_ms - s_last_bump > 220u) {
                s_last_bump = g_game.now_ms;
                sfx_play(SFX_BUMP);
            }
        }
    }

    /* goal ring */
    if (g_game.has_goal) {
        float dx = g_game.px - g_game.goal_x;
        float dy = g_game.py - g_game.goal_y;
        if (dx * dx + dy * dy < GOAL_R2) {
            on_goal();
            return;
        }
    }

    /* floor support: the ball drops when its center leaves the floor */
    if (!stage_floor(stage_cell(stage_get(g_game.stage), stage_col(g_game.px), stage_row(g_game.py)))) {
        start_fall();
        return;
    }

    /* bananas */
    for (int i = 0; i < g_game.nb; i++) {
        if (g_game.banana[i].taken) continue;
        float dx = g_game.px - g_game.banana[i].x;
        float dy = g_game.py - g_game.banana[i].y;
        if (dx * dx + dy * dy < BANANA_R2) {
            g_game.banana[i].taken = 1;
            g_game.bananas_taken++;
            g_game.attempt_score += 10;
            g_game.score += 10;
            sfx_play(SFX_BANANA);
        }
    }
}
