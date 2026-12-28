# ============================================================================
# Skat for Sega Master System - devkitSMS + PSGlib + SDCC Makefile
# Uses strictly local libraries in libs/devkitSMS/
# 256 KB Banked ROM:
#   Banks 0-1  : Code + Palettes
#   Banks 2-6  : 56x80 4-Farben-Turnierbild cards
#   Bank  7    : Turnierbild + Altenburger German UI tilesets
#   Banks 8-12 : 56x80 Altenburger Deutsches Blatt cards
#   Bank  13   : PSGlib Chiptune BGM + SFX streams
# ============================================================================

CC       = sdcc
PYTHON   = python

DEVKITSMS_DIR = libs/devkitSMS
SMSLIB_DIR    = $(DEVKITSMS_DIR)/SMSlib
SMSLIB_INC    = $(SMSLIB_DIR)/src
SMSLIB_LIB    = $(SMSLIB_INC)/SMSlib.lib
PSGLIB_DIR    = $(DEVKITSMS_DIR)/PSGlib
PSGLIB_INC    = $(PSGLIB_DIR)/src
PSGLIB_LIB    = $(PSGLIB_INC)/PSGlib.lib
PEEP_RULES    = $(SMSLIB_INC)/peep-rules.txt
CRT0          = $(DEVKITSMS_DIR)/crt0/crt0_sms.rel

ifeq ($(OS),Windows_NT)
  MAKESMS = $(DEVKITSMS_DIR)/tools/makesms/Windows/makesms.exe
else
  MAKESMS = $(DEVKITSMS_DIR)/tools/makesms/Linux/makesms
endif

PROGNAME = skat
ROM      = $(PROGNAME).sms
IHX      = build/$(PROGNAME).ihx

CFLAGS    = -mz80 -I$(SMSLIB_INC) -I$(PSGLIB_INC) -Isrc --peep-file $(PEEP_RULES) --opt-code-size
BANKFLAGS = -mz80 --opt-code-size
LDFLAGS   = -mz80 --no-std-crt0 --data-loc 0xC000 \
            -Wl-b_BANK2=0x28000 -Wl-b_BANK3=0x38000 \
            -Wl-b_BANK4=0x48000 -Wl-b_BANK5=0x58000 \
            -Wl-b_BANK6=0x68000 -Wl-b_BANK7=0x78000 \
            -Wl-b_BANK8=0x88000 -Wl-b_BANK9=0x98000 \
            -Wl-b_BANK10=0xA8000 -Wl-b_BANK11=0xB8000 \
            -Wl-b_BANK12=0xC8000 -Wl-b_BANK13=0xD8000 \
            -Wl-b_BANK14=0xE8000

CORE_OBJS = build/main.rel build/skat.rel build/ui.rel build/sfx.rel build/ui_gfx.rel
BANK_OBJS = build/bank2_cards.rel build/bank3_cards.rel build/bank4_cards.rel \
            build/bank5_cards.rel build/bank6_cards.rel build/bank7_ui.rel \
            build/bank8_cards_de.rel build/bank9_cards_de.rel build/bank10_cards_de.rel \
            build/bank11_cards_de.rel build/bank12_cards_de.rel build/bank13_music.rel \
            build/ai.rel

GEN_CARDS = src/gfx.h src/ui_gfx.c src/bank7_ui.c \
            src/bank2_cards.c src/bank3_cards.c src/bank4_cards.c \
            src/bank5_cards.c src/bank6_cards.c \
            src/bank8_cards_de.c src/bank9_cards_de.c src/bank10_cards_de.c \
            src/bank11_cards_de.c src/bank12_cards_de.c

GEN_MUSIC = src/music.h src/bank13_music.c

.PHONY: all assets clean

all: $(ROM)

assets: $(GEN_CARDS) $(GEN_MUSIC)

$(GEN_CARDS): tools/convert_cards.py
	$(PYTHON) tools/convert_cards.py

$(GEN_MUSIC): tools/make_music.py
	$(PYTHON) tools/make_music.py

build:
	$(PYTHON) -c "import os; os.makedirs('build', exist_ok=True)"

build/main.rel: src/main.c src/skat.h src/ai.h src/ui.h src/sfx.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/skat.rel: src/skat.c src/skat.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/ai.rel: src/ai.c src/ai.h src/skat.h | build
	$(CC) $(CFLAGS) --codeseg BANK14 --constseg BANK14 -c $< -o $@

build/ui.rel: src/ui.c src/ui.h src/skat.h src/gfx.h src/sfx.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/sfx.rel: src/sfx.c src/sfx.h src/music.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/ui_gfx.rel: src/ui_gfx.c src/gfx.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/bank2_cards.rel: src/bank2_cards.c | build
	$(CC) $(BANKFLAGS) --constseg BANK2 -c $< -o $@

build/bank3_cards.rel: src/bank3_cards.c | build
	$(CC) $(BANKFLAGS) --constseg BANK3 -c $< -o $@

build/bank4_cards.rel: src/bank4_cards.c | build
	$(CC) $(BANKFLAGS) --constseg BANK4 -c $< -o $@

build/bank5_cards.rel: src/bank5_cards.c | build
	$(CC) $(BANKFLAGS) --constseg BANK5 -c $< -o $@

build/bank6_cards.rel: src/bank6_cards.c | build
	$(CC) $(BANKFLAGS) --constseg BANK6 -c $< -o $@

build/bank7_ui.rel: src/bank7_ui.c | build
	$(CC) $(BANKFLAGS) --constseg BANK7 -c $< -o $@

build/bank8_cards_de.rel: src/bank8_cards_de.c | build
	$(CC) $(BANKFLAGS) --constseg BANK8 -c $< -o $@

build/bank9_cards_de.rel: src/bank9_cards_de.c | build
	$(CC) $(BANKFLAGS) --constseg BANK9 -c $< -o $@

build/bank10_cards_de.rel: src/bank10_cards_de.c | build
	$(CC) $(BANKFLAGS) --constseg BANK10 -c $< -o $@

build/bank11_cards_de.rel: src/bank11_cards_de.c | build
	$(CC) $(BANKFLAGS) --constseg BANK11 -c $< -o $@

build/bank12_cards_de.rel: src/bank12_cards_de.c | build
	$(CC) $(BANKFLAGS) --constseg BANK12 -c $< -o $@

build/bank13_music.rel: src/bank13_music.c | build
	$(CC) $(BANKFLAGS) --constseg BANK13 -c $< -o $@

$(SMSLIB_LIB):
	$(MAKE) -C $(SMSLIB_INC) OPT="--opt-code-size" SMSlib.lib

$(PSGLIB_LIB):
	$(MAKE) -C $(PSGLIB_INC) CFLAGS="-mz80 --opt-code-size" PSGlib.lib

$(IHX): $(SMSLIB_LIB) $(PSGLIB_LIB) $(CORE_OBJS) $(BANK_OBJS)
	$(CC) -o $@ $(LDFLAGS) $(CRT0) $(CORE_OBJS) $(SMSLIB_LIB) $(PSGLIB_LIB) $(BANK_OBJS)

$(ROM): $(IHX)
	$(MAKESMS) -pp $< $@

clean:
	$(PYTHON) -c "import os, shutil; shutil.rmtree('build', ignore_errors=True); os.path.exists('$(ROM)') and os.remove('$(ROM)')"
