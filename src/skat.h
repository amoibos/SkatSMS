#ifndef SKAT_H
#define SKAT_H

/* Suits ordered by Farbspiele Grundwert */
#define SUIT_KARO   0   /* Grundwert 9  */
#define SUIT_HERZ   1   /* Grundwert 10 */
#define SUIT_PIK    2   /* Grundwert 11 */
#define SUIT_KREUZ  3   /* Grundwert 12 */
#define SUIT_NONE   4

/* Game types (0..3 match SUIT_KARO..SUIT_KREUZ directly!) */
#define GAME_KARO   0   /* Grundwert 9  */
#define GAME_HERZ   1   /* Grundwert 10 */
#define GAME_PIK    2   /* Grundwert 11 */
#define GAME_KREUZ  3   /* Grundwert 12 */
#define GAME_GRAND  4   /* Grundwert 24 (only 4 Buben are trump) */
#define GAME_NULL   5   /* Fixed 23 / 35 / 46 / 59, no trumps */
#define GAME_RAMSCH 6   /* Kneipe mode: all passed, only 4 Buben trump, avoid Augen! */
#define GAME_NONE   7

/* Handspiel / Null announcement levels */
#define ANN_NONE      0
#define ANN_SCHNEIDER 1 /* Handspiel: Schneider angesagt (>=90 Augen, +2 over Hand) */
#define ANN_SCHWARZ   2 /* Handspiel: Schwarz angesagt (10 tricks, +4 over Hand) */
#define ANN_OUVERT    3 /* Null Ouvert (46/59) or Farbspiel/Grand Ouvert (Hand + Schwarz) */

/* Ranks ordered by Farbspiel/Grand non-trump trick strength (Bube is trump) */
#define RANK_7      0   /* 0 Augen  */
#define RANK_8      1   /* 0 Augen  */
#define RANK_9      2   /* 0 Augen  */
#define RANK_D      3   /* 3 Augen  */
#define RANK_K      4   /* 4 Augen  */
#define RANK_10     5   /* 10 Augen */
#define RANK_A      6   /* 11 Augen */
#define RANK_B      7   /* 2 Augen  */

#define CARD_NONE   0xFF
#define CARD_MAKE(suit, rank) ((unsigned char)(((suit) << 3) | (rank)))
#define CARD_SUIT(c)          ((unsigned char)((c) >> 3))
#define CARD_RANK(c)          ((unsigned char)((c) & 7))

/* Players (clockwise: SOUTH -> WEST(Links) -> EAST(Rechts) -> SOUTH) */
#define PLAYER_SOUTH 0  /* Human  */
#define PLAYER_WEST  1  /* Links  */
#define PLAYER_EAST  2  /* Rechts */

/* Void bitmask bits for g.void_mask[player] */
#define VOID_SUIT_BIT(s) ((unsigned char)(1u << (s)))
#define VOID_TRUMP_BIT   0x10

#define NUM_BID_STEPS 39

typedef struct {
    /* Match rule configuration */
    unsigned char rule_kneipe;      /* 0 = Turnier (ISkO), 1 = Kneipe (Ramsch + Kontra/Re) */
    unsigned char list_length;      /* 0 = Endlos, else 12 / 18 / 36 rounds */
    unsigned char deck_german;      /* 0 = 4-Farben-Turnierbild, 1 = Altenburger Deutsches Blatt */

    /* Hands & Skat */
    unsigned char hand[3][12];
    unsigned char hand_count[3];
    unsigned char init_hand[3][10]; /* Snapshot of initial 10-card deal for History screen */
    unsigned char skat[2];
    unsigned char orig_skat[2];

    /* Round setup */
    unsigned char round_num;
    unsigned char geber;
    unsigned char vorhand;
    unsigned char mittelhand;
    unsigned char hinterhand;

    /* Bidding & Contract */
    unsigned char solo_player;      /* 0..2 or 0xFF for Ramsch / eingepasst */
    unsigned int  bid_value;        /* Winning Reizwert (18..264) */
    unsigned char game_type;        /* GAME_KARO..GAME_RAMSCH or GAME_NONE */
    unsigned char hand_game;        /* 1 = Handspiel (Skat not taken) */
    unsigned char ouvert_game;      /* 1 = Ouvert (soloist plays open cards) */
    unsigned char announce_level;   /* ANN_NONE..ANN_OUVERT */
    unsigned char contra_mult;      /* 1 = normal, 2 = Kontra, 4 = Re */
    unsigned char conceded;         /* 1 = Alleinspieler gave up (Aufgegeben) */

    /* Trick state */
    unsigned char trick_num;        /* 0..9 */
    unsigned char trick_leader;     /* 0..2 */
    unsigned char trick_turn;       /* 0..2 (cards played so far in trick) */
    unsigned char trick_cards[3];   /* Indexed by player (0..2), CARD_NONE if not yet played */
    unsigned char trick_order[3];   /* Player order in current trick */
    unsigned char last_trick_cards[3]; /* Previous completed trick (for "Letzter Stich") */
    unsigned char has_last_trick;
    unsigned char last_winner;
    unsigned char last_trick_pts;

    /* Public Card Memory (100% fair: tracks ONLY publicly played cards!) */
    unsigned char suit_played[4];   /* Bit r set if CARD_MAKE(s, r) has been played */
    unsigned char void_mask[3];     /* Bit 0..3 = plain suit void, Bit 4 = trump void */

    /* Round points */
    unsigned char solo_points;      /* Augen won by Alleinspieler */
    unsigned char opp_points;       /* Augen won by Gegenpartei */
    unsigned char solo_tricks;      /* Tricks won by Alleinspieler */
    unsigned char player_points[3]; /* Per-player Augen (used by Ramsch!) */
    unsigned char player_tricks[3]; /* Per-player tricks (used by Ramsch!) */

    /* Round result summary */
    unsigned char spitzen_mit;      /* 1 = Mit, 0 = Ohne */
    unsigned char spitzen_count;    /* 1..11 (Farbspiel), 1..4 (Grand), 0 (Null/Ramsch) */
    unsigned char mult_total;       /* Total multiplier */
    unsigned char schneider;        /* 1 = Schneider */
    unsigned char schwarz;          /* 1 = Schwarz */
    unsigned char ueberreizt;       /* 1 = Ueberreizt */
    unsigned char solo_won;         /* 1 = Solo won */
    unsigned char ramsch_durchmarsch; /* 1 = someone won all 10 tricks in Ramsch */
    unsigned char ramsch_jungfrau;  /* 1 = someone had 0 tricks in Ramsch (x2) */
    int           round_delta;      /* Signed points for solo_player */
    int           player_delta[3];  /* Per-player signed delta (used by Ramsch & summary) */

    /* Cumulative tournament scores */
    int           total_score[3];
} GameState;

extern GameState g;
extern const unsigned int  BID_VALUES[NUM_BID_STEPS];
extern const unsigned char SUIT_BASE_VALUE[4];
extern const unsigned char RANK_POINTS[8];
extern const unsigned char NULL_RANK_ORDER[8];
extern const char * const SUIT_NAMES[4];
extern const char * const GAME_NAMES[7];
extern const char * const RANK_SHORT[8];
extern const char * const PLAYER_NAMES[3];

const char *skat_game_name(unsigned char game_type);
const char *skat_rank_short(unsigned char rank);

/* RNG */
void skat_srand(unsigned int seed);
unsigned int skat_rand(void);

/* Card helpers */
unsigned char card_points(unsigned char card);
unsigned char card_is_trump(unsigned char card, unsigned char game_type);
unsigned char card_trump_strength(unsigned char card, unsigned char game_type);
unsigned char card_null_strength(unsigned char card);
unsigned char card_beats(unsigned char challenger, unsigned char best,
                         unsigned char led_card, unsigned char game_type);
unsigned char card_was_played(unsigned char card);

/* Deck, dealing, sorting */
void skat_init_match(void);
void skat_deal_round(void);
void skat_sort_hand(unsigned char player, unsigned char game_type);

/* Rules: Bedienpflicht, trick resolution & conceding */
unsigned char skat_is_legal_play(unsigned char player, unsigned char card);
unsigned char skat_find_trick_winner(void);
void skat_play_card(unsigned char player, unsigned char hand_idx);
void skat_finish_trick(void);
void skat_concede_round(void);

/* Scoring */
void skat_calc_spitzen(const unsigned char *cards, unsigned char count,
                       unsigned char game_type,
                       unsigned char *out_mit, unsigned char *out_count);
unsigned int skat_preview_game_value(unsigned char player, unsigned char game_type,
                                     unsigned char is_hand, unsigned char announce,
                                     unsigned char *out_mit, unsigned char *out_spitzen);
void skat_snapshot_solo_cards(void);
void skat_score_round(void);

/* Utility */
void skat_remove_from_hand(unsigned char player, unsigned char idx);

#endif
