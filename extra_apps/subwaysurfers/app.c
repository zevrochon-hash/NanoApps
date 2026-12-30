/*
 * app.c - Subway Surfers (fan clone): state, rules, spawning, touch, sound
 * queue and saved best score / coin bank.
 *
 * World layout: the player runs toward the camera. Every track object has a
 * near face at distance z ahead of the player and extends away to z + len.
 * All objects move toward the player at the run speed.
 */
#include "hb_sdk.h"
#include "gfx.h"
#include "app.h"
#include "sfx_data.h"

SubApp g_app;

/* ------------------------------------------------------------------ save -- */
#define SAVE_MAGIC 0x53554257u

typedef struct {
    uint32_t magic;
    uint32_t best;
    uint32_t bank;
    uint32_t runs;
    uint32_t boards;   /* hoverboards owned (added after the first release) */
    uint32_t jets;     /* jetpacks owned (added after the first release) */
} SubSave;

static void load_game(void)
{
    SubSave s = { 0, 0, 0, 0, 0, 0 };
    uint32_t n = hb_fs_read(SUB_SAVE_PATH, &s, (uint32_t)sizeof s);
    if (n < 16u) return;
    if (s.magic != SAVE_MAGIC) return;
    if (s.best > 10000000u || s.bank > 10000000u) return;
    g_app.best = (int)s.best;
    g_app.bank = (int)s.bank;
    g_app.runs = s.runs;
    /* Old 16-byte saves have no gear fields; they keep the starter gear. */
    if (n >= 24u) {
        g_app.boards = s.boards > (uint32_t)ITEM_MAX ? ITEM_MAX : (int)s.boards;
        g_app.jets = s.jets > (uint32_t)ITEM_MAX ? ITEM_MAX : (int)s.jets;
    }
}

static void save_game(void)
{
    SubSave s;
    s.magic = SAVE_MAGIC;
    s.best = (uint32_t)(g_app.best < 0 ? 0 : g_app.best);
    s.bank = (uint32_t)(g_app.bank < 0 ? 0 : g_app.bank);
    s.runs = g_app.runs;
    s.boards = (uint32_t)(g_app.boards < 0 ? 0 : g_app.boards);
    s.jets = (uint32_t)(g_app.jets < 0 ? 0 : g_app.jets);
    hb_fs_mkdir(SUB_DATA_DIR);
    (void)hb_fs_write(SUB_SAVE_PATH, &s, (uint32_t)sizeof s);
}

/* ------------------------------------------------------------------ sound -- */
typedef struct {
    const char *name;
    const uint8_t *wav;
    uint32_t bytes;
    uint16_t wait_ms;
    uint16_t volume;
} SfxFile;

static const SfxFile SFX_FILES[SFX_COUNT] = {
    { "click.wav", SFX_CLICK_WAV, (uint32_t)sizeof SFX_CLICK_WAV,   50u, 0x2600u },
    { "jump.wav",  SFX_JUMP_WAV,  (uint32_t)sizeof SFX_JUMP_WAV,   130u, 0x2c00u },
    { "roll.wav",  SFX_ROLL_WAV,  (uint32_t)sizeof SFX_ROLL_WAV,   125u, 0x2a00u },
    { "lane.wav",  SFX_LANE_WAV,  (uint32_t)sizeof SFX_LANE_WAV,    65u, 0x2400u },
    { "coin.wav",  SFX_COIN_WAV,  (uint32_t)sizeof SFX_COIN_WAV,    85u, 0x2e00u },
    { "power.wav", SFX_POWER_WAV, (uint32_t)sizeof SFX_POWER_WAV,  300u, 0x3000u },
    { "crash.wav", SFX_CRASH_WAV, (uint32_t)sizeof SFX_CRASH_WAV,  450u, 0x3800u },
};

/* Bump when the WAV data in sfx_data.h changes, so device copies refresh. */
#define SFX_PACK_VERSION 1u

static uint32_t s_sfx_ok;
static uint32_t s_sfx_until;
#ifdef SUB_TEST
static int g_sfx_plays[SFX_COUNT];
#endif

static void append_str(char *dst, int cap, const char *s)
{
    int n = 0;
    while (dst[n] && n < cap - 1) n++;
    while (*s && n < cap - 1) dst[n++] = *s++;
    dst[n] = 0;
}

static void sfx_path(const char *name, char *out, int cap)
{
    out[0] = 0;
    append_str(out, cap, SUB_DATA_DIR "/");
    append_str(out, cap, name);
}

static void sfx_init(void)
{
    hb_fs_mkdir(SUB_DATA_DIR);
    uint32_t ver = 0;
    uint32_t all = 0;
    for (int i = 0; i < SFX_COUNT; i++) all |= 1u << i;
    if (hb_fs_read(SUB_SFX_VER_PATH, &ver, (uint32_t)sizeof ver) == (uint32_t)sizeof ver &&
        ver == SFX_PACK_VERSION) {
        s_sfx_ok = all;
        return;
    }
    s_sfx_ok = 0;
    for (int i = 0; i < SFX_COUNT; i++) {
        char path[64];
        sfx_path(SFX_FILES[i].name, path, (int)sizeof path);
        if (hb_fs_write(path, SFX_FILES[i].wav, SFX_FILES[i].bytes))
            s_sfx_ok |= 1u << i;
    }
    if (s_sfx_ok == all) {
        uint32_t v = SFX_PACK_VERSION;
        (void)hb_fs_write(SUB_SFX_VER_PATH, &v, (uint32_t)sizeof v);
    }
}

static void sfx_play(int id, int force)
{
    if (id < 0 || id >= SFX_COUNT) return;
    if (!(s_sfx_ok & (1u << id))) return;
#ifdef SUB_TEST
    g_sfx_plays[id]++;
#endif
    uint32_t now = hb_time_uptime_ms();
    if (!force && (int32_t)(now - s_sfx_until) < 0) return;
    char path[64];
    sfx_path(SFX_FILES[id].name, path, (int)sizeof path);
    if (hb_audio_play_wav_main(path, SFX_FILES[id].volume))
        s_sfx_until = now + SFX_FILES[id].wait_ms;
    else
        s_sfx_until = now + 30u;
}

/* ------------------------------------------------------------------ util -- */
static uint32_t rnd(void)
{
    uint32_t x = g_app.rng;
    if (!x) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_app.rng = x;
    return x;
}

static int rnd_n(int n)
{
    if (n <= 1) return 0;
    return (int)(rnd() % (uint32_t)n);
}

/* touch state (shared by gameplay, crash and the touch handlers) */
static int s_prev_down;
static int s_press_x, s_press_y;
static int s_swipe_done;
static int s_touch_locked;

static int in_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

void app_seed_rng(uint32_t seed)
{
    g_app.rng = seed ? seed : 0x9e3779b9u;
}

static float jump_height(void)
{
    float t = g_app.jump_t;
    if (t <= 0.0f || t >= 1.0f) return 0.0f;
    return 4.0f * t * (1.0f - t) * 54.0f;
}

static int jump_ok(void)
{
    float t = g_app.jump_t;
    return t >= 0.14f && t <= 0.86f;
}

/* ------------------------------------------------------------ particles -- */
static void particle_add(float x, float y, float vx, float vy, float life,
                         uint32_t rgb, int size)
{
    for (int i = 0; i < SUB_PART_MAX; i++) {
        SubParticle *p = &g_app.part[i];
        if (p->active) continue;
        p->x = x; p->y = y; p->vx = vx; p->vy = vy;
        p->life = life; p->max_life = life;
        p->rgb = rgb;
        p->size = (uint8_t)(size < 1 ? 1 : size);
        p->active = 1;
        return;
    }
}

static void particles_update(float dt)
{
    for (int i = 0; i < SUB_PART_MAX; i++) {
        SubParticle *p = &g_app.part[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0.0f) { p->active = 0; continue; }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 280.0f * dt;
    }
}

static int player_screen_x(void)
{
    return 120 + (int)(g_app.lane_x * 64.0f);
}

static void burst(int n, float x, float y, uint32_t rgb, int spread)
{
    for (int i = 0; i < n; i++) {
        float vx = (float)(rnd_n((uint32_t)(spread * 2 + 1)) - spread) * 14.0f;
        float vy = -40.0f - (float)rnd_n(110u);
        particle_add(x + (float)(rnd_n(17u) - 8), y + (float)(rnd_n(13u) - 6),
                     vx, vy, 0.28f + (float)rnd_n(22u) * 0.01f, rgb, 2);
    }
}

/* ------------------------------------------------------------- entities -- */
static SubEnt *ent_alloc(void)
{
    for (int i = 0; i < SUB_ENT_MAX; i++)
        if (g_app.ent[i].type == ENT_NONE) return &g_app.ent[i];
    return 0;
}

static void ent_add(int type, int lane, float z, float len, float h, int variant)
{
    SubEnt *e = ent_alloc();
    if (!e) return;
    e->type = (uint8_t)type;
    e->lane = (int8_t)lane;
    e->z = z;
    e->len = len;
    e->h = h;
    e->variant = (uint8_t)variant;
    e->passed = 0;
}

static void clear_run_world(void)
{
    for (int i = 0; i < SUB_ENT_MAX; i++) {
        g_app.ent[i].type = ENT_NONE;
        g_app.ent[i].passed = 0;
    }
    for (int i = 0; i < SUB_PART_MAX; i++) g_app.part[i].active = 0;
}

static int ent_overlap(const SubEnt *e, float near_lim, float far_lim)
{
    return e->z <= near_lim && e->z + e->len >= -far_lim;
}

static int rnd_lane(void)
{
    return rnd_n(3) - 1;
}

static int other_lane(int lane)
{
    int a[2];
    int n = 0;
    for (int l = -1; l <= 1; l++)
        if (l != lane) a[n++] = l;
    return a[rnd_n(n)];
}

static void blocked_lanes(int free_lane, int *a, int *b)
{
    int n = 0;
    for (int l = -1; l <= 1; l++) {
        if (l == free_lane) continue;
        if (n == 0) *a = l;
        else *b = l;
        n++;
    }
}

static void add_coin_line(int lane, float z0, int count, float h)
{
    for (int i = 0; i < count; i++)
        ent_add(ENT_COIN, lane, z0 + (float)i * 0.9f, 0.4f, h, 0);
}

/* Spawn one pattern whose near edge sits at distance z. Returns the length
   of the pattern so the next one can be placed after its tail. Every pattern
   keeps at least one lane completely free. */
static float spawn_event(float z)
{
    static const uint8_t T0[] = { 0, 0, 1, 1, 1, 2, 2, 3, 3, 8, 7 };
    static const uint8_t T1[] = { 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 7, 8 };
    static const uint8_t T2[] = { 0, 1, 2, 2, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8 };
    const uint8_t *tab;
    int n;
    if (g_app.dist < 90.0f) { tab = T0; n = (int)sizeof T0; }
    else if (g_app.dist < 240.0f) { tab = T1; n = (int)sizeof T1; }
    else { tab = T2; n = (int)sizeof T2; }
    int pat = tab[rnd_n(n)];

    switch (pat) {
    case 0: {
        int l = rnd_lane();
        int cnt = 5 + rnd_n(2);
        add_coin_line(l, z, cnt, 0.0f);
        return (float)(cnt - 1) * 0.9f + 1.4f;
    }
    case 1: {
        int l = rnd_lane();
        ent_add(ENT_BARRIER, l, z, 0.9f, 0.0f, rnd_n(2));
        add_coin_line(other_lane(l), z, 4, 0.0f);
        return 1.3f;
    }
    case 2: {
        int l = rnd_lane();
        ent_add(ENT_SIGN, l, z, 0.9f, 0.0f, rnd_n(2));
        add_coin_line(other_lane(l), z, 4, 0.0f);
        return 1.3f;
    }
    case 3: {
        int l = rnd_lane();
        float len = 6.5f + (float)rnd_n(3);
        ent_add(ENT_TRAIN, l, z, len, 0.0f, rnd_n(3));
        add_coin_line(other_lane(l), z + 0.4f, (int)len, 0.0f);
        return len;
    }
    case 4: {
        int f = rnd_lane();
        int a = -1, b = 1;
        blocked_lanes(f, &a, &b);
        ent_add(ENT_BARRIER, a, z, 0.9f, 0.0f, rnd_n(2));
        ent_add(ENT_BARRIER, b, z, 0.9f, 0.0f, rnd_n(2));
        add_coin_line(f, z, 5, 0.0f);
        return 1.4f;
    }
    case 5: {
        int f = rnd_lane();
        int a = -1, b = 1;
        blocked_lanes(f, &a, &b);
        if (rnd_n(2)) { int t = a; a = b; b = t; }
        ent_add(ENT_BARRIER, a, z, 0.9f, 0.0f, rnd_n(2));
        ent_add(ENT_SIGN, b, z, 0.9f, 0.0f, rnd_n(2));
        add_coin_line(f, z, 5, 0.0f);
        return 1.4f;
    }
    case 6: {
        int f = rnd_lane();
        int a = -1, b = 1;
        blocked_lanes(f, &a, &b);
        float la = 5.8f + (float)rnd_n(4);
        float lb = 5.8f + (float)rnd_n(4);
        ent_add(ENT_TRAIN, a, z, la, 0.0f, rnd_n(3));
        ent_add(ENT_TRAIN, b, z, lb, 0.0f, rnd_n(3));
        float m = la > lb ? la : lb;
        int cnt = (int)m;
        if (cnt > 7) cnt = 7;
        add_coin_line(f, z + 0.4f, cnt, 0.0f);
        return m;
    }
    case 7: {
        static const float ARC[5] = { 8.0f, 26.0f, 42.0f, 26.0f, 8.0f };
        int l = rnd_lane();
        ent_add(ENT_BARRIER, l, z + 2.0f, 0.9f, 0.0f, rnd_n(2));
        for (int i = 0; i < 5; i++)
            ent_add(ENT_COIN, l, z + (float)i * 0.9f, 0.4f, ARC[i], 0);
        return 4.6f;
    }
    default: {
        int l = rnd_lane();
        int type = rnd_n(2) ? ENT_MAGNET : ENT_DOUBLE;
        ent_add(type, l, z + 0.6f, 0.9f, 0.0f, 0);
        add_coin_line(other_lane(l), z, 3, 0.0f);
        return 1.4f;
    }
    }
}

/* -------------------------------------------------------------- gameplay -- */
#ifdef SUB_TEST
static int s_autospawn = 1;
#else
#define s_autospawn 1
#endif
static uint32_t s_last_ms;

static void collect_coin(SubEnt *e)
{
    int pts = g_app.double_t > 0.0f ? 20 : 10;
    g_app.coins++;
    g_app.score_f += (float)pts;
    g_app.last_coin_pts = pts;
    sfx_play(SFX_COIN, 0);
    burst(2, (float)player_screen_x(), 336.0f, 0xffd23fu, 3);
    e->type = ENT_NONE;
}

static void collect_power(int type, int variant)
{
    (void)variant;
    if (type == ENT_MAGNET) g_app.magnet_t = SUB_POWER_TIME;
    else g_app.double_t = SUB_POWER_TIME;
    sfx_play(SFX_POWER, 0);
    burst(10, (float)player_screen_x(), 332.0f,
          type == ENT_MAGNET ? 0x49a8ffu : 0x53d27du, 6);
}

static void bank_run(void)
{
    g_app.score = (int)g_app.score_f;
    g_app.new_best = 0;
    if (g_app.score > g_app.best) {
        g_app.best = g_app.score;
        g_app.new_best = 1;
    }
    g_app.bank += g_app.coins;
    if (g_app.bank > 9999999) g_app.bank = 9999999;
    g_app.runs++;
    save_game();
}

static void crash(void)
{
    if (g_app.screen != ST_PLAY) return;
    bank_run();
    g_app.screen = ST_OVER;
    g_app.crash_flash = 0.55f;
    g_app.hint_t = 0.0f;
    sfx_play(SFX_CRASH, 1);
    burst(14, (float)player_screen_x(), 330.0f, 0xff6b4au, 8);
    burst(8, (float)player_screen_x(), 344.0f, 0xffd23fu, 7);
    if (s_prev_down) s_touch_locked = 1;
}

static void start_run(void)
{
    clear_run_world();
    g_app.screen = ST_PLAY;
    g_app.dist = 0.0f;
    g_app.score_f = 0.0f;
    g_app.score = 0;
    g_app.coins = 0;
    g_app.speed = 7.5f;
    g_app.lane = 0;
    g_app.lane_x = 0.0f;
    g_app.jump_t = 0.0f;
    g_app.roll_t = 0.0f;
    g_app.magnet_t = 0.0f;
    g_app.double_t = 0.0f;
    g_app.board_t = 0.0f;
    g_app.jet_t = 0.0f;
    g_app.land_t = 0.0f;
    g_app.spawn_at = 18.0f;
    g_app.hint_t = 4.0f;
    g_app.crash_flash = 0.0f;
    g_app.new_best = 0;
    g_app.last_coin_pts = 0;
    g_app.run_count++;
    app_seed_rng(hb_time_uptime_ms() ^ ((uint32_t)g_app.run_count * 0x9e3779b9u) ^
                 0x51a7c0deu);
    s_swipe_done = 0;
}

static void input_jump(void)
{
    g_app.hint_t = 0.0f;
    if (g_app.jet_t > 0.0f || g_app.board_t > 0.0f) return;
    if (g_app.roll_t > 0.0f) g_app.roll_t = 0.0f;
    if (g_app.jump_t <= 0.0f) {
        g_app.jump_t = 0.001f;
        sfx_play(SFX_JUMP, 0);
    }
}

static void input_roll(void)
{
    g_app.hint_t = 0.0f;
    if (g_app.jet_t > 0.0f || g_app.board_t > 0.0f) return;
    if (g_app.jump_t > 0.0f) g_app.jump_t = 0.0f;
    if (g_app.roll_t <= 0.0f) {
        g_app.roll_t = SUB_ROLL_TIME;
        sfx_play(SFX_ROLL, 0);
    }
}

static void input_lane(int dir)
{
    int nl = g_app.lane + dir;
    if (nl < -1) nl = -1;
    if (nl > 1) nl = 1;
    if (nl != g_app.lane) {
        g_app.lane = nl;
        sfx_play(SFX_LANE, 0);
    }
    g_app.hint_t = 0.0f;
}

/* Use one owned jetpack: fly for a few seconds. */
static void use_jetpack(void)
{
    SubApp *g = &g_app;
    if (g->jets <= 0 || g->jet_t > 0.0f || g->board_t > 0.0f) return;
    g->jets--;
    g->jet_t = SUB_JET_TIME;
    g->jump_t = 0.0f;
    g->roll_t = 0.0f;
    g->land_t = 0.0f;
    g->hint_t = 0.0f;
    sfx_play(SFX_POWER, 0);
    burst(12, (float)player_screen_x(), 350.0f, 0xffb347u, 7);
    save_game();
}

/* Use one owned hoverboard to block a crash: ride safely for a short time. */
static void use_hoverboard(void)
{
    SubApp *g = &g_app;
    g->boards--;
    g->board_t = SUB_BOARD_TIME;
    g->jump_t = 0.0f;
    g->roll_t = 0.0f;
    sfx_play(SFX_POWER, 0);
    burst(12, (float)player_screen_x(), 360.0f, 0x5fe8ffu, 8);
    save_game();
}

static void update_play(float dt)
{
    SubApp *g = &g_app;
    if (g->hint_t > 0.0f) {
        g->hint_t -= dt;
        if (g->hint_t < 0.0f) g->hint_t = 0.0f;
    }
    g->dist += g->speed * dt;
    g->scroll += g->speed * dt;
    float target_speed = 7.5f + g->dist * 0.0065f;
    if (target_speed > 16.0f) target_speed = 16.0f;
    g->speed = target_speed;

    if (g->magnet_t > 0.0f) { g->magnet_t -= dt; if (g->magnet_t < 0.0f) g->magnet_t = 0.0f; }
    if (g->double_t > 0.0f) { g->double_t -= dt; if (g->double_t < 0.0f) g->double_t = 0.0f; }
    if (g->board_t > 0.0f) { g->board_t -= dt; if (g->board_t < 0.0f) g->board_t = 0.0f; }
    if (g->jet_t > 0.0f) {
        g->jet_t -= dt;
        if (g->jet_t <= 0.0f) {
            g->jet_t = 0.0f;
            g->land_t = SUB_LAND_GRACE;
            burst(8, (float)player_screen_x(), 382.0f, 0xd7d2c8u, 6);
        }
    }
    if (g->land_t > 0.0f) { g->land_t -= dt; if (g->land_t < 0.0f) g->land_t = 0.0f; }
    float mult = g->double_t > 0.0f ? 2.0f : 1.0f;
    g->score_f += g->speed * dt * mult;

    float diff = (float)g->lane - g->lane_x;
    float step = dt * 11.0f;
    if (diff > step) g->lane_x += step;
    else if (diff < -step) g->lane_x -= step;
    else g->lane_x = (float)g->lane;

    if (g->jump_t > 0.0f) {
        g->jump_t += dt / SUB_JUMP_TIME;
        if (g->jump_t >= 1.0f) {
            g->jump_t = 0.0f;
            burst(3, (float)player_screen_x() - 9.0f, 382.0f, 0xd7d2c8u, 2);
            burst(3, (float)player_screen_x() + 9.0f, 382.0f, 0xd7d2c8u, 2);
        }
    }
    if (g->roll_t > 0.0f) {
        g->roll_t -= dt;
        if (g->roll_t < 0.0f) g->roll_t = 0.0f;
    }

    for (int i = 0; i < SUB_ENT_MAX; i++) {
        SubEnt *e = &g->ent[i];
        if (e->type != ENT_NONE) e->z -= g->speed * dt;
    }

    if (s_autospawn) {
        g->spawn_at -= g->speed * dt;
        for (int guard = 0; guard < 4 && g->spawn_at <= 25.0f; guard++) {
            float len = spawn_event(g->spawn_at);
            float gap = 6.2f + (float)rnd_n(3) * 0.9f;
            if (g->dist > 350.0f) gap -= 1.0f;
            g->spawn_at += len + gap;
        }
    }

    for (int i = 0; i < SUB_ENT_MAX; i++) {
        SubEnt *e = &g->ent[i];
        if (e->type == ENT_NONE || e->passed) continue;
        int flying = g->jet_t > 0.0f;
        if (e->type == ENT_COIN) {
            if (g->magnet_t > 0.0f && e->z <= 7.5f && e->z > -0.6f) {
                collect_coin(e);
                continue;
            }
            if (!ent_overlap(e, 0.55f, 0.35f)) continue;
            if (flying) {
                collect_coin(e);          /* flight grabs coins in every lane */
                continue;
            }
            if ((int)e->lane != g->lane) continue;
            if (e->h > 0.0f && jump_height() < e->h - 14.0f) continue;
            collect_coin(e);
            continue;
        }
        if (e->type == ENT_MAGNET || e->type == ENT_DOUBLE) {
            if (!ent_overlap(e, 0.45f, 0.30f)) continue;
            if ((int)e->lane != g->lane) continue;
            collect_power(e->type, e->variant);
            e->type = ENT_NONE;
            continue;
        }
        if (!ent_overlap(e, 0.35f, 0.35f)) continue;
        if ((int)e->lane != g->lane) continue;
        if (flying || g->land_t > 0.0f || g->board_t > 0.0f) {
            e->passed = 1;                /* over it in flight, landing grace or board ride */
            continue;
        }
        int cleared = 0;
        if (e->type == ENT_BARRIER && jump_ok()) {
            cleared = 1;
            burst(4, 120.0f + (float)e->lane * 50.0f, 356.0f, 0xf6c227u, 4);
        } else if (e->type == ENT_SIGN && g->roll_t > 0.0f) {
            cleared = 1;
        }
        if (cleared) {
            e->passed = 1;
            continue;
        }
        if (g->boards > 0) {
            use_hoverboard();         /* the board blocks this crash once */
            e->passed = 1;
            continue;
        }
        crash();
        return;
    }

    for (int i = 0; i < SUB_ENT_MAX; i++) {
        SubEnt *e = &g->ent[i];
        if (e->type == ENT_NONE) continue;
        if (e->z + e->len < -1.5f || e->z > 40.0f) {
            e->type = ENT_NONE;
            e->passed = 0;
        }
    }
    g->score = (int)g->score_f;
}

/* ----------------------------------------------------------------- touch -- */
#define SWIPE_MIN 18
#define TAP_MAX   12

static int swipe_dir(int dx, int dy)
{
    int ax = iabs(dx), ay = iabs(dy);
    if (ax >= ay) return dx >= 0 ? 1 : 3;   /* 1 right, 3 left */
    return dy < 0 ? 0 : 2;                  /* 0 up, 2 down */
}

static void gesture(int dir)
{
    if (g_app.screen != ST_PLAY) return;
    if (dir == 0) input_jump();
    else if (dir == 2) input_roll();
    else if (dir == 1) input_lane(1);
    else input_lane(-1);
}

/* Buy one shop item with coins and save at once. */
static void buy_item(int *owned, int price)
{
    if (g_app.bank < price || *owned >= ITEM_MAX) return;
    g_app.bank -= price;
    (*owned)++;
    save_game();
}

static void tap(int x, int y)
{
    SubApp *g = &g_app;
    switch (g->screen) {
    case ST_TITLE:
        if (in_rect(x, y, T_START_X, T_START_Y, T_START_W, T_START_H)) {
            sfx_play(SFX_CLICK, 0);
            start_run();
        } else if (in_rect(x, y, T_SHOP_X, T_SHOP_Y, T_SHOP_W, T_SHOP_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_SHOP;
        } else if (in_rect(x, y, T_HELP_X, T_HELP_Y, T_HELP_W, T_HELP_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_HELP;
        }
        break;
    case ST_SHOP:
        if (in_rect(x, y, S_BACK_X, S_BACK_Y, S_BACK_W, S_BACK_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_TITLE;
        } else if (in_rect(x, y, S_BOARD_X, S_BOARD_Y, S_BOARD_W, S_BOARD_H)) {
            sfx_play(SFX_CLICK, 0);
            buy_item(&g->boards, HOVER_PRICE);
        } else if (in_rect(x, y, S_JET_X, S_JET_Y, S_JET_W, S_JET_H)) {
            sfx_play(SFX_CLICK, 0);
            buy_item(&g->jets, JET_PRICE);
        }
        break;
    case ST_HELP:
        if (in_rect(x, y, H_BACK_X, H_BACK_Y, H_BACK_W, H_BACK_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_TITLE;
        }
        break;
    case ST_PLAY:
        if (in_rect(x, y, P_PAUSE_X, P_PAUSE_Y, P_PAUSE_W, P_PAUSE_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_PAUSED;
        } else if (in_rect(x, y, J_BTN_X, J_BTN_Y, J_BTN_W, J_BTN_H)) {
            use_jetpack();
        } else {
            input_jump();
        }
        break;
    case ST_PAUSED:
        if (in_rect(x, y, P_RES_X, P_RES_Y, P_RES_W, P_RES_H)) {
            sfx_play(SFX_CLICK, 0);
            g->screen = ST_PLAY;
        } else if (in_rect(x, y, P_QUIT_X, P_QUIT_Y, P_QUIT_W, P_QUIT_H)) {
            sfx_play(SFX_CLICK, 0);
            bank_run();
            clear_run_world();
            g->crash_flash = 0.0f;
            g->hint_t = 0.0f;
            g->screen = ST_TITLE;
        }
        break;
    case ST_OVER:
        if (in_rect(x, y, O_RETRY_X, O_RETRY_Y, O_RETRY_W, O_RETRY_H)) {
            sfx_play(SFX_CLICK, 0);
            start_run();
        } else if (in_rect(x, y, O_MENU_X, O_MENU_Y, O_MENU_W, O_MENU_H)) {
            sfx_play(SFX_CLICK, 0);
            clear_run_world();
            g->crash_flash = 0.0f;
            g->screen = ST_TITLE;
        }
        break;
    default:
        break;
    }
}

void app_touch(int down, int x, int y)
{
    if (x < 0) x = 0;
    else if (x > SCREEN_W - 1) x = SCREEN_W - 1;
    if (y < 0) y = 0;
    else if (y > SCREEN_H - 1) y = SCREEN_H - 1;

    down = down ? 1 : 0;
    if (down) {
        if (!s_prev_down) {
            s_press_x = x;
            s_press_y = y;
            s_swipe_done = 0;
            s_touch_locked = 0;
        } else if (!s_swipe_done && !s_touch_locked) {
            int dx = x - s_press_x, dy = y - s_press_y;
            if (iabs(dx) >= SWIPE_MIN || iabs(dy) >= SWIPE_MIN) {
                s_swipe_done = 1;
                gesture(swipe_dir(dx, dy));
            }
        }
    } else if (s_prev_down) {
        if (!s_swipe_done && !s_touch_locked) {
            int dx = x - s_press_x, dy = y - s_press_y;
            if (iabs(dx) >= SWIPE_MIN || iabs(dy) >= SWIPE_MIN)
                gesture(swipe_dir(dx, dy));
            else if (iabs(dx) < TAP_MAX && iabs(dy) < TAP_MAX)
                tap(x, y);
        }
    }
    s_prev_down = down;
}

/* ------------------------------------------------------------- lifecycle -- */
void app_init(void)
{
    g_app.screen = ST_TITLE;
    g_app.dist = 0.0f;
    g_app.scroll = 0.0f;
    g_app.speed = 7.5f;
    g_app.score_f = 0.0f;
    g_app.score = 0;
    g_app.coins = 0;
    g_app.best = 0;
    g_app.bank = 0;
    g_app.runs = 0;
    g_app.boards = 1;   /* free starter gear; load_game() replaces it */
    g_app.jets = 1;
    g_app.lane = 0;
    g_app.lane_x = 0.0f;
    g_app.jump_t = 0.0f;
    g_app.roll_t = 0.0f;
    g_app.magnet_t = 0.0f;
    g_app.double_t = 0.0f;
    g_app.board_t = 0.0f;
    g_app.jet_t = 0.0f;
    g_app.land_t = 0.0f;
    g_app.spawn_at = 18.0f;
    g_app.hint_t = 0.0f;
    g_app.crash_flash = 0.0f;
    g_app.time = 0.0f;
    g_app.new_best = 0;
    g_app.last_coin_pts = 0;
    g_app.run_count = 0;
    clear_run_world();
    s_sfx_ok = 0;
    s_sfx_until = 0;
#ifdef SUB_TEST
    s_autospawn = 1;
    for (int i = 0; i < SFX_COUNT; i++) g_sfx_plays[i] = 0;
#endif
    s_prev_down = 0;
    s_press_x = s_press_y = 0;
    s_swipe_done = 0;
    s_touch_locked = 0;

    gfx_init();
    hb_fs_mkdir(SUB_DATA_DIR);
    sfx_init();
    load_game();
    app_seed_rng(hb_time_uptime_ms() ^ 0x51ed270bu);
    s_last_ms = hb_time_uptime_ms();
}

void app_tick(uint32_t now_ms)
{
    uint32_t dt_ms = now_ms - s_last_ms;
    s_last_ms = now_ms;
    if (dt_ms > 60u) dt_ms = 60u;
    float dt = (float)dt_ms * 0.001f;

    g_app.time += dt;
    if (g_app.crash_flash > 0.0f) {
        g_app.crash_flash -= dt;
        if (g_app.crash_flash < 0.0f) g_app.crash_flash = 0.0f;
    }
    particles_update(dt);
    if (g_app.screen == ST_PLAY) {
        update_play(dt);
    } else if (g_app.screen == ST_TITLE || g_app.screen == ST_HELP || g_app.screen == ST_SHOP) {
        g_app.scroll += 4.5f * dt;
    }
}

/* ------------------------------------------------------------ host hooks -- */
#ifdef SUB_TEST
SubApp *sub_test_app(void) { return &g_app; }
int sub_test_sfx_count(int id)
{
    if (id < 0 || id >= SFX_COUNT) return 0;
    return g_sfx_plays[id];
}
void sub_test_sfx_reset(void)
{
    for (int i = 0; i < SFX_COUNT; i++) g_sfx_plays[i] = 0;
}
void sub_test_clear_ents(void)
{
    for (int i = 0; i < SUB_ENT_MAX; i++) {
        g_app.ent[i].type = ENT_NONE;
        g_app.ent[i].passed = 0;
    }
}
void sub_test_spawn(int type, int lane, float z, float len, float h, int variant)
{
    ent_add(type, lane, z, len, h, variant);
}
void sub_test_autospawn(int on)
{
    s_autospawn = on ? 1 : 0;
}
void sub_test_set_stats(int score, int coins)
{
    g_app.score = score;
    g_app.score_f = (float)score;
    g_app.coins = coins;
}
#endif
