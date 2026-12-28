#include "ai.h"
#include "skat.h"

/* =========================================================================
 * Fair Public Card Memory Helpers (ONLY inspects player's hand + played cards)
 * ========================================================================= */
static unsigned char player_holds(unsigned char player, unsigned char card) {
    unsigned char i;
    for (i = 0; i < g.hand_count[player]; i++) {
        if (g.hand[player][i] == card) return 1;
    }
    return 0;
}

/* Count how many trumps are STILL unseen (held by opponents or in Skat) */
static unsigned char ai_unseen_trumps(unsigned char player) {
    unsigned char cnt = 0;
    unsigned char s, r, c;

    if (g.game_type == GAME_NULL) return 0;

    /* Check all 4 Buben */
    for (s = 0; s < 4; s++) {
        c = CARD_MAKE(s, RANK_B);
        if (!card_was_played(c) && !player_holds(player, c)) cnt++;
    }
    /* Check 7 trump suit cards in Farbspiel */
    if (g.game_type < 4) {
        for (r = 0; r < 7; r++) {
            c = CARD_MAKE(g.game_type, r);
            if (!card_was_played(c) && !player_holds(player, c)) cnt++;
        }
    }
    return cnt;
}

/* True if `card` (non-trump) is the highest remaining card in its plain suit! */
static unsigned char ai_is_boss_plain(unsigned char player, unsigned char card) {
    unsigned char s = CARD_SUIT(card);
    unsigned char r = CARD_RANK(card);
    unsigned char hr;
    for (hr = (unsigned char)(r + 1); hr <= RANK_A; hr++) {
        unsigned char hc = CARD_MAKE(s, hr);
        if (!card_was_played(hc) && !player_holds(player, hc)) {
            return 0;
        }
    }
    return 1;
}

/* True if `card` (trump) is the highest remaining trump out! */
static unsigned char ai_is_boss_trump(unsigned char player, unsigned char card) {
    unsigned char my_str = card_trump_strength(card, g.game_type);
    unsigned char s, r, c;

    for (s = 0; s < 4; s++) {
        c = CARD_MAKE(s, RANK_B);
        if (card_trump_strength(c, g.game_type) > my_str &&
            !card_was_played(c) && !player_holds(player, c)) {
            return 0;
        }
    }
    if (g.game_type < 4) {
        for (r = 0; r < 7; r++) {
            c = CARD_MAKE(g.game_type, r);
            if (card_trump_strength(c, g.game_type) > my_str &&
                !card_was_played(c) && !player_holds(player, c)) {
                return 0;
            }
        }
    }
    return 1;
}

/* =========================================================================
 * Hand Evaluation (Fair: ONLY looks at player's own cards!)
 * ========================================================================= */
static int eval_suit_score(const unsigned char *cards, unsigned char count,
                           unsigned char suit) {
    unsigned char i, c, r, s;
    unsigned char trumps = 0;
    unsigned char suit_cnt[4] = { 0, 0, 0, 0 };
    int score = 0;

    for (i = 0; i < count; i++) {
        c = cards[i];
        r = CARD_RANK(c);
        s = CARD_SUIT(c);
        if (r == RANK_B) {
            trumps++;
            score += (s == SUIT_KREUZ) ? 26 :
                     (s == SUIT_PIK)   ? 21 :
                     (s == SUIT_HERZ)  ? 16 : 12;
        } else if (s == suit) {
            trumps++;
            if (r == RANK_A) score += 16;
            else if (r == RANK_10) score += 13;
            else if (r == RANK_K) score += 9;
            else if (r == RANK_D) score += 7;
            else score += 5;
        } else {
            suit_cnt[s]++;
            if (r == RANK_A) score += 12;
            else if (r == RANK_10) score += 5;
            else if (r == RANK_K) score += 2;
        }
    }

    if (trumps >= 6) score += 22;
    else if (trumps == 5) score += 12;
    else if (trumps <= 3) score -= 30;

    for (s = 0; s < 4; s++) {
        if (s != suit && suit_cnt[s] == 0 && trumps >= 5) score += 7;
    }
    return score;
}

static int eval_grand_score(const unsigned char *cards, unsigned char count) {
    unsigned char i, c, r, s;
    unsigned char jacks = 0;
    unsigned char aces = 0;
    unsigned char has_ace[4] = { 0, 0, 0, 0 };
    unsigned char has_ten[4] = { 0, 0, 0, 0 };
    int score = 0;

    for (i = 0; i < count; i++) {
        c = cards[i];
        r = CARD_RANK(c);
        s = CARD_SUIT(c);
        if (r == RANK_B) {
            jacks++;
            score += (s == SUIT_KREUZ) ? 32 :
                     (s == SUIT_PIK)   ? 26 :
                     (s == SUIT_HERZ)  ? 18 : 14;
        } else if (r == RANK_A) {
            aces++;
            has_ace[s] = 1;
            score += 18;
        } else if (r == RANK_10) {
            has_ten[s] = 1;
            score += 6;
        } else if (r == RANK_K) {
            score += 2;
        }
    }

    for (s = 0; s < 4; s++) {
        if (has_ace[s] && has_ten[s]) score += 12;
    }

    if (jacks >= 3) score += 18;
    else if (jacks <= 1) score -= 45;
    if (aces <= 1) score -= 20;

    return score;
}

static unsigned char eval_null_danger(const unsigned char *cards, unsigned char count) {
    unsigned char s, i;
    unsigned char danger = 0;

    for (s = 0; s < 4; s++) {
        unsigned char mask = 0;
        unsigned char cnt = 0;
        for (i = 0; i < count; i++) {
            if (CARD_SUIT(cards[i]) == s) {
                mask |= (unsigned char)(1u << card_null_strength(cards[i]));
                cnt++;
            }
        }
        if (cnt == 0) continue;

        if ((mask & 1) == 0) {
            if (cnt == 1) danger += (mask & 2) ? 1 : 2;
            else if ((mask & 2) && (mask & 4)) danger += 1;
            else danger += 3;
        } else {
            if (cnt == 2) {
                if (mask & 0xE0) danger += 1;
            } else if (cnt >= 3) {
                if ((mask & 6) == 0 && (mask & 0xF0)) danger += 2;
            }
        }
    }
    return danger;
}

static unsigned char is_airtight_null(const unsigned char *cards, unsigned char count) {
    unsigned char s, i;
    if (eval_null_danger(cards, count) != 0) return 0;
    for (s = 0; s < 4; s++) {
        unsigned char mask = 0;
        unsigned char cnt = 0;
        for (i = 0; i < count; i++) {
            if (CARD_SUIT(cards[i]) == s) {
                mask |= (unsigned char)(1u << card_null_strength(cards[i]));
                cnt++;
            }
        }
        if (cnt == 0) continue;
        if ((mask & 1) == 0) return 0;
        if (cnt >= 2 && (mask & 6) == 0) return 0;
    }
    return 1;
}

unsigned int ai_max_bid(unsigned char player) {
    const unsigned char *h = g.hand[player];
    unsigned char cnt = g.hand_count[player];
    unsigned char best_suit = SUIT_KARO;
    int best_suit_sc = -1000;
    unsigned char s;
    unsigned char mit, sp;
    unsigned int best_bid = 0;

    for (s = 0; s < 4; s++) {
        int sc = eval_suit_score(h, cnt, s);
        if (sc > best_suit_sc) {
            best_suit_sc = sc;
            best_suit = s;
        }
    }
    if (best_suit_sc >= 66) {
        unsigned int val;
        skat_calc_spitzen(h, cnt, best_suit, &mit, &sp);
        if (!mit && sp > 2) sp = 2;
        val = (unsigned int)(sp + 1) * (unsigned int)SUIT_BASE_VALUE[best_suit];
        if (best_suit_sc < 78 && val > 22) val = 22;
        else if (best_suit_sc < 92 && val > 36) val = 36;
        else if (best_suit_sc < 108 && val > 48) val = 48;
        if (val > best_bid) best_bid = val;
    }

    {
        int gsc = eval_grand_score(h, cnt);
        if (gsc >= 92) {
            unsigned int gval;
            skat_calc_spitzen(h, cnt, GAME_GRAND, &mit, &sp);
            if (!mit && sp > 2) sp = 2;
            if (mit && sp == 4 && gsc >= 175) {
                gval = 264u;
            } else {
                gval = (unsigned int)(sp + (gsc >= 122 ? 2 : 1)) * 24u;
                if (gsc < 105 && gval > 48) gval = 48;
                else if (gsc < 118 && gval > 72) gval = 72;
            }
            if (gval > best_bid) best_bid = gval;
        }
    }

    {
        unsigned char nd = eval_null_danger(h, cnt);
        if (is_airtight_null(h, cnt)) {
            if (59u > best_bid) best_bid = 59u;
        } else if (nd == 0) {
            if (35u > best_bid) best_bid = 35u;
        } else if (nd == 1) {
            if (46u > best_bid) best_bid = 46u;
        } else if (nd <= 2) {
            if (23u > best_bid) best_bid = 23u;
        }
    }

    if (best_bid > 264u) best_bid = 264u;
    return best_bid;
}

unsigned char ai_accept_bid(unsigned char player, unsigned int target_bid) {
    return (target_bid <= ai_max_bid(player)) ? 1 : 0;
}

/* Fair Kontra / Re decisions in Kneipe mode */
unsigned char ai_want_contra(unsigned char player) {
    const unsigned char *h = g.hand[player];
    unsigned char cnt = g.hand_count[player];
    unsigned char i, tr = 0, jacks = 0, aces = 0, low7 = 0;

    for (i = 0; i < cnt; i++) {
        unsigned char c = h[i];
        if (card_is_trump(c, g.game_type)) tr++;
        if (CARD_RANK(c) == RANK_B) jacks++;
        if (CARD_RANK(c) == RANK_A && !card_is_trump(c, g.game_type)) aces++;
        if (CARD_RANK(c) == RANK_7) low7++;
    }

    if (g.game_type == GAME_NULL) {
        return (low7 >= 3) ? 1 : 0;
    }
    if (g.game_type == GAME_GRAND) {
        return (jacks >= 2 && aces >= 2) ? 1 : 0;
    }
    return ((tr >= 5) || (tr >= 4 && jacks >= 2 && aces >= 1)) ? 1 : 0;
}

unsigned char ai_want_re(unsigned char player) {
    const unsigned char *h = g.hand[player];
    unsigned char cnt = g.hand_count[player];

    if (g.game_type == GAME_NULL) {
        return is_airtight_null(h, cnt);
    }
    if (g.game_type == GAME_GRAND) {
        return (eval_grand_score(h, cnt) >= 132) ? 1 : 0;
    }
    return (eval_suit_score(h, cnt, g.game_type) >= 118) ? 1 : 0;
}

static int discard_desirability(unsigned char card, unsigned char game_type,
                                const unsigned char *suit_cnt) {
    unsigned char r = CARD_RANK(card);
    unsigned char s = CARD_SUIT(card);
    int sc = 0;

    if (r == RANK_B) return -200;
    if (game_type < 4 && s == game_type) return -120 + (int)(6 - r);
    if (r == RANK_A) return (game_type == GAME_GRAND) ? -80 : -20;

    if (r == RANK_10) sc += (game_type == GAME_GRAND) ? 18 : 32;
    else if (r == RANK_K) sc += 22;
    else if (r == RANK_D) sc += 18;
    else sc += 8;

    if (suit_cnt[s] == 1) sc += 25;
    else if (suit_cnt[s] == 2) sc += 14;
    return sc;
}

void ai_handle_skat_and_trump(unsigned char player) {
    unsigned char best_game = GAME_KARO;
    int best_score = -1000;
    unsigned char s, i, k;
    unsigned char mit, sp;
    unsigned int val;
    unsigned char suit_cnt[4];

    g.ouvert_game = 0;
    g.announce_level = ANN_NONE;

    /* Check Handspiel / Ouvert Hand first */
    {
        unsigned char nd10 = eval_null_danger(g.hand[player], 10);
        unsigned char air10 = is_airtight_null(g.hand[player], 10);
        int gsc10 = eval_grand_score(g.hand[player], 10);

        if (air10 && g.bid_value <= 59u && gsc10 < 100 && g.bid_value >= 23u) {
            g.hand_game = 1;
            g.ouvert_game = 1;
            g.announce_level = ANN_OUVERT;
            g.game_type = GAME_NULL;
            skat_sort_hand(player, g.game_type);
            return;
        }
        if (g.bid_value > 23u && g.bid_value <= 35u && nd10 == 0 && gsc10 < 100) {
            g.hand_game = 1;
            g.game_type = GAME_NULL;
            skat_sort_hand(player, g.game_type);
            return;
        }
        if (gsc10 >= 175) {
            skat_calc_spitzen(g.hand[player], 10, GAME_GRAND, &mit, &sp);
            if (mit && sp == 4) {
                g.hand_game = 1;
                g.ouvert_game = 1;
                g.announce_level = ANN_OUVERT;
                g.game_type = GAME_GRAND;
                skat_sort_hand(player, g.game_type);
                return;
            }
        }
        if (gsc10 >= 124) {
            skat_calc_spitzen(g.hand[player], 10, GAME_GRAND, &mit, &sp);
            if ((unsigned int)(sp + 2) * 24u >= g.bid_value) {
                g.hand_game = 1;
                g.game_type = GAME_GRAND;
                skat_sort_hand(player, g.game_type);
                return;
            }
        }
    }

    /* Take the 2 Skat cards */
    g.hand[player][10] = g.skat[0];
    g.hand[player][11] = g.skat[1];
    g.hand_count[player] = 12;
    g.hand_game = 0;

    for (s = 0; s < 4; s++) {
        int sc = eval_suit_score(g.hand[player], 12, s);
        skat_calc_spitzen(g.hand[player], 12, s, &mit, &sp);
        val = (unsigned int)(sp + 1) * (unsigned int)SUIT_BASE_VALUE[s];
        if (val >= g.bid_value) sc += 45;
        if (sc > best_score) {
            best_score = sc;
            best_game = s;
        }
    }

    {
        int gsc = eval_grand_score(g.hand[player], 12);
        skat_calc_spitzen(g.hand[player], 12, GAME_GRAND, &mit, &sp);
        val = (unsigned int)(sp + 1) * 24u;
        if (val >= g.bid_value) gsc += 45;
        if (gsc >= 135 && gsc > best_score) {
            best_score = gsc;
            best_game = GAME_GRAND;
        }
    }

    if (g.bid_value <= 46u) {
        unsigned char best_nd = 99;
        unsigned char can_airtight = 0;
        unsigned char a, b, j;
        unsigned char tmp10[10];
        for (a = 0; a < 12; a++) {
            for (b = (unsigned char)(a + 1); b < 12; b++) {
                unsigned char p = 0;
                unsigned char d;
                for (j = 0; j < 12; j++) {
                    if (j != a && j != b) tmp10[p++] = g.hand[player][j];
                }
                d = eval_null_danger(tmp10, 10);
                if (d < best_nd) best_nd = d;
                if (is_airtight_null(tmp10, 10)) can_airtight = 1;
            }
        }
        if (can_airtight && best_score < 125) {
            best_game = GAME_NULL;
            g.ouvert_game = 1;
            g.announce_level = ANN_OUVERT;
        } else if (g.bid_value <= 23u && best_nd == 0 && best_score < 125) {
            best_game = GAME_NULL;
        }
    }

    g.game_type = best_game;

    if (g.game_type == GAME_NULL) {
        unsigned char best_a = 0, best_b = 1;
        unsigned char best_nd = 255;
        unsigned char best_air = 0;
        unsigned char a, b, j;
        unsigned char tmp10[10];
        for (a = 0; a < 12; a++) {
            for (b = (unsigned char)(a + 1); b < 12; b++) {
                unsigned char p = 0;
                unsigned char d, air;
                for (j = 0; j < 12; j++) {
                    if (j != a && j != b) tmp10[p++] = g.hand[player][j];
                }
                d = eval_null_danger(tmp10, 10);
                air = is_airtight_null(tmp10, 10);
                if ((air && !best_air) || (air == best_air && d < best_nd)) {
                    best_nd = d;
                    best_air = air;
                    best_a = a;
                    best_b = b;
                }
            }
        }
        g.skat[0] = g.hand[player][best_a];
        g.skat[1] = g.hand[player][best_b];
        skat_remove_from_hand(player, best_b);
        skat_remove_from_hand(player, best_a);
        skat_sort_hand(player, g.game_type);
        return;
    }

    for (k = 0; k < 2; k++) {
        unsigned char best_idx = 0;
        int best_d = -1000;

        for (s = 0; s < 4; s++) suit_cnt[s] = 0;
        for (i = 0; i < g.hand_count[player]; i++) {
            unsigned char c = g.hand[player][i];
            if (!card_is_trump(c, g.game_type)) {
                suit_cnt[CARD_SUIT(c)]++;
            }
        }

        for (i = 0; i < g.hand_count[player]; i++) {
            int d = discard_desirability(g.hand[player][i], g.game_type, suit_cnt);
            if (d > best_d) {
                best_d = d;
                best_idx = i;
            }
        }
        g.skat[k] = g.hand[player][best_idx];
        skat_remove_from_hand(player, best_idx);
    }

    skat_sort_hand(player, g.game_type);
}

static unsigned char would_win_now(unsigned char card) {
    unsigned char p0 = g.trick_order[0];
    unsigned char led = g.trick_cards[p0];
    unsigned char best = led;

    if (g.trick_turn == 2) {
        unsigned char p1 = g.trick_order[1];
        if (card_beats(g.trick_cards[p1], best, led, g.game_type)) {
            best = g.trick_cards[p1];
        }
    }
    return card_beats(card, best, led, g.game_type);
}

static unsigned char current_trick_winner(void) {
    unsigned char p0 = g.trick_order[0];
    if (g.trick_turn == 1) return p0;
    if (card_beats(g.trick_cards[g.trick_order[1]], g.trick_cards[p0],
                   g.trick_cards[p0], g.game_type)) {
        return g.trick_order[1];
    }
    return p0;
}

/* =========================================================================
 * Ramsch AI: Avoid Augen! Duck tricks & dump high points onto trick winner!
 * ========================================================================= */
static unsigned char ai_choose_ramsch_play(unsigned char player,
                                           const unsigned char *legal, unsigned char lcnt) {
    unsigned char i;
    unsigned char best_idx = legal[0];

    if (g.trick_turn == 0) {
        /* Lead lowest-Augen non-trump card (7/8/9); avoid leading A/10 or high Buben! */
        int best_v = -1000;
        for (i = 0; i < lcnt; i++) {
            unsigned char c = g.hand[player][legal[i]];
            unsigned char tr = card_is_trump(c, GAME_RAMSCH);
            int v = -(int)card_points(c) * 10 - (tr ? (int)card_trump_strength(c, GAME_RAMSCH) * 6 : (int)CARD_RANK(c) * 3);
            if (v > best_v) { best_v = v; best_idx = legal[i]; }
        }
        return best_idx;
    }

    /* Following: prefer DUCKING with the HIGHEST-Augen card that loses! */
    {
        unsigned char found_duck = 0;
        int best_duck = -1000;
        int best_win = -1000;
        unsigned char win_idx = legal[0];

        for (i = 0; i < lcnt; i++) {
            unsigned char c = g.hand[player][legal[i]];
            unsigned char tr = card_is_trump(c, GAME_RAMSCH);
            if (!would_win_now(c)) {
                /* Dump high Augen (10/A/K) safely onto whoever is winning! */
                int v = (int)card_points(c) * 12 + (tr ? 20 : (int)CARD_RANK(c) * 2);
                found_duck = 1;
                if (v > best_duck) { best_duck = v; best_idx = legal[i]; }
            } else {
                /* Forced to win: prefer cheapest Augen or shedding high Bube */
                int v = -(int)card_points(c) * 8 + (tr ? (int)card_trump_strength(c, GAME_RAMSCH) * 2 : 0);
                if (v > best_win) { best_win = v; win_idx = legal[i]; }
            }
        }
        return found_duck ? best_idx : win_idx;
    }
}

/* =========================================================================
 * Null AI (uses void memory too!)
 * ========================================================================= */
static unsigned char ai_choose_null_play(unsigned char player,
                                         const unsigned char *legal, unsigned char lcnt) {
    unsigned char i;
    unsigned char is_solo = (player == g.solo_player);
    unsigned char best_idx = legal[0];

    if (g.trick_turn == 0) {
        int best_v = -1000;
        for (i = 0; i < lcnt; i++) {
            unsigned char c = g.hand[player][legal[i]];
            unsigned char s = CARD_SUIT(c);
            int v = -(int)card_null_strength(c) * 10;
            /* Defenders prefer leading a suit the Soloist is NOT void in! */
            if (!is_solo && (g.void_mask[g.solo_player] & VOID_SUIT_BIT(s))) {
                v -= 40;
            }
            if (v > best_v) { best_v = v; best_idx = legal[i]; }
        }
        return best_idx;
    }

    if (is_solo) {
        unsigned char found_duck = 0;
        int best_duck_ns = -1;
        unsigned char lowest_win_ns = 255;
        unsigned char lowest_win_idx = legal[0];

        for (i = 0; i < lcnt; i++) {
            unsigned char c = g.hand[player][legal[i]];
            unsigned char ns = card_null_strength(c);
            if (!would_win_now(c)) {
                found_duck = 1;
                if ((int)ns > best_duck_ns) { best_duck_ns = (int)ns; best_idx = legal[i]; }
            } else if (ns < lowest_win_ns) {
                lowest_win_ns = ns;
                lowest_win_idx = legal[i];
            }
        }
        return found_duck ? best_idx : lowest_win_idx;
    } else {
        unsigned char cur_win = current_trick_winner();
        unsigned char solo_winning = (cur_win == g.solo_player);
        unsigned char led_suit = CARD_SUIT(g.trick_cards[g.trick_order[0]]);
        unsigned char following = (CARD_SUIT(g.hand[player][legal[0]]) == led_suit);

        if (!following) {
            int best_ns = -1;
            for (i = 0; i < lcnt; i++) {
                int ns = (int)card_null_strength(g.hand[player][legal[i]]);
                if (ns > best_ns) { best_ns = ns; best_idx = legal[i]; }
            }
            return best_idx;
        }

        if (solo_winning) {
            unsigned char found_duck = 0;
            int best_duck = -1;
            for (i = 0; i < lcnt; i++) {
                unsigned char c = g.hand[player][legal[i]];
                if (!would_win_now(c)) {
                    int ns = (int)card_null_strength(c);
                    found_duck = 1;
                    if (ns > best_duck) { best_duck = ns; best_idx = legal[i]; }
                }
            }
            if (found_duck) return best_idx;
        }

        {
            unsigned char min_ns = 255;
            for (i = 0; i < lcnt; i++) {
                unsigned char ns = card_null_strength(g.hand[player][legal[i]]);
                if (ns < min_ns) { min_ns = ns; best_idx = legal[i]; }
            }
            return best_idx;
        }
    }
}

/* =========================================================================
 * Farbspiel & Grand AI WITH REAL FAIR CARD MEMORY!
 * ========================================================================= */
unsigned char ai_choose_play_index(unsigned char player) {
    unsigned char n = g.hand_count[player];
    unsigned char legal[10];
    unsigned char lcnt = 0;
    unsigned char i;
    unsigned char is_solo = (player == g.solo_player);
    unsigned char best_idx;
    unsigned char unseen_tr;
    unsigned char partner = 0;

    for (i = 0; i < n; i++) {
        if (skat_is_legal_play(player, g.hand[player][i])) {
            legal[lcnt++] = i;
        }
    }
    if (lcnt == 1) return legal[0];

    if (g.game_type == GAME_RAMSCH) {
        return ai_choose_ramsch_play(player, legal, lcnt);
    }
    if (g.game_type == GAME_NULL) {
        return ai_choose_null_play(player, legal, lcnt);
    }

    unseen_tr = ai_unseen_trumps(player);
    if (!is_solo) {
        /* Identify defender's partner */
        unsigned char p;
        for (p = 0; p < 3; p++) {
            if (p != player && p != g.solo_player) partner = p;
        }
    }

    /* Case 1: Leading the trick (uses unseen_trumps, boss cards, and void masks!) */
    if (g.trick_turn == 0) {
        int best_val = -1000;
        unsigned char def1 = (unsigned char)((g.solo_player + 1) % 3);
        unsigned char def2 = (unsigned char)((g.solo_player + 2) % 3);
        unsigned char enemies_trump_dry = (unseen_tr == 0 ||
            ((g.void_mask[def1] & VOID_TRUMP_BIT) && (g.void_mask[def2] & VOID_TRUMP_BIT))) ? 1 : 0;

        best_idx = legal[0];
        for (i = 0; i < lcnt; i++) {
            unsigned char c = g.hand[player][legal[i]];
            unsigned char tr = card_is_trump(c, g.game_type);
            unsigned char s = CARD_SUIT(c);
            unsigned char r = CARD_RANK(c);
            int v = 0;

            if (is_solo) {
                if (tr) {
                    if (enemies_trump_dry) {
                        /* All enemy trumps are GONE -> don't waste trumps! */
                        v = -15 + (int)card_points(c);
                    } else {
                        /* Pull enemy trumps — especially with a BOSS trump! */
                        v = 45 + (ai_is_boss_trump(player, c) ? 28 : (int)card_trump_strength(c, g.game_type) * 2);
                    }
                } else {
                    unsigned char boss = ai_is_boss_plain(player, c);
                    unsigned char def_void = ((g.void_mask[def1] | g.void_mask[def2]) & VOID_SUIT_BIT(s)) ? 1 : 0;
                    if (boss) {
                        /* Cash boss Ace OR promoted 10/King! Careful if enemy is void & still holds trump! */
                        v = (enemies_trump_dry || !def_void) ? 75 : 22;
                    } else if (r <= RANK_9) {
                        v = 20 - (int)r;
                    } else if (r == RANK_10) {
                        v = 2; /* Protect non-boss 10! */
                    } else {
                        v = 14;
                    }
                }
            } else {
                /* Defender leading: use Soloist & Partner void memory + boss cards! */
                if (tr) {
                    v = 0 - (int)card_trump_strength(c, g.game_type);
                } else {
                    unsigned char boss = ai_is_boss_plain(player, c);
                    unsigned char solo_void = (g.void_mask[g.solo_player] & VOID_SUIT_BIT(s)) ? 1 : 0;
                    unsigned char solo_tr_void = (g.void_mask[g.solo_player] & VOID_TRUMP_BIT) ? 1 : 0;
                    unsigned char part_void = (g.void_mask[partner] & VOID_SUIT_BIT(s)) ? 1 : 0;
                    unsigned char part_tr_void = (g.void_mask[partner] & VOID_TRUMP_BIT) ? 1 : 0;

                    if (boss) v = 58;
                    else if (r <= RANK_9) v = 28 - (int)r;
                    else if (r == RANK_K) v = 22;
                    else if (r == RANK_D) v = 20;
                    else v = 8;

                    /* NEVER feed a suit the Soloist can ruff! */
                    if (solo_void && !solo_tr_void && unseen_tr > 0) v -= 45;
                    /* Feed a suit our partner is void in (so partner can ruff!) */
                    if (part_void && !part_tr_void && !boss) v += 24;
                }
            }
            if (v > best_val) {
                best_val = v;
                best_idx = legal[i];
            }
        }
        return best_idx;
    }

    /* Case 2: Following in trick (2nd or 3rd player) */
    {
        unsigned char cur_win = current_trick_winner();
        unsigned char partner_winning = (!is_solo && cur_win != g.solo_player);
        unsigned char pts_on_table = card_points(g.trick_cards[g.trick_order[0]]);
        if (g.trick_turn == 2) {
            pts_on_table = (unsigned char)(pts_on_table + card_points(g.trick_cards[g.trick_order[1]]));
        }

        /* 3rd player & partner winning -> SCHMIEREN! (throw high non-boss points, keep boss cards!) */
        if (g.trick_turn == 2 && partner_winning) {
            int best_v = -1000;
            best_idx = legal[0];
            for (i = 0; i < lcnt; i++) {
                unsigned char c = g.hand[player][legal[i]];
                unsigned char tr = card_is_trump(c, g.game_type);
                int v = (int)card_points(c) * 10 - (tr ? 28 : 0);
                /* Prefer keeping a promoted boss plain card if we have another 10 to schmieren */
                if (!tr && ai_is_boss_plain(player, c) && CARD_RANK(c) == RANK_A) v -= 15;
                if (v > best_v) { best_v = v; best_idx = legal[i]; }
            }
            return best_idx;
        }

        /* Check if we can win the trick */
        {
            unsigned char can_win = 0;
            unsigned char win_best = legal[0];
            int win_best_score = -1000;

            for (i = 0; i < lcnt; i++) {
                unsigned char c = g.hand[player][legal[i]];
                if (would_win_now(c)) {
                    int v;
                    unsigned char tr = card_is_trump(c, g.game_type);
                    can_win = 1;
                    if (g.trick_turn == 2) {
                        v = (int)card_points(c) * 4 - (tr ? (int)card_trump_strength(c, g.game_type) * 5 : (int)CARD_RANK(c) * 2);
                    } else {
                        /* 2nd player: strongly take with a boss card or when points are on table! */
                        v = (int)pts_on_table * 2 + (tr ? (ai_is_boss_trump(player, c) ? 18 : (int)card_trump_strength(c, g.game_type) * 2)
                                                        : (ai_is_boss_plain(player, c) ? 24 : (int)CARD_RANK(c) * 3));
                    }
                    if (v > win_best_score) {
                        win_best_score = v;
                        win_best = legal[i];
                    }
                }
            }

            if (can_win) {
                unsigned char win_card = g.hand[player][win_best];
                if (!(partner_winning && CARD_RANK(win_card) == RANK_B && pts_on_table < 10)) {
                    return win_best;
                }
            }
        }

        /* Cannot win: throw lowest-value card (preserve boss cards!) */
        {
            int worst_v = 1000;
            best_idx = legal[0];
            for (i = 0; i < lcnt; i++) {
                unsigned char c = g.hand[player][legal[i]];
                unsigned char tr = card_is_trump(c, g.game_type);
                int v = (int)card_points(c) * 10 + (tr ? 40 + (int)card_trump_strength(c, g.game_type) : (int)CARD_RANK(c));
                if (!tr && ai_is_boss_plain(player, c)) v += 30;
                if (v < worst_v) { worst_v = v; best_idx = legal[i]; }
            }
            return best_idx;
        }
    }
}
