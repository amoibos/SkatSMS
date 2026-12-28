#ifndef SFX_H
#define SFX_H

void sfx_init(void);
void sfx_update(void);

void sfx_music_set(unsigned char on);
unsigned char sfx_music_is_on(void);
void sfx_music_toggle(void);

void sfx_cursor(void);
void sfx_card(void);
void sfx_bid(void);
void sfx_error(void);
void sfx_trick_win(void);
void sfx_trick_lose(void);
void sfx_round_win(void);
void sfx_round_lose(void);

#endif
