#include "SMSlib.h"
#include "skat.h"
#include "ai.h"
#include "ui.h"
#include "sfx.h"

/* SEGA & SDSC ROM Headers */
SMS_EMBED_SEGA_ROM_HEADER(9999, 4);
SMS_EMBED_SDSC_HEADER_AUTO_DATE(1, 3, "SkatSMS", "Skat",
                                "Skat (Turnier+Deutsch, PSG Musik, KI) fuer SMS");

static unsigned char frame_cnt = 0;
static unsigned char round_restart_req = 0;

/* Safe ROM Bank 14 wrappers for AI engine (keeps Bank 0/1 spacious!) */
#define AI_ROM_BANK 14

static unsigned char call_ai_accept_bid(unsigned char player, unsigned int target_bid) {
    unsigned char res;
    SMS_saveROMBank();
    SMS_mapROMBank(AI_ROM_BANK);
    res = ai_accept_bid(player, target_bid);
    SMS_restoreROMBank();
    return res;
}

static void call_ai_handle_skat_and_trump(unsigned char player) {
    SMS_saveROMBank();
    SMS_mapROMBank(AI_ROM_BANK);
    ai_handle_skat_and_trump(player);
    SMS_restoreROMBank();
}

static unsigned char call_ai_want_contra(unsigned char player) {
    unsigned char res;
    SMS_saveROMBank();
    SMS_mapROMBank(AI_ROM_BANK);
    res = ai_want_contra(player);
    SMS_restoreROMBank();
    return res;
}

static unsigned char call_ai_want_re(unsigned char player) {
    unsigned char res;
    SMS_saveROMBank();
    SMS_mapROMBank(AI_ROM_BANK);
    res = ai_want_re(player);
    SMS_restoreROMBank();
    return res;
}

static unsigned char call_ai_choose_play_index(unsigned char player) {
    unsigned char res;
    SMS_saveROMBank();
    SMS_mapROMBank(AI_ROM_BANK);
    res = ai_choose_play_index(player);
    SMS_restoreROMBank();
    return res;
}

static void step_frame(void) {
    SMS_waitForVBlank();
    SMS_copySpritestoSAT();
    sfx_update();
    frame_cnt++;
}

static void wait_frames(unsigned char count) {
    while (count--) {
        step_frame();
    }
}

static unsigned int wait_for_key(unsigned int mask) {
    unsigned int k;
    for (;;) {
        step_frame();
        k = SMS_getKeysPressed();
        if (k & mask) return k;
    }
}

static char msg_buf[24];

static void str_copy_at(char *dst, unsigned char *pos, const char *src) {
    while (*src && *pos < 20) {
        dst[(*pos)++] = *src++;
    }
    dst[*pos] = 0;
}

static void u16_append(char *dst, unsigned char *pos, unsigned int v) {
    unsigned char d100 = 0, d10 = 0;
    while (v >= 100u) { v -= 100u; d100++; }
    while (v >= 10u)  { v -= 10u;  d10++;  }
    if (d100 > 0 && *pos < 20) dst[(*pos)++] = (char)('0' + d100);
    if ((d100 > 0 || d10 > 0) && *pos < 20) dst[(*pos)++] = (char)('0' + d10);
    if (*pos < 20) dst[(*pos)++] = (char)('0' + v);
    dst[*pos] = 0;
}

/* =========================================================================
 * Phase 0: Rule Selection Overlay (Modus, Liste, Kartenblatt)
 * ========================================================================= */
static void phase_rules_setup(void) {
    static const unsigned char LIST_CHOICES[4] = { 0, 12, 18, 36 };
    static const unsigned char ROW_Y[4] = { 7, 9, 11, 14 };
    unsigned char list_idx = 0;
    unsigned char sel = 0;
    unsigned int k;

    if (g.list_length == 12) list_idx = 1;
    else if (g.list_length == 18) list_idx = 2;
    else if (g.list_length == 36) list_idx = 3;

    ui_draw_rules_dialog();

    for (;;) {
        ui_set_menu_cursor(5, ROW_Y[sel], frame_cnt);
        step_frame();
        if (SMS_queryPauseRequested()) {
            SMS_resetPauseRequest();
            sfx_music_toggle();
        }
        k = SMS_getKeysPressed();

        if (k & PORT_A_KEY_UP) {
            sel = (sel == 0) ? 3 : (unsigned char)(sel - 1);
            sfx_cursor();
        } else if (k & PORT_A_KEY_DOWN) {
            sel = (sel == 3) ? 0 : (unsigned char)(sel + 1);
            sfx_cursor();
        } else if (k & (PORT_A_KEY_LEFT | PORT_A_KEY_RIGHT | PORT_A_KEY_1)) {
            if (sel == 0) {
                g.rule_kneipe = !g.rule_kneipe;
                sfx_cursor();
                ui_draw_rules_dialog();
            } else if (sel == 1) {
                if (k & PORT_A_KEY_LEFT) list_idx = (list_idx == 0) ? 3 : (unsigned char)(list_idx - 1);
                else list_idx = (unsigned char)((list_idx + 1) & 3);
                g.list_length = LIST_CHOICES[list_idx];
                sfx_cursor();
                ui_draw_rules_dialog();
            } else if (sel == 2) {
                g.deck_german = !g.deck_german;
                ui_reload_deck_tiles();
                sfx_cursor();
                ui_draw_rules_dialog();
            } else if (k & PORT_A_KEY_1) {
                sfx_bid();
                break;
            }
        }
    }
    ui_hide_cursor();
}

/* =========================================================================
 * Real SMS Pause Menu (Pause Button or UP during trick play)
 * Returns: 0 = resume, 1 = player conceded, 2 = restart round
 * ========================================================================= */
static unsigned char run_pause_menu(unsigned char in_trick, unsigned char can_restart) {
    unsigned char can_concede = (in_trick && g.solo_player == PLAYER_SOUTH && g.game_type != GAME_RAMSCH) ? 1 : 0;
    unsigned char can_last = (in_trick && g.has_last_trick) ? 1 : 0;
    unsigned char sel = 0;
    unsigned int k;

    ui_draw_pause_menu(sfx_music_is_on(), can_last, can_concede, can_restart);

    for (;;) {
        ui_set_menu_cursor(6, (unsigned char)(5 + sel), frame_cnt);
        step_frame();
        if (SMS_queryPauseRequested()) {
            SMS_resetPauseRequest();
            sfx_cursor();
            break;
        }
        k = SMS_getKeysPressed();

        if (k & PORT_A_KEY_UP) {
            sel = (sel == 0) ? 5 : (unsigned char)(sel - 1);
            sfx_cursor();
        } else if (k & PORT_A_KEY_DOWN) {
            sel = (sel == 5) ? 0 : (unsigned char)(sel + 1);
            sfx_cursor();
        } else if (k & PORT_A_KEY_2) {
            sfx_cursor();
            break;
        } else if (k & (PORT_A_KEY_LEFT | PORT_A_KEY_RIGHT)) {
            if (sel == 1) {
                sfx_music_toggle();
                sfx_cursor();
                ui_draw_pause_menu(sfx_music_is_on(), can_last, can_concede, can_restart);
            } else if (sel == 2) {
                g.deck_german = !g.deck_german;
                ui_reload_deck_tiles();
                sfx_cursor();
                ui_draw_pause_menu(sfx_music_is_on(), can_last, can_concede, can_restart);
            }
        } else if (k & PORT_A_KEY_1) {
            if (sel == 0) {
                sfx_cursor();
                break;
            } else if (sel == 1) {
                sfx_music_toggle();
                sfx_cursor();
                ui_draw_pause_menu(sfx_music_is_on(), can_last, can_concede, can_restart);
            } else if (sel == 2) {
                g.deck_german = !g.deck_german;
                ui_reload_deck_tiles();
                sfx_cursor();
                ui_draw_pause_menu(sfx_music_is_on(), can_last, can_concede, can_restart);
            } else if (sel == 3) {
                if (can_last) {
                    sfx_card();
                    ui_hide_cursor();
                    ui_draw_last_trick();
                    wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
                    sfx_cursor();
                    break;
                } else {
                    sfx_error();
                }
            } else if (sel == 4) {
                if (can_concede) {
                    sfx_round_lose();
                    ui_hide_cursor();
                    skat_concede_round();
                    return 1;
                } else {
                    sfx_error();
                }
            } else if (sel == 5) {
                if (can_restart) {
                    sfx_bid();
                    ui_hide_cursor();
                    round_restart_req = 1;
                    return 2;
                } else {
                    sfx_error();
                }
            }
        }
    }

    ui_hide_cursor();
    if (in_trick) {
        ui_draw_hud_top();
        ui_draw_opponent_fans();
        ui_clear_table_center();
        ui_draw_trick_table(PLAYER_SOUTH);
    }
    return 0;
}

/* =========================================================================
 * Animations: Dealing Fan-Out & Trick Collection Slide
 * ========================================================================= */
static void animate_deal(void) {
    unsigned char k;
    unsigned char skip = 0;

    ui_clear_felt();
    ui_draw_hud_top();
    ui_hide_cursor();

    for (k = 1; k <= 10; k++) {
        unsigned char f;
        if (!skip) {
            ui_draw_deal_step(k, 1);
            sfx_card();
            for (f = 0; f < 2; f++) {
                step_frame();
                if (SMS_getKeysPressed() & (PORT_A_KEY_1 | PORT_A_KEY_2)) { skip = 1; break; }
            }
        }
        if (!skip) {
            ui_draw_deal_step(k, 0);
            for (f = 0; f < 2; f++) {
                step_frame();
                if (SMS_getKeysPressed() & (PORT_A_KEY_1 | PORT_A_KEY_2)) { skip = 1; break; }
            }
        }
    }

    ui_draw_opponent_fans();
    ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
}

static void animate_trick_collect(unsigned char winner) {
    unsigned char s;
    for (s = 1; s <= 6; s++) {
        ui_draw_trick_slide_frame(winner, s);
        wait_frames(2);
    }
    ui_clear_table_center();
}

/* =========================================================================
 * Phase 1: Reizen (Floating Overlay Dialog — vanishes cleanly when done!)
 * ========================================================================= */
static unsigned char ask_player_bid(unsigned int target_bid, unsigned char is_saying) {
    unsigned char p = 0;
    unsigned int k;

    str_copy_at(msg_buf, &p, is_saying ? "DU: " : "HALTEN: ");
    u16_append(msg_buf, &p, target_bid);
    str_copy_at(msg_buf, &p, "?");

    ui_draw_reizen_dialog(target_bid, msg_buf, is_saying ? 2 : 1);
    ui_hide_cursor();

    for (;;) {
        step_frame();
        if (SMS_queryPauseRequested()) {
            SMS_resetPauseRequest();
            if (run_pause_menu(0, 1) == 2) return 0;
            ui_draw_hud_top();
            ui_draw_opponent_fans();
            ui_clear_table_center();
            ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
            ui_draw_reizen_dialog(target_bid, msg_buf, is_saying ? 2 : 1);
            continue;
        }
        k = SMS_getKeysPressed();
        if (k & PORT_A_KEY_1) {
            sfx_bid();
            return 1;
        }
        if (k & PORT_A_KEY_2) {
            sfx_cursor();
            return 0;
        }
    }
}

static unsigned char run_bid_duel(unsigned char bidder, unsigned char listener,
                                  unsigned char *step_idx, unsigned int *highest_bid) {
    unsigned char p;

    while (*step_idx < NUM_BID_STEPS) {
        unsigned int val = BID_VALUES[*step_idx];
        unsigned char b_ok, l_ok;

        if (bidder == PLAYER_SOUTH) {
            b_ok = ask_player_bid(val, 1);
        } else {
            b_ok = call_ai_accept_bid(bidder, val);
            p = 0;
            str_copy_at(msg_buf, &p, PLAYER_NAMES[bidder]);
            if (b_ok) {
                str_copy_at(msg_buf, &p, " SAGT ");
                u16_append(msg_buf, &p, val);
                sfx_bid();
            } else {
                str_copy_at(msg_buf, &p, " PASST");
                sfx_cursor();
            }
            ui_draw_reizen_dialog(b_ok ? val : *highest_bid, msg_buf, 0);
            wait_frames(38);
        }

        if (!b_ok || round_restart_req) return listener;

        if (listener == PLAYER_SOUTH) {
            l_ok = ask_player_bid(val, 0);
        } else {
            l_ok = call_ai_accept_bid(listener, val);
            p = 0;
            str_copy_at(msg_buf, &p, PLAYER_NAMES[listener]);
            str_copy_at(msg_buf, &p, l_ok ? " SAGT JA" : " PASST");
            if (l_ok) sfx_bid(); else sfx_cursor();
            ui_draw_reizen_dialog(val, msg_buf, 0);
            wait_frames(38);
        }

        if (round_restart_req) return listener;

        *highest_bid = val;
        (*step_idx)++;

        if (!l_ok) return bidder;
    }
    return listener;
}

static unsigned char phase_reizen(void) {
    unsigned char step_idx = 0;
    unsigned int highest = 0;
    unsigned char winner1, winner2;
    unsigned char p;

    /* Stage 1: Mittelhand -> Vorhand */
    winner1 = run_bid_duel(g.mittelhand, g.vorhand, &step_idx, &highest);
    if (round_restart_req) return 0;

    /* Stage 2: Hinterhand -> Winner 1 */
    winner2 = run_bid_duel(g.hinterhand, winner1, &step_idx, &highest);
    if (round_restart_req) return 0;

    if (highest == 0) {
        unsigned char take18;
        if (g.vorhand == PLAYER_SOUTH) {
            take18 = ask_player_bid(18, 1);
            if (round_restart_req) return 0;
        } else {
            take18 = call_ai_accept_bid(g.vorhand, 18);
            p = 0;
            str_copy_at(msg_buf, &p, PLAYER_NAMES[g.vorhand]);
            str_copy_at(msg_buf, &p, take18 ? " SPIELT 18" : " PASST");
            ui_draw_reizen_dialog(take18 ? 18 : 0, msg_buf, 0);
            wait_frames(42);
        }
        if (!take18) {
            if (g.rule_kneipe) {
                /* Kneipe mode: all passed -> RAMSCH! */
                g.solo_player = 0xFF;
                g.game_type = GAME_RAMSCH;
                g.bid_value = 0;
                ui_draw_reizen_dialog(0, "ALLE PASSEN: RAMSCH!", 0);
                sfx_bid();
                wait_frames(55);
                ui_clear_table_center();
                return 2; /* 2 = Ramsch */
            }
            ui_draw_reizen_dialog(0, "EINGEPASST!", 0);
            ui_print(7, 8, "1:NEU GEBEN");
            sfx_error();
            wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
            ui_clear_table_center();
            return 0;
        }
        highest = 18;
        winner2 = g.vorhand;
    }

    g.solo_player = winner2;
    g.bid_value = highest;

    ui_draw_hud_top();
    ui_draw_opponent_fans();

    p = 0;
    str_copy_at(msg_buf, &p, PLAYER_NAMES[g.solo_player]);
    str_copy_at(msg_buf, &p, " SPIELT!");
    ui_draw_reizen_dialog(g.bid_value, msg_buf, 0);
    wait_frames(42);

    /* Close Reizen overlay completely back to clean green felt! */
    ui_clear_table_center();
    return 1;
}

/* =========================================================================
 * Phase 2: Skat aufnehmen / Druecken / Farbe ansagen
 * ========================================================================= */
static void phase_human_solo_setup(void) {
    unsigned int k;
    unsigned char sel = 0;
    unsigned char mark1 = 0xFF, mark2 = 0xFF;

    /* Show the 2 HUGE 56x80 Skat card backs on the table + compact overlay prompt */
    ui_clear_table_center();
    ui_draw_card_back(8, 2);
    ui_draw_card_back(17, 2);
    ui_draw_pill(8, 13, "1:SKAT  2:HAND");
    ui_hide_cursor();

    for (;;) {
        step_frame();
        k = SMS_getKeysPressed();
        if (k & PORT_A_KEY_1) {
            g.hand_game = 0;
            sfx_card();
            break;
        }
        if (k & PORT_A_KEY_2) {
            g.hand_game = 1;
            sfx_bid();
            break;
        }
    }

    if (!g.hand_game) {
        unsigned char sk0 = g.skat[0];
        unsigned char sk1 = g.skat[1];
        unsigned char new1 = 0xFF, new2 = 0xFF;
        unsigned char idx;

        /* Sort the 2 Skat cards directly into the player's hand (now 12 cards) */
        g.hand[PLAYER_SOUTH][10] = sk0;
        g.hand[PLAYER_SOUTH][11] = sk1;
        g.hand_count[PLAYER_SOUTH] = 12;
        skat_sort_hand(PLAYER_SOUTH, GAME_NONE);

        for (idx = 0; idx < 12; idx++) {
            if (g.hand[PLAYER_SOUTH][idx] == sk0) new1 = idx;
            else if (g.hand[PLAYER_SOUTH][idx] == sk1) new2 = idx;
        }

        /* Clean empty green table (no random card in the middle!).
         * ALL 12 cards start DOWN; the 2 newly received Skat cards have a WHITE background!
         * Button 1 raises/lowers up to 2 cards to return to the Skat; Button 2 confirms. */
        ui_clear_table_center();
        ui_set_druecken_palette(1);
        ui_draw_pill(8, 12, "DRUECKEN (0/2)");
        ui_draw_player_hand(sel, 0, mark1, mark2, new1, new2);

        for (;;) {
            unsigned char marked_cnt;
            ui_set_hand_cursor(12, sel, frame_cnt);
            step_frame();
            k = SMS_getKeysPressed();

            if (k & PORT_A_KEY_LEFT) {
                sel = (sel == 0) ? 11 : (unsigned char)(sel - 1);
                sfx_cursor();
            } else if (k & PORT_A_KEY_RIGHT) {
                sel = (sel == 11) ? 0 : (unsigned char)(sel + 1);
                sfx_cursor();
            } else if (k & PORT_A_KEY_1) {
                if (sel == mark1) {
                    mark1 = 0xFF;
                    sfx_cursor();
                } else if (sel == mark2) {
                    mark2 = 0xFF;
                    sfx_cursor();
                } else if (mark1 == 0xFF) {
                    mark1 = sel;
                    sfx_card();
                } else if (mark2 == 0xFF) {
                    mark2 = sel;
                    sfx_card();
                } else {
                    sfx_error();
                }

                ui_draw_player_hand(sel, 0, mark1, mark2, new1, new2);
                ui_clear_area_felt(4, 12, 24, 1);
                marked_cnt = (unsigned char)((mark1 != 0xFF ? 1 : 0) + (mark2 != 0xFF ? 1 : 0));
                if (marked_cnt == 2) {
                    ui_draw_pill(6, 12, "2:DRUECKEN 1:ZUR.");
                } else if (marked_cnt == 1) {
                    ui_draw_pill(8, 12, "DRUECKEN (1/2)");
                } else {
                    ui_draw_pill(8, 12, "DRUECKEN (0/2)");
                }
            } else if ((k & PORT_A_KEY_2) && mark1 != 0xFF && mark2 != 0xFF) {
                unsigned char hi = (mark1 > mark2) ? mark1 : mark2;
                unsigned char lo = (mark1 > mark2) ? mark2 : mark1;
                g.skat[0] = g.hand[PLAYER_SOUTH][lo];
                g.skat[1] = g.hand[PLAYER_SOUTH][hi];
                skat_remove_from_hand(PLAYER_SOUTH, hi);
                skat_remove_from_hand(PLAYER_SOUTH, lo);
                sfx_bid();
                break;
            }
        }
        ui_set_druecken_palette(0);
    }

    /* Floating Game Selection Overlay Dialog (Karo..Null + 2:Schneider/Schwarz/Ouvert) */
    {
        unsigned char sel_game = GAME_KREUZ;
        unsigned char announce = ANN_NONE;
        ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
        ui_draw_trump_dialog(sel_game, announce);

        for (;;) {
            ui_set_menu_cursor(8, (unsigned char)(4 + sel_game), frame_cnt);
            step_frame();
            k = SMS_getKeysPressed();

            if (k & PORT_A_KEY_UP) {
                sel_game = (sel_game == 0) ? 5 : (unsigned char)(sel_game - 1);
                if (sel_game == GAME_NULL && announce != ANN_OUVERT) announce = ANN_NONE;
                if (!g.hand_game && sel_game != GAME_NULL) announce = ANN_NONE;
                sfx_cursor();
                ui_draw_trump_dialog(sel_game, announce);
            } else if (k & PORT_A_KEY_DOWN) {
                sel_game = (sel_game == 5) ? 0 : (unsigned char)(sel_game + 1);
                if (sel_game == GAME_NULL && announce != ANN_OUVERT) announce = ANN_NONE;
                if (!g.hand_game && sel_game != GAME_NULL) announce = ANN_NONE;
                sfx_cursor();
                ui_draw_trump_dialog(sel_game, announce);
            } else if (k & PORT_A_KEY_2) {
                if (sel_game == GAME_NULL) {
                    announce = (announce == ANN_OUVERT) ? ANN_NONE : ANN_OUVERT;
                    sfx_bid();
                    ui_draw_trump_dialog(sel_game, announce);
                } else if (g.hand_game) {
                    announce = (unsigned char)((announce + 1) & 3);
                    sfx_bid();
                    ui_draw_trump_dialog(sel_game, announce);
                } else {
                    sfx_error();
                }
            } else if (k & PORT_A_KEY_1) {
                g.game_type = sel_game;
                g.announce_level = announce;
                g.ouvert_game = (announce == ANN_OUVERT) ? 1 : 0;
                sfx_bid();
                break;
            }
        }
    }

    ui_hide_cursor();
    ui_clear_table_center();
    skat_sort_hand(PLAYER_SOUTH, g.game_type);
}

/* Kneipe mode: optional Kontra (x2) & Re (x4) before Trick 1 */
static void phase_kontra_re(void) {
    unsigned char contra_by = 0xFF;
    unsigned char p;

    if (!g.rule_kneipe || g.game_type == GAME_RAMSCH) return;

    /* Check defenders for Kontra */
    for (p = 0; p < 3; p++) {
        if (p == g.solo_player) continue;
        if (p == PLAYER_SOUTH) {
            unsigned int k;
            ui_draw_dialog_box(6, 4, 20, 6);
            ui_print(8, 5, "KONTRA SAGEN?");
            ui_print(8, 7, "1:KONTRA  2:NEIN");
            ui_hide_cursor();
            k = wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
            ui_clear_table_center();
            if (k & PORT_A_KEY_1) {
                contra_by = PLAYER_SOUTH;
                sfx_bid();
                break;
            }
        } else if (call_ai_want_contra(p)) {
            unsigned char pos = 0;
            contra_by = p;
            str_copy_at(msg_buf, &pos, PLAYER_NAMES[p]);
            str_copy_at(msg_buf, &pos, " KONTRA!");
            ui_draw_dialog_box(6, 4, 20, 5);
            ui_print(8, 6, msg_buf);
            sfx_bid();
            wait_frames(50);
            ui_clear_table_center();
            break;
        }
    }

    if (contra_by == 0xFF) return;
    g.contra_mult = 2;

    /* Soloist may reply with RE (x4)! */
    if (g.solo_player == PLAYER_SOUTH) {
        unsigned int k;
        ui_draw_dialog_box(6, 4, 20, 6);
        ui_print(9, 5, "RE SAGEN?");
        ui_print(8, 7, "1:RE      2:NEIN");
        k = wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
        ui_clear_table_center();
        if (k & PORT_A_KEY_1) {
            g.contra_mult = 4;
            sfx_bid();
        }
    } else if (call_ai_want_re(g.solo_player)) {
        unsigned char pos = 0;
        g.contra_mult = 4;
        str_copy_at(msg_buf, &pos, PLAYER_NAMES[g.solo_player]);
        str_copy_at(msg_buf, &pos, " SAGT RE!");
        ui_draw_dialog_box(6, 4, 20, 5);
        ui_print(8, 6, msg_buf);
        sfx_bid();
        wait_frames(50);
        ui_clear_table_center();
    }
}

static void phase_contract_setup(void) {
    if (g.solo_player == PLAYER_SOUTH) {
        phase_human_solo_setup();
    } else {
        call_ai_handle_skat_and_trump(g.solo_player);
        skat_sort_hand(PLAYER_SOUTH, g.game_type);
        ui_draw_hud_top();
        ui_draw_opponent_fans();
        ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);

        {
            unsigned char p = 0;
            str_copy_at(msg_buf, &p, PLAYER_NAMES[g.solo_player]);
            str_copy_at(msg_buf, &p, " SPIELT:");
            ui_draw_dialog_box(5, 4, 22, 7);
            ui_print(8, 5, msg_buf);
            if (g.game_type < 4) {
                ui_print_suit_icon(8, 7, g.game_type);
                ui_print(10, 7, skat_game_name(g.game_type));
            } else {
                ui_print(9, 7, skat_game_name(g.game_type));
            }
            if (g.ouvert_game) {
                ui_print(8, 9, g.hand_game ? "OUVERT HAND!" : "OUVERT!");
            } else if (g.hand_game) {
                ui_print(19, 7, "HAND");
            }
        }
        sfx_bid();
        wait_frames(70);
        ui_clear_table_center();
    }

    skat_snapshot_solo_cards();
    phase_kontra_re();
}

/* =========================================================================
 * Phase 3: Trick Play (Clean Card-First Table, Zero Text Clutter!)
 * ========================================================================= */
static void show_card_zoom(unsigned char card) {
    ui_hide_cursor();
    ui_draw_full_card(card, CARD_SLOT_SOUTH, 12, 3);
    wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
    sfx_cursor();
    ui_draw_trick_table(PLAYER_SOUTH);
}

/* Returns hand index (0..9), 0xFE if conceded, or 0xFD if round restarted */
static unsigned char human_pick_trick_card(unsigned char *sel_io) {
    unsigned char n = g.hand_count[PLAYER_SOUTH];
    unsigned char sel = *sel_io;
    unsigned char i;
    unsigned int k;

    if (sel >= n) sel = (unsigned char)(n - 1);

    /* Snap cursor to a legal card by default */
    if (!skat_is_legal_play(PLAYER_SOUTH, g.hand[PLAYER_SOUTH][sel])) {
        for (i = 0; i < n; i++) {
            if (skat_is_legal_play(PLAYER_SOUTH, g.hand[PLAYER_SOUTH][i])) {
                sel = i;
                break;
            }
        }
    }

    ui_draw_player_hand(sel, 1, 0xFF, 0xFF, 0xFF, 0xFF);

    for (;;) {
        ui_set_hand_cursor(n, sel, frame_cnt);
        step_frame();
        if (SMS_queryPauseRequested()) {
            unsigned char pr;
            SMS_resetPauseRequest();
            pr = run_pause_menu(1, 1);
            if (pr == 1) return 0xFE;
            if (pr == 2) return 0xFD;
            ui_draw_player_hand(sel, 1, 0xFF, 0xFF, 0xFF, 0xFF);
            continue;
        }
        k = SMS_getKeysPressed();

        if (k & PORT_A_KEY_LEFT) {
            sel = (sel == 0) ? (unsigned char)(n - 1) : (unsigned char)(sel - 1);
            sfx_cursor();
            ui_draw_player_hand(sel, 1, 0xFF, 0xFF, 0xFF, 0xFF);
        } else if (k & PORT_A_KEY_RIGHT) {
            sel = (sel + 1 >= n) ? 0 : (unsigned char)(sel + 1);
            sfx_cursor();
            ui_draw_player_hand(sel, 1, 0xFF, 0xFF, 0xFF, 0xFF);
        } else if (k & PORT_A_KEY_UP) {
            unsigned char pr;
            sfx_cursor();
            pr = run_pause_menu(1, 1);
            if (pr == 1) return 0xFE;
            if (pr == 2) return 0xFD;
            ui_draw_player_hand(sel, 1, 0xFF, 0xFF, 0xFF, 0xFF);
        } else if (k & PORT_A_KEY_2) {
            sfx_cursor();
            show_card_zoom(g.hand[PLAYER_SOUTH][sel]);
        } else if (k & PORT_A_KEY_1) {
            if (skat_is_legal_play(PLAYER_SOUTH, g.hand[PLAYER_SOUTH][sel])) {
                *sel_io = sel;
                ui_hide_cursor();
                return sel;
            } else {
                sfx_error();
            }
        }
    }
}

static void phase_play_tricks(void) {
    unsigned char human_sel = 0;

    ui_clear_table_center();

    while (g.trick_num < 10) {
        unsigned char turn;
        unsigned char cur_player = g.trick_leader;

        g.trick_cards[0] = CARD_NONE;
        g.trick_cards[1] = CARD_NONE;
        g.trick_cards[2] = CARD_NONE;
        g.trick_turn = 0;

        ui_draw_hud_top();
        ui_draw_opponent_fans();
        ui_draw_trick_table(cur_player);

        for (turn = 0; turn < 3; turn++) {
            unsigned char play_idx;
            unsigned char next_player = (unsigned char)((cur_player + 1) % 3);

            if (cur_player == PLAYER_SOUTH) {
                ui_draw_trick_table(PLAYER_SOUTH);
                play_idx = human_pick_trick_card(&human_sel);
                if (play_idx == 0xFE || play_idx == 0xFD) {
                    /* Player conceded (Aufgeben) or restarted round! */
                    return;
                }
                skat_play_card(PLAYER_SOUTH, play_idx);
                sfx_card();
                ui_draw_trick_table(turn < 2 ? next_player : 0xFF);
                ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
                wait_frames(18);
            } else {
                unsigned char w;
                ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
                ui_draw_trick_table(cur_player);
                for (w = 0; w < 26; w++) {
                    ui_set_turn_arrow(cur_player, frame_cnt);
                    step_frame();
                }
                ui_hide_cursor();
                play_idx = call_ai_choose_play_index(cur_player);
                skat_play_card(cur_player, play_idx);
                sfx_card();
                ui_draw_opponent_fans();
                ui_draw_trick_table(turn < 2 ? next_player : 0xFF);
                wait_frames(22);
            }

            cur_player = next_player;
        }

        skat_finish_trick();
        ui_draw_hud_top();

        if (g.game_type == GAME_RAMSCH) {
            if (g.last_winner == PLAYER_SOUTH) sfx_trick_lose();
            else sfx_trick_win();
        } else if (g.last_winner == PLAYER_SOUTH ||
                   (g.solo_player != PLAYER_SOUTH && g.last_winner != g.solo_player)) {
            sfx_trick_win();
        } else {
            sfx_trick_lose();
        }

        for (;;) {
            ui_set_turn_arrow(g.last_winner, frame_cnt);
            step_frame();
            if (SMS_queryPauseRequested()) {
                unsigned char pr;
                SMS_resetPauseRequest();
                pr = run_pause_menu(1, 1);
                if (pr == 1 || pr == 2) return;
                continue;
            }
            if (SMS_getKeysPressed() & (PORT_A_KEY_1 | PORT_A_KEY_2)) break;
        }
        ui_hide_cursor();

        /* Slide the 3 trick cards smoothly toward the trick winner (LINKS, DU, RECHTS)! */
        animate_trick_collect(g.last_winner);

        /* Early termination rules:
         * - Null ends immediately once Soloist wins 1 trick
         * - Schwarz angesagt / Farbspiel or Grand Ouvert ends immediately if opponents win 1 trick */
        if (g.game_type == GAME_NULL && g.solo_tricks > 0) {
            break;
        }
        if (g.hand_game && (g.announce_level == ANN_OUVERT || g.announce_level == ANN_SCHWARZ) &&
            g.game_type != GAME_NULL && g.solo_tricks < g.trick_num) {
            break;
        }
    }
}

/* =========================================================================
 * Main Entry Point
 * ========================================================================= */
void main(void) {
    unsigned int seed_acc = 0x1337u;

    g.rule_kneipe = 0;
    g.list_length = 0;
    g.deck_german = 0;
    ui_init();
    sfx_init();
    skat_init_match();

    ui_draw_title_screen();
    for (;;) {
        step_frame();
        if (SMS_queryPauseRequested()) {
            SMS_resetPauseRequest();
            sfx_music_toggle();
        }
        seed_acc = (unsigned int)((seed_acc << 1) ^ SMS_getVCount() ^ frame_cnt);
        if (SMS_getKeysPressed() & (PORT_A_KEY_1 | PORT_A_KEY_2)) {
            sfx_bid();
            break;
        }
    }
    skat_srand(seed_acc);
    phase_rules_setup();

    for (;;) {
        unsigned char reiz_res;
        round_restart_req = 0;
        skat_deal_round();
        animate_deal();
        reiz_res = phase_reizen();

        if (round_restart_req || reiz_res == 0) {
            /* Restarted via Pause menu or Eingepasst in Turnier mode -> redeal */
            if (round_restart_req) g.geber = (unsigned char)((g.geber + 2) % 3);
            g.round_num--;
            continue;
        }

        if (reiz_res == 1) {
            phase_contract_setup();
        } else {
            /* Ramsch: sort all hands with Buben trump! */
            skat_sort_hand(0, GAME_RAMSCH);
            skat_sort_hand(1, GAME_RAMSCH);
            skat_sort_hand(2, GAME_RAMSCH);
            ui_draw_hud_top();
            ui_draw_player_hand(0xFF, 0, 0xFF, 0xFF, 0xFF, 0xFF);
        }

        phase_play_tricks();
        if (round_restart_req) {
            /* Round restarted via Pause menu -> redeal same round & dealer! */
            g.geber = (unsigned char)((g.geber + 2) % 3);
            g.round_num--;
            continue;
        }

        skat_score_round();
        ui_hide_cursor();
        ui_draw_round_summary();

        if (g.game_type == GAME_RAMSCH) {
            if (g.player_delta[PLAYER_SOUTH] < 0) sfx_round_lose();
            else sfx_round_win();
        } else if ((g.solo_player == PLAYER_SOUTH && g.solo_won) ||
                   (g.solo_player != PLAYER_SOUTH && !g.solo_won)) {
            sfx_round_win();
        } else {
            sfx_round_lose();
        }

        {
            unsigned char show_hist = 0;
            for (;;) {
                unsigned int k = wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
                sfx_cursor();
                if (k & PORT_A_KEY_1) break;
                show_hist = !show_hist;
                if (show_hist) ui_draw_deal_history();
                else ui_draw_round_summary();
            }
        }

        /* End of fixed list (12 / 18 / 36 rounds)? Show Podium and start new series! */
        if (g.list_length > 0 && g.round_num >= g.list_length) {
            ui_draw_series_end();
            sfx_round_win();
            wait_for_key(PORT_A_KEY_1 | PORT_A_KEY_2);
            sfx_cursor();
            skat_init_match();
            phase_rules_setup();
        }
    }
}
