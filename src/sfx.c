#pragma disable_warning 357
#include "SMSlib.h"
#include "PSGlib.h"
#include "music.h"
#include "sfx.h"

static unsigned char music_on = 1;

void sfx_init(void) {
    PSGSilenceChannels();
    PSGSetMusicVolumeAttenuation(0);
    PSGSetSFXVolumeAttenuation(0);
    music_on = 1;
    PSGPlay((void *)skat_bgm_psg);
}

void sfx_update(void) {
    SMS_saveROMBank();
    SMS_mapROMBank(MUSIC_ROM_BANK);
    PSGFrame();
    PSGSFXFrame();
    SMS_restoreROMBank();
}

void sfx_music_set(unsigned char on) {
    music_on = on ? 1 : 0;
    if (music_on) {
        if (PSGGetStatus() == PSG_STOPPED) {
            PSGPlay((void *)skat_bgm_psg);
        }
    } else {
        PSGStop();
    }
}

unsigned char sfx_music_is_on(void) {
    return music_on;
}

void sfx_music_toggle(void) {
    sfx_music_set(!music_on);
}

static void play_sfx(const unsigned char *stream) {
    PSGSFXPlay((void *)stream, SFX_CHANNEL2);
}

void sfx_cursor(void)     { play_sfx(sfx_cursor_psg); }
void sfx_card(void)       { play_sfx(sfx_card_psg); }
void sfx_bid(void)        { play_sfx(sfx_bid_psg); }
void sfx_error(void)      { play_sfx(sfx_error_psg); }
void sfx_trick_win(void)  { play_sfx(sfx_trick_win_psg); }
void sfx_trick_lose(void) { play_sfx(sfx_trick_lose_psg); }
void sfx_round_win(void)  { play_sfx(sfx_round_win_psg); }
void sfx_round_lose(void) { play_sfx(sfx_round_lose_psg); }
