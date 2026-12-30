/*
 * Balatro (fan clone) - game rules, scoring, shop and save file.
 * No drawing here and no libc, so the same file runs on the iPod and in
 * the host test build.
 */
#include "game.h"
#include "hb_sdk.h"

/* ---------- tables ---------- */
const uint32_t BASE_TARGET[NUM_ANTES][3] = {
    { 300u, 450u, 600u },
    { 800u, 1200u, 1600u },
    { 2000u, 3000u, 4000u },
    { 5000u, 7500u, 10000u },
    { 11000u, 16500u, 22000u },
    { 20000u, 30000u, 40000u },
    { 35000u, 52500u, 70000u },
    { 50000u, 75000u, 100000u },
};

const HandDef HANDS[NUM_HANDS] = {
    { "HIGH CARD", 5, 1, 10, 1 },
    { "PAIR", 10, 2, 15, 1 },
    { "TWO PAIR", 20, 2, 20, 1 },
    { "THREE OF A KIND", 30, 3, 20, 2 },
    { "STRAIGHT", 30, 4, 30, 3 },
    { "FLUSH", 35, 4, 15, 2 },
    { "FULL HOUSE", 40, 4, 25, 2 },
    { "FOUR OF A KIND", 60, 7, 30, 3 },
    { "STRAIGHT FLUSH", 100, 8, 40, 4 },
};

#define HM(t) (1u << (t))
#define M_STRAIGHT (HM(H_STRAIGHT) | HM(H_STRAIGHTFLUSH))
#define M_FLUSH (HM(H_FLUSH) | HM(H_STRAIGHTFLUSH))
#define M_PAIRS (HM(H_PAIR) | HM(H_TWOPAIR))
#define M_TRIPLES (HM(H_THREE) | HM(H_FULL))

const JokerDef JOKERS[NUM_JOKERS] = {
    /* common */
    { "BRICK", "BRICK", 0, "+25 CHIPS", 4, 0, JK_FLAT, 0, 0, 25, 0, 10 },
    { "SPARK PLUG", "SPARK", "PLUG", "+3 MULT", 4, 0, JK_FLAT, 1, 0, 0, 3, 10 },
    { "HEARTBEAT", "HEART", "BEAT", "+2 MULT FOR EACH HEART SCORED", 5, 0, JK_SUIT, 2, SUIT_HEART, 0, 2, 10 },
    { "CLUB SODA", "CLUB", "SODA", "+2 MULT FOR EACH CLUB SCORED", 5, 0, JK_SUIT, 3, SUIT_CLUB, 0, 2, 10 },
    { "SPADE SQUAD", "SPADE", "SQUAD", "+15 CHIPS FOR EACH SPADE SCORED", 5, 0, JK_SUIT, 4, SUIT_SPADE, 15, 0, 10 },
    { "DIAMOND RING", "DIAMOND", "RING", "+15 CHIPS FOR EACH DIAMOND SCORED", 5, 0, JK_SUIT, 5, SUIT_DIAMOND, 15, 0, 10 },
    { "FACE PAINT", "FACE", "PAINT", "+3 MULT FOR EACH FACE CARD SCORED", 5, 0, JK_FACE, 0, 0, 0, 3, 10 },
    { "ACE UP", "ACE UP", 0, "+20 CHIPS FOR EACH ACE SCORED", 5, 0, JK_ACE, 1, 0, 20, 0, 10 },
    { "PAIR OF SHOES", "PAIR", "SHOES", "+6 MULT FOR A PAIR OR TWO PAIR", 5, 0, JK_HAND, 2, M_PAIRS, 0, 6, 10 },
    { "ODD JOB", "ODD JOB", 0, "+5 MULT FOR THREE KIND OR FULL HOUSE", 5, 0, JK_HAND, 3, M_TRIPLES, 0, 5, 10 },
    { "FOUR PLAY", "FOUR", "PLAY", "+30 CHIPS IF YOU PLAY 4 OR MORE CARDS", 5, 0, JK_MIN, 4, 4, 30, 0, 10 },
    { "BANK SHOT", "BANK", "SHOT", "+2 MULT FOR EACH DISCARD LEFT", 5, 0, JK_DISCARD, 5, 0, 0, 2, 10 },
    /* uncommon */
    { "CROWD FUND", "CROWD", "FUND", "+2 MULT FOR EACH CARD SCORED", 6, 1, JK_PERCARD, 0, 0, 0, 2, 10 },
    { "COIN JAR", "COIN", "JAR", "+1 MULT FOR EVERY $5 YOU HOLD", 6, 1, JK_MONEY, 1, 0, 0, 1, 10 },
    { "LINE UP", "LINE", "UP", "+8 MULT FOR A STRAIGHT", 6, 1, JK_HAND, 2, M_STRAIGHT, 0, 8, 10 },
    { "FLUSH FUND", "FLUSH", "FUND", "+40 CHIPS AND +4 MULT FOR A FLUSH", 6, 1, JK_HAND, 3, M_FLUSH, 40, 4, 10 },
    { "FULL PLATE", "FULL", "PLATE", "+25 CHIPS AND +4 MULT FOR A FULL HOUSE", 6, 1, JK_HAND, 4, HM(H_FULL), 25, 4, 10 },
    { "OLD FAITHFUL", "OLD", "FAITH", "GAINS +1 MULT EACH HAND YOU PLAY", 6, 1, JK_GROW, 5, 0, 0, 0, 10 },
    { "TRIPLE THREAT", "TRIPLE", "THREAT", "X3 MULT FOR THREE OF A KIND", 7, 1, JK_HAND, 0, HM(H_THREE), 0, 0, 30 },
    { "MATCH MAKER", "MATCH", "MAKER", "X2 MULT FOR A PAIR OR TWO PAIR", 7, 1, JK_HAND, 1, M_PAIRS, 0, 0, 20 },
    { "ONE-MAN BAND", "ONE-MAN", "BAND", "X2 MULT IF YOU PLAY EXACTLY 1 CARD", 7, 1, JK_EXACT, 2, 1, 0, 0, 20 },
    /* rare */
    { "CLOSER", "CLOSER", 0, "X3 MULT ON YOUR LAST HAND", 8, 2, JK_LAST, 3, 0, 0, 0, 30 },
    { "GOLDEN TICKET", "GOLD", "TICKET", "X2 MULT FOR FLUSH OR FULL HOUSE", 9, 2, JK_HAND, 4, (uint16_t)(M_FLUSH | HM(H_FULL)), 0, 0, 20 },
    { "FOUR ALARM", "FOUR", "ALARM", "X4 MULT FOR FOUR OF A KIND", 9, 2, JK_HAND, 5, HM(H_FOUR), 0, 0, 40 },
    { "REGAL", "REGAL", 0, "X3 MULT FOR A STRAIGHT FLUSH", 8, 2, JK_HAND, 0, HM(H_STRAIGHTFLUSH), 0, 0, 30 },
    { "GOLD CHEST", "GOLD", "CHEST", "+50 CHIPS AND +8 MULT IF YOU HAVE $15", 8, 2, JK_RICH, 1, 15, 50, 8, 10 },
};

const BossDef BOSSES[NUM_BOSSES] = {
    { "THE CLIFF", "SCORE TARGET IS DOUBLED", BE_CLIFF, 0 },
    { "THE DROUGHT", "YOU GET NO DISCARDS THIS ROUND", BE_DROUGHT, 0 },
    { "THE LAST HAND", "YOU GET ONLY 1 HAND THIS ROUND", BE_LASTHAND, 0 },
    { "THE CURSE", "FACE CARDS GIVE NO CHIPS", BE_FACE0, 0 },
    { "THE FROST", "SPADES GIVE NO CHIPS", BE_SUIT0, SUIT_SPADE },
    { "THE EMBER", "HEARTS GIVE NO CHIPS", BE_SUIT0, SUIT_HEART },
    { "THE THORN", "CLUBS GIVE NO CHIPS", BE_SUIT0, SUIT_CLUB },
    { "THE PRISM", "DIAMONDS GIVE NO CHIPS", BE_SUIT0, SUIT_DIAMOND },
    { "THE TOLL", "LOSE $1 FOR EACH CARD PLAYED", BE_TOLL, 0 },
    { "THE SHARD", "HAND BASE CHIPS AND MULT ARE HALVED", BE_SHARD, 0 },
    { "THE RUST", "YOUR HAND LOSES 1 LEVEL EACH PLAY", BE_RUST, 0 },
    { "THE STRICT", "YOU MUST PLAY 5 CARDS", BE_STRICT, 0 },
    { "THE ECHO", "NO HAND TYPE TWICE IN A ROUND", BE_ECHO, 0 },
    { "THE CAGE", "HAND SIZE IS 7 THIS ROUND", BE_CAGE, 0 },
    { "THE STATUE", "CARDS PLAYED THIS ANTE GIVE NO CHIPS", BE_STATUE, 0 },
};

/* ---------- small helpers ---------- */
static void zero_bytes(void *p, int n)
{
    uint8_t *b = (uint8_t *)p;
    for (int i = 0; i < n; i++) b[i] = 0;
}

static uint32_t rng_next(Game *g)
{
    uint32_t x = g->rng;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static uint32_t rng_below(Game *g, uint32_t n)
{
    if (n == 0u) return 0u;
    return rng_next(g) % n;
}

static void add_money(Game *g, int delta)
{
    int m = (int)g->money + delta;
    if (m < 0) m = 0;
    if (m > 9999) m = 9999;
    g->money = (uint16_t)m;
}

int card_chips(int id)
{
    int r = card_rank(id);
    if (r == RANK_ACE) return 11;
    if (r >= RANK_JACK) return 10;
    return r + 2;
}

const char *rank_text(int id)
{
    static const char *R[NUM_RANKS] = {
        "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"
    };
    int r = card_rank(id);
    if (r < 0 || r >= NUM_RANKS) r = 0;
    return R[r];
}

const char *hand_name(int type)
{
    if (type < 0 || type >= NUM_HANDS) return "";
    return HANDS[type].name;
}

/* ---------- poker hands ---------- */
void hand_eval(const uint8_t *cards, int n, HandEval *out)
{
    int rc[NUM_RANKS];
    int sc[4] = { 0, 0, 0, 0 };
    for (int r = 0; r < NUM_RANKS; r++) rc[r] = 0;
    if (n > PLAY_MAX) n = PLAY_MAX;
    for (int i = 0; i < n; i++) {
        rc[card_rank(cards[i])]++;
        sc[card_suit(cards[i])]++;
    }
    int flush = 0;
    if (n == 5) {
        for (int s = 0; s < 4; s++) if (sc[s] == 5) flush = 1;
    }
    int straight = 0;
    if (n == 5) {
        int distinct = 0;
        for (int r = 0; r < NUM_RANKS; r++) if (rc[r]) distinct++;
        if (distinct == 5) {
            for (int r0 = 0; r0 <= 8; r0++) {
                if (rc[r0] && rc[r0 + 1] && rc[r0 + 2] && rc[r0 + 3] && rc[r0 + 4]) straight = 1;
            }
            /* A-2-3-4-5: the ace plays low */
            if (rc[12] && rc[0] && rc[1] && rc[2] && rc[3]) straight = 1;
        }
    }
    int four = 0, three = 0, pairs = 0, hi_rank = 0;
    for (int r = NUM_RANKS - 1; r >= 0; r--) {
        if (rc[r]) { hi_rank = r; break; }
    }
    for (int r = 0; r < NUM_RANKS; r++) {
        if (rc[r] == 4) four = 1;
        else if (rc[r] == 3) three = 1;
        else if (rc[r] == 2) pairs++;
    }
    int type;
    if (straight && flush) type = H_STRAIGHTFLUSH;
    else if (four) type = H_FOUR;
    else if (three && pairs >= 1) type = H_FULL;
    else if (flush) type = H_FLUSH;
    else if (straight) type = H_STRAIGHT;
    else if (three) type = H_THREE;
    else if (pairs == 2) type = H_TWOPAIR;
    else if (pairs == 1) type = H_PAIR;
    else type = H_HIGH;

    uint8_t mask = 0;
    int sn = 0;
    for (int i = 0; i < n; i++) {
        int r = card_rank(cards[i]);
        int take;
        switch (type) {
        case H_HIGH: take = (r == hi_rank); break;
        case H_PAIR: take = (rc[r] == 2); break;
        case H_TWOPAIR: take = (rc[r] == 2); break;
        case H_THREE: take = (rc[r] == 3); break;
        case H_FOUR: take = (rc[r] == 4); break;
        default: take = 1; break;
        }
        if (take) { mask |= (uint8_t)(1u << i); sn++; }
    }
    out->type = type;
    out->score_mask = mask;
    out->scoring_n = sn;
}

void hand_base(const Game *g, int type, int shard, int *chips, int *mult)
{
    int lvl = g->lvl[type];
    if (lvl < 1) lvl = 1;
    int c = HANDS[type].chips + (lvl - 1) * HANDS[type].lvl_chips;
    int m = HANDS[type].mult + (lvl - 1) * HANDS[type].lvl_mult;
    if (shard) { c = (c + 1) / 2; m = (m + 1) / 2; }
    *chips = c;
    *mult = m;
}

/* ---------- blind helpers ---------- */
int game_boss_for_ante(const Game *g, int ante)
{
    int idx = (ante - 1) % NUM_BOSSES;
    if (idx < 0) idx = 0;
    int b = g->boss_order[idx];
    if (b < 0 || b >= NUM_BOSSES) b = 0;
    return b;
}

int game_boss_kind(const Game *g)
{
    if (g->blind_idx != BL_BOSS) return BE_NONE;
    return BOSSES[game_boss_for_ante(g, g->ante)].kind;
}

const BossDef *game_blind_boss(const Game *g)
{
    if (g->blind_idx != BL_BOSS) return 0;
    return &BOSSES[game_boss_for_ante(g, g->ante)];
}

int game_reward(int blind_idx)
{
    return blind_idx == BL_SMALL ? 3 : blind_idx == BL_BIG ? 4 : 5;
}

int game_skip_bonus(int blind_idx)
{
    return blind_idx == BL_SMALL ? 2 : blind_idx == BL_BIG ? 3 : 0;
}

int game_joker_count(const Game *g)
{
    int n = 0;
    for (int i = 0; i < JOKER_SLOTS; i++) if (g->joker[i] >= 0) n++;
    return n;
}

int game_sel_count(const Game *g)
{
    int n = 0;
    for (int i = 0; i < g->hand_n; i++) if (g->sel[i]) n++;
    return n;
}

int game_sell_value(int joker_id)
{
    if (joker_id < 0 || joker_id >= NUM_JOKERS) return 1;
    int v = JOKERS[joker_id].cost / 2;
    return v < 1 ? 1 : v;
}

uint32_t game_target_for(const Game *g, int ante, int blind_idx)
{
    if (blind_idx < 0) blind_idx = 0;
    if (blind_idx > 2) blind_idx = 2;
    uint32_t t;
    if (ante <= NUM_ANTES) {
        int a = ante < 1 ? 1 : ante;
        t = BASE_TARGET[a - 1][blind_idx];
    } else {
        int k = ante - NUM_ANTES - 1;
        uint64_t base = 110000ull;
        for (int i = 0; i < k; i++) {
            base *= 5;
            if (base > (uint64_t)SCORE_CAP) { base = SCORE_CAP; break; }
        }
        if (blind_idx == BL_BIG) base = base * 3 / 2;
        else if (blind_idx == BL_BOSS) base = base * 2;
        t = base > (uint64_t)SCORE_CAP ? (uint32_t)SCORE_CAP : (uint32_t)base;
    }
    if (blind_idx == BL_BOSS) {
        int b = game_boss_for_ante(g, ante);
        if (BOSSES[b].kind == BE_CLIFF) {
            uint64_t d = (uint64_t)t * 2;
            t = d > (uint64_t)SCORE_CAP ? (uint32_t)SCORE_CAP : (uint32_t)d;
        }
    }
    return t;
}

uint32_t game_target(const Game *g)
{
    return game_target_for(g, g->ante, g->blind_idx);
}

int game_score_shown(const Game *g)
{
    if (!g->anim || g->anim_void || g->anim_nsteps == 0) return (int)g->round_score;
    if (g->anim_show < g->anim_nsteps && g->anim_steps[g->anim_show].kind == STEP_TOTAL)
        return (int)g->round_score;
    int v = (int)g->round_score - g->anim_gain;
    return v < 0 ? 0 : v;
}

void game_preview(const Game *g, int *type, const char **why)
{
    uint8_t cards[PLAY_MAX];
    int n = 0;
    for (int i = 0; i < g->hand_n && n < PLAY_MAX; i++) {
        if (g->sel[i]) cards[n++] = g->hand[i];
    }
    if (why) *why = 0;
    if (n == 0) {
        if (type) *type = -1;
        return;
    }
    HandEval ev;
    hand_eval(cards, n, &ev);
    if (type) *type = ev.type;
    int bk = game_boss_kind(g);
    if (bk == BE_STRICT && n != 5) {
        if (why) *why = HINT_STRICT;
    } else if (bk == BE_ECHO && (g->hand_used & (uint8_t)(1u << ev.type))) {
        if (why) *why = HINT_ECHO;
    }
}

/* ---------- save file ---------- */
static void put8(uint8_t *b, int *p, uint8_t v) { b[(*p)++] = v; }
static void put16(uint8_t *b, int *p, uint16_t v)
{
    b[(*p)++] = (uint8_t)(v & 0xffu);
    b[(*p)++] = (uint8_t)(v >> 8);
}
static void put32(uint8_t *b, int *p, uint32_t v)
{
    b[(*p)++] = (uint8_t)(v & 0xffu);
    b[(*p)++] = (uint8_t)((v >> 8) & 0xffu);
    b[(*p)++] = (uint8_t)((v >> 16) & 0xffu);
    b[(*p)++] = (uint8_t)((v >> 24) & 0xffu);
}
static uint8_t get8(const uint8_t *b, int *p) { return b[(*p)++]; }
static uint16_t get16(const uint8_t *b, int *p)
{
    uint16_t v = (uint16_t)b[*p];
    v = (uint16_t)(v | ((uint16_t)b[*p + 1] << 8));
    *p += 2;
    return v;
}
static uint32_t get32(const uint8_t *b, int *p)
{
    uint32_t v = (uint32_t)b[*p] | ((uint32_t)b[*p + 1] << 8) |
                 ((uint32_t)b[*p + 2] << 16) | ((uint32_t)b[*p + 3] << 24);
    *p += 4;
    return v;
}

static int valid_run(const Game *g)
{
    if (g->ante < 1 || g->ante > 99) return 0;
    if (g->blind_idx > 2) return 0;
    if (g->money > 9999) return 0;
    if (g->stage != ST_BLIND && g->stage != ST_PLAY && g->stage != ST_SHOP && g->stage != ST_CASHOUT) return 0;
    for (int i = 0; i < NUM_HANDS; i++) {
        if (g->lvl[i] < 1 || g->lvl[i] > 99) return 0;
    }
    int empty = 0;
    for (int i = 0; i < JOKER_SLOTS; i++) {
        int j = g->joker[i];
        if (j < -1 || j >= NUM_JOKERS) return 0;
        if (j < 0) empty = 1;
        else if (empty) return 0;
    }
    uint8_t seen[64];
    for (int i = 0; i < 64; i++) seen[i] = 0;
    for (int i = 0; i < NUM_BOSSES; i++) {
        int v = g->boss_order[i];
        if (v >= NUM_BOSSES || seen[v]) return 0;
        seen[v] = 1;
    }
    for (int i = 0; i < 64; i++) seen[i] = 0;
    for (int i = 0; i < DECK_SIZE; i++) {
        int v = g->deck[i];
        if (v >= DECK_SIZE || seen[v]) return 0;
        seen[v] = 1;
    }
    if (g->deck_pos > g->deck_n || g->deck_n > DECK_SIZE) return 0;
    if (g->hand_size < 1 || g->hand_size > HAND_CAP) return 0;
    if (g->hand_n > HAND_CAP || g->hand_n > g->hand_size) return 0;
    /* the hand is made of cards taken from the deck; no hand card may be in
     * the part of the deck that is still to be drawn */
    for (int i = 0; i < 64; i++) seen[i] = 0;
    for (int i = g->deck_pos; i < g->deck_n; i++) seen[g->deck[i]] = 1;
    for (int i = 0; i < g->hand_n; i++) {
        int v = g->hand[i];
        if (v >= DECK_SIZE || seen[v]) return 0;
        seen[v] = 1;
    }
    if (g->target > SCORE_CAP || g->round_score > SCORE_CAP) return 0;
    if (g->reward > 10 || g->hands_left > 10 || g->discards_left > 10) return 0;
    for (int k = 0; k < SHOP_JOKERS; k++) {
        if (g->shop_j[k] < -1 || g->shop_j[k] >= NUM_JOKERS) return 0;
        if (g->shop_j_sold[k] > 1) return 0;
    }
    if (g->shop_up < -1 || g->shop_up >= NUM_HANDS || g->shop_up_sold > 1) return 0;
    if (g->reroll_cost < 1 || g->reroll_cost > 50) return 0;
    if (g->sel_joker < -1 || g->sel_joker >= JOKER_SLOTS) return 0;
    if (g->cash_reward > 1000 || g->cash_hands > 1000 || g->cash_interest > 1000 || g->cash_total > 3000) return 0;
    return 1;
}

#ifdef BAL_TEST
int bal_test_valid(const Game *g) { return valid_run(g); }
#endif

void game_save(Game *g)
{
    uint8_t b[SAVE_BYTES];
    int p = 0;
    int ra = (g->run_active && (g->stage == ST_BLIND || g->stage == ST_PLAY ||
              g->stage == ST_SHOP || g->stage == ST_CASHOUT)) ? 1 : 0;
    put8(b, &p, 'B'); put8(b, &p, 'L'); put8(b, &p, 'T'); put8(b, &p, '1');
    put8(b, &p, 1);
    put8(b, &p, (uint8_t)ra);
    put16(b, &p, g->best_ante);
    put16(b, &p, g->wins);
    put16(b, &p, g->runs);
    put8(b, &p, ra ? g->stage : 0);
    put8(b, &p, g->ante);
    put8(b, &p, g->blind_idx);
    put8(b, &p, g->sort_mode);
    put16(b, &p, g->money);
    for (int i = 0; i < NUM_HANDS; i++) put8(b, &p, g->lvl[i]);
    for (int i = 0; i < JOKER_SLOTS; i++) put8(b, &p, (uint8_t)g->joker[i]);
    for (int i = 0; i < JOKER_SLOTS; i++) put8(b, &p, g->joker_ctr[i]);
    for (int i = 0; i < NUM_BOSSES; i++) put8(b, &p, g->boss_order[i]);
    for (int i = 0; i < DECK_SIZE; i++) put8(b, &p, g->deck[i]);
    put8(b, &p, g->deck_pos);
    put8(b, &p, g->deck_n);
    put8(b, &p, g->hand_n);
    for (int i = 0; i < HAND_CAP; i++) put8(b, &p, g->hand[i]);
    put32(b, &p, g->target);
    put32(b, &p, g->round_score);
    put8(b, &p, g->reward);
    put8(b, &p, g->hands_left);
    put8(b, &p, g->discards_left);
    put8(b, &p, g->hand_size);
    put32(b, &p, g->ante_lo);
    put32(b, &p, g->ante_hi);
    put8(b, &p, g->hand_used);
    for (int k = 0; k < SHOP_JOKERS; k++) put8(b, &p, (uint8_t)g->shop_j[k]);
    for (int k = 0; k < SHOP_JOKERS; k++) put8(b, &p, g->shop_j_sold[k]);
    put8(b, &p, (uint8_t)g->shop_up);
    put8(b, &p, g->shop_up_sold);
    put8(b, &p, g->reroll_cost);
    put8(b, &p, (uint8_t)g->sel_joker);
    put16(b, &p, g->cash_reward);
    put16(b, &p, g->cash_hands);
    put16(b, &p, g->cash_interest);
    put16(b, &p, g->cash_total);
    put32(b, &p, g->rng);
    if (p != SAVE_BYTES) return;
    hb_fs_mkdir(DATA_DIR);
    hb_fs_write(SAVE_PATH, b, SAVE_BYTES);
}

static void load_save(Game *g)
{
    uint8_t b[SAVE_BYTES];
    if (hb_fs_read(SAVE_PATH, b, SAVE_BYTES) != SAVE_BYTES) return;
    if (b[0] != 'B' || b[1] != 'L' || b[2] != 'T' || b[3] != '1' || b[4] != 1) return;
    int p = 5;
    uint8_t flags = get8(b, &p);
    uint16_t best = get16(b, &p), wins = get16(b, &p), runs = get16(b, &p);
    if (best > 999 || wins > 9999 || runs > 9999) return;
    uint8_t sstage = get8(b, &p);
    g->best_ante = best;
    g->wins = wins;
    g->runs = runs;
    g->stage = sstage;
    g->ante = get8(b, &p);
    g->blind_idx = get8(b, &p);
    g->sort_mode = get8(b, &p);
    g->money = get16(b, &p);
    for (int i = 0; i < NUM_HANDS; i++) g->lvl[i] = get8(b, &p);
    for (int i = 0; i < JOKER_SLOTS; i++) g->joker[i] = (int8_t)get8(b, &p);
    for (int i = 0; i < JOKER_SLOTS; i++) g->joker_ctr[i] = get8(b, &p);
    for (int i = 0; i < NUM_BOSSES; i++) g->boss_order[i] = get8(b, &p);
    for (int i = 0; i < DECK_SIZE; i++) g->deck[i] = get8(b, &p);
    g->deck_pos = get8(b, &p);
    g->deck_n = get8(b, &p);
    g->hand_n = get8(b, &p);
    for (int i = 0; i < HAND_CAP; i++) g->hand[i] = get8(b, &p);
    g->target = get32(b, &p);
    g->round_score = get32(b, &p);
    g->reward = get8(b, &p);
    g->hands_left = get8(b, &p);
    g->discards_left = get8(b, &p);
    g->hand_size = get8(b, &p);
    g->ante_lo = get32(b, &p);
    g->ante_hi = get32(b, &p);
    g->hand_used = get8(b, &p);
    for (int k = 0; k < SHOP_JOKERS; k++) g->shop_j[k] = (int8_t)get8(b, &p);
    for (int k = 0; k < SHOP_JOKERS; k++) g->shop_j_sold[k] = get8(b, &p);
    g->shop_up = (int8_t)get8(b, &p);
    g->shop_up_sold = get8(b, &p);
    g->reroll_cost = get8(b, &p);
    g->sel_joker = (int8_t)get8(b, &p);
    g->cash_reward = get16(b, &p);
    g->cash_hands = get16(b, &p);
    g->cash_interest = get16(b, &p);
    g->cash_total = get16(b, &p);
    g->rng = get32(b, &p);
    if (p != SAVE_BYTES) { g->stage = ST_TITLE; return; }
    if (g->rng == 0u) g->rng = 0x9e3779b9u;
    for (int i = 0; i < HAND_CAP; i++) g->sel[i] = 0;
    g->info_joker = -1;
    g->anim = 0;
    g->anim_void = 0;
    g->anim_pending = PEND_NONE;
    g->anim_nsteps = 0;
    g->prev_stage = ST_TITLE;
    if ((flags & 1) && valid_run(g)) {
        g->run_active = 1;
    } else {
        g->run_active = 0;
        g->stage = ST_TITLE;
        g->info_joker = -1;
        g->sel_joker = -1;
    }
}

/* ---------- lifecycle ---------- */
void game_init(Game *g)
{
    zero_bytes(g, (int)sizeof(Game));
    g->stage = ST_TITLE;
    g->prev_stage = ST_TITLE;
    g->info_joker = -1;
    g->sel_joker = -1;
    g->sort_mode = 0;
    g->reroll_cost = 2;
    for (int i = 0; i < NUM_HANDS; i++) g->lvl[i] = 1;
    for (int i = 0; i < JOKER_SLOTS; i++) g->joker[i] = -1;
    for (int k = 0; k < SHOP_JOKERS; k++) { g->shop_j[k] = -1; g->shop_j_sold[k] = 1; }
    g->shop_up = -1;
    g->shop_up_sold = 1;
    g->rng = 0x9e3779b9u;
    load_save(g);
    g->anim = 0;
    g->anim_pending = PEND_NONE;
    g->anim_void = 0;
    g->anim_nsteps = 0;
    g->info_joker = -1;
    g->prev_stage = ST_TITLE;
}

void game_new_run(Game *g)
{
    uint16_t best = g->best_ante, wins = g->wins, runs = g->runs;
    uint32_t seed = g->rng ^ 0x5bd1e995u;
    seed ^= seed >> 15;
    seed *= 0x2c1b3c6du;
    seed ^= seed >> 12;
    zero_bytes(g, (int)sizeof(Game));
    g->best_ante = best;
    g->wins = wins;
    g->runs = (uint16_t)(runs >= 9999 ? 9999 : runs + 1);
    g->rng = seed ? seed : 0x1234567u;
    for (int i = 0; i < NUM_BOSSES; i++) g->boss_order[i] = (uint8_t)i;
    for (int i = 0; i < DECK_SIZE; i++) g->deck[i] = (uint8_t)i;
    for (int i = NUM_BOSSES - 1; i > 0; i--) {
        int j = (int)rng_below(g, (uint32_t)(i + 1));
        uint8_t t = g->boss_order[i];
        g->boss_order[i] = g->boss_order[j];
        g->boss_order[j] = t;
    }
    g->ante = 1;
    g->blind_idx = BL_SMALL;
    g->sort_mode = 0;
    g->money = 4;
    for (int i = 0; i < NUM_HANDS; i++) g->lvl[i] = 1;
    for (int i = 0; i < JOKER_SLOTS; i++) { g->joker[i] = -1; g->joker_ctr[i] = 0; }
    for (int k = 0; k < SHOP_JOKERS; k++) { g->shop_j[k] = -1; g->shop_j_sold[k] = 1; }
    g->shop_up = -1;
    g->shop_up_sold = 1;
    g->reroll_cost = 2;
    g->sel_joker = -1;
    g->hand_size = HAND_CAP;
    g->info_joker = -1;
    g->anim = 0;
    g->anim_pending = PEND_NONE;
    g->prev_stage = ST_TITLE;
    g->run_active = 1;
    g->stage = ST_BLIND;
    game_save(g);
}

void game_open_help(Game *g)
{
    if (g->stage != ST_TITLE) return;
    g->prev_stage = ST_TITLE;
    g->stage = ST_HELP;
}

void game_close_help(Game *g)
{
    if (g->stage != ST_HELP) return;
    g->stage = g->prev_stage;
}

void game_title(Game *g)
{
    g->stage = ST_TITLE;
    g->info_joker = -1;
    g->anim = 0;
    g->anim_pending = PEND_NONE;
}

void game_abandon(Game *g)
{
    g->run_active = 0;
    g->anim = 0;
    g->anim_pending = PEND_NONE;
    g->info_joker = -1;
    g->sel_joker = -1;
    g->stage = ST_TITLE;
    game_save(g);
}

/* ---------- deck ---------- */
static void shuffle_rest(Game *g)
{
    uint8_t inhand[DECK_SIZE];
    for (int i = 0; i < DECK_SIZE; i++) inhand[i] = 0;
    for (int i = 0; i < g->hand_n; i++) inhand[g->hand[i]] = 1;
    int n = 0;
    for (int id = 0; id < DECK_SIZE; id++) {
        if (!inhand[id]) g->deck[n++] = (uint8_t)id;
    }
    for (int i = n - 1; i > 0; i--) {
        int j = (int)rng_below(g, (uint32_t)(i + 1));
        if (j != i) {
            uint8_t t = g->deck[i];
            g->deck[i] = g->deck[j];
            g->deck[j] = t;
        }
    }
    g->deck_n = (uint8_t)n;
    g->deck_pos = 0;
}

static void refill_hand(Game *g)
{
    while (g->hand_n < g->hand_size) {
        if (g->deck_pos >= g->deck_n) shuffle_rest(g);
        if (g->deck_pos >= g->deck_n) break;
        g->hand[g->hand_n++] = g->deck[g->deck_pos++];
    }
}

static int hand_less(const Game *g, int a, int b)
{
    int ra = card_rank(a), rb = card_rank(b);
    int sa = card_suit(a), sb = card_suit(b);
    if (g->sort_mode == 0) {
        if (ra != rb) return ra > rb;
        return sa < sb;
    }
    if (sa != sb) return sa < sb;
    return ra > rb;
}

static void sort_hand(Game *g, int keep_sel)
{
    uint64_t selmask = 0;
    if (keep_sel) {
        for (int i = 0; i < g->hand_n; i++) if (g->sel[i]) selmask |= (1ull << g->hand[i]);
    }
    for (int i = 1; i < g->hand_n; i++) {
        uint8_t v = g->hand[i];
        int j = i;
        while (j > 0 && hand_less(g, v, g->hand[j - 1])) {
            g->hand[j] = g->hand[j - 1];
            j--;
        }
        g->hand[j] = v;
    }
    for (int i = 0; i < HAND_CAP; i++) g->sel[i] = 0;
    if (keep_sel) {
        for (int i = 0; i < g->hand_n; i++) {
            if ((selmask >> g->hand[i]) & 1ull) g->sel[i] = 1;
        }
    }
}

/* ---------- blind flow ---------- */
static void next_blind(Game *g)
{
    if (g->blind_idx == BL_BOSS) {
        if (g->ante < 99) g->ante++;           /* same limit as the save file */
        g->blind_idx = BL_SMALL;
        g->ante_lo = 0;
        g->ante_hi = 0;
    } else {
        g->blind_idx++;
    }
    g->stage = ST_BLIND;
    g->info_joker = -1;
    g->sel_joker = -1;
    g->anim = 0;
    g->anim_pending = PEND_NONE;
    game_save(g);
}

void game_play_blind(Game *g)
{
    if (g->stage != ST_BLIND) return;
    int bk = game_boss_kind(g);
    g->target = game_target(g);
    g->reward = (uint8_t)game_reward(g->blind_idx);
    g->hands_left = (bk == BE_LASTHAND) ? 1 : 4;
    g->discards_left = (bk == BE_DROUGHT) ? 0 : 3;
    g->hand_size = (bk == BE_CAGE) ? (HAND_CAP - 1) : HAND_CAP;
    g->round_score = 0;
    g->hand_used = 0;
    g->hand_n = 0;
    g->deck_pos = 0;
    g->deck_n = 0;
    for (int i = 0; i < HAND_CAP; i++) g->sel[i] = 0;
    refill_hand(g);
    sort_hand(g, 0);
    g->anim = 0;
    g->anim_void = 0;
    g->anim_pending = PEND_NONE;
    g->anim_nsteps = 0;
    g->info_joker = -1;
    g->sel_joker = -1;
    g->stage = ST_PLAY;
    game_save(g);
}

void game_skip_blind(Game *g)
{
    if (g->stage != ST_BLIND || g->blind_idx == BL_BOSS) return;
    add_money(g, game_skip_bonus(g->blind_idx));
    next_blind(g);
}

/* ---------- round actions ---------- */
void game_card_tap(Game *g, int hand_idx)
{
    if (g->stage != ST_PLAY || g->anim) return;
    if (hand_idx < 0 || hand_idx >= g->hand_n) return;
    if (g->sel[hand_idx]) {
        g->sel[hand_idx] = 0;
        return;
    }
    if (game_sel_count(g) >= PLAY_MAX) return;
    g->sel[hand_idx] = 1;
}

void game_sort(Game *g)
{
    if (g->stage != ST_PLAY || g->anim) return;
    g->sort_mode = (uint8_t)(g->sort_mode ? 0 : 1);
    sort_hand(g, 1);
    game_save(g);
}

void game_discard(Game *g)
{
    if (g->stage != ST_PLAY || g->anim || g->discards_left == 0) return;
    int cnt = game_sel_count(g);
    if (cnt < 1 || cnt > PLAY_MAX) return;
    int w = 0;
    for (int i = 0; i < g->hand_n; i++) {
        if (g->sel[i]) continue;
        g->hand[w++] = g->hand[i];
    }
    g->hand_n = (uint8_t)w;
    for (int i = 0; i < HAND_CAP; i++) g->sel[i] = 0;
    g->discards_left--;
    refill_hand(g);
    sort_hand(g, 0);
    game_save(g);
}

static int card_debuff(const Game *g, int bk, int boss_suit, int id)
{
    if (bk == BE_FACE0 && card_rank(id) >= RANK_JACK) return 1;
    if (bk == BE_SUIT0 && card_suit(id) == boss_suit) return 1;
    if (bk == BE_STATUE) {
        if (id < 32) {
            if ((g->ante_lo >> id) & 1u) return 1;
        } else {
            if ((g->ante_hi >> (id - 32)) & 1u) return 1;
        }
    }
    return 0;
}

static void joker_calc(Game *g, int slot, int type, int n_played, const uint8_t *played,
                       uint8_t ev_mask, const uint8_t *worth, int sworth_n,
                       int hands_before, int discards_before,
                       int *oc, int *om, int *ox)
{
    const JokerDef *d = &JOKERS[g->joker[slot]];
    int c = 0, m = 0, x = 10;
    switch (d->kind) {
    case JK_FLAT:
        c = d->chips; m = d->mult; x = d->x10;
        break;
    case JK_HAND:
        if (d->param & (1u << type)) { c = d->chips; m = d->mult; x = d->x10; }
        break;
    case JK_SUIT: {
        int cnt = 0;
        for (int i = 0; i < n_played; i++) {
            if (!(ev_mask & (1u << i))) continue;
            if (!worth[i]) continue;
            if (card_suit(played[i]) == (int)d->param) cnt++;
        }
        c = d->chips * cnt;
        m = d->mult * cnt;
        break;
    }
    case JK_FACE: {
        int cnt = 0;
        for (int i = 0; i < n_played; i++) {
            if (!(ev_mask & (1u << i))) continue;
            if (!worth[i]) continue;
            if (card_rank(played[i]) >= RANK_JACK) cnt++;
        }
        m = d->mult * cnt;
        break;
    }
    case JK_ACE: {
        int cnt = 0;
        for (int i = 0; i < n_played; i++) {
            if (!(ev_mask & (1u << i))) continue;
            if (!worth[i]) continue;
            if (card_rank(played[i]) == RANK_ACE) cnt++;
        }
        c = d->chips * cnt;
        break;
    }
    case JK_PERCARD:
        m = d->mult * sworth_n;
        break;
    case JK_MONEY:
        m = d->mult * (int)(g->money / 5);
        break;
    case JK_LAST:
        if (hands_before == 1) { c = d->chips; m = d->mult; x = d->x10; }
        break;
    case JK_GROW:
        m = g->joker_ctr[slot];
        break;
    case JK_DISCARD:
        m = d->mult * discards_before;
        break;
    case JK_EXACT:
        if (n_played == (int)d->param) { c = d->chips; m = d->mult; x = d->x10; }
        break;
    case JK_MIN:
        if (n_played >= (int)d->param) { c = d->chips; m = d->mult; x = d->x10; }
        break;
    case JK_RICH:
        if ((int)g->money >= (int)d->param) { c = d->chips; m = d->mult; x = d->x10; }
        break;
    default:
        break;
    }
    *oc = c;
    *om = m;
    *ox = x;
}

static void apply_step(Game *g, const ScoreStep *s)
{
    if (s->kind == STEP_CARD) {
        g->anim_chips += s->chips;
    } else if (s->kind == STEP_JOKER) {
        g->anim_chips += s->chips;
        g->anim_mult += s->mult;
        if (s->x10 != 10) g->anim_mult = (int32_t)((int64_t)g->anim_mult * s->x10 / 10);
    }
}

static void finish_anim(Game *g)
{
    uint8_t pend = g->anim_pending;
    g->anim = 0;
    g->anim_void = 0;
    g->anim_nsteps = 0;
    g->anim_pending = PEND_NONE;
    if (pend == PEND_DRAW) {
        refill_hand(g);
        sort_hand(g, 0);
        game_save(g);
    } else if (pend == PEND_WIN) {
        g->cash_reward = g->reward;
        g->cash_hands = g->hands_left;
        g->cash_interest = (uint16_t)((g->money / 5) > 5 ? 5 : (g->money / 5));
        g->cash_total = (uint16_t)(g->cash_reward + g->cash_hands + g->cash_interest);
        add_money(g, (int)g->cash_total);
        g->stage = ST_CASHOUT;
        game_save(g);
    } else if (pend == PEND_LOSE) {
        if (g->best_ante < g->ante) g->best_ante = g->ante;
        g->run_active = 0;
        g->stage = ST_OVER;
        game_save(g);
    }
}

void game_play_hand(Game *g)
{
    if (g->stage != ST_PLAY || g->anim || g->hands_left == 0) return;
    uint8_t played[PLAY_MAX];
    uint8_t worth[PLAY_MAX];
    int n = 0;
    for (int i = 0; i < g->hand_n && n < PLAY_MAX; i++) {
        if (g->sel[i]) played[n++] = g->hand[i];
    }
    if (n == 0) return;
    HandEval ev;
    hand_eval(played, n, &ev);

    int bk = game_boss_kind(g);
    int boss_suit = -1;
    if (bk == BE_SUIT0) boss_suit = BOSSES[game_boss_for_ante(g, g->ante)].param;
    int voided = 0;
    if (bk == BE_STRICT && n != 5) voided = 1;
    if (bk == BE_ECHO && (g->hand_used & (uint8_t)(1u << ev.type))) voided = 1;

    int chips, mult;
    hand_base(g, ev.type, bk == BE_SHARD, &chips, &mult);
    int base_chips = chips, base_mult = mult;
    int sworth_n = 0;
    for (int i = 0; i < n; i++) {
        worth[i] = (uint8_t)(card_debuff(g, bk, boss_suit, played[i]) ? 0 : 1);
        if ((ev.score_mask & (1u << i)) && worth[i]) sworth_n++;
    }

    int nsteps = 0;
    int32_t gain = 0;
    uint8_t anim_mask = 0;
    int hands_before = (int)g->hands_left;
    int discards_before = (int)g->discards_left;
    if (!voided) {
        for (int i = 0; i < n; i++) {
            if (!(ev.score_mask & (1u << i))) continue;
            if (!worth[i]) continue;
            int cc = card_chips(played[i]);
            chips += cc;
            ScoreStep *s = &g->anim_steps[nsteps++];
            s->kind = STEP_CARD;
            s->idx = (uint8_t)i;
            s->chips = (int16_t)cc;
            s->mult = 0;
            s->x10 = 10;
            s->gain = 0;
            anim_mask |= (uint8_t)(1u << i);
        }
        for (int slot = 0; slot < JOKER_SLOTS; slot++) {
            int id = g->joker[slot];
            if (id < 0) continue;
            if (JOKERS[id].kind == JK_GROW && g->joker_ctr[slot] < 250) g->joker_ctr[slot]++;
            int c, m, x;
            joker_calc(g, slot, ev.type, n, played, ev.score_mask, worth, sworth_n,
                       hands_before, discards_before, &c, &m, &x);
            if (c == 0 && m == 0 && x == 10) continue;
            if (nsteps >= MAX_STEPS - 1) break;
            ScoreStep *s = &g->anim_steps[nsteps++];
            s->kind = STEP_JOKER;
            s->idx = (uint8_t)slot;
            s->chips = (int16_t)c;
            s->mult = (int16_t)m;
            s->x10 = (int16_t)x;
            s->gain = 0;
            chips += c;
            mult += m;
            if (x != 10) mult = (int)((int64_t)mult * x / 10);
        }
        int64_t tot = (int64_t)chips * mult;
        if (tot < 0) tot = 0;
        if (tot > (int64_t)SCORE_CAP) tot = SCORE_CAP;
        gain = (int32_t)tot;
        ScoreStep *s = &g->anim_steps[nsteps++];
        s->kind = STEP_TOTAL;
        s->idx = 0;
        s->chips = 0;
        s->mult = 0;
        s->x10 = 10;
        s->gain = gain;
    }

    int64_t ns = (int64_t)g->round_score + gain;
    if (ns > (int64_t)SCORE_CAP) ns = SCORE_CAP;
    g->round_score = (uint32_t)ns;
    if (g->hands_left > 0) g->hands_left--;
    if (bk == BE_TOLL) add_money(g, -n);
    if (bk == BE_RUST && !voided && g->lvl[ev.type] > 1) g->lvl[ev.type]--;
    g->hand_used |= (uint8_t)(1u << ev.type);
    for (int i = 0; i < n; i++) {
        int id = played[i];
        if (id < 32) g->ante_lo |= (1u << id);
        else g->ante_hi |= (1u << (id - 32));
    }
    {
        int w = 0;
        for (int i = 0; i < g->hand_n; i++) {
            if (g->sel[i]) continue;
            g->hand[w++] = g->hand[i];
        }
        g->hand_n = (uint8_t)w;
        for (int i = 0; i < HAND_CAP; i++) g->sel[i] = 0;
    }

    g->anim = 1;
    g->anim_void = (uint8_t)voided;
    g->anim_nplayed = (uint8_t)n;
    for (int i = 0; i < PLAY_MAX; i++) g->anim_played[i] = i < n ? played[i] : 0;
    g->anim_score_mask = anim_mask;
    g->anim_type = (uint8_t)ev.type;
    g->anim_nsteps = (uint8_t)nsteps;
    g->anim_chips = base_chips;
    g->anim_mult = base_mult;
    g->anim_gain = gain;
    g->anim_t = 0;
    if (voided) {
        g->anim_show = 0xff;
        g->anim_step = 0;
        g->anim_chips = 0;
        g->anim_mult = 0;
    } else {
        g->anim_show = 0;
        g->anim_step = 1;
        apply_step(g, &g->anim_steps[0]);
    }
    if (g->round_score >= g->target) g->anim_pending = PEND_WIN;
    else if (g->hands_left == 0) g->anim_pending = PEND_LOSE;
    else g->anim_pending = PEND_DRAW;
    g->info_joker = -1;
}

static int anim_step_ms(const Game *g)
{
    if (g->anim_void) return 950;
    if (g->anim_show >= g->anim_nsteps) return 0;
    uint8_t k = g->anim_steps[g->anim_show].kind;
    if (k == STEP_CARD) return 220;
    if (k == STEP_JOKER) return 300;
    return 560;
}

void game_tick(Game *g, uint32_t dt_ms)
{
    if (!g->anim) return;
    int t = (int)g->anim_t + (int)(dt_ms > 250u ? 250u : dt_ms);
    for (int guard = 0; guard < 40 && g->anim; guard++) {
        int dur = anim_step_ms(g);
        if (dur <= 0 || t < dur) break;
        t -= dur;
        if (!g->anim_void && g->anim_step < g->anim_nsteps) {
            g->anim_show = g->anim_step++;
            apply_step(g, &g->anim_steps[g->anim_show]);
        } else {
            finish_anim(g);
        }
    }
    if (g->anim) g->anim_t = (uint16_t)(t > 65000 ? 65000 : t);
}

void game_skip_anim(Game *g)
{
    if (!g->anim) return;
    if (!g->anim_void) {
        while (g->anim_step < g->anim_nsteps) {
            g->anim_show = g->anim_step++;
            apply_step(g, &g->anim_steps[g->anim_show]);
        }
    }
    g->anim_t = 0;
    finish_anim(g);
}

/* ---------- cashout and shop ---------- */
static int joker_owned(const Game *g, int id)
{
    for (int i = 0; i < JOKER_SLOTS; i++) if (g->joker[i] == id) return 1;
    return 0;
}

static int roll_joker(Game *g, int a, int b)
{
    int cand[NUM_JOKERS];
    int nc = 0;
    for (int id = 0; id < NUM_JOKERS; id++) {
        if (id == a || id == b) continue;
        if (joker_owned(g, id)) continue;
        cand[nc++] = id;
    }
    if (nc == 0) return 0;
    return cand[rng_below(g, (uint32_t)nc)];
}

static void roll_offers(Game *g)
{
    g->shop_j[0] = (int8_t)roll_joker(g, -1, -1);
    g->shop_j[1] = (int8_t)roll_joker(g, g->shop_j[0], -1);
    g->shop_j_sold[0] = 0;
    g->shop_j_sold[1] = 0;
    g->shop_up = (int8_t)rng_below(g, NUM_HANDS);
    g->shop_up_sold = 0;
}

void game_collect(Game *g)
{
    if (g->stage != ST_CASHOUT) return;
    if (g->ante == NUM_ANTES && g->blind_idx == BL_BOSS) {
        if (g->wins < 9999) g->wins++;
        if (g->best_ante < g->ante) g->best_ante = g->ante;
        g->run_active = 0;
        g->stage = ST_WIN;
        game_save(g);
    } else {
        g->stage = ST_SHOP;
        g->reroll_cost = 2;
        g->sel_joker = -1;
        g->info_joker = -1;
        g->anim = 0;
        roll_offers(g);
        game_save(g);
    }
}

const char *game_shop_buy_joker(Game *g, int offer)
{
    if (g->stage != ST_SHOP) return "NOT IN SHOP";
    if (offer < 0 || offer >= SHOP_JOKERS || g->shop_j[offer] < 0 || g->shop_j_sold[offer]) return "SOLD";
    int id = g->shop_j[offer];
    if (game_joker_count(g) >= JOKER_SLOTS) return "JOKER SLOTS FULL";
    int cost = JOKERS[id].cost;
    if ((int)g->money < cost) return "NOT ENOUGH $";
    add_money(g, -cost);
    for (int i = 0; i < JOKER_SLOTS; i++) {
        if (g->joker[i] < 0) { g->joker[i] = (int8_t)id; g->joker_ctr[i] = 0; break; }
    }
    g->shop_j_sold[offer] = 1;
    g->sel_joker = -1;
    game_save(g);
    return 0;
}

const char *game_shop_buy_upgrade(Game *g)
{
    if (g->stage != ST_SHOP) return "NOT IN SHOP";
    if (g->shop_up < 0 || g->shop_up_sold) return "SOLD";
    if (g->lvl[g->shop_up] >= 99) return "MAX LEVEL";
    if ((int)g->money < UPGRADE_COST) return "NOT ENOUGH $";
    add_money(g, -UPGRADE_COST);
    g->lvl[g->shop_up]++;
    g->shop_up_sold = 1;
    game_save(g);
    return 0;
}

const char *game_shop_reroll(Game *g)
{
    if (g->stage != ST_SHOP) return "NOT IN SHOP";
    if ((int)g->money < (int)g->reroll_cost) return "NOT ENOUGH $";
    add_money(g, -(int)g->reroll_cost);
    if (g->reroll_cost < 20) g->reroll_cost++;
    g->sel_joker = -1;
    roll_offers(g);
    game_save(g);
    return 0;
}

void game_shop_select_joker(Game *g, int slot)
{
    if (g->stage != ST_SHOP) return;
    if (slot < 0 || slot >= JOKER_SLOTS || g->joker[slot] < 0) { g->sel_joker = -1; return; }
    g->sel_joker = (g->sel_joker == slot) ? (int8_t)-1 : (int8_t)slot;
}

const char *game_shop_sell_selected(Game *g)
{
    if (g->stage != ST_SHOP) return "NOT IN SHOP";
    int slot = g->sel_joker;
    if (slot < 0 || slot >= JOKER_SLOTS || g->joker[slot] < 0) return "SELECT A JOKER";
    int id = g->joker[slot];
    add_money(g, game_sell_value(id));
    for (int i = slot; i < JOKER_SLOTS - 1; i++) {
        g->joker[i] = g->joker[i + 1];
        g->joker_ctr[i] = g->joker_ctr[i + 1];
    }
    g->joker[JOKER_SLOTS - 1] = -1;
    g->joker_ctr[JOKER_SLOTS - 1] = 0;
    g->sel_joker = -1;
    game_save(g);
    return 0;
}

void game_shop_next(Game *g)
{
    if (g->stage != ST_SHOP) return;
    next_blind(g);
}

void game_endless(Game *g)
{
    if (g->stage != ST_WIN) return;
    g->run_active = 1;
    g->ante = (uint8_t)(NUM_ANTES + 1);
    g->blind_idx = BL_SMALL;
    g->ante_lo = 0;
    g->ante_hi = 0;
    g->hand_used = 0;
    g->hand_n = 0;
    g->round_score = 0;
    g->target = 0;
    g->info_joker = -1;
    g->anim = 0;
    g->anim_pending = PEND_NONE;
    g->sel_joker = -1;
    g->stage = ST_BLIND;
    game_save(g);
}
