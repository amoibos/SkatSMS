#include "skat.h"

GameState g;

/* Official Skat Reizwerte: Farbspiele, Grand (24), Null (23/35/46/59) & Ouvert up to 264 */
const unsigned int BID_VALUES[NUM_BID_STEPS] = {
    18, 20, 22, 23, 24, 27, 30, 33, 35, 36,
    40, 44, 45, 46, 48, 50, 54, 55, 59, 60,
    63, 66, 70, 72, 77, 80, 84, 88, 90, 96,
    99, 108, 120, 144, 168, 192, 216, 240, 264
};

const unsigned char SUIT_BASE_VALUE[4] = { 9, 10, 11, 12 };
const unsigned char RANK_POINTS[8]     = { 0, 0, 0, 3, 4, 10, 11, 2 };

/* Null trick-winning order: 7(0) < 8(1) < 9(2) < 10(3) < B(4) < D(5) < K(6) < A(7) */
const unsigned char NULL_RANK_ORDER[8] = { 0, 1, 2, 5, 6, 3, 7, 4 };

const char * const SUIT_NAMES[4]   = { "KARO", "HERZ", "PIK", "KREUZ" };
const char * const GAME_NAMES[7]   = { "KARO", "HERZ", "PIK", "KREUZ", "GRAND", "NULL", "RAMSCH" };
const char * const RANK_SHORT[8]   = { "7", "8", "9", "D", "K", "10", "A", "B" };
const char * const PLAYER_NAMES[3] = { "DU", "LINKS", "RECHTS" };

static const char * const GAME_NAMES_DE[7] = { "SCHELLEN", "HERZ", "GRUEN", "EICHEL", "GRAND", "NULL", "RAMSCH" };
static const char * const RANK_SHORT_DE[8] = { "7", "8", "9", "O", "K", "10", "A", "U" };

const char *skat_game_name(unsigned char game_type) {
    if (game_type >= 7) return "";
    return g.deck_german ? GAME_NAMES_DE[game_type] : GAME_NAMES[game_type];
}

const char *skat_rank_short(unsigned char rank) {
    rank &= 7;
    return g.deck_german ? RANK_SHORT_DE[rank] : RANK_SHORT[rank];
}

/* 16-bit xorshift RNG */
static unsigned int rng_state = 0xACE1u;

void skat_srand(unsigned int seed) {
    rng_state = (seed == 0) ? 0xACE1u : seed;
}

unsigned int skat_rand(void) {
    unsigned int x = rng_state;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    rng_state = x;
    return x;
}

unsigned char card_points(unsigned char card) {
    return RANK_POINTS[CARD_RANK(card)];
}

unsigned char card_null_strength(unsigned char card) {
    return NULL_RANK_ORDER[CARD_RANK(card)];
}

unsigned char card_is_trump(unsigned char card, unsigned char game_type) {
    if (game_type == GAME_NULL) return 0;
    if (CARD_RANK(card) == RANK_B) return 1; /* Farbspiel, Grand, and Ramsch all have 4 Buben as trump! */
    if (game_type < 4 && CARD_SUIT(card) == game_type) return 1;
    return 0;
}

unsigned char card_trump_strength(unsigned char card, unsigned char game_type) {
    unsigned char r = CARD_RANK(card);
    if (game_type == GAME_NULL) return 0;
    if (r == RANK_B) {
        return (unsigned char)(7 + CARD_SUIT(card));
    }
    if (game_type < 4 && CARD_SUIT(card) == game_type) {
        return r;
    }
    return 0;
}

unsigned char card_beats(unsigned char challenger, unsigned char best,
                         unsigned char led_card, unsigned char game_type) {
    if (game_type == GAME_NULL) {
        if (CARD_SUIT(challenger) == CARD_SUIT(led_card) &&
            CARD_SUIT(best) == CARD_SUIT(led_card)) {
            return card_null_strength(challenger) > card_null_strength(best);
        }
        return 0;
    }

    {
        unsigned char c_tr = card_is_trump(challenger, game_type);
        unsigned char b_tr = card_is_trump(best, game_type);

        if (c_tr && b_tr) {
            return card_trump_strength(challenger, game_type) >
                   card_trump_strength(best, game_type);
        }
        if (c_tr && !b_tr) return 1;
        if (!c_tr && b_tr) return 0;

        if (CARD_SUIT(challenger) == CARD_SUIT(led_card) &&
            CARD_SUIT(best) == CARD_SUIT(led_card)) {
            return CARD_RANK(challenger) > CARD_RANK(best);
        }
        return 0;
    }
}

unsigned char card_was_played(unsigned char card) {
    return (g.suit_played[CARD_SUIT(card)] & (unsigned char)(1u << CARD_RANK(card))) ? 1 : 0;
}

static unsigned char sort_key(unsigned char card, unsigned char game_type) {
    static const unsigned char suit_order_default[4] = { 3, 1, 2, 0 };
    unsigned char s = CARD_SUIT(card);
    unsigned char r = CARD_RANK(card);
    unsigned char group;

    if (s == suit_order_default[0]) group = 0;
    else if (s == suit_order_default[1]) group = 1;
    else if (s == suit_order_default[2]) group = 2;
    else group = 3;

    if (game_type == GAME_NULL) {
        return (unsigned char)(group * 8 + (7 - card_null_strength(card)));
    }

    if (r == RANK_B) {
        return (unsigned char)(3 - s);
    }
    if (game_type < 4 && s == game_type) {
        return (unsigned char)(4 + (6 - r));
    }

    return (unsigned char)(12 + group * 8 + (6 - r));
}

void skat_sort_hand(unsigned char player, unsigned char game_type) {
    unsigned char n = g.hand_count[player];
    unsigned char i, j, tmp;
    for (i = 0; i < n; i++) {
        for (j = i + 1; j < n; j++) {
            if (sort_key(g.hand[player][j], game_type) <
                sort_key(g.hand[player][i], game_type)) {
                tmp = g.hand[player][i];
                g.hand[player][i] = g.hand[player][j];
                g.hand[player][j] = tmp;
            }
        }
    }
}

void skat_init_match(void) {
    g.round_num = 0;
    g.geber = PLAYER_EAST;
    g.total_score[0] = 0;
    g.total_score[1] = 0;
    g.total_score[2] = 0;
}

void skat_deal_round(void) {
    unsigned char deck[32];
    unsigned char i, j, tmp;

    g.round_num++;
    g.geber = (unsigned char)((g.geber + 1) % 3);
    g.vorhand = (unsigned char)((g.geber + 1) % 3);
    g.mittelhand = (unsigned char)((g.geber + 2) % 3);
    g.hinterhand = g.geber;

    for (i = 0; i < 32; i++) deck[i] = i;

    for (i = 31; i > 0; i--) {
        j = (unsigned char)(skat_rand() % (unsigned int)(i + 1));
        tmp = deck[i];
        deck[i] = deck[j];
        deck[j] = tmp;
    }

    for (i = 0; i < 10; i++) {
        g.hand[0][i] = deck[i];
        g.hand[1][i] = deck[10 + i];
        g.hand[2][i] = deck[20 + i];
    }
    g.hand_count[0] = 10;
    g.hand_count[1] = 10;
    g.hand_count[2] = 10;

    g.skat[0] = deck[30];
    g.skat[1] = deck[31];
    g.orig_skat[0] = deck[30];
    g.orig_skat[1] = deck[31];

    g.solo_player = 0xFF;
    g.bid_value = 0;
    g.game_type = GAME_NONE;
    g.hand_game = 0;
    g.ouvert_game = 0;
    g.announce_level = ANN_NONE;
    g.contra_mult = 1;
    g.conceded = 0;

    g.trick_num = 0;
    g.trick_leader = g.vorhand;
    g.trick_turn = 0;
    g.trick_cards[0] = CARD_NONE;
    g.trick_cards[1] = CARD_NONE;
    g.trick_cards[2] = CARD_NONE;
    g.last_trick_cards[0] = CARD_NONE;
    g.last_trick_cards[1] = CARD_NONE;
    g.last_trick_cards[2] = CARD_NONE;
    g.has_last_trick = 0;
    g.last_winner = 0;
    g.last_trick_pts = 0;

    /* Reset fair public card memory */
    for (i = 0; i < 4; i++) g.suit_played[i] = 0;
    for (i = 0; i < 3; i++) {
        g.void_mask[i] = 0;
        g.player_points[i] = 0;
        g.player_tricks[i] = 0;
        g.player_delta[i] = 0;
    }

    g.solo_points = 0;
    g.opp_points = 0;
    g.solo_tricks = 0;

    skat_sort_hand(0, GAME_NONE);
    skat_sort_hand(1, GAME_NONE);
    skat_sort_hand(2, GAME_NONE);

    for (i = 0; i < 10; i++) {
        g.init_hand[0][i] = g.hand[0][i];
        g.init_hand[1][i] = g.hand[1][i];
        g.init_hand[2][i] = g.hand[2][i];
    }
}

void skat_remove_from_hand(unsigned char player, unsigned char idx) {
    unsigned char i;
    unsigned char n = g.hand_count[player];
    for (i = idx; i + 1 < n; i++) {
        g.hand[player][i] = g.hand[player][i + 1];
    }
    g.hand_count[player] = (unsigned char)(n - 1);
}

unsigned char skat_is_legal_play(unsigned char player, unsigned char card) {
    unsigned char led_card;
    unsigned char led_is_trump;
    unsigned char led_suit;
    unsigned char i, c;
    unsigned char has_match = 0;

    if (g.trick_turn == 0) return 1;

    led_card = g.trick_cards[g.trick_order[0]];
    led_is_trump = card_is_trump(led_card, g.game_type);
    led_suit = CARD_SUIT(led_card);

    if (led_is_trump) {
        if (card_is_trump(card, g.game_type)) return 1;
        for (i = 0; i < g.hand_count[player]; i++) {
            if (card_is_trump(g.hand[player][i], g.game_type)) {
                has_match = 1;
                break;
            }
        }
        return !has_match;
    } else {
        if (!card_is_trump(card, g.game_type) && CARD_SUIT(card) == led_suit) {
            return 1;
        }
        for (i = 0; i < g.hand_count[player]; i++) {
            c = g.hand[player][i];
            if (!card_is_trump(c, g.game_type) && CARD_SUIT(c) == led_suit) {
                has_match = 1;
                break;
            }
        }
        return !has_match;
    }
}

void skat_play_card(unsigned char player, unsigned char hand_idx) {
    unsigned char card = g.hand[player][hand_idx];

    /* Update fair public card memory: detect when a player fails to follow suit/trump! */
    if (g.trick_turn > 0) {
        unsigned char led = g.trick_cards[g.trick_order[0]];
        if (card_is_trump(led, g.game_type)) {
            if (!card_is_trump(card, g.game_type)) {
                g.void_mask[player] |= VOID_TRUMP_BIT;
            }
        } else {
            unsigned char led_s = CARD_SUIT(led);
            if (card_is_trump(card, g.game_type) || CARD_SUIT(card) != led_s) {
                g.void_mask[player] |= VOID_SUIT_BIT(led_s);
            }
        }
    }

    /* Record card as publicly played */
    g.suit_played[CARD_SUIT(card)] |= (unsigned char)(1u << CARD_RANK(card));

    skat_remove_from_hand(player, hand_idx);
    g.trick_cards[player] = card;
    g.trick_order[g.trick_turn] = player;
    g.trick_turn++;
}

unsigned char skat_find_trick_winner(void) {
    unsigned char p0 = g.trick_order[0];
    unsigned char p1 = g.trick_order[1];
    unsigned char p2 = g.trick_order[2];
    unsigned char led = g.trick_cards[p0];
    unsigned char win_p = p0;
    unsigned char best = led;

    if (card_beats(g.trick_cards[p1], best, led, g.game_type)) {
        win_p = p1;
        best = g.trick_cards[p1];
    }
    if (card_beats(g.trick_cards[p2], best, led, g.game_type)) {
        win_p = p2;
    }
    return win_p;
}

void skat_finish_trick(void) {
    unsigned char winner = skat_find_trick_winner();
    unsigned char pts = (unsigned char)(
        card_points(g.trick_cards[0]) +
        card_points(g.trick_cards[1]) +
        card_points(g.trick_cards[2])
    );

    g.last_trick_cards[0] = g.trick_cards[0];
    g.last_trick_cards[1] = g.trick_cards[1];
    g.last_trick_cards[2] = g.trick_cards[2];
    g.has_last_trick = 1;

    g.last_winner = winner;
    g.last_trick_pts = pts;

    g.player_points[winner] = (unsigned char)(g.player_points[winner] + pts);
    g.player_tricks[winner]++;

    if (winner == g.solo_player) {
        g.solo_points = (unsigned char)(g.solo_points + pts);
        g.solo_tricks++;
    } else {
        g.opp_points = (unsigned char)(g.opp_points + pts);
    }

    g.trick_num++;
    g.trick_leader = winner;
    g.trick_turn = 0;
}

/* Official Skat concede (Aufgeben): remaining cards go to Gegenpartei; Soloist loses */
void skat_concede_round(void) {
    unsigned char p, i;
    g.conceded = 1;
    if (g.game_type == GAME_NULL) {
        g.solo_tricks = 1; /* Marks Null as lost */
        return;
    }
    /* Award all unplayed cards (and any cards on current unfinished trick) to Gegenpartei */
    for (p = 0; p < 3; p++) {
        if (g.trick_cards[p] != CARD_NONE && g.trick_turn > 0) {
            g.opp_points = (unsigned char)(g.opp_points + card_points(g.trick_cards[p]));
        }
        for (i = 0; i < g.hand_count[p]; i++) {
            g.opp_points = (unsigned char)(g.opp_points + card_points(g.hand[p][i]));
        }
        g.hand_count[p] = 0;
    }
}

static unsigned char spitzen_card(unsigned char idx, unsigned char game_type) {
    static const unsigned char rank_seq[7] = {
        RANK_A, RANK_10, RANK_K, RANK_D, RANK_9, RANK_8, RANK_7
    };
    if (idx < 4) {
        return CARD_MAKE((unsigned char)(3 - idx), RANK_B);
    }
    return CARD_MAKE(game_type, rank_seq[idx - 4]);
}

static unsigned char has_card_in_list(const unsigned char *cards, unsigned char count,
                                      unsigned char target) {
    unsigned char i;
    for (i = 0; i < count; i++) {
        if (cards[i] == target) return 1;
    }
    return 0;
}

void skat_calc_spitzen(const unsigned char *cards, unsigned char count,
                       unsigned char game_type,
                       unsigned char *out_mit, unsigned char *out_count) {
    unsigned char max_sp;
    unsigned char has_top;
    unsigned char sp = 1;
    unsigned char idx;

    if (game_type == GAME_NULL || game_type == GAME_RAMSCH) {
        *out_mit = 0;
        *out_count = 0;
        return;
    }

    max_sp = (game_type == GAME_GRAND) ? 4 : 11;
    has_top = has_card_in_list(cards, count, CARD_MAKE(SUIT_KREUZ, RANK_B));

    for (idx = 1; idx < max_sp; idx++) {
        unsigned char present = has_card_in_list(cards, count, spitzen_card(idx, game_type));
        if (present == has_top) {
            sp++;
        } else {
            break;
        }
    }
    *out_mit = has_top;
    *out_count = sp;
}

static unsigned char null_base_value(unsigned char is_hand, unsigned char is_ouvert) {
    if (is_ouvert) return is_hand ? 59 : 46;
    return is_hand ? 35 : 23;
}

unsigned int skat_preview_game_value(unsigned char player, unsigned char game_type,
                                     unsigned char is_hand, unsigned char announce,
                                     unsigned char *out_mit, unsigned char *out_spitzen) {
    unsigned char all12[12];
    unsigned char i;
    unsigned char mit, sp, mult, base;
    unsigned char cnt = 10;

    if (game_type == GAME_NULL) {
        if (out_mit) *out_mit = 0;
        if (out_spitzen) *out_spitzen = 0;
        return (unsigned int)null_base_value(is_hand, (announce == ANN_OUVERT));
    }

    for (i = 0; i < 10; i++) all12[i] = g.hand[player][i];
    if (!is_hand) {
        all12[10] = g.skat[0];
        all12[11] = g.skat[1];
        cnt = 12;
    }

    skat_calc_spitzen(all12, cnt, game_type, &mit, &sp);
    if (out_mit) *out_mit = mit;
    if (out_spitzen) *out_spitzen = sp;

    if (is_hand && announce == ANN_OUVERT) mult = (unsigned char)(sp + 7);
    else if (is_hand && announce == ANN_SCHWARZ) mult = (unsigned char)(sp + 6);
    else if (is_hand && announce == ANN_SCHNEIDER) mult = (unsigned char)(sp + 4);
    else mult = (unsigned char)(sp + 1 + (is_hand ? 1 : 0));

    base = (game_type == GAME_GRAND) ? 24 : SUIT_BASE_VALUE[game_type];
    return (unsigned int)mult * (unsigned int)base;
}

static unsigned char solo_cards_12[12];

void skat_snapshot_solo_cards(void) {
    unsigned char i;
    if (g.solo_player >= 3) return;
    for (i = 0; i < 10; i++) {
        solo_cards_12[i] = g.hand[g.solo_player][i];
    }
    solo_cards_12[10] = g.skat[0];
    solo_cards_12[11] = g.skat[1];
}

static void score_ramsch(void) {
    unsigned char p;
    unsigned char max_pts = 0;
    unsigned char skat_pts = (unsigned char)(card_points(g.skat[0]) + card_points(g.skat[1]));

    /* Last trick winner gets the Skat Augen */
    g.player_points[g.last_winner] = (unsigned char)(g.player_points[g.last_winner] + skat_pts);

    g.ramsch_durchmarsch = 0;
    g.ramsch_jungfrau = 0;
    g.player_delta[0] = 0;
    g.player_delta[1] = 0;
    g.player_delta[2] = 0;

    /* Check Durchmarsch (1 player won all 10 tricks -> +120!) */
    for (p = 0; p < 3; p++) {
        if (g.player_tricks[p] == 10) {
            g.ramsch_durchmarsch = 1;
            g.player_delta[p] = 120;
            g.total_score[p] += 120;
            g.round_delta = 120;
            return;
        }
        if (g.player_tricks[p] == 0) g.ramsch_jungfrau = 1;
        if (g.player_points[p] > max_pts) max_pts = g.player_points[p];
    }

    /* Loser(s) with highest Augen lose -Augen (doubled if Jungfrau!) */
    for (p = 0; p < 3; p++) {
        if (g.player_points[p] == max_pts) {
            int pen = -(int)max_pts;
            if (g.ramsch_jungfrau) pen *= 2;
            g.player_delta[p] = pen;
            g.total_score[p] += pen;
            g.round_delta = pen;
        }
    }
}

void skat_score_round(void) {
    unsigned char base;
    unsigned char mult;
    unsigned int game_val;
    unsigned char skat_pts;
    unsigned char c_mult = (g.contra_mult >= 1) ? g.contra_mult : 1;

    g.schneider = 0;
    g.schwarz = 0;
    g.ueberreizt = 0;
    g.ramsch_durchmarsch = 0;
    g.ramsch_jungfrau = 0;
    g.player_delta[0] = 0;
    g.player_delta[1] = 0;
    g.player_delta[2] = 0;

    if (g.game_type == GAME_RAMSCH) {
        score_ramsch();
        return;
    }

    /* Null / Null Hand / Null Ouvert / Null Ouvert Hand */
    if (g.game_type == GAME_NULL) {
        unsigned char null_val = null_base_value(g.hand_game, g.ouvert_game);
        g.spitzen_mit = 0;
        g.spitzen_count = 0;
        g.mult_total = 1;

        if ((unsigned int)null_val < g.bid_value) {
            unsigned char req_mult = (unsigned char)((g.bid_value + null_val - 1u) / null_val);
            g.ueberreizt = 1;
            g.solo_won = 0;
            g.mult_total = req_mult;
            g.round_delta = -(int)(2u * (unsigned int)req_mult * (unsigned int)null_val * (unsigned int)c_mult);
        } else if (!g.conceded && g.solo_tricks == 0) {
            g.solo_won = 1;
            g.round_delta = (int)((unsigned int)null_val * (unsigned int)c_mult);
        } else {
            g.solo_won = 0;
            g.round_delta = -(int)(2u * (unsigned int)null_val * (unsigned int)c_mult);
        }

        g.player_delta[g.solo_player] = g.round_delta;
        g.total_score[g.solo_player] += g.round_delta;
        return;
    }

    /* Farbspiele & Grand (including Hand, Schneider/Schwarz angesagt, Ouvert, Kontra/Re) */
    skat_pts = (unsigned char)(card_points(g.skat[0]) + card_points(g.skat[1]));
    g.solo_points = (unsigned char)(g.solo_points + skat_pts);

    skat_calc_spitzen(solo_cards_12, 12, g.game_type, &g.spitzen_mit, &g.spitzen_count);

    base = (g.game_type == GAME_GRAND) ? 24 : SUIT_BASE_VALUE[g.game_type];

    if (g.solo_points >= 90 || g.solo_points <= 30) g.schneider = 1;
    if (g.solo_tricks == 10 || g.solo_tricks == 0) g.schwarz = 1;

    /* Compute multiplier according to official ISkO rules */
    if (g.hand_game && g.announce_level == ANN_OUVERT) {
        g.schneider = 1;
        g.schwarz = 1;
        mult = (unsigned char)(g.spitzen_count + 7);
    } else if (g.hand_game && g.announce_level == ANN_SCHWARZ) {
        g.schneider = 1;
        g.schwarz = 1;
        mult = (unsigned char)(g.spitzen_count + 6);
    } else if (g.hand_game && g.announce_level == ANN_SCHNEIDER) {
        g.schneider = 1;
        mult = (unsigned char)(g.spitzen_count + 4 + (g.schwarz ? 1 : 0));
    } else {
        mult = (unsigned char)(g.spitzen_count + 1);
        if (g.hand_game) mult++;
        if (g.schneider) mult++;
        if (g.schwarz)   mult++;
    }

    game_val = (unsigned int)mult * (unsigned int)base;
    g.mult_total = mult;

    if (game_val < g.bid_value) {
        unsigned char req_mult = (unsigned char)((g.bid_value + base - 1u) / base);
        g.ueberreizt = 1;
        g.solo_won = 0;
        g.mult_total = req_mult;
        g.round_delta = -(int)(2u * (unsigned int)req_mult * (unsigned int)base * (unsigned int)c_mult);
    } else {
        unsigned char met_goal = 0;
        if (!g.conceded) {
            if (g.hand_game && (g.announce_level == ANN_OUVERT || g.announce_level == ANN_SCHWARZ)) {
                met_goal = (g.solo_tricks == 10) ? 1 : 0;
            } else if (g.hand_game && g.announce_level == ANN_SCHNEIDER) {
                met_goal = (g.solo_points >= 90) ? 1 : 0;
            } else {
                met_goal = (g.solo_points >= 61) ? 1 : 0;
            }
        }

        if (met_goal) {
            g.solo_won = 1;
            g.round_delta = (int)(game_val * (unsigned int)c_mult);
        } else {
            g.solo_won = 0;
            g.round_delta = -(int)(2u * game_val * (unsigned int)c_mult);
        }
    }

    g.player_delta[g.solo_player] = g.round_delta;
    g.total_score[g.solo_player] += g.round_delta;
}
