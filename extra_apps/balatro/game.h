/*
 * Balatro (fan clone for NanoApps, iPod nano 7) - game rules and state.
 * Original code, art and sounds: a poker roguelike inspired by the genre,
 * not a copy of the original game or of any calculator port.
 */
#ifndef BALATRO_GAME_H
#define BALATRO_GAME_H

#include <stdint.h>

#define FB_W 240
#define FB_H 432

#define HAND_CAP 8          /* cards held in hand (2 rows of 4) */
#define PLAY_MAX 5          /* cards in a play or discard */
#define JOKER_SLOTS 5
#define NUM_HANDS 9
#define NUM_RANKS 13
#define DECK_SIZE 52
#define NUM_BOSSES 15
#define NUM_JOKERS 26
#define SHOP_JOKERS 2
#define NUM_ANTES 8
#define UPGRADE_COST 4
#define SCORE_CAP 999999999

#define DATA_DIR "/Data/Balatro"
#define SAVE_PATH DATA_DIR "/save"
#define SAVE_BYTES 156

enum { ST_TITLE = 0, ST_HELP, ST_BLIND, ST_PLAY, ST_CASHOUT, ST_SHOP, ST_WIN, ST_OVER };
enum { H_HIGH = 0, H_PAIR, H_TWOPAIR, H_THREE, H_STRAIGHT, H_FLUSH, H_FULL, H_FOUR, H_STRAIGHTFLUSH };
enum { SUIT_SPADE = 0, SUIT_HEART, SUIT_CLUB, SUIT_DIAMOND };
enum { RANK_JACK = 9, RANK_QUEEN = 10, RANK_KING = 11, RANK_ACE = 12 };
enum { BL_SMALL = 0, BL_BIG = 1, BL_BOSS = 2 };

/* reason texts for hands voided by a boss rule */
#define HINT_STRICT "STRICT: YOU MUST PLAY 5 CARDS"
#define HINT_ECHO "ECHO: HAND ALREADY USED"

/* joker effect kinds */
enum {
    JK_FLAT = 0,   /* always: chips, mult, x10 */
    JK_HAND,       /* if hand type bit is in param: chips, mult, x10 */
    JK_SUIT,       /* per scoring card of suit param: chips, mult */
    JK_FACE,       /* per scoring face card: mult */
    JK_ACE,        /* per scoring ace: chips */
    JK_PERCARD,    /* per scoring card: mult */
    JK_MONEY,      /* per full $5 held: mult */
    JK_LAST,       /* if this is the last hand: chips, mult, x10 */
    JK_GROW,       /* mult = counter; counter +1 each hand played */
    JK_DISCARD,    /* per discard left: mult */
    JK_EXACT,      /* if exactly param cards played: chips, mult, x10 */
    JK_MIN,        /* if at least param cards played: chips, mult, x10 */
    JK_RICH        /* if money >= param: chips, mult, x10 */
};

/* boss blind effects */
enum {
    BE_NONE = 0, BE_CLIFF, BE_DROUGHT, BE_LASTHAND, BE_FACE0, BE_SUIT0, BE_TOLL,
    BE_SHARD, BE_RUST, BE_STRICT, BE_ECHO, BE_CAGE, BE_STATUE
};

/* scoring animation */
enum { STEP_CARD = 1, STEP_JOKER, STEP_TOTAL };
enum { PEND_NONE = 0, PEND_DRAW, PEND_WIN, PEND_LOSE };
#define MAX_STEPS 12

typedef struct {
    const char *name;
    int chips, mult;        /* base values at level 1 */
    int lvl_chips, lvl_mult;/* added per extra level */
} HandDef;

typedef struct {
    const char *name;
    const char *tag1, *tag2;/* short label for the small joker tile */
    const char *desc;
    uint8_t cost, rar, kind, col;
    uint16_t param;
    int16_t chips, mult, x10;
} JokerDef;

typedef struct {
    const char *name;
    const char *desc;
    uint8_t kind, param;
} BossDef;

typedef struct {
    uint8_t kind, idx;
    int16_t chips, mult, x10;
    int32_t gain;
} ScoreStep;

typedef struct {
    uint32_t rng;
    uint8_t stage, prev_stage;
    uint8_t run_active;
    /* stats */
    uint16_t best_ante, wins, runs;
    /* run */
    uint8_t ante, blind_idx, sort_mode;
    uint16_t money;
    uint8_t lvl[NUM_HANDS];
    int8_t joker[JOKER_SLOTS];
    uint8_t joker_ctr[JOKER_SLOTS];
    uint8_t boss_order[NUM_BOSSES];
    uint8_t deck[DECK_SIZE];
    uint8_t deck_pos, deck_n;
    uint8_t hand[HAND_CAP], hand_n;
    uint8_t sel[HAND_CAP];
    uint32_t target, round_score;
    uint8_t reward, hands_left, discards_left, hand_size;
    uint32_t ante_lo, ante_hi;      /* cards played this ante (52-bit set) */
    uint8_t hand_used;              /* hand types played this round */
    /* shop */
    int8_t shop_j[SHOP_JOKERS];
    uint8_t shop_j_sold[SHOP_JOKERS];
    int8_t shop_up;
    uint8_t shop_up_sold;
    uint8_t reroll_cost;
    int8_t sel_joker;
    /* cashout breakdown */
    uint16_t cash_reward, cash_hands, cash_interest, cash_total;
    /* transient */
    int8_t info_joker;              /* joker id shown in detail popup, -1 none */
    uint8_t anim, anim_void;
    uint8_t anim_nplayed, anim_played[PLAY_MAX];
    uint8_t anim_score_mask;        /* bit i: played card i scores and is not debuffed */
    uint8_t anim_type;
    uint8_t anim_nsteps, anim_step, anim_show;
    uint16_t anim_t;
    int32_t anim_chips, anim_mult;
    int32_t anim_gain;
    uint8_t anim_pending;
    ScoreStep anim_steps[MAX_STEPS];
} Game;

typedef struct {
    int type;
    uint8_t score_mask;
    int scoring_n;
} HandEval;

extern const HandDef HANDS[NUM_HANDS];
extern const JokerDef JOKERS[NUM_JOKERS];
extern const BossDef BOSSES[NUM_BOSSES];
extern const uint32_t BASE_TARGET[NUM_ANTES][3];

/* card helpers: id = suit * 13 + rank, rank 0 = 2 .. 12 = A */
static inline int card_suit(int id) { return id / 13; }
static inline int card_rank(int id) { return id % 13; }
int card_chips(int id);
const char *rank_text(int id);
const char *hand_name(int type);

/* pure poker evaluation */
void hand_eval(const uint8_t *cards, int n, HandEval *out);
void hand_base(const Game *g, int type, int shard, int *chips, int *mult);

/* blind helpers */
int game_boss_for_ante(const Game *g, int ante);
int game_boss_kind(const Game *g);          /* BE_* if the current blind is a boss */
const BossDef *game_blind_boss(const Game *g); /* boss def for current blind or 0 */
uint32_t game_target_for(const Game *g, int ante, int blind_idx);
uint32_t game_target(const Game *g);
int game_reward(int blind_idx);
int game_skip_bonus(int blind_idx);
int game_joker_count(const Game *g);
int game_sel_count(const Game *g);
int game_sell_value(int joker_id);
int game_score_shown(const Game *g);
void game_preview(const Game *g, int *type, const char **why);

/* lifecycle */
void game_init(Game *g);
void game_save(Game *g);
void game_new_run(Game *g);
void game_open_help(Game *g);
void game_close_help(Game *g);
void game_title(Game *g);
void game_abandon(Game *g);

/* blind select */
void game_play_blind(Game *g);
void game_skip_blind(Game *g);

/* round */
void game_card_tap(Game *g, int hand_idx);
void game_sort(Game *g);
void game_play_hand(Game *g);
void game_discard(Game *g);
void game_tick(Game *g, uint32_t dt_ms);
void game_skip_anim(Game *g);
void game_collect(Game *g);

/* shop (return 0 on success or a short reason) */
const char *game_shop_buy_joker(Game *g, int offer);
const char *game_shop_buy_upgrade(Game *g);
const char *game_shop_reroll(Game *g);
void game_shop_select_joker(Game *g, int slot);
const char *game_shop_sell_selected(Game *g);
void game_shop_next(Game *g);

/* end screens */
void game_endless(Game *g);

#endif
