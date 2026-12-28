#include "SMSlib.h"
#include "gfx.h"
#include "skat.h"
#include "ui.h"

/* Track currently loaded card in each of the 4 VRAM slots */
static unsigned char slot_loaded_card[4] = { 0xFE, 0xFE, 0xFE, 0xFE };

static const unsigned char * const card_bank_ptrs[5] = {
    card_tiles_bank2,
    card_tiles_bank3,
    card_tiles_bank4,
    card_tiles_bank5,
    card_tiles_bank6
};

static const unsigned char * const card_bank_de_ptrs[5] = {
    card_tiles_de_bank8,
    card_tiles_de_bank9,
    card_tiles_de_bank10,
    card_tiles_de_bank11,
    card_tiles_de_bank12
};

static unsigned int slot_base_tile(unsigned char slot) {
    if (slot == 0) return VRAM_SLOT_0;
    if (slot == 1) return VRAM_SLOT_1;
    if (slot == 2) return VRAM_SLOT_2;
    return VRAM_SLOT_BACK;
}

static void upload_card_to_slot(unsigned char card_id, unsigned char slot) {
    unsigned char bank_idx = (unsigned char)(card_id / CARDS_PER_BANK);
    unsigned char in_bank  = (unsigned char)(card_id % CARDS_PER_BANK);
    const unsigned char *src = (g.deck_german ? card_bank_de_ptrs[bank_idx] : card_bank_ptrs[bank_idx])
                               + (unsigned int)in_bank * CARD_BYTES_SIZE;
    unsigned char rom_bank = (unsigned char)((g.deck_german ? 8 : 2) + bank_idx);

    SMS_saveROMBank();
    SMS_mapROMBank(rom_bank);
    SMS_waitForVBlank();
    SMS_loadTiles(src, slot_base_tile(slot), CARD_BYTES_SIZE);
    SMS_restoreROMBank();
    slot_loaded_card[slot] = card_id;
}

void ui_load_card_back(void) {
    upload_card_to_slot(CARD_ID_BACK, CARD_SLOT_BACK);
}

void ui_reload_deck_tiles(void) {
    SMS_saveROMBank();
    SMS_mapROMBank(7);
    SMS_waitForVBlank();
    SMS_loadTiles(g.deck_german ? ui_tiles_de : ui_tiles, 0, UI_TILES_SIZE);
    SMS_restoreROMBank();

    slot_loaded_card[0] = 0xFE;
    slot_loaded_card[1] = 0xFE;
    slot_loaded_card[2] = 0xFE;
    slot_loaded_card[3] = 0xFE;
    ui_load_card_back();
}

void ui_init(void) {
    SMS_displayOff();
    SMS_initSprites();
    SMS_useFirstHalfTilesforSprites(1);
    SMS_setBackdropColor(2);

    SMS_loadBGPalette(bg_palette);
    SMS_loadSpritePalette(spr_palette);
    ui_reload_deck_tiles();

    ui_clear_felt();
    SMS_copySpritestoSAT();
    SMS_displayOn();
}

void ui_clear_area_felt(unsigned char x, unsigned char y, unsigned char w, unsigned char h) {
    unsigned char r, c;
    for (r = 0; r < h; r++) {
        SMS_setNextTileatXY(x, (unsigned char)(y + r));
        for (c = 0; c < w; c++) {
            SMS_setTile(TILE_FELT);
        }
    }
}

void ui_clear_felt(void) {
    ui_clear_area_felt(0, 0, 32, 24);
}

void ui_clear_bar(unsigned char y) {
    unsigned char c;
    SMS_setNextTileatXY(0, y);
    for (c = 0; c < 32; c++) {
        SMS_setTile(TILE_BAR_BG);
    }
}

/* Clear only the center table felt between West's & East's card-back fans */
void ui_clear_table_center(void) {
    ui_clear_area_felt(3, 1, 26, 13);
}

void ui_print(unsigned char x, unsigned char y, const char *s) {
    unsigned char ch;
    SMS_setNextTileatXY(x, y);
    while ((ch = (unsigned char)*s++) != 0) {
        if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 32);
        if (ch < 32 || ch > 95) ch = ' ';
        SMS_setTile((unsigned int)font_ascii_map[ch - 32]);
    }
}

void ui_print_u8(unsigned char x, unsigned char y, unsigned char v, unsigned char pad_width) {
    char buf[5];
    unsigned char pos = 0;
    unsigned char d100 = 0, d10 = 0;

    while (v >= 100) { v = (unsigned char)(v - 100); d100++; }
    while (v >= 10)  { v = (unsigned char)(v - 10);  d10++;  }

    if (pad_width >= 3 || d100 > 0) buf[pos++] = (char)('0' + d100);
    if (pad_width >= 2 || d100 > 0 || d10 > 0) buf[pos++] = (char)('0' + d10);
    buf[pos++] = (char)('0' + v);
    buf[pos] = 0;
    ui_print(x, y, buf);
}

void ui_print_s16(unsigned char x, unsigned char y, int v, unsigned char show_plus) {
    char buf[8];
    unsigned char pos = 0;
    unsigned int av;
    unsigned char started = 0;
    unsigned int div;

    if (v < 0) {
        buf[pos++] = '-';
        av = (unsigned int)(-v);
    } else {
        if (show_plus && v > 0) buf[pos++] = '+';
        av = (unsigned int)v;
    }

    for (div = 1000; div >= 10; div /= 10) {
        unsigned char d = 0;
        while (av >= div) { av -= div; d++; }
        if (d > 0 || started) {
            buf[pos++] = (char)('0' + d);
            started = 1;
        }
    }
    buf[pos++] = (char)('0' + av);
    buf[pos] = 0;
    ui_print(x, y, buf);
}

void ui_print_suit_icon(unsigned char x, unsigned char y, unsigned char suit) {
    if (suit < 4) {
        SMS_setTileatXY(x, y, (unsigned int)(TILE_HUD_SUIT_BASE + suit));
    } else {
        SMS_setTileatXY(x, y, (unsigned int)font_ascii_map['-' - 32]);
    }
}

void ui_draw_full_card(unsigned char card, unsigned char slot, unsigned char tx, unsigned char ty) {
    unsigned int base = slot_base_tile(slot);
    unsigned char r, c;

    if (card >= 32) {
        ui_draw_card_back(tx, ty);
        return;
    }
    if (slot_loaded_card[slot] != card) {
        upload_card_to_slot(card, slot);
    }

    for (r = 0; r < CARD_TILE_H; r++) {
        SMS_setNextTileatXY(tx, (unsigned char)(ty + r));
        for (c = 0; c < CARD_TILE_W; c++) {
            SMS_setTile((unsigned int)(base + r * CARD_TILE_W + c));
        }
    }
}

void ui_draw_card_back(unsigned char tx, unsigned char ty) {
    unsigned char r, c;
    if (slot_loaded_card[CARD_SLOT_BACK] != CARD_ID_BACK) {
        ui_load_card_back();
    }
    for (r = 0; r < CARD_TILE_H; r++) {
        SMS_setNextTileatXY(tx, (unsigned char)(ty + r));
        for (c = 0; c < CARD_TILE_W; c++) {
            SMS_setTile((unsigned int)(VRAM_SLOT_BACK + r * CARD_TILE_W + c));
        }
    }
}

static void draw_slot_box(unsigned char tx, unsigned char ty,
                          unsigned char active, const char *label) {
    unsigned int corner = active ? TILE_SLOT_ACT_TL : TILE_SLOT_TL;
    ui_clear_area_felt(tx, ty, CARD_TILE_W, CARD_TILE_H);
    SMS_setTileatXY(tx, ty, corner);
    SMS_setTileatXY((unsigned char)(tx + CARD_TILE_W - 1), ty, corner | TILE_FLIPPED_X);
    SMS_setTileatXY(tx, (unsigned char)(ty + CARD_TILE_H - 1), corner | TILE_FLIPPED_Y);
    SMS_setTileatXY((unsigned char)(tx + CARD_TILE_W - 1), (unsigned char)(ty + CARD_TILE_H - 1),
                    corner | TILE_FLIPPED_X | TILE_FLIPPED_Y);
    if (active && label) {
        unsigned char len = 0;
        const char *p = label;
        while (*p++) len++;
        ui_print((unsigned char)(tx + ((CARD_TILE_W - len) >> 1)),
                 (unsigned char)(ty + 4), label);
    }
}

void ui_draw_empty_slot(unsigned char tx, unsigned char ty) {
    draw_slot_box(tx, ty, 0, 0);
}

void ui_draw_dialog_box(unsigned char x, unsigned char y, unsigned char w, unsigned char h) {
    unsigned char r, c;
    /* Top border */
    SMS_setTileatXY(x, y, TILE_DLG_TL);
    SMS_setNextTileatXY((unsigned char)(x + 1), y);
    for (c = 1; c + 1 < w; c++) SMS_setTile(TILE_DLG_T);
    SMS_setTileatXY((unsigned char)(x + w - 1), y, TILE_DLG_TR);

    /* Middle rows */
    for (r = 1; r + 1 < h; r++) {
        SMS_setTileatXY(x, (unsigned char)(y + r), TILE_DLG_L);
        SMS_setNextTileatXY((unsigned char)(x + 1), (unsigned char)(y + r));
        for (c = 1; c + 1 < w; c++) SMS_setTile(TILE_BAR_BG);
        SMS_setTileatXY((unsigned char)(x + w - 1), (unsigned char)(y + r), TILE_DLG_R);
    }

    /* Bottom border */
    SMS_setTileatXY(x, (unsigned char)(y + h - 1), TILE_DLG_BL);
    SMS_setNextTileatXY((unsigned char)(x + 1), (unsigned char)(y + h - 1));
    for (c = 1; c + 1 < w; c++) SMS_setTile(TILE_DLG_B);
    SMS_setTileatXY((unsigned char)(x + w - 1), (unsigned char)(y + h - 1), TILE_DLG_BR);
}

void ui_draw_pill(unsigned char x, unsigned char y, const char *text) {
    unsigned char len = 0;
    const char *p = text;
    while (*p++) len++;
    if (x > 0) SMS_setTileatXY((unsigned char)(x - 1), y, TILE_BAR_BG);
    ui_print(x, y, text);
    if ((unsigned char)(x + len) < 32) SMS_setTileatXY((unsigned char)(x + len), y, TILE_BAR_BG);
}

void ui_draw_title_screen(void) {
    ui_clear_felt();
    ui_draw_dialog_box(5, 1, 22, 3);
    ui_print(7, 2, "SKAT  (SMS ED.)");

    /* Showcase 3 HUGE 56x80 free Skatblatt cards prominently! */
    ui_draw_full_card(CARD_MAKE(SUIT_KREUZ, RANK_B), CARD_SLOT_WEST,  3, 6);
    ui_draw_full_card(CARD_MAKE(SUIT_HERZ,  RANK_K), CARD_SLOT_SOUTH, 12, 5);
    ui_draw_full_card(CARD_MAKE(SUIT_PIK,   RANK_D), CARD_SLOT_EAST,  21, 6);

    ui_draw_dialog_box(5, 18, 22, 4);
    ui_print(7, 19, "BUTTON 1: STARTEN");
    ui_print(6, 20, "FARBE GRAND NULL H");
}

void ui_draw_table_init(void) {
    ui_clear_felt();
    ui_draw_hud_top();
    ui_draw_opponent_fans();
}

static char role_char(unsigned char p) {
    if (p == g.vorhand) return 'V';
    if (p == g.mittelhand) return 'M';
    return 'H';
}

/* Single ultra-slim 8px top HUD bar: Spielart, Stich, eigene Hand (V/M/H), SOLO, Augen! */
void ui_draw_hud_top(void) {
    char rbuf[2];
    rbuf[0] = role_char(PLAYER_SOUTH);
    rbuf[1] = 0;

    ui_clear_bar(0);
    if (g.game_type != GAME_NONE) {
        if (g.game_type < 4) {
            ui_print_suit_icon(0, 0, g.game_type);
        } else if (g.game_type == GAME_GRAND) {
            ui_print(0, 0, "G");
        } else if (g.game_type == GAME_NULL) {
            ui_print(0, 0, "N");
        } else {
            ui_print(0, 0, "R");
        }
        if (g.trick_num >= 9) {
            ui_print(1, 0, "10/10");
        } else {
            ui_print_u8(2, 0, (unsigned char)(g.trick_num + 1), 1);
            ui_print(3, 0, "/10");
        }
        ui_print(7, 0, rbuf);
    } else {
        ui_print(1, 0, "R");
        ui_print_u8(2, 0, g.round_num, 1);
        ui_print(5, 0, "DU:");
        ui_print(8, 0, rbuf);
        if (g.bid_value > 0) {
            ui_print(11, 0, "R:");
            ui_print_s16(13, 0, (int)g.bid_value, 0);
        }
    }

    if (g.game_type == GAME_RAMSCH) {
        ui_print(9, 0, "RAMSCH");
        ui_print(17, 0, "DU:");
        ui_print_u8(20, 0, g.player_points[PLAYER_SOUTH], 3);
        ui_print(24, 0, "L:");
        ui_print_u8(26, 0, g.player_points[PLAYER_WEST], 2);
        ui_print(29, 0, "R:");
        ui_print_u8(31, 0, (unsigned char)(g.player_points[PLAYER_EAST] / 10), 1);
    } else if (g.solo_player != 0xFF) {
        ui_print(9, 0, "SOLO:");
        ui_print(14, 0, PLAYER_NAMES[g.solo_player]);
        if (g.game_type == GAME_NULL) {
            if (g.ouvert_game) {
                ui_print(21, 0, g.hand_game ? "NULL OUV H" : "NULL OUV");
            } else {
                ui_print(21, 0, g.hand_game ? "NULL HAND" : "NULLSPIEL");
            }
        } else if (g.ouvert_game) {
            ui_print(21, 0, "OUVERT");
        } else {
            ui_print(21, 0, "S:");
            ui_print_u8(23, 0, g.solo_points, 3);
            ui_print(27, 0, "G:");
            ui_print_u8(29, 0, g.opp_points, 3);
        }
    } else {
        ui_print(18, 0, "PKT:");
        ui_print_s16(22, 0, g.total_score[PLAYER_SOUTH], 1);
    }
}

/* Draw Links' (left) and Rechts' (right) visible card stacks (rows 1..11)
 * with V/M/H + Solo crown cleanly BELOW the stack on row 12.
 * When this opponent plays OUVERT, all remaining cards are displayed OPEN face-up! */
static void draw_one_opponent_fan_ex(unsigned char player, unsigned char col_x,
                                     unsigned char is_solo, char role,
                                     unsigned char is_right, unsigned char max_cards) {
    unsigned char count = g.hand_count[player];
    unsigned char show_open = (is_solo && g.ouvert_game && g.game_type != GAME_NONE) ? 1 : 0;
    unsigned char k;
    char rbuf[2];
    rbuf[0] = role;
    rbuf[1] = 0;

    ui_clear_area_felt(col_x, 1, 3, 13);

    if (count > max_cards) count = max_cards;
    if (count > 10) count = 10;

    if (count > 0) {
        if (show_open) {
            for (k = 0; k < count; k++) {
                unsigned char c = g.hand[player][k];
                unsigned char s = CARD_SUIT(c);
                unsigned char r = CARD_RANK(c);
                unsigned char row = (unsigned char)(1 + k);
                SMS_setTileatXY(col_x,                      row, (unsigned int)(TILE_HAND_RANK_BASE + s * 8 + r));
                SMS_setTileatXY((unsigned char)(col_x + 1), row, (unsigned int)(TILE_OPEN_SUIT_BASE + s));
                SMS_setTileatXY((unsigned char)(col_x + 2), row, TILE_HC_TOPR);
            }
            {
                unsigned char brow = (unsigned char)(1 + count);
                SMS_setTileatXY(col_x,                      brow, TILE_HC_BOTL);
                SMS_setTileatXY((unsigned char)(col_x + 1), brow, TILE_HC_BOTM);
                SMS_setTileatXY((unsigned char)(col_x + 2), brow, TILE_HC_BOTR);
            }
        } else {
            for (k = 0; k < count; k++) {
                unsigned char row = (unsigned char)(1 + k);
                SMS_setTileatXY(col_x,                      row, TILE_OPP_TOP_L);
                SMS_setTileatXY((unsigned char)(col_x + 1), row, TILE_OPP_TOP_M);
                SMS_setTileatXY((unsigned char)(col_x + 2), row, TILE_OPP_TOP_R);
            }
            {
                unsigned char brow = (unsigned char)(1 + count);
                SMS_setTileatXY(col_x,                      brow, TILE_OPP_BOT_L);
                SMS_setTileatXY((unsigned char)(col_x + 1), brow, TILE_OPP_BOT_M);
                SMS_setTileatXY((unsigned char)(col_x + 2), brow, TILE_OPP_BOT_R);
            }
        }
    }

    /* Row 12: V/M/H position badge + Gold Solo crown cleanly BELOW the card stack! */
    ui_print((unsigned char)(col_x + (is_right ? 2 : 0)), 12, rbuf);
    if (is_solo) {
        SMS_setTileatXY((unsigned char)(col_x + (is_right ? 0 : 2)), 12, TILE_SOLO_CROWN);
    }
}

void ui_draw_opponent_fans(void) {
    draw_one_opponent_fan_ex(PLAYER_WEST, 0,  (g.solo_player == PLAYER_WEST),
                             role_char(PLAYER_WEST), 0, 10);
    draw_one_opponent_fan_ex(PLAYER_EAST, 29, (g.solo_player == PLAYER_EAST),
                             role_char(PLAYER_EAST), 1, 10);
}

/* Clipped draw of an already-loaded VRAM card slot inside the center felt box (x=3..28, y=1..13) */
static void draw_slot_clipped(unsigned char slot, int tx, int ty) {
    unsigned int base = slot_base_tile(slot);
    unsigned char r, c;
    for (r = 0; r < CARD_TILE_H; r++) {
        int dy = ty + (int)r;
        if (dy < 1 || dy > 13) continue;
        for (c = 0; c < CARD_TILE_W; c++) {
            int dx = tx + (int)c;
            if (dx < 3 || dx > 28) continue;
            SMS_setTileatXY((unsigned char)dx, (unsigned char)dy,
                            (unsigned int)(base + r * CARD_TILE_W + c));
        }
    }
}

/* Smoothly slide the 3 trick cards (already in VRAM slots 0..2!) toward the trick winner!
 * step = 1..6 (0 = stationary, 6 = off into winner's area). Zero VRAM tile uploads! */
void ui_draw_trick_slide_frame(unsigned char winner, unsigned char step) {
    int wx = 4,  wy = 2;
    int sx = 12, sy = 3;
    int ex = 21, ey = 2;
    int s = (int)step;

    if (winner == PLAYER_WEST) {
        wx -= s * 4;
        sx -= s * 4;
        ex -= s * 4;
    } else if (winner == PLAYER_EAST) {
        wx += s * 4;
        sx += s * 4;
        ex += s * 4;
    } else {
        /* Slide down toward player's hand while gently converging horizontally */
        wx += s;
        ex -= s;
        wy += s * 2;
        sy += s * 2;
        ey += s * 2;
    }

    SMS_waitForVBlank();
    ui_clear_table_center();
    draw_slot_clipped(CARD_SLOT_WEST,  wx, wy);
    draw_slot_clipped(CARD_SLOT_SOUTH, sx, sy);
    draw_slot_clipped(CARD_SLOT_EAST,  ex, ey);
}

void ui_draw_trick_table(unsigned char active_player) {
    /* 3 HUGE 56x80 Skatblatt cards centered between Links & Rechts fans!
     * Empty slot of the player currently to act glows in bright gold with name! */
    if (g.trick_cards[PLAYER_WEST] != CARD_NONE) {
        ui_draw_full_card(g.trick_cards[PLAYER_WEST], CARD_SLOT_WEST, 4, 2);
    } else {
        draw_slot_box(4, 2, (active_player == PLAYER_WEST), "LINKS");
    }

    if (g.trick_cards[PLAYER_SOUTH] != CARD_NONE) {
        ui_draw_full_card(g.trick_cards[PLAYER_SOUTH], CARD_SLOT_SOUTH, 12, 3);
    } else {
        draw_slot_box(12, 3, (active_player == PLAYER_SOUTH), "DU");
    }

    if (g.trick_cards[PLAYER_EAST] != CARD_NONE) {
        ui_draw_full_card(g.trick_cards[PLAYER_EAST], CARD_SLOT_EAST, 21, 2);
    } else {
        draw_slot_box(21, 2, (active_player == PLAYER_EAST), "RECHTS");
    }
}

static unsigned char hand_step_x(unsigned char n) {
    return (n <= 10) ? 3 : 2;
}

static unsigned char hand_start_x(unsigned char n) {
    unsigned char step = hand_step_x(n);
    unsigned char total_w;
    if (n == 0) return 15;
    total_w = (unsigned char)(n * step + 1);
    if (total_w >= 32) return 0;
    return (unsigned char)((32 - total_w) >> 1);
}

void ui_set_druecken_palette(unsigned char enable) {
    SMS_waitForVBlank();
    SMS_loadBGPalette(enable ? bg_palette_druecken : bg_palette);
    SMS_loadSpritePalette(enable ? spr_palette_new_skat : spr_palette);
}

static unsigned char card_row_y(unsigned char i, unsigned char sel_idx,
                                unsigned char mark1, unsigned char mark2,
                                unsigned char druecken_mode) {
    if (druecken_mode) {
        /* During Druecken: ALL cards start DOWN (row 16); ONLY selected discard cards
         * (max 2!) rise UP to row 14! New Skat cards stay down with WHITE background. */
        if (i == mark1 || i == mark2) return 14;
        return 16;
    }
    if (i == sel_idx) return 14; /* Active hovered card during trick play */
    return 16;
}

/* BIG full-width player hand cards (rows 16..23; selected/discarded cards rise to 14..23!) */
void ui_draw_player_hand(unsigned char sel_idx, unsigned char check_legal,
                         unsigned char mark1, unsigned char mark2,
                         unsigned char new1, unsigned char new2) {
    unsigned char n = g.hand_count[PLAYER_SOUTH];
    unsigned char step = hand_step_x(n);
    unsigned char sx = hand_start_x(n);
    unsigned char druecken_mode = (n > 10) ? 1 : 0;
    unsigned char i;

    ui_clear_area_felt(0, 14, 32, 10);

    for (i = 0; i < n; i++) {
        unsigned char c = g.hand[PLAYER_SOUTH][i];
        unsigned char suit = CARD_SUIT(c);
        unsigned char rank = CARD_RANK(c);
        unsigned char is_new = (i == new1 || i == new2);
        unsigned char legal = (!check_legal || skat_is_legal_play(PLAYER_SOUTH, c));
        /* During Druecken: TILE_USE_SPRITE_PALETTE gives the 2 newly taken Skat cards
         * a crisp PURE WHITE background! During trick play: dims illegal cards! */
        unsigned int attr = druecken_mode
                            ? (is_new ? TILE_USE_SPRITE_PALETTE : 0)
                            : (legal ? 0 : TILE_USE_SPRITE_PALETTE);

        unsigned char cx = (unsigned char)(sx + i * step);
        unsigned char cy = card_row_y(i, sel_idx, mark1, mark2, druecken_mode);
        unsigned char next_cy = 16;
        unsigned int rank_tile = (unsigned int)(TILE_HAND_RANK_BASE + suit * 8 + rank);
        unsigned int art_base = (unsigned int)(TILE_BIG_PIP_BASE + suit * 4);
        unsigned char r;

        if (i + 1 < n) {
            next_cy = card_row_y((unsigned char)(i + 1), sel_idx, mark1, mark2, druecken_mode);
        }

        /* Row 0 of card: Rank + clean top border + right corner if raised above neighbor */
        SMS_setTileatXY(cx, cy, rank_tile | attr);
        if (step == 3) {
            SMS_setTileatXY((unsigned char)(cx + 1), cy, TILE_HC_TOPM | attr);
            SMS_setTileatXY((unsigned char)(cx + 2), cy,
                            ((cy < next_cy && i + 1 < n) ? TILE_HC_TOPR : TILE_HC_TOPM) | attr);
        } else {
            SMS_setTileatXY((unsigned char)(cx + 1), cy,
                            ((cy < next_cy && i + 1 < n) ? TILE_HC_TOPR : TILE_HC_TOPM) | attr);
        }

        /* Rows 1..2 of card: ONE clean BIG 16x16 suit pip right below Rank (no clipping!) */
        SMS_setTileatXY(cx,                      (unsigned char)(cy + 1), (art_base + 0) | attr);
        SMS_setTileatXY((unsigned char)(cx + 1), (unsigned char)(cy + 1),
                        (((unsigned char)(cy + 1) < next_cy && i + 1 < n && step == 2)
                         ? (unsigned int)(TILE_BIG_PIP_TR_BASE + suit)
                         : (art_base + 1)) | attr);
        SMS_setTileatXY(cx,                      (unsigned char)(cy + 2), (art_base + 2) | attr);
        SMS_setTileatXY((unsigned char)(cx + 1), (unsigned char)(cy + 2), (art_base + 3) | attr);
        if (step == 3) {
            SMS_setTileatXY((unsigned char)(cx + 2), (unsigned char)(cy + 1),
                            (((unsigned char)(cy + 1) < next_cy && i + 1 < n) ? TILE_HC_MIDR : TILE_HC_MIDM) | attr);
            SMS_setTileatXY((unsigned char)(cx + 2), (unsigned char)(cy + 2), TILE_HC_MIDM | attr);
        }

        /* Lower card body extending cleanly to bottom row 23 */
        for (r = (unsigned char)(cy + 3); r < 23; r++) {
            SMS_setTileatXY(cx, r, TILE_HC_MIDL | attr);
            SMS_setTileatXY((unsigned char)(cx + 1), r, TILE_HC_MIDM | attr);
            if (step == 3) SMS_setTileatXY((unsigned char)(cx + 2), r, TILE_HC_MIDM | attr);
        }
        SMS_setTileatXY(cx, 23, TILE_HC_BOTL | attr);
        SMS_setTileatXY((unsigned char)(cx + 1), 23, TILE_HC_BOTM | attr);
        if (step == 3) SMS_setTileatXY((unsigned char)(cx + 2), 23, TILE_HC_BOTM | attr);

        /* Rightmost card finishes with full crisp right border */
        if (i == n - 1) {
            unsigned char rx = (unsigned char)(cx + step);
            SMS_setTileatXY(rx, cy, TILE_HC_TOPR | attr);
            for (r = (unsigned char)(cy + 1); r < 23; r++) {
                SMS_setTileatXY(rx, r, TILE_HC_MIDR | attr);
            }
            SMS_setTileatXY(rx, 23, TILE_HC_BOTR | attr);
        }
    }
}

/* Dealing Animation Step: draws opponents growing to shown_count and reveals player cards 0..shown_count-1.
 * When flip_back == 1, the newest card (shown_count - 1) shows its card-back briefly before flipping open! */
void ui_draw_deal_step(unsigned char shown_count, unsigned char flip_back) {
    unsigned char n = g.hand_count[PLAYER_SOUTH];
    unsigned char sx = 0; /* 10 cards * 3 + 1 = 31 -> centered at x = 0 */
    unsigned char i;

    if (shown_count > n) shown_count = n;

    draw_one_opponent_fan_ex(PLAYER_WEST, 0,  0, role_char(PLAYER_WEST), 0, shown_count);
    draw_one_opponent_fan_ex(PLAYER_EAST, 29, 0, role_char(PLAYER_EAST), 1, shown_count);

    ui_clear_area_felt(0, 14, 32, 10);
    if (shown_count == 0) return;

    for (i = 0; i < shown_count; i++) {
        unsigned char cx = (unsigned char)(sx + i * 3);
        unsigned char r;

        if (flip_back && i == (unsigned char)(shown_count - 1)) {
            /* Brief face-down card back right before flipping face-up! */
            SMS_setTileatXY(cx,                      16, TILE_OPP_TOP_L);
            SMS_setTileatXY((unsigned char)(cx + 1), 16, TILE_OPP_TOP_M);
            SMS_setTileatXY((unsigned char)(cx + 2), 16, TILE_OPP_TOP_M);
            SMS_setTileatXY((unsigned char)(cx + 3), 16, TILE_OPP_TOP_R);
            for (r = 17; r < 23; r++) {
                SMS_setTileatXY(cx,                      r, TILE_OPP_TOP_L);
                SMS_setTileatXY((unsigned char)(cx + 1), r, TILE_OPP_TOP_M);
                SMS_setTileatXY((unsigned char)(cx + 2), r, TILE_OPP_TOP_M);
                SMS_setTileatXY((unsigned char)(cx + 3), r, TILE_OPP_TOP_R);
            }
            SMS_setTileatXY(cx,                      23, TILE_OPP_BOT_L);
            SMS_setTileatXY((unsigned char)(cx + 1), 23, TILE_OPP_BOT_M);
            SMS_setTileatXY((unsigned char)(cx + 2), 23, TILE_OPP_BOT_M);
            SMS_setTileatXY((unsigned char)(cx + 3), 23, TILE_OPP_BOT_R);
        } else {
            unsigned char c = g.hand[PLAYER_SOUTH][i];
            unsigned char suit = CARD_SUIT(c);
            unsigned char rank = CARD_RANK(c);
            unsigned int rank_tile = (unsigned int)(TILE_HAND_RANK_BASE + suit * 8 + rank);
            unsigned int art_base = (unsigned int)(TILE_BIG_PIP_BASE + suit * 4);

            SMS_setTileatXY(cx,                      16, rank_tile);
            SMS_setTileatXY((unsigned char)(cx + 1), 16, TILE_HC_TOPM);
            SMS_setTileatXY((unsigned char)(cx + 2), 16, TILE_HC_TOPM);
            SMS_setTileatXY(cx,                      17, (art_base + 0));
            SMS_setTileatXY((unsigned char)(cx + 1), 17, (art_base + 1));
            SMS_setTileatXY((unsigned char)(cx + 2), 17, TILE_HC_MIDM);
            SMS_setTileatXY(cx,                      18, (art_base + 2));
            SMS_setTileatXY((unsigned char)(cx + 1), 18, (art_base + 3));
            SMS_setTileatXY((unsigned char)(cx + 2), 18, TILE_HC_MIDM);
            for (r = 19; r < 23; r++) {
                SMS_setTileatXY(cx,                      r, TILE_HC_MIDL);
                SMS_setTileatXY((unsigned char)(cx + 1), r, TILE_HC_MIDM);
                SMS_setTileatXY((unsigned char)(cx + 2), r, TILE_HC_MIDM);
            }
            SMS_setTileatXY(cx,                      23, TILE_HC_BOTL);
            SMS_setTileatXY((unsigned char)(cx + 1), 23, TILE_HC_BOTM);
            SMS_setTileatXY((unsigned char)(cx + 2), 23, TILE_HC_BOTM);

            if (i == (unsigned char)(shown_count - 1)) {
                unsigned char rx = (unsigned char)(cx + 3);
                SMS_setTileatXY(rx, 16, TILE_HC_TOPR);
                for (r = 17; r < 23; r++) {
                    SMS_setTileatXY(rx, r, TILE_HC_MIDR);
                }
                SMS_setTileatXY(rx, 23, TILE_HC_BOTR);
            }
        }
    }
}

void ui_set_hand_cursor(unsigned char hand_count, unsigned char sel_idx, unsigned char frame) {
    unsigned char sx, step, px, py;
    (void)frame;
    SMS_initSprites();
    if (hand_count == 0 || sel_idx >= hand_count) return;
    step = hand_step_x(hand_count);
    sx = hand_start_x(hand_count);
    px = (unsigned char)((sx + sel_idx * step) * 8 + (step == 3 ? 8 : 4));
    py = 13 * 8;
    SMS_addSprite(px, py, SPR_CURSOR_DOWN);
}

void ui_set_menu_cursor(unsigned char tx, unsigned char ty, unsigned char frame) {
    unsigned char px = (unsigned char)(tx * 8);
    unsigned char py = (unsigned char)(ty * 8);
    (void)frame;
    SMS_initSprites();
    SMS_addSprite(px, py, SPR_CURSOR_RIGHT);
}

void ui_set_turn_arrow(unsigned char player, unsigned char frame) {
    (void)frame;
    SMS_initSprites();
    if (player == PLAYER_WEST) {
        SMS_addSprite(3 * 8, 6 * 8, SPR_CURSOR_RIGHT);
    } else if (player == PLAYER_EAST) {
        SMS_addSprite(28 * 8, 6 * 8, SPR_CURSOR_LEFT);
    } else if (player == PLAYER_SOUTH) {
        SMS_addSprite(15 * 8, 1 * 8 + 4, SPR_CURSOR_DOWN);
    }
}

void ui_hide_cursor(void) {
    SMS_initSprites();
}

/* Rule Selection Overlay (Mode: Turnier/Kneipe, List: Endlos/12/18/36, Deck: Turnier/Deutsch) */
void ui_draw_rules_dialog(void) {
    ui_clear_felt();
    ui_draw_dialog_box(3, 2, 26, 19);
    ui_print(9, 4, "REGEL-AUSWAHL");

    ui_print(7, 7,  "MODUS: ");
    ui_print(14, 7, g.rule_kneipe ? "KNEIPE " : "TURNIER");

    ui_print(7, 9,  "LISTE: ");
    if (g.list_length == 0) {
        ui_print(14, 9, "ENDLOS");
    } else {
        ui_print_u8(14, 9, g.list_length, 2);
        ui_print(17, 9, "SPIELE");
    }

    ui_print(7, 11, "BLATT: ");
    ui_print(14, 11, g.deck_german ? "DEUTSCH" : "TURNIER");
    ui_print_suit_icon(22, 11, 3);
    ui_print_suit_icon(23, 11, 2);
    ui_print_suit_icon(24, 11, 1);
    ui_print_suit_icon(25, 11, 0);

    ui_print(7, 14, "SPIEL STARTEN");

    ui_print(5, 17, g.rule_kneipe ? "RAMSCH + KONTRA/RE" : "OFFIZIELL (ISKO)");
    ui_print(5, 18, "HOCH/RUNTER  1:OK");
}

/* Floating Reizen Overlay Dialog (centered over green felt, vanishes when done!)
 * mode: 0 = info only, 1 = halten (1:JA 2:WEG), 2 = sagen (1:REIZEN 2:WEG) */
void ui_draw_reizen_dialog(unsigned int bid_val, const char *status_line, unsigned char mode) {
    char rbuf[2];
    rbuf[0] = role_char(PLAYER_SOUTH);
    rbuf[1] = 0;

    ui_draw_dialog_box(5, 3, 22, 8);
    ui_print(7, 4, "REIZEN(");
    ui_print(14, 4, rbuf);
    ui_print(15, 4, ")");
    if (bid_val > 0) {
        ui_print(17, 4, ":");
        ui_print_s16(19, 4, (int)bid_val, 0);
    }

    if (status_line) {
        ui_print(7, 6, status_line);
    }

    if (mode == 2) {
        ui_print(7, 8, "1:REIZEN  2:WEG");
    } else if (mode == 1) {
        ui_print(7, 8, "1:JA      2:WEG");
    }
}

/* Floating Game Selection Overlay Dialog (Karo..Null + 2:Schneider/Schwarz/Ouvert) */
void ui_draw_trump_dialog(unsigned char sel_game, unsigned char announce) {
    unsigned char s;
    unsigned char can_ann = (sel_game == GAME_NULL || g.hand_game) ? 1 : 0;

    ui_clear_table_center();
    ui_draw_dialog_box(5, 1, 22, 12);
    if (g.hand_game) {
        ui_print(7, 2, "HAND (");
        ui_print_s16(13, 2, (int)g.bid_value, 0);
        ui_print(g.bid_value >= 100u ? 16 : 15, 2, ")");
    } else {
        ui_print(7, 2, "SPIEL (");
        ui_print_s16(14, 2, (int)g.bid_value, 0);
        ui_print(g.bid_value >= 100u ? 17 : 16, 2, ")");
    }

    for (s = 0; s < 6; s++) {
        unsigned char row = (unsigned char)(4 + s);
        if (s < 4) ui_print_suit_icon(10, row, s);
        ui_print(12, row, skat_game_name(s));
    }

    if (can_ann) {
        if (announce == ANN_OUVERT)         ui_print(7, 11, "1:OK  2:*OUVERT*");
        else if (announce == ANN_SCHWARZ)   ui_print(7, 11, "1:OK  2:SCHWARZ ");
        else if (announce == ANN_SCHNEIDER) ui_print(7, 11, "1:OK  2:SCHNEID.");
        else                                ui_print(7, 11, sel_game == GAME_NULL ? "1:OK  2:OUVERT  " : "1:OK  2:ANSAGE  ");
    } else {
        ui_print(10, 11, "1:ANSAGEN");
    }
}

/* Real SMS Pause Menu Overlay (Pause Button or UP during trick play) */
void ui_draw_pause_menu(unsigned char music_on, unsigned char can_last_trick,
                        unsigned char can_concede, unsigned char can_restart) {
    ui_draw_dialog_box(4, 2, 24, 11);
    ui_print(13, 3, "PAUSE");
    ui_print(8, 5, "WEITER");
    ui_print(8, 6, music_on      ? "MUSIK: AN " : "MUSIK: AUS");
    ui_print(8, 7, g.deck_german ? "BLATT: DEUTSCH" : "BLATT: TURNIER");
    ui_print(8, 8, can_last_trick ? "LETZTER STICH" : "(KEIN STICH)");
    ui_print(8, 9, can_concede    ? "AUFGEBEN"      : "(NICHT SOLO)");
    ui_print(8, 10, can_restart   ? "RUNDE NEU"     : "(KEINE RUNDE)");
}

void ui_draw_last_trick(void) {
    ui_clear_table_center();
    ui_draw_full_card(g.last_trick_cards[PLAYER_WEST],  CARD_SLOT_WEST,  4, 2);
    ui_draw_full_card(g.last_trick_cards[PLAYER_SOUTH], CARD_SLOT_SOUTH, 12, 3);
    ui_draw_full_card(g.last_trick_cards[PLAYER_EAST],  CARD_SLOT_EAST,  21, 2);
    ui_draw_pill(8, 13, "LETZTER STICH");
}

/* Clean Round Summary Overlay Screen (Farbspiele, Grand, Null, Hand, Ouvert, Ramsch) */
void ui_draw_round_summary(void) {
    ui_clear_felt();
    ui_draw_dialog_box(2, 1, 28, 22);

    ui_print(7, 2, "RUNDE ");
    ui_print_u8(13, 2, g.round_num, 2);
    if (g.list_length > 0) {
        ui_print(15, 2, "/");
        ui_print_u8(16, 2, g.list_length, 2);
        ui_print(19, 2, "ERGEBNIS");
    } else {
        ui_print(16, 2, "ABRECHNUNG");
    }

    if (g.game_type == GAME_RAMSCH) {
        ui_print(4, 4, "SPIEL: RAMSCH");
        if (g.ramsch_durchmarsch)    ui_print(4, 6, "DURCHMARSCH! (+120)");
        else if (g.ramsch_jungfrau)  ui_print(4, 6, "JUNGFRAU (X2)!");
        else                         ui_print(4, 6, "AUGEN DIESE RUNDE:");

        ui_print(4, 8,  "DU:     "); ui_print_u8(12, 8,  g.player_points[0], 3); ui_print_s16(18, 8,  g.player_delta[0], 1);
        ui_print(4, 9,  "LINKS:  "); ui_print_u8(12, 9,  g.player_points[1], 3); ui_print_s16(18, 9,  g.player_delta[1], 1);
        ui_print(4, 10, "RECHTS: "); ui_print_u8(12, 10, g.player_points[2], 3); ui_print_s16(18, 10, g.player_delta[2], 1);
    } else {
        ui_print(4, 4, "SOLO: ");
        ui_print(10, 4, PLAYER_NAMES[g.solo_player]);
        if (g.game_type < 4) {
            ui_print_suit_icon(17, 4, g.game_type);
            ui_print(19, 4, skat_game_name(g.game_type));
        } else {
            ui_print(17, 4, skat_game_name(g.game_type));
        }
        if (g.ouvert_game) ui_print(24, 4, g.hand_game ? "OH" : "OU");
        else if (g.hand_game) ui_print(25, 4, "H");

        if (g.game_type == GAME_NULL) {
            ui_print(4, 6, g.conceded ? "AUFGEGEBEN!" :
                           (g.solo_tricks == 0 ? "KEIN STICH GEMACHT!" : "STICH GEMACHT!"));
            if (g.ouvert_game) {
                ui_print(4, 8, g.hand_game ? "NULL OUVERT HAND (59)" : "NULL OUVERT (46)");
            } else {
                ui_print(4, 8, g.hand_game ? "NULL HAND (35)" : "NULL (23)");
            }
        } else {
            ui_print(4, 6, "AUGEN: SOLO ");
            ui_print_u8(16, 6, g.solo_points, 3);
            ui_print(20, 6, "GEG ");
            ui_print_u8(24, 6, g.opp_points, 3);

            ui_print(4, 8, "SPITZ: ");
            ui_print(11, 8, g.spitzen_mit ? "MIT " : "OHNE ");
            ui_print_u8(16, 8, g.spitzen_count, 1);
            ui_print(19, 8, "X");
            ui_print_u8(20, 8, g.mult_total, 2);
            if (g.announce_level == ANN_OUVERT)         ui_print(23, 8, "OUV");
            else if (g.announce_level == ANN_SCHWARZ)   ui_print(23, 8, "SW!");
            else if (g.announce_level == ANN_SCHNEIDER) ui_print(23, 8, "SN!");
            else if (g.hand_game)                       ui_print(23, 8, "HAND");
        }

        ui_print(4, 9, "REIZ:  ");
        ui_print_s16(11, 9, (int)g.bid_value, 0);
        if (g.conceded)            ui_print(15, 9, "AUFGEGEBEN!");
        else if (g.ueberreizt)     ui_print(15, 9, "UEBERREIZT!");
        else if (g.contra_mult==4) ui_print(15, 9, "RE (X4)!");
        else if (g.contra_mult==2) ui_print(15, 9, "KONTRA (X2)");
        else if (g.schwarz)        ui_print(15, 9, "SCHWARZ!");
        else if (g.schneider)      ui_print(15, 9, "SCHNEIDER!");

        ui_print(4, 11, g.solo_won ? "GEWONNEN!  " : "VERLOREN!  ");
        ui_print_s16(16, 11, g.round_delta, 1);
    }

    ui_print(4, 13, "SKAT: ");
    ui_print_suit_icon(11, 13, CARD_SUIT(g.skat[0]));
    ui_print(12, 13, skat_rank_short(CARD_RANK(g.skat[0])));
    ui_print_suit_icon(17, 13, CARD_SUIT(g.skat[1]));
    ui_print(18, 13, skat_rank_short(CARD_RANK(g.skat[1])));

    ui_print(4, 16, "DU:     ");
    ui_print_s16(13, 16, g.total_score[PLAYER_SOUTH], 1);
    ui_print(4, 17, "LINKS:  ");
    ui_print_s16(13, 17, g.total_score[PLAYER_WEST], 1);
    ui_print(4, 18, "RECHTS: ");
    ui_print_s16(13, 18, g.total_score[PLAYER_EAST], 1);

    ui_print(4, 20, "1:WEITER  2:KARTEN");
}

/* Draw a horizontal row of crisp 2-tile-wide mini cards ([Rank][Suit] + bottom cap) */
static void draw_mini_card_row(unsigned char x, unsigned char y,
                               const unsigned char *cards, unsigned char count) {
    unsigned char i;
    for (i = 0; i < count; i++) {
        unsigned char c = cards[i];
        unsigned char s = CARD_SUIT(c);
        unsigned char r = CARD_RANK(c);
        unsigned char cx = (unsigned char)(x + i * 2);
        SMS_setTileatXY(cx,                      y, (unsigned int)(TILE_HAND_RANK_BASE + s * 8 + r));
        SMS_setTileatXY((unsigned char)(cx + 1), y, (unsigned int)(TILE_OPEN_SUIT_BASE + s));
        SMS_setTileatXY(cx,                      (unsigned char)(y + 1), TILE_HC_BOTL);
        SMS_setTileatXY((unsigned char)(cx + 1), (unsigned char)(y + 1), TILE_HC_BOTM);
    }
    if (count > 0) {
        unsigned char rx = (unsigned char)(x + count * 2);
        SMS_setTileatXY(rx, y, TILE_HC_TOPR);
        SMS_setTileatXY(rx, (unsigned char)(y + 1), TILE_HC_BOTR);
    }
}

/* End-of-round Deal History Screen: shows all 3 initial 10-card hands + Ur-Skat + Gedrueckt */
void ui_draw_deal_history(void) {
    static const unsigned char order[3] = { PLAYER_SOUTH, PLAYER_WEST, PLAYER_EAST };
    static const unsigned char row_y[3] = { 2, 7, 12 };
    unsigned char k;
    char rbuf[2];
    rbuf[1] = 0;

    ui_clear_felt();
    ui_clear_bar(0);
    ui_print(3, 0, "KARTENVERTEILUNG R");
    ui_print_u8(21, 0, g.round_num, 2);

    for (k = 0; k < 3; k++) {
        unsigned char p = order[k];
        unsigned char y = row_y[k];
        rbuf[0] = role_char(p);
        ui_print(5, y, PLAYER_NAMES[p]);
        ui_print(12, y, "(");
        ui_print(13, y, rbuf);
        ui_print(14, y, ")");
        if (p == g.solo_player) ui_print(17, y, "*SOLO");
        draw_mini_card_row(5, (unsigned char)(y + 1), g.init_hand[p], 10);
    }

    /* Original Skat & Discarded Skat side-by-side */
    ui_print(5, 17, "UR-SKAT:");
    draw_mini_card_row(5, 18, g.orig_skat, 2);

    if (g.hand_game) {
        ui_print(17, 17, "HANDSPIEL");
    } else {
        ui_print(17, 17, "GEDRUECKT:");
        draw_mini_card_row(17, 18, g.skat, 2);
    }

    ui_clear_bar(23);
    ui_print(3, 23, "1:WEITER   2:ABRECHNUNG");
}

/* End-of-series Podium Screen (for 12 / 18 / 36 round lists) */
void ui_draw_series_end(void) {
    unsigned char rank[3] = { 0, 1, 2 };
    unsigned char i, j, tmp;

    for (i = 0; i < 3; i++) {
        for (j = (unsigned char)(i + 1); j < 3; j++) {
            if (g.total_score[rank[j]] > g.total_score[rank[i]]) {
                tmp = rank[i]; rank[i] = rank[j]; rank[j] = tmp;
            }
        }
    }

    ui_clear_felt();
    ui_draw_dialog_box(3, 3, 26, 17);
    ui_print(7, 5, "LISTEN-ENDSTAND");

    for (i = 0; i < 3; i++) {
        unsigned char y = (unsigned char)(8 + i * 2);
        ui_print_u8(6, y, (unsigned char)(i + 1), 1);
        ui_print(7, y, ".");
        ui_print(10, y, PLAYER_NAMES[rank[i]]);
        ui_print_s16(18, y, g.total_score[rank[i]], 1);
    }

    ui_print(6, 16, "1:NEUE LISTE");
}
