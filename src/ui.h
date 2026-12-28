#ifndef UI_H
#define UI_H

/* Card VRAM slot IDs (each is 56x80 px = 7x10 = 70 tiles!) */
#define CARD_SLOT_WEST   0
#define CARD_SLOT_SOUTH  1
#define CARD_SLOT_EAST   2
#define CARD_SLOT_BACK   3

void ui_init(void);
void ui_reload_deck_tiles(void);
void ui_clear_felt(void);
void ui_clear_bar(unsigned char y);
void ui_clear_area_felt(unsigned char x, unsigned char y, unsigned char w, unsigned char h);
void ui_clear_table_center(void);

/* Compact text & numeric helpers (using compact font map) */
void ui_print(unsigned char x, unsigned char y, const char *s);
void ui_print_u8(unsigned char x, unsigned char y, unsigned char v, unsigned char pad_width);
void ui_print_s16(unsigned char x, unsigned char y, int v, unsigned char show_plus);
void ui_print_suit_icon(unsigned char x, unsigned char y, unsigned char suit);

/* High-res 56x80 Skatblatt card drawing (ROM Banks 2..6 -> VRAM slot 0..3) */
void ui_load_card_back(void);
void ui_draw_full_card(unsigned char card, unsigned char slot, unsigned char tx, unsigned char ty);
void ui_draw_card_back(unsigned char tx, unsigned char ty);
void ui_draw_empty_slot(unsigned char tx, unsigned char ty);

/* Floating overlay dialog box (gold/wood border over green felt) */
void ui_draw_dialog_box(unsigned char x, unsigned char y, unsigned char w, unsigned char h);
void ui_draw_pill(unsigned char x, unsigned char y, const char *text);

/* Table, opponent card-back fans, minimal top HUD & large player hand */
void ui_draw_title_screen(void);
void ui_draw_table_init(void);
void ui_draw_hud_top(void);
void ui_draw_opponent_fans(void);
void ui_draw_trick_table(unsigned char active_player);
void ui_set_druecken_palette(unsigned char enable);
void ui_draw_player_hand(unsigned char sel_idx, unsigned char check_legal,
                         unsigned char mark1, unsigned char mark2,
                         unsigned char new1, unsigned char new2);
void ui_draw_deal_step(unsigned char shown_count, unsigned char flip_back);
void ui_draw_trick_slide_frame(unsigned char winner, unsigned char step);

/* Sprite cursor helpers */
void ui_set_hand_cursor(unsigned char hand_count, unsigned char sel_idx, unsigned char frame);
void ui_set_menu_cursor(unsigned char tx, unsigned char ty, unsigned char frame);
void ui_set_turn_arrow(unsigned char player, unsigned char frame);
void ui_hide_cursor(void);

/* Floating Overlay Dialogs (mode: 0=info, 1=halten JA/WEG, 2=sagen REIZEN/WEG) */
void ui_draw_rules_dialog(void);
void ui_draw_reizen_dialog(unsigned int bid_val, const char *status_line, unsigned char mode);
void ui_draw_trump_dialog(unsigned char sel_game, unsigned char announce);
void ui_draw_pause_menu(unsigned char music_on, unsigned char can_last_trick,
                        unsigned char can_concede, unsigned char can_restart);
void ui_draw_last_trick(void);
void ui_draw_round_summary(void);
void ui_draw_deal_history(void);
void ui_draw_series_end(void);

#endif
