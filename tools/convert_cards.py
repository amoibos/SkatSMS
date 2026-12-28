#!/usr/bin/env python3
"""
Crisp pixel-art Sega Master System Skatblatt generator (56x80 px = 7x10 tiles).
- Clean, unmistakable single-headed Skatblatt court portraits (Bube, Dame, Koenig)
  modeled on classic German/French Skatblatt motifs (feathered cap + halberd,
  crown + veil + rose, bearded king + crown + sword) with zero SVG speckle noise.
- Razor-sharp symmetric pip layouts for 7, 8, 9, 10 and bold centerpiece Ace.
- Clean ornate royal-blue card back and matching opponent card-back fans.
- Clean hand cards using ONLY crisp ranks + 16x16 suit symbols (no weird icons).
"""

import os
import struct
import sys
import zlib

# ============================================================================
# SMS 16-color BG Palette (6-bit RGB: 0..3 -> 0, 85, 170, 255)
# Includes warm skin tones (15=light peach, 5=warm peach/tan) for crisp faces!
# ============================================================================
BG_PALETTE_2BIT = [
    (0, 0, 0),  # 0: Black (Kreuz, outlines, eyes, dark hair)
    (0, 1, 0),  # 1: Dark Green (HUD bg, card drop shadow)
    (0, 2, 1),  # 2: Classic Skat Felt Green
    (0, 2, 0),  # 3: Tournament Pik Green (#00AA00)
    (1, 0, 0),  # 4: Dark Brown/Maroon (beard/hair shadow, wood dark)
    (3, 2, 1),  # 5: Warm Peach/Tan (skin shading)
    (3, 2, 0),  # 6: Tournament Karo Gold-Yellow (#FFAA00 - crisp on white!)
    (3, 3, 0),  # 7: Bright Yellow (crown highlight, blond hair, HUD Karo)
    (3, 3, 3),  # 8: Pure White (text, ermine, card back trim)
    (3, 3, 3),  # 9: CARD_BG = PURE WHITE during entire gameplay!
    (3, 0, 0),  # 10: Bright Crimson (Herz & royal red robe)
    (2, 0, 0),  # 11: Deep Crimson (robe shadow)
    (0, 1, 2),  # 12: Royal Blue (tunic, card back)
    (1, 2, 3),  # 13: Sky Blue (robe & card back highlight)
    (2, 2, 2),  # 14: Soft Light-Gray Bevel on white card paper
    (3, 3, 2),  # 15: Light Peach/Cream (clean skin tone for faces)
]

# Temporary BG palette ONLY during Druecken so the 10 old cards are light gray (#AAAAAA)
# while the 2 newly taken Skat cards shine PURE WHITE (#FFFFFF) via spr_palette_new_skat!
BG_PALETTE_DRUECKEN_2BIT = list(BG_PALETTE_2BIT)
BG_PALETTE_DRUECKEN_2BIT[9]  = (2, 2, 2)  # Old cards = light gray during Druecken
BG_PALETTE_DRUECKEN_2BIT[14] = (1, 1, 1)  # Dark-gray bevel on gray cards

# Normal Sprite palette during gameplay (illegal hand cards gently dimmed to light gray!)
SPR_PALETTE_2BIT = [
    (0, 1, 0),  # 0: Transparent for sprites / dark green for BG
    (0, 1, 0),  # 1: Dark Green
    (0, 2, 1),  # 2: Felt Green
    (0, 1, 0),  # 3: Dim Pik Green (illegal hand card)
    (1, 0, 0),  # 4: Dark Brown
    (2, 1, 0),  # 5: Dim Tan
    (3, 3, 0),  # 6: Bright Gold (cursor sprite! & dim Karo)
    (2, 2, 0),  # 7: Dim Yellow
    (2, 2, 2),  # 8: Dim White
    (2, 2, 2),  # 9: Dimmed Card Paper (illegal hand card = soft light gray!)
    (2, 0, 0),  # 10: Dim Herz Red
    (3, 0, 0),  # 11: Bright Red
    (0, 0, 2),  # 12: Dim Blue
    (1, 2, 3),  # 13: Light Blue
    (1, 1, 1),  # 14: Dark Bevel
    (3, 3, 3),  # 15: Pure White (sprite highlight)
]

# Special Sprite Palette used ONLY during Druecken so the 2 newly taken Skat cards
# have a bright PURE WHITE background (index 9 = RGB(3,3,3))!
SPR_PALETTE_NEW_SKAT_2BIT = [
    (0, 0, 0),  # 0: Black (Kreuz / outlines; transparent for sprites)
    (0, 1, 0),  # 1: Dark Green
    (0, 2, 1),  # 2: Felt Green
    (0, 2, 0),  # 3: Tournament Pik Green
    (1, 0, 0),  # 4: Dark Brown
    (3, 2, 1),  # 5: Warm Tan
    (3, 2, 0),  # 6: Rich Gold-Yellow (Karo on white card paper & cursor!)
    (3, 3, 0),  # 7: Bright Yellow
    (3, 3, 3),  # 8: Pure White
    (3, 3, 3),  # 9: PURE WHITE CARD PAPER for the 2 newly taken Skat cards!
    (3, 0, 0),  # 10: Bright Crimson (Herz)
    (2, 0, 0),  # 11: Deep Crimson
    (0, 1, 2),  # 12: Royal Blue
    (1, 2, 3),  # 13: Sky Blue
    (2, 2, 2),  # 14: Soft Light-Gray Bevel on white card
    (3, 3, 3),  # 15: Pure White (sprite highlight)
]

# 4-Color Skat-Turnierbild suit ink colors on pure white card paper (index 9 = #FFFFFF):
# Kreuz=Black(0), Pik=Green(3), Herz=Red(10), Karo=Gold-Yellow(6 = #FFAA00, super crisp on white!)
CARD_BG = 9
SUIT_INK = {
    "club":    0,
    "spade":   3,
    "heart":   10,
    "diamond": 6,
}

PALETTE_RGB8 = [(r * 85, g * 85, b * 85) for (r, g, b) in BG_PALETTE_2BIT]

CARD_W = 56
CARD_H = 80
CARD_TW = CARD_W // 8            # 7 tiles
CARD_TH = CARD_H // 8            # 10 tiles
CARD_TILES = CARD_TW * CARD_TH   # 70 tiles
CARD_BYTES = CARD_TILES * 32     # 2240 bytes
CARDS_PER_BANK = 7               # 7 * 2240 = 15680 <= 16384


# ============================================================================
# Crisp Pixel-Art Corner Ranks (6x9), Small Pips (7x7), Medium Pips (9x11),
# and Bold Ace Centerpiece Pips (21x23)
# ============================================================================
CORNER_RANKS = {
    "7": [
        "111111",
        "111111",
        "000011",
        "000110",
        "001100",
        "001100",
        "011000",
        "011000",
        "011000",
    ],
    "8": [
        "011110",
        "110011",
        "110011",
        "110011",
        "011110",
        "110011",
        "110011",
        "110011",
        "011110",
    ],
    "9": [
        "011110",
        "110011",
        "110011",
        "110011",
        "011111",
        "000011",
        "110011",
        "110011",
        "011110",
    ],
    "10": [
        "100110",
        "101001",
        "101001",
        "101001",
        "101001",
        "101001",
        "101001",
        "101001",
        "100110",
    ],
    "B": [
        "111110",
        "110011",
        "110011",
        "111110",
        "110011",
        "110011",
        "110011",
        "110011",
        "111110",
    ],
    "D": [
        "111100",
        "110110",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110110",
        "111100",
    ],
    "K": [
        "110011",
        "110110",
        "111100",
        "111000",
        "111100",
        "110110",
        "110011",
        "110011",
        "110011",
    ],
    "A": [
        "001100",
        "011110",
        "110011",
        "110011",
        "111111",
        "111111",
        "110011",
        "110011",
        "110011",
    ],
    "U": [
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "011110",
    ],
    "O": [
        "011110",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "110011",
        "011110",
    ],
}

SMALL_PIPS = {
    "diamond": [
        "0001000",
        "0011100",
        "0111110",
        "1111111",
        "0111110",
        "0011100",
        "0001000",
    ],
    "heart": [
        "0110110",
        "1111111",
        "1111111",
        "1111111",
        "0111110",
        "0011100",
        "0001000",
    ],
    "spade": [
        "0001000",
        "0011100",
        "0111110",
        "1111111",
        "1111111",
        "0101010",
        "0011100",
    ],
    "club": [
        "0011100",
        "0111110",
        "0011100",
        "1111111",
        "1111111",
        "0101010",
        "0011100",
    ],
}

MED_PIPS = {
    "diamond": [
        "000010000",
        "000010000",
        "000111000",
        "001111100",
        "111111111",
        "111111111",
        "001111100",
        "000111000",
        "000010000",
        "000010000",
    ],
    "heart": [
        "011101110",
        "111111111",
        "111111111",
        "111111111",
        "111111111",
        "011111110",
        "001111100",
        "000111000",
        "000010000",
        "000000000",
    ],
    "spade": [
        "000010000",
        "000111000",
        "001111100",
        "011111110",
        "111111111",
        "111111111",
        "111111111",
        "011010110",
        "000111000",
        "001111100",
    ],
    "club": [
        "000111000",
        "001111100",
        "001111100",
        "000111000",
        "011010110",
        "111111111",
        "111111111",
        "011010110",
        "000111000",
        "001111100",
    ],
}

ACE_PIPS = {
    "diamond": [
        "..........1..........",
        "..........1..........",
        ".........111.........",
        ".........111.........",
        "........11111........",
        ".......1111111.......",
        "......111111111......",
        ".....11111111111.....",
        "...111111111111111...",
        ".1111111111111111111.",
        "111111111111111111111",
        "111111111111111111111",
        ".1111111111111111111.",
        "...111111111111111...",
        ".....11111111111.....",
        "......111111111......",
        ".......1111111.......",
        "........11111........",
        ".........111.........",
        ".........111.........",
        "..........1..........",
        "..........1..........",
    ],
    "heart": [
        "....1111.....1111....",
        "..11111111.11111111..",
        ".1111111111111111111.",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        ".1111111111111111111.",
        ".1111111111111111111.",
        "..11111111111111111..",
        "...111111111111111...",
        "....1111111111111....",
        ".....11111111111.....",
        "......111111111......",
        ".......1111111.......",
        "........11111........",
        ".........111.........",
        "..........1..........",
    ],
    "spade": [
        "..........1..........",
        ".........111.........",
        "........11111........",
        ".......1111111.......",
        "......111111111......",
        ".....11111111111.....",
        "....1111111111111....",
        "...111111111111111...",
        "..11111111111111111..",
        ".1111111111111111111.",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        ".1111111111111111111.",
        "..111111..1..111111..",
        "...1111..111..1111...",
        ".........111.........",
        "........11111........",
        ".......1111111.......",
        ".....11111111111.....",
    ],
    "club": [
        "........11111........",
        "......111111111......",
        ".....11111111111.....",
        ".....11111111111.....",
        ".....11111111111.....",
        "......111111111......",
        ".......1111111.......",
        "..1111...111...1111..",
        ".111111.11111.111111.",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        "111111111111111111111",
        ".1111111.111.1111111.",
        "..11111..111..11111..",
        ".........111.........",
        "........11111........",
        "........11111........",
        ".......1111111.......",
        ".....11111111111.....",
    ],
}


# ============================================================================
# CLEAN, HAND-CRAFTED 31x57 SINGLE-HEADED SKATBLATT COURT PORTRAITS
# Legend:
#   '.' = white bg (8)
#   'K' = black outline/eyes (0)
#   'W' = pure white collar/ermine (8)
#   'S' = light skin peach (15)
#   's' = warm skin shade (5)
#   'H' = hair/beard primary (per-suit)
#   'h' = hair/beard shade (per-suit)
#   'Y' = bright gold/yellow (7)
#   'O' = rich gold shade (6)
#   'P' = primary robe color (per-suit)
#   'p' = primary robe shadow (per-suit)
#   'Q' = secondary tunic/accent color (per-suit)
#   'q' = secondary accent shadow (per-suit)
#   'R' = bright red jewel/rose/lip (10)
#   'r' = deep red shade (11)
#   'G' = silver steel blade (9)
#   'g' = dark steel shadow (14)
# ============================================================================

# KOENIG (King): Bearded royal monarch with golden crown, ermine cloak & upright sword!
ART_KING = [
    "...............................",
    "...............................",
    ".............K...K.............",
    "........K...KYK.KYK...K........",
    ".......KYK..KYK.KYK..KYK.......",
    ".......KYYKKYYYKYKYKKYYK.......",
    ".......KYYYYYYYYYYYYYYYK.......",
    ".......KOYRYOYQYOQOYRYOK.......",
    ".......KOOOOOOOOOOOOOOOK.......",
    ".......KKKKKKKKKKKKKKKKK.......",
    "......KHHKSSSSSSSSSSSKHHK......",
    ".....KHHhKSSKKSSSKKSSKhHHK.....",
    ".....KHHhKSSKKSSSKKSSKhHHK.....",
    ".....KHHhKSSSSSsSSSSSKhHHK.....",
    ".....KHHhKSSsSSsSSsSSKhHHK.....",
    ".....KHHhKSHHHsSsHHHSKhHHK.....",
    "......KHHKSHHHHHHHHHHSKHK......",
    "......KHHhKHHHhhhHHHHhKHK......",
    ".......KHHKHHHHHHHHHHKHK.......",
    "........KKKHHHHHHHHHHKK....K...",
    ".........KKhHHHHHHHHhKK...KGG..",
    "......KKKKWWKHHHHHHKWWKK..KGGK.",
    "....KKPPPPWWWKHHHHKWWWPPKKKGGK.",
    "...KPPPPPPWWWWKKKKWWWWPPPPKGGK.",
    "..KPPpPPPPWWWWWWWWWWWWPPPPKGGK.",
    "..KPPpPPPKWWWKKKKKKWWWKPPPKGGK.",
    "..KPPpPPPKWWKQQQQQQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQOYYOQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQOYYOQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQQQQQQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQQQQQQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQOYYOQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQOYYOQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQQQQQQKWWKPPPKGGK.",
    ".KPPppPPPKWWKQQQQQQKWWKPPPKGGK.",
    ".KPPppPPPKKKKYYYYYYKKKKPPPKGGK.",
    ".KPPppPPPPPPKOOOOOOKPPPPPpKGGK.",
    ".KPPppPPPPPPKYYYYYYKPPPPPpKGGK.",
    ".KPPppPPPPPPKOOOOOOKPPPPPpKGGK.",
    ".KPPppPPPKQQQQQQQQQQQQKPPpKGGK.",
    ".KPPppPPPKQQqQQQQQQqQQKPPKYYYK.",
    ".KPPppPPPKQQqQQYYQQqQQKPPKOYOK.",
    ".KPPppPPPKQQqQQYYQQqQQKPPKSSSK.",
    ".KPPppPPPKQQqQQQQQQqQQKPPKSSsK.",
    ".KPPppPPPKQQqQQYYQQqQQKPPKKOK..",
    ".KPPppPPPKQQqQQYYQQqQQKPPPpK...",
    ".KPPppPPPKQQqQQQQQQqQQKPPPpK...",
    ".KPPppPPPKQQqQQQQQQqQQKPPPpK...",
    ".KPPppPPPKQQqQQYYQQqQQKPPPpK...",
    ".KPPppPPPKQQqQQYYQQqQQKPPPpK...",
    "..KPPpPPPKQQqQQQQQQqQQKPPpK....",
    "..KPPpPPPKQQqQQQQQQqQQKPPpK....",
    "..KPPpPPPKQQqQQQQQQqQQKPPpK....",
    "...KPPPPPYYYYYYYYYYYYYYPPK.....",
    "...KPPPPPOOOOOOOOOOOOOOPPK.....",
    "....KKKKKKKKKKKKKKKKKKKKK......",
    "...............................",
]

# DAME (Queen): Noble queen with golden crown, royal veil, ruffled collar & red rose!
ART_QUEEN = [
    "...............................",
    "...............................",
    "..............KKK..............",
    "..........KK.KYYYK.KK..........",
    ".........KYYKKYYYKKYYK.........",
    ".........KYYYYYYYYYYYK.........",
    ".........KOYRYOYOYRYOK.........",
    ".........KOOOOOOOOOOOK.........",
    "........KKKKKKKKKKKKKKK........",
    ".......KWWKHHHHHHHHHKWWK.......",
    "......KWWWKHHSSSSSHHKWWWK......",
    "......KWWKHHSSSSSSSSHKWWK......",
    ".....KWWWKSSKKSSSKKSSKWWWK.....",
    ".....KWWWKSSKKSSSKKSSKWWWK.....",
    ".....KWWWKSSSSSsSSSSSKWWWK.....",
    ".....KWWWKSSsSSSSSsSSKWWWK.....",
    ".....KWWWKSSSSRRRSSSSKWWWK.....",
    ".....KWWWKSSSSsSsSSSSKWWWK.....",
    "......KWWWKSSSSSSSSSKWWWK......",
    "......KWWWWKSSSSSSSKWWWWK......",
    "......KWWWWKKSSSSSKKWWWWK......",
    ".....KWWWWWKKKKWKKKKWWWWWK.....",
    "....KWWWWWKWKWWWWWKWKWWWWWK....",
    "....KPPPPKWWWWWWWWWWWKPPPPK....",
    "...KPPPPPPKWWWWWWWWWKPPPPPPK...",
    "..KPPpPPPPPKWWWWWWWKPPPPpPPK...",
    "..KPPpPPPPPPKKKKKKKPPPPPpPPK...",
    "..KPPpPPPPPKYQQQQQYKPPPPpPPK...",
    "..KPPpPPPPPKYQQYQQYKPPPPpPPK...",
    "..KPPpPPPPPKYQYYYQYKPPPPpPPK...",
    "..KPPpPPPPPKYQQYQQYKPPPPpPPK...",
    "..KPPpPPPPPKYQQQQQYKPPPPpPPK...",
    "..KPPpPPPPPKYQQQQQYKPPKRRRK....",
    "..KPPpPPPKKKYYYYYYYKKKRRRRRK...",
    "..KPPpPPKQQQOOOOOOOQQKRRRRRK...",
    "..KPPpPPKQQqYYYYYYYqQKRRrRRK...",
    "..KPPpPPKQQqOOOOOOOqQKKRRRK....",
    "..KPPpPPKQQqQQQQQQQqQKPPKPK....",
    "..KPPpPPKQQqQQYYYQQqQKPKSSK....",
    "..KPPpPPKQQqQQYYYQQqQKPKSSK....",
    "..KPPpPPKQQqQQQQQQQqQKPPKK.....",
    "..KPPpPPKQQqQQYYYQQqQKPPpK.....",
    "..KPPpPPKQQqQQYYYQQqQKPPpK.....",
    "..KPPpPPKQQqQQQQQQQqQKPPpK.....",
    ".KPPppPPKQQqQQYYYQQqQKPPppK....",
    ".KPPppPPKQQqQQYYYQQqQKPPppK....",
    ".KPPppPPKQQqQQQQQQQqQKPPppK....",
    ".KPPppPPKQQqQQYYYQQqQKPPppK....",
    ".KPPppPPKQQqQQYYYQQqQKPPppK....",
    ".KPPppPPKQQqQQQQQQQqQKPPppK....",
    ".KPPppPPKQQqQQQQQQQqQKPPppK....",
    ".KPPppPPKQQqQQQQQQQqQKPPppK....",
    ".KPPppPPKQQqQQQQQQQqQKPPppK....",
    "..KPPPPPYYYYYYYYYYYYYYPPPK.....",
    "..KPPPPPOOOOOOOOOOOOOOPPPK.....",
    "...KKKKKKKKKKKKKKKKKKKKKK......",
    "...............................",
]

# BUBE (Jack/Knave): Youthful page with feathered velvet beret, sash & tall halberd!
ART_JACK = [
    "...............................",
    "..........................K....",
    ".........................KGG...",
    ".........KKKKKKKKKK.....KGGGK..",
    ".......KKPPPPPPPPPPKK..KGGggK..",
    "......KPPPPPPPPPPPPPPKKGGggK...",
    ".....KPPpPPYYYYYYPPpPPKGGgK....",
    ".....KPPpPPOOOOOOPPpPPKKggK....",
    ".....KKKKKKKKKKKKKKKKKK.KPK....",
    ".....KHHHHHHKKKKKHHHHHK.KPK....",
    "....KHHhHHKSSSSSSSKHHhHK.KPK...",
    "....KHHhHKSSKKSSKKSSKhHK.KPK...",
    "....KHHhHKSSKKSSKKSSKhHK.KPK...",
    "....KHHhHKSSSSsSSSSSKhHK.KPK...",
    "....KHHhHKSSSSSSSSSSKhHK.KPK...",
    "....KHHhHKSSSKKKKSSSKhHK.KPK...",
    "....KHHhHKSSSSSSSSSSKhHK.KPK...",
    ".....KHHhKKSSSSSSSSKKhHK.KPK...",
    "......KHHKKKSSSSSSKKKHK..KPK...",
    ".......KKKKKKSSSSKKKKK...KPK...",
    "......KWWWWKKKKKKKKWWK...KPK...",
    "....KKPPPPWWKSSSSKWWPPK..KPK...",
    "...KPPPPPPWWWKKKKWWWPPPK.KPK...",
    "..KPPpPPPPWWWWWWWWWWPPPPKKPK...",
    "..KPPpPPPPPKWWWWWWKPPPPPpKPK...",
    "..KPPpPPPPPPKKKKKKPPPPPppKPK...",
    ".KPPppPPPKYYYYYYKQQQQQQKpKPK...",
    ".KPPppPPPKYOOOOYKKQQQQQKpKPK...",
    ".KPPppPPPKPPPPKYOOYKQQQKpKPK...",
    ".KPPppPPPKPPPPPKYOOYKQQKpKPK...",
    ".KPPppPPPKPPPPPPKYOOYKQKpKPK...",
    ".KPPppPPPKPPPPPPPKYOOYKKpKPK...",
    ".KPPppPPPKPPpPPPPPKYOOYKpKPK...",
    ".KPPppPPPKPPpPPPPPPKYOOYKSSK...",
    ".KPPppPPPKPPpPPPPPPPKYOYKSSK...",
    ".KPPppPPPKQQQQQQQQQQPKYYKSSK...",
    ".KPPppPPPKKKKKKKKKKKKKKKKPK....",
    ".KPPppPPPKYYYYYYYYYYYYKKKPK....",
    ".KPPppPPPKOOOOOOOOOOOOOKKPK....",
    ".KPPppPPPKKKKKKKKKKKKKKKKPK....",
    ".KPPppPPPKPPPPPKQQQQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    ".KPPppPPPKPPpPPKQQqQQQQKpKPK...",
    "..KPPpPPPKPPpPPKQQqQQQQKpKPK...",
    "..KPPpPPPKPPpPPKQQqQQQQKpKPK...",
    "..KPPpPPPKPPpPPKQQqQQQQKpKPK...",
    "...KPPPPPYYYYYYYYYYYYYYPKKPK...",
    "...KPPPPPOOOOOOOOOOOOOOPKKPK...",
    "....KKKKKKKKKKKKKKKKKKKK.KKK...",
    "...............................",
]

# Distinct royal color themes per suit (matches traditional Skatblatt colors!)
SUIT_THEMES = {
    "club":    {"P": 12, "p": 0,  "Q": 10, "q": 11, "H": 4,  "h": 0},   # Royal Blue & Crimson, dark hair
    "spade":   {"P": 10, "p": 11, "Q": 12, "q": 0,  "H": 7,  "h": 6},   # Crimson & Royal Blue, golden hair
    "heart":   {"P": 10, "p": 11, "Q": 6,  "q": 4,  "H": 4,  "h": 0},   # Crimson & Gold, dark brown hair
    "diamond": {"P": 12, "p": 13, "Q": 10, "q": 11, "H": 7,  "h": 6},   # Royal Blue & Crimson, blond hair
}


def draw_bitmap(px, w, h, bmp, ox, oy, color, flip_y=False):
    bh = len(bmp)
    bw = len(bmp[0])
    for gy in range(bh):
        row = bmp[bh - 1 - gy] if flip_y else bmp[gy]
        yy = oy + gy
        if 0 <= yy < h:
            for gx in range(bw):
                if row[gx] == "1":
                    xx = ox + gx
                    if 0 <= xx < w:
                        px[yy * w + xx] = color


def apply_card_frame(px, is_cover=False):
    """Apply rounded card outline, subtle bevel, and 1px felt drop shadow."""
    w, h = CARD_W, CARD_H
    cw, ch_ = w - 1, h - 1

    for x in range(w):
        px[(h - 1) * w + x] = 1
    for y in range(h):
        px[y * w + (w - 1)] = 1
    for cx, cy in ((w - 1, 0), (w - 1, 1), (0, h - 1), (1, h - 1), (w - 1, h - 1)):
        px[cy * w + cx] = 2

    for x in range(cw):
        px[0 * w + x] = 0
        px[(ch_ - 1) * w + x] = 0
    for y in range(ch_):
        px[y * w + 0] = 0
        px[y * w + (cw - 1)] = 0

    for x in range(2, cw - 2):
        if px[1 * w + x] == CARD_BG:
            px[1 * w + x] = 8       # Crisp subtle top highlight
        if px[(ch_ - 2) * w + x] == CARD_BG:
            px[(ch_ - 2) * w + x] = 14  # Subtle bottom bevel
    for y in range(2, ch_ - 2):
        if px[y * w + 1] == CARD_BG:
            px[y * w + 1] = 8       # Crisp subtle left highlight
        if px[y * w + (cw - 2)] == CARD_BG:
            px[y * w + (cw - 2)] = 14   # Subtle right bevel

    for cx, cy in ((0, 0), (1, 0), (0, 1),
                   (cw - 1, 0), (cw - 2, 0), (cw - 1, 1),
                   (0, ch_ - 1), (1, ch_ - 1), (0, ch_ - 2),
                   (cw - 1, ch_ - 1)):
        px[cy * w + cx] = 2
    for cx, cy in ((1, 1), (cw - 2, 1), (1, ch_ - 2), (cw - 2, ch_ - 2)):
        px[cy * w + cx] = 0


def draw_corners(px, suit_name, rank_label):
    ink = SUIT_INK[suit_name]
    glyph = CORNER_RANKS[rank_label]
    pip = SMALL_PIPS[suit_name]
    draw_bitmap(px, CARD_W, CARD_H, glyph, 3, 3, ink)
    draw_bitmap(px, CARD_W, CARD_H, pip,   2, 14, ink)
    draw_bitmap(px, CARD_W, CARD_H, glyph, 46, 66, ink)
    draw_bitmap(px, CARD_W, CARD_H, pip,   46, 58, ink)


def make_number_card(suit_name, rank_label):
    px = [CARD_BG] * (CARD_W * CARD_H)
    ink = SUIT_INK[suit_name]

    if rank_label == "A":
        ace = ACE_PIPS[suit_name]
        ox = (55 - len(ace[0])) // 2
        oy = (79 - len(ace)) // 2
        draw_bitmap(px, CARD_W, CARD_H, ace, ox, oy, ink)
        if suit_name == "diamond":
            cx, cy = 27, 39
            for dy in range(-3, 4):
                for dx in range(-3, 4):
                    if abs(dx) + abs(dy) <= 3:
                        px[(cy + dy) * CARD_W + (cx + dx)] = 7
        elif suit_name == "club":
            cx, cy = 27, 39
            px[cy * CARD_W + cx] = 7
            px[(cy - 1) * CARD_W + cx] = 6
            px[(cy + 1) * CARD_W + cx] = 6
            px[cy * CARD_W + (cx - 1)] = 6
            px[cy * CARD_W + (cx + 1)] = 6
    else:
        pip = MED_PIPS[suit_name]
        # Clean symmetric Skatblatt pip coordinates (clear of bottom-right corner pip!)
        L, M, R = 13, 23, 32
        layouts = {
            "7": [
                (L, 9, False),  (R, 9, False),
                (M, 21, False),
                (L, 34, False), (R, 34, False),
                (L, 58, True),  (R, 58, True),
            ],
            "8": [
                (L, 9, False),  (R, 9, False),
                (M, 21, False),
                (L, 34, False), (R, 34, False),
                (M, 47, True),
                (L, 59, True),  (R, 59, True),
            ],
            "9": [
                (L, 8, False),  (R, 8, False),
                (L, 24, False), (R, 24, False),
                (M, 34, False),
                (L, 45, True),  (R, 45, True),
                (L, 60, True),  (R, 60, True),
            ],
            "10": [
                (L, 8, False),  (R, 8, False),
                (M, 17, False),
                (L, 26, False), (R, 26, False),
                (L, 43, True),  (R, 43, True),
                (M, 52, True),
                (L, 61, True),  (R, 61, True),
            ],
        }
        for (x, y, flip) in layouts[rank_label]:
            draw_bitmap(px, CARD_W, CARD_H, pip, x, y, ink, flip_y=flip)

    draw_corners(px, suit_name, rank_label)
    apply_card_frame(px)
    return px


def make_court_card(suit_name, rank_label):
    px = [CARD_BG] * (CARD_W * CARD_H)
    theme = SUIT_THEMES[suit_name]

    art = ART_KING if rank_label == "K" else (ART_QUEEN if rank_label == "D" else ART_JACK)

    cmap = {
        ".": CARD_BG, "K": 0, "W": 8,
        "S": 15, "s": 5,
        "H": theme["H"], "h": theme["h"],
        "Y": 7, "O": 6,
        "P": theme["P"], "p": theme["p"],
        "Q": theme["Q"], "q": theme["q"],
        "R": 10, "r": 11,
        "G": 14, "g": 4,
    }

    # Inner portrait frame box: x=11..43 (33px), y=10..68 (59px)
    fx0, fy0, fx1, fy1 = 11, 10, 43, 68
    for x in range(fx0, fx1 + 1):
        px[fy0 * CARD_W + x] = 6  # Gold frame border
        px[fy1 * CARD_W + x] = 6
    for y in range(fy0, fy1 + 1):
        px[y * CARD_W + fx0] = 6
        px[y * CARD_W + fx1] = 6

    # Render 31x57 crisp pixel-art court figure inside frame (x=12..42, y=11..67)
    for gy, row in enumerate(art):
        for gx, ch in enumerate(row):
            px[(fy0 + 1 + gy) * CARD_W + (fx0 + 1 + gx)] = cmap[ch]

    draw_corners(px, suit_name, rank_label)
    apply_card_frame(px)
    return px


def make_card_back():
    """Clean, classic royal-blue ornate Skatblatt card back (zero noise!)."""
    px = [8] * (CARD_W * CARD_H)
    # Royal-blue inner panel (x=4..50, y=4..74)
    for y in range(4, 75):
        for x in range(4, 51):
            px[y * CARD_W + x] = 12
    # Crisp white inner border frame
    for x in range(6, 49):
        px[6 * CARD_W + x] = 8
        px[72 * CARD_W + x] = 8
    for y in range(6, 73):
        px[y * CARD_W + 6] = 8
        px[y * CARD_W + 48] = 8
    # Classic diamond lattice pattern inside (x=8..46, y=8..70)
    for y in range(8, 71):
        for x in range(8, 47):
            dx = (x - 8) % 6
            dy = (y - 8) % 6
            if (dx + dy) % 6 == 3 or (dx - dy) % 6 == 3:
                px[y * CARD_W + x] = 13  # Sky blue lattice lines
            elif dx == 3 and dy == 3:
                px[y * CARD_W + x] = 8   # Crisp white diamond center dot
    # Center medallion diamond
    cx, cy = 27, 39
    for dy in range(-7, 8):
        for dx in range(-7, 8):
            m = abs(dx) + abs(dy)
            if m == 7:
                px[(cy + dy) * CARD_W + (cx + dx)] = 8
            elif m == 6:
                px[(cy + dy) * CARD_W + (cx + dx)] = 6
            elif m < 6:
                px[(cy + dy) * CARD_W + (cx + dx)] = 12 if (m % 2 == 0) else 13
    apply_card_frame(px, is_cover=True)
    return px


# ============================================================================
# ALTENBURGER DEUTSCHES BLATT (Eichel, Gruen/Laub, Herz, Schellen)
# Multi-color pixel-art pips using our 16-color SMS BG palette:
#   '.' = transparent (keep bg)
#   'K' = Black (0), 'D' = Dark Green (1), 'G' = Spruce Green (3)
#   'W' = Dark Wood Brown (4), 'T' = Warm Tan (5), 'O' = Gold (6), 'Y' = Yellow (7)
#   'H' = White highlight (8), 'R' = Bright Red (10), 'r' = Deep Red (11)
# ============================================================================
DE_PIP_CMAP = {
    "K": 0, "D": 1, "G": 3, "W": 4, "T": 5, "O": 6, "Y": 7, "H": 8, "R": 10, "r": 11,
}

DE_SMALL_PIPS = {
    # Schellen (golden round bell with red equatorial band & dark slit)
    "diamond": [
        "..OOO..",
        ".OYHYO.",
        "OYYRYYO",
        "ORRRRR0".replace("0", "O"),
        "OOKKKOO",
        ".OOKOO.",
        "..OOO..",
    ],
    # Herz (rich red Altenburger heart)
    "heart": [
        ".RR.RR.",
        "RRHRRRR",
        "RRRRRRR",
        "RRRRRRr",
        ".RRRRr.",
        "..RRr..",
        "...r...",
    ],
    # Gruen / Laub (pointed green linden leaf with stem)
    "spade": [
        "...G...",
        "..GDG..",
        ".GGDGG.",
        "GGGAGGG".replace("A", "D"),
        "GGGDGGG",
        ".GGDGG.",
        "...D...",
    ],
    # Eichel (acorn: dark brown cap + golden nut + black outline)
    "club": [
        "...W...",
        ".WWKWW.",
        "WWKWWKW",
        ".KOOOK.",
        ".KOOTK.",
        "..KOK..",
        "...K...",
    ],
}

DE_MED_PIPS = {
    # 9x10 Schelle (Altenburger Bell)
    "diamond": [
        "...KKK...",
        "..KOOOK..",
        ".KOYHYOK.",
        "KOYYOYYOK",
        "KRRRRRRRK",
        "KOOOKOOOK",
        "KOOOKOOOK",
        ".KOOOOOK.",
        "..KOOOK..",
        "...KKK...",
    ],
    # 9x10 Altenburger Herz
    "heart": [
        ".KKK.KKK.",
        "KRRRKRRRK",
        "KRHRRRRRK",
        "KRRRRRRrK",
        "KRRRRRRrK",
        ".KRRRRrK.",
        "..KRRrK..",
        "...KrK...",
        "....K....",
        ".........",
    ],
    # 9x10 Altenburger Gruen (Laubblatt)
    "spade": [
        "....K....",
        "...KGK...",
        "..KGDGK..",
        ".KGGDGKK.".replace("KK", "GK"),
        "KGGGDGGGK",
        "KGGGDGGGK",
        "KGGGDGGGK",
        ".KGGDGGK.",
        "..KKDKK..",
        "....D....",
    ],
    # 9x10 Altenburger Eichel (Acorn)
    "club": [
        "....K....",
        "..KWWWK..",
        ".KWKWKWK.",
        "KWWKWWKWK",
        "KKKKKKKKK",
        ".KOTOOOK.",
        ".KOTOOOK.",
        ".KOOOOOK.",
        "..KOOOK..",
        "...KKK...",
    ],
}

DE_ACE_PIPS = {
    # 15x17 bold Altenburger Schelle
    "diamond": [
        ".....KKKKK.....",
        "...KKOOOOOKK...",
        "..KOYYHHHYYOK..",
        ".KOYHYYYYYYYOK.",
        ".KOYHYYYYYYYOK.",
        "KOYYYYYYYYYYYOK",
        "KRRRRRRRRRRRRRK",
        "KrrRRRRRRRRRrrK",
        "KOOOOOKKKOOOOOK",
        "KOOOOOKKKOOOOOK",
        "KOOOOOKKKOOOOOK",
        ".KOOOOOKOOOOOK.",
        ".KOOOOOOOOOOOK.",
        "..KOOOOOOOOOK..",
        "...KKOOOOOKK...",
        ".....KKKKK.....",
        "...............",
    ],
    # 15x17 bold Altenburger Herz
    "heart": [
        "..KKKK...KKKK..",
        ".KRRRRK.KRRRRK.",
        "KRRHHRRKRRRRRRK",
        "KRRHHRRRRRRRRRK",
        "KRRRRRRRRRRRRrK",
        "KRRRRRRRRRRRRrK",
        "KRRRRRRRRRRRRrK",
        ".KRRRRRRRRRRrK.",
        ".KRRRRRRRRRRrK.",
        "..KRRRRRRRRrK..",
        "...KRRRRRRrK...",
        "....KRRRRrK....",
        ".....KRRrK.....",
        "......KrK......",
        ".......K.......",
        "...............",
        "...............",
    ],
    # 15x17 bold Altenburger Gruen (Laubblatt)
    "spade": [
        ".......K.......",
        "......KGK......",
        ".....KGGGK.....",
        "....KGGDGGK....",
        "...KGGGDGGGK...",
        "..KGGGGDGGGGK..",
        ".KGGDGGDGGDGGK.",
        "KGGGGGGDGGGGGGK",
        "KGGGGGGDGGGGGGK",
        "KGGGDGGDGGDGGGK",
        "KGGGGGGDGGGGGGK",
        ".KGGGGGDGGGGGK.",
        "..KGGGGDGGGGK..",
        "...KKKGDGKKK...",
        "......KDK......",
        "......KDK......",
        ".......K.......",
    ],
    # 15x17 bold Altenburger Eichel (Acorn)
    "club": [
        "......KKK......",
        "......KWK......",
        "...KKKWWWKKK...",
        "..KWKWKWKWKWK..",
        ".KWKWKWKWKWKWK.",
        "KWWKWKWKWKWKWWK",
        "KWWWWWWWWWWWWWK",
        "KKKKKKKKKKKKKKK",
        ".KOOTOOOOOOOOK.",
        ".KOOTOOOOOOOOK.",
        ".KOOTOOOOOOOOK.",
        ".KOOOOOOOOOOOK.",
        "..KOOOOOOOOOK..",
        "..KOOOOOOOOOK..",
        "...KOOOOOOOK...",
        "....KKOOOKK....",
        "......KKK......",
    ],
}

DE_LARGE_PIP_16 = {
    # 16x16 Schelle (gold bell w/ red stripe & dark slit on white paper)
    "diamond": [
        "................",
        ".....KKKKKK.....",
        "...KKOOOOOOKK...",
        "..KOYHYYYYYYOK..",
        ".KOYHYYYYYYYYOK.",
        ".KYYYYYYYYYYYYK.",
        ".KRRRRRRRRRRRRK.",
        ".KrrRRRRRRRRrrK.",
        ".KOOOOOKKOOOOOK.",
        ".KOOOOOKKOOOOOK.",
        ".KOOOOOKKOOOOOK.",
        "..KOOOOOOOOOOK..",
        "...KKOOOOOOKK...",
        ".....KKKKKK.....",
        "................",
        "................",
    ],
    # 16x16 Herz (rich Altenburger crimson heart)
    "heart": [
        "................",
        "..KKKK....KKKK..",
        ".KRRRRK..KRRRRK.",
        "KRRHHRRKKRRRRRRK",
        "KRRHRRRRRRRRRRrK",
        "KRRRRRRRRRRRRRrK",
        "KRRRRRRRRRRRRRrK",
        ".KRRRRRRRRRRRrK.",
        "..KRRRRRRRRRrK..",
        "...KRRRRRRRrK...",
        "....KRRRRRrK....",
        ".....KRRRrK.....",
        "......KRrK......",
        ".......KK.......",
        "................",
        "................",
    ],
    # 16x16 Gruen / Laub (lush green Altenburger leaf with dark vein & stem)
    "spade": [
        "................",
        ".......KK.......",
        "......KGGK......",
        ".....KGGDGK.....",
        "....KGGGDGGK....",
        "...KGGGGDGGGK...",
        "..KGGDGGDGDGGK..",
        ".KGGGGGGDGGGGGK.",
        ".KGGGGGGDGGGGGK.",
        ".KGGGDGGDGGDGGK.",
        "..KGGGGGDGGGGK..",
        "...KKGGGDGGKK...",
        "......KDDK......",
        "......KDDK......",
        ".......KK.......",
        "................",
    ],
    # 16x16 Eichel (Acorn: dark brown crosshatched cap + golden-tan nut)
    "club": [
        "................",
        ".......KK.......",
        "....KKKWWKKK....",
        "..KKWKWKWKWKKK..",
        ".KWKWKWKWKWKWWK.",
        ".KWWWWWWWWWWWWK.",
        ".KKKKKKKKKKKKKK.",
        "..KOTOOOOOOOOK..",
        "..KOTOOOOOOOOK..",
        "..KOTOOOOOOOOK..",
        "..KOOOOOOOOOOK..",
        "...KOOOOOOOOK...",
        "....KOOOOOOK....",
        ".....KKOOKK.....",
        ".......KK.......",
        "................",
    ],
}


def draw_color_bitmap(px, w, h, rows, x0, y0, cmap, flip_y=False):
    rh = len(rows)
    for ry in range(rh):
        src_r = rows[rh - 1 - ry] if flip_y else rows[ry]
        py = y0 + ry
        if py < 0 or py >= h:
            continue
        for rx, ch in enumerate(src_r):
            if ch != ".":
                px_x = x0 + rx
                if 0 <= px_x < w:
                    px[py * w + px_x] = cmap[ch]


def draw_de_corners(px, suit_name, rank_label):
    ink = SUIT_INK[suit_name]
    glyph = CORNER_RANKS[rank_label]
    pip = DE_SMALL_PIPS[suit_name]
    draw_bitmap(px, CARD_W, CARD_H, glyph, 3, 3, ink)
    draw_color_bitmap(px, CARD_W, CARD_H, pip, 2, 14, DE_PIP_CMAP)
    draw_bitmap(px, CARD_W, CARD_H, glyph, 46, 66, ink)
    draw_color_bitmap(px, CARD_W, CARD_H, pip, 46, 58, DE_PIP_CMAP)


def make_de_number_card(suit_name, rank_label):
    px = [CARD_BG] * (CARD_W * CARD_H)

    if rank_label == "A":
        # Authentic Altenburger Daus: 2 bold suit emblems (top & bottom) + ornate central wreath!
        ace = DE_ACE_PIPS[suit_name]
        ox = (55 - len(ace[0])) // 2
        draw_color_bitmap(px, CARD_W, CARD_H, ace, ox, 9,  DE_PIP_CMAP, flip_y=False)
        draw_color_bitmap(px, CARD_W, CARD_H, ace, ox, 52, DE_PIP_CMAP, flip_y=True)
        # Decorative golden & green baroque scroll bar between the two emblems
        for x in range(15, 40):
            px[39 * CARD_W + x] = 6
            px[40 * CARD_W + x] = 7
        for dy in range(-5, 6):
            for dx in range(-7, 8):
                d = abs(dx) * 2 + abs(dy) * 3
                if 13 <= d <= 16:
                    px[(39 + dy) * CARD_W + (27 + dx)] = 3  # Green wreath ring
                elif d <= 6:
                    px[(39 + dy) * CARD_W + (27 + dx)] = 10 if (d <= 2) else 7
    else:
        pip = DE_MED_PIPS[suit_name]
        L, M, R = 13, 23, 32
        layouts = {
            "7": [
                (L, 9, False),  (R, 9, False),
                (M, 21, False),
                (L, 34, False), (R, 34, False),
                (L, 58, True),  (R, 58, True),
            ],
            "8": [
                (L, 9, False),  (R, 9, False),
                (M, 21, False),
                (L, 34, False), (R, 34, False),
                (M, 47, True),
                (L, 59, True),  (R, 59, True),
            ],
            "9": [
                (L, 8, False),  (R, 8, False),
                (L, 24, False), (R, 24, False),
                (M, 34, False),
                (L, 45, True),  (R, 45, True),
                (L, 60, True),  (R, 60, True),
            ],
            "10": [
                (L, 8, False),  (R, 8, False),
                (M, 17, False),
                (L, 26, False), (R, 26, False),
                (L, 43, True),  (R, 43, True),
                (M, 52, True),
                (L, 61, True),  (R, 61, True),
            ],
        }
        for (x, y, flip) in layouts[rank_label]:
            draw_color_bitmap(px, CARD_W, CARD_H, pip, x, y, DE_PIP_CMAP, flip_y=flip)

    draw_de_corners(px, suit_name, rank_label)
    apply_card_frame(px)
    return px


# ALTENBURGER OBER: Plumed Cavalier nobleman with feathered hat, mustache, cloak & rapier!
ART_OBER = [
    "...............................",
    ".............KKKKK.............",
    "...........KKRRRRRKK...........",
    ".........KKRRYRRRRRRK..........",
    "........KRRRYRRRRRRRK..........",
    "........KRRRRRRRRRRK...........",
    ".......KKKKKKKKKKKKKK..........",
    "......KPPPPPPPPPPPPPPK.........",
    ".....KPPYYYYYYYYYYYYPPK........",
    ".....KKKKKKKKKKKKKKKKKK........",
    ".........KHHHHHHHHK............",
    "........KHHSSSSSSHHK...........",
    "........KHSSKSSKSSHK...........",
    "........KHSSSSSSSSHK...........",
    "........KHSSsSSsSSHK...........",
    "........KHSSHKKHSSHK...........",
    "........KHHsHHHHsHHK...........",
    ".........KHHSSSSHHK............",
    "..........KKKKKKKK.............",
    ".........KWWWWWWWWK............",
    "........KWWKWWWWKWWK...........",
    ".......KPPPKKKKKKPPPK......KK..",
    "......KPPPPKYYYYKPPPPK....KGGK.",
    ".....KPPPPPKYOOYKPPPPPK...KGGK.",
    ".....KPPpPPKYYYYKPPpPPK...KGGK.",
    ".....KPPpPPKQQQQKPPpPPK...KGGK.",
    ".....KPPpPPKQqQQKPPpPPK...KGGK.",
    ".....KPPpPPKYYYYKPPpPPK...KGGK.",
    ".....KPPpPPKQQQQKPPpPPK...KGGK.",
    ".....KPPpPPKQqQQKPPpPPK...KGGK.",
    ".....KPPpPPKYYYYKPPpPPK...KGGK.",
    ".....KPPpPPKQQQQKPPpPPK...KGGK.",
    ".....KPPpPPKQqQQKPPpPPK...KGGK.",
    ".....KPPpPPKYYYYKPPpPPK..KYYYK.",
    ".....KPPpPPKOOOOOOKpPPK..KOOOK.",
    ".....KPPpPPKYYYYYYKpPPK...KYK..",
    ".....KPPpPPKQQQQQQKpPPK...KSK..",
    ".....KPPpPPKQqQQqQKpPPK...KSK..",
    ".....KPPpPPKQQQQQQKpPPK...KKK..",
    ".....KPPpPPKQqQQqQKpPPK........",
    ".....KPPpPPKQQQQQQKpPPK........",
    ".....KPPpPPKQqQQqQKpPPK........",
    ".....KPPpPPKQQQQQQKpPPK........",
    ".....KPPpPPKQqQQqQKpPPK........",
    ".....KPPpPPKQQQQQQKpPPK........",
    ".....KPPpPPKQqQQqQKpPPK........",
    ".....KPPpPPKQQQQQQKpPPK........",
    ".....KPPpPPKQqQQqQKpPPK........",
    ".....KPPpPPKYYYYYYKpPPK........",
    ".....KPPpPPKOOOOOOKpPPK........",
    ".....KPPPPPKKKKKKKPPPPK........",
    "......KKKKKKKKKKKKKKKK.........",
    ".......KOOOOOKKOOOOOK..........",
    ".......KYYYYYKKYYYYYK..........",
    ".......KKKKKK..KKKKKK..........",
    "...............................",
    "...............................",
]


def make_de_court_card(suit_name, rank_label):
    """Altenburger Unter (U), Ober (O), Koenig (K) with authentic high/low suit emblem placement!"""
    px = [CARD_BG] * (CARD_W * CARD_H)
    theme = SUIT_THEMES[suit_name]

    # Authentic Altenburger court figures: Koenig (King), Ober (Plumed Cavalier), Unter (Halberdier)
    art = ART_KING if rank_label == "K" else (ART_OBER if rank_label == "O" else ART_JACK)

    cmap = {
        ".": CARD_BG, "K": 0, "W": 8,
        "S": 15, "s": 5,
        "H": theme["H"], "h": theme["h"],
        "Y": 7, "O": 6,
        "P": theme["P"], "p": theme["p"],
        "Q": theme["Q"], "q": theme["q"],
        "R": 10, "r": 11,
        "G": 14, "g": 4,
    }

    # Classic Altenburger double-line wood/gold inner frame
    fx0, fy0, fx1, fy1 = 11, 10, 43, 68
    for x in range(fx0, fx1 + 1):
        px[fy0 * CARD_W + x] = 4  # Dark brown outer wood frame
        px[fy1 * CARD_W + x] = 4
    for y in range(fy0, fy1 + 1):
        px[y * CARD_W + fx0] = 4
        px[y * CARD_W + fx1] = 4

    for gy, row in enumerate(art):
        for gx, ch in enumerate(row):
            px[(fy0 + 1 + gy) * CARD_W + (fx0 + 1 + gx)] = cmap[ch]

    # Authentic Altenburger hallmark:
    # - Ober (O) & Koenig (K): suit emblem prominently placed HIGH (top-left inside frame)
    # - Unter (U): suit emblem prominently placed LOW (bottom-left inside frame)
    badge = DE_MED_PIPS[suit_name]
    if rank_label == "U":
        draw_color_bitmap(px, CARD_W, CARD_H, badge, 13, 55, DE_PIP_CMAP)
    else:
        draw_color_bitmap(px, CARD_W, CARD_H, badge, 13, 12, DE_PIP_CMAP)

    draw_de_corners(px, suit_name, rank_label)
    apply_card_frame(px)
    return px


def make_de_card_back():
    """Warm crimson & gold Altenburger tapestry card back (instantly distinct from blue Turnier back!)."""
    px = [8] * (CARD_W * CARD_H)
    for y in range(4, 75):
        for x in range(4, 51):
            px[y * CARD_W + x] = 11  # Deep crimson
    for x in range(6, 49):
        px[6 * CARD_W + x] = 6   # Gold inner frame
        px[72 * CARD_W + x] = 6
    for y in range(6, 73):
        px[y * CARD_W + 6] = 6
        px[y * CARD_W + 48] = 6
    for y in range(8, 71):
        for x in range(8, 47):
            dx = (x - 8) % 6
            dy = (y - 8) % 6
            if (dx + dy) % 6 == 3 or (dx - dy) % 6 == 3:
                px[y * CARD_W + x] = 10  # Bright crimson diamond weave
            elif dx == 3 and dy == 3:
                px[y * CARD_W + x] = 7   # Gold diamond dot
    cx, cy = 27, 39
    for dy in range(-7, 8):
        for dx in range(-7, 8):
            m = abs(dx) + abs(dy)
            if m == 7:
                px[(cy + dy) * CARD_W + (cx + dx)] = 7
            elif m == 6:
                px[(cy + dy) * CARD_W + (cx + dx)] = 8
            elif m < 6:
                px[(cy + dy) * CARD_W + (cx + dx)] = 11 if (m % 2 == 0) else 6
    apply_card_frame(px, is_cover=True)
    return px


# ============================================================================
# SMS 4bpp Tile Encoder & PNG Writer
# ============================================================================
def encode_tile_4bpp(grid_8x8):
    out = bytearray(32)
    for row in range(8):
        p0 = p1 = p2 = p3 = 0
        for col in range(8):
            c = grid_8x8[row][col] & 0x0F
            bit = 7 - col
            if c & 1:
                p0 |= 1 << bit
            if c & 2:
                p1 |= 1 << bit
            if c & 4:
                p2 |= 1 << bit
            if c & 8:
                p3 |= 1 << bit
        out[row * 4 + 0] = p0
        out[row * 4 + 1] = p1
        out[row * 4 + 2] = p2
        out[row * 4 + 3] = p3
    return bytes(out)


def image_to_sms_tiles(pixels, w, h):
    data = bytearray()
    for ty in range(h // 8):
        for tx in range(w // 8):
            grid = [
                [pixels[(ty * 8 + y) * w + (tx * 8 + x)] for x in range(8)]
                for y in range(8)
            ]
            data.extend(encode_tile_4bpp(grid))
    return bytes(data)


def write_png(path, w, h, indexed_pixels, palette_rgb):
    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            r, g, b = palette_rgb[indexed_pixels[y * w + x]]
            raw.extend((r, g, b))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", ihdr)
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 6))
    png += chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)


# ============================================================================
# Compact Font + Opponent Card Backs + Clean Large Hand Cards + Dialog Borders
# ============================================================================
FONT_CHARS = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:+-/!?().*<>"

FONT_8X8 = {
    " ": [0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00],
    "!": [0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00],
    "(": [0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00],
    ")": [0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00],
    "*": [0x00, 0x24, 0x18, 0x7E, 0x18, 0x24, 0x00, 0x00],
    "+": [0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00],
    "-": [0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00],
    ".": [0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00],
    "/": [0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x00, 0x00],
    "0": [0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00],
    "1": [0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00],
    "2": [0x3C, 0x66, 0x06, 0x1C, 0x30, 0x60, 0x7E, 0x00],
    "3": [0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00],
    "4": [0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00],
    "5": [0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00],
    "6": [0x3C, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x3C, 0x00],
    "7": [0x7E, 0x66, 0x0C, 0x18, 0x18, 0x18, 0x18, 0x00],
    "8": [0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00],
    "9": [0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00],
    ":": [0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00],
    "<": [0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x00],
    ">": [0x30, 0x18, 0x0C, 0x06, 0x0C, 0x18, 0x30, 0x00],
    "?": [0x3C, 0x66, 0x06, 0x1C, 0x18, 0x00, 0x18, 0x00],
    "A": [0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00],
    "B": [0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00],
    "C": [0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00],
    "D": [0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00],
    "E": [0x7E, 0x60, 0x60, 0x78, 0x60, 0x60, 0x7E, 0x00],
    "F": [0x7E, 0x60, 0x60, 0x78, 0x60, 0x60, 0x60, 0x00],
    "G": [0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00],
    "H": [0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00],
    "I": [0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00],
    "J": [0x1E, 0x0C, 0x0C, 0x0C, 0x6C, 0x6C, 0x38, 0x00],
    "K": [0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00],
    "L": [0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x00],
    "M": [0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63, 0x00],
    "N": [0x66, 0x76, 0x7E, 0x7E, 0x6E, 0x66, 0x66, 0x00],
    "O": [0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00],
    "P": [0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00],
    "Q": [0x3C, 0x66, 0x66, 0x66, 0x6A, 0x6C, 0x36, 0x00],
    "R": [0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x00],
    "S": [0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00],
    "T": [0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00],
    "U": [0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00],
    "V": [0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00],
    "W": [0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00],
    "X": [0x66, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x66, 0x00],
    "Y": [0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x00],
    "Z": [0x7E, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x7E, 0x00],
}

LARGE_PIP_16 = {
    # Concave Turnierbild Karo (Rich Gold-Yellow 'O' = #FFAA00, crisp on white & gray!)
    "diamond": [
        "................",
        "........O.......",
        "........O.......",
        ".......OOO......",
        "......OOOOO.....",
        ".....OOYOOOO....",
        "....OOYYYOOO....",
        "..OOOYYYYYOOOO..",
        "..OOOYYYYYOOOO..",
        "....OOYYYOOO....",
        ".....OOYOOOO....",
        "......OOOOO.....",
        ".......OOO......",
        "........O.......",
        "........O.......",
        "................",
    ],
    # Bright Red Herz
    "heart": [
        "................",
        "................",
        "...RRR....RRR...",
        "..RRRRR..RRRRR..",
        "..RRRRRRRRRRRR..",
        "..RRRRRRRRRRRR..",
        "..RRRRRRRRRRRR..",
        "...RRRRRRRRRR...",
        "....RRRRRRRR....",
        ".....RRRRRR.....",
        "......RRRR......",
        ".......RR.......",
        "................",
        "................",
        "................",
        "................",
    ],
    # Tournament Green Pik ('G')
    "spade": [
        "................",
        "........G.......",
        ".......GGG......",
        "......GGGGG.....",
        ".....GGGGGGG....",
        "....GGGGGGGGG...",
        "...GGGGGGGGGGG..",
        "..GGGGGGGGGGGGG.",
        "..GGGGGGGGGGGGG.",
        "..GGGGGGGGGGGGG.",
        "...GGGG.G.GGGG..",
        ".......GGG......",
        "......GGGGG.....",
        ".....GGGGGGG....",
        "................",
        "................",
    ],
    # Classic Black Kreuz ('K')
    "club": [
        "................",
        "......KKKKK.....",
        ".....KKKKKKK....",
        ".....KKKKKKK....",
        "......KKKKK.....",
        ".......KKK......",
        "...KKKK.K.KKKK..",
        "..KKKKKKKKKKKKK.",
        "..KKKKKKKKKKKKK.",
        "..KKKKKKKKKKKKK.",
        "...KKKK.K.KKKK..",
        ".......KKK......",
        "......KKKKK.....",
        ".....KKKKKKK....",
        "................",
        "................",
    ],
}

HAND_RANKS = {
    "7":  ["111111", "000011", "000110", "001100", "011000", "011000", "011000"],
    "8":  ["011110", "110011", "110011", "011110", "110011", "110011", "011110"],
    "9":  ["011110", "110011", "110011", "011111", "000011", "110011", "011110"],
    "10": ["100110", "101001", "101001", "101001", "101001", "101001", "100110"],
    "B":  ["111110", "110011", "110011", "111110", "110011", "110011", "111110"],
    "D":  ["111100", "110110", "110011", "110011", "110011", "110110", "111100"],
    "K":  ["110011", "110110", "111100", "111000", "111100", "110110", "110011"],
    "A":  ["001100", "011110", "110011", "111111", "110011", "110011", "110011"],
    "U":  ["110011", "110011", "110011", "110011", "110011", "110011", "011110"],
    "O":  ["011110", "110011", "110011", "110011", "110011", "110011", "011110"],
}


def make_grid(lines, cmap):
    return [[cmap[ch] for ch in line] for line in lines]


def build_ui_tiles(german=False):
    tiles = []
    grids = []

    def add_tile(grid):
        idx = len(tiles)
        tiles.append(encode_tile_4bpp(grid))
        grids.append(grid)
        return idx

    names = {}

    for ch in FONT_CHARS:
        bits = FONT_8X8[ch]
        grid = [[1] * 8 for _ in range(8)]
        for r in range(8):
            for c in range(8):
                if bits[r] & (0x80 >> c):
                    grid[r][c] = 8
                    if r + 1 < 8 and not (bits[r + 1] & (0x80 >> c)):
                        grid[r + 1][c] = 0
        add_tile(grid)

    names["FONT_COUNT"] = len(FONT_CHARS)

    names["TILE_FELT"] = add_tile([[2] * 8 for _ in range(8)])

    names["TILE_BAR_BG"] = add_tile([[1] * 8 for _ in range(8)])

    # HUD suit icons on Dark Green (1)
    cmap_hud = {".": 1, "R": 10, "W": 8, "Y": 7, "O": 6, "G": 3, "B": 4, "K": 0}
    names["TILE_HUD_SUIT_BASE"] = len(tiles)
    hud_arts = (
        # German Altenburger HUD icons: Schelle, Herz, Gruen, Eichel
        (
            [
                "..YYY...",
                ".YOOOY..",
                "YORRROY.",
                "YORRROY.",
                "YOKKKOY.",
                ".YOOOY..",
                "..YYY...",
                "........",
            ],
            [
                "........",
                ".RR.RR..",
                "RRRRRRR.",
                "RRRRRRR.",
                ".RRRRR..",
                "..RRR...",
                "...R....",
                "........",
            ],
            [
                "...G....",
                "..GGG...",
                ".GGYGG..",
                "GGGGGGG.",
                "GGGGGGG.",
                ".GGYGG..",
                "...G....",
                "........",
            ],
            [
                "...W....",
                ".WWWWW..",
                "WWWWWWW.",
                ".OOOOO..",
                ".OYYOO..",
                "..OOO...",
                "...O....",
                "........",
            ],
        )
        if german else
        # 4-Color Skat-Turnierbild HUD icons: Karo, Herz, Pik, Kreuz
        (
            [
                "...Y....",
                "...Y....",
                "..YYY...",
                "YYYYYYY.",
                "..YYY...",
                "...Y....",
                "...Y....",
                "........",
            ],
            [
                "........",
                ".RR.RR..",
                "RRRRRRR.",
                "RRRRRRR.",
                ".RRRRR..",
                "..RRR...",
                "...R....",
                "........",
            ],
            [
                "...G....",
                "..GGG...",
                ".GGGGG..",
                "GGGGGGG.",
                "GG.G.GG.",
                "...G....",
                "..GGG...",
                "........",
            ],
            [
                "..WWW...",
                "..WWW...",
                "...W....",
                "WW.W.WW.",
                "WWWWWWW.",
                "WW.W.WW.",
                "...W....",
                "..WWW...",
            ],
        )
    )
    for art in hud_arts:
        add_tile(make_grid(art, cmap_hud))

    # Opponent card-back fan tiles (royal blue for Turnier, warm crimson/gold for Altenburger!)
    if german:
        cmap_back = {"G": 2, "D": 1, "K": 0, "W": 8, "B": 11, "L": 6, "S": 9}
    else:
        cmap_back = {"G": 2, "D": 1, "K": 0, "W": 8, "B": 12, "L": 13, "S": 9}
    names["TILE_OPP_TOP_L"] = add_tile(make_grid([
        "GKKKKKKK", "KWWWWWWW", "KWBBBBBB", "KWBLBBLB",
        "KWBBLBBL", "KWBBBBBB", "KWBLBBLB", "KWBBLBBL",
    ], cmap_back))
    names["TILE_OPP_TOP_M"] = add_tile(make_grid([
        "KKKKKKKK", "WWWWWWWW", "BBBBBBBB", "BLBBLBBL",
        "BBLBBLBB", "BBBBBBBB", "BLBBLBBL", "BBLBBLBB",
    ], cmap_back))
    names["TILE_OPP_TOP_R"] = add_tile(make_grid([
        "KKKKKKGG", "WWWWWKDG", "BBBBWKDG", "BLBBWKDG",
        "BBLBWKDG", "BBBBWKDG", "BLBBWKDG", "BBLBWKDG",
    ], cmap_back))
    names["TILE_OPP_BOT_L"] = add_tile(make_grid([
        "KWBBBBBB", "KWBLBBLB", "KWBBLBBL", "KWBBBBBB",
        "KWWWWWWW", "KSSSSSSS", "GKKKKKKK", "GGDDDDDD",
    ], cmap_back))
    names["TILE_OPP_BOT_M"] = add_tile(make_grid([
        "BBBBBBBB", "BLBBLBBL", "BBLBBLBB", "BBBBBBBB",
        "WWWWWWWW", "SSSSSSSS", "KKKKKKKK", "DDDDDDDD",
    ], cmap_back))
    names["TILE_OPP_BOT_R"] = add_tile(make_grid([
        "BBBBWKDG", "BLBBWKDG", "BBLBWKDG", "BBBBWKDG",
        "WWWWWKDG", "SSSSWKDG", "KKKKKDDG", "DDDDDDGG",
    ], cmap_back))

    cmap_card = {"K": 0, "W": CARD_BG, "R": 10, "G": 2, "Y": 7, "O": 6, "B": 12, "S": 14, ".": CARD_BG}

    names["TILE_HAND_SUIT_BASE"] = len(tiles)
    for art in (
        ["KWWWWWWW", "KWWWYWWW", "KWWYYYWW", "KWYYYYYW", "KWWYYYWW", "KWWWYWWW", "KWWWWWWW", "KWWWWWWW"],
        ["KWWWWWWW", "KWRRWRRW", "KRRRRRRR", "KRRRRRRR", "KWRRRRRW", "KWWRRRWW", "KWWWRWWW", "KWWWWWWW"],
        ["KWWWWWWW", "KWWWKWWW", "KWWKKKWW", "KWKKKKKW", "KWKKKKKW", "KWWWKWWW", "KWWKKKWW", "KWWWWWWW"],
        ["KWWWWWWW", "KWWKKKWW", "KWWKKKWW", "KWKKWKKW", "KWKKKKKW", "KWWWKWWW", "KWWKKKWW", "KWWWWWWW"],
    ):
        add_tile(make_grid(art, cmap_card))

    # Crisp 16x16 suit pips on white card paper (CARD_BG = 9)
    pip16_cmap = {
        ".": CARD_BG, "O": 6, "Y": 7, "R": 10, "r": 11, "G": 3, "D": 1,
        "K": 0, "W": 4, "T": 5, "H": 8,
    }
    pip16_src = DE_LARGE_PIP_16 if german else LARGE_PIP_16
    names["TILE_BIG_PIP_BASE"] = len(tiles)
    for sname in ("diamond", "heart", "spade", "club"):
        art16 = pip16_src[sname]
        for ty in range(2):
            for tx in range(2):
                grid = [[CARD_BG] * 8 for _ in range(8)]
                for y in range(8):
                    for x in range(8):
                        grid[y][x] = pip16_cmap[art16[ty * 8 + y][tx * 8 + x]]
                if tx == 0:
                    for y in range(8):
                        grid[y][0] = 0
                add_tile(grid)

    # Top-right quadrant of 16x16 suit pip WITH crisp right card border (for raised 12-card hand!)
    names["TILE_BIG_PIP_TR_BASE"] = len(tiles)
    for sname in ("diamond", "heart", "spade", "club"):
        art16 = pip16_src[sname]
        grid = [[CARD_BG] * 8 for _ in range(8)]
        for y in range(8):
            for x in range(8):
                grid[y][x] = pip16_cmap[art16[y][8 + x]]
            grid[y][7] = 0  # Crisp 1px right card border (never clips suit pixels!)
        add_tile(grid)

    # 4 crisp 8x8 suit tiles with top black card border (for open OUVERT opponent hand!)
    open_cmap = {".": CARD_BG, "K": 0, "G": 3, "D": 1, "R": 10, "O": 6, "Y": 7, "W": 4}
    names["TILE_OPEN_SUIT_BASE"] = len(tiles)
    open_arts = (
        # German Altenburger 8x8 open icons: Schelle, Herz, Gruen, Eichel
        (
            [
                "KKKKKKKK",
                "..OOOO..",
                ".OYYYYO.",
                ".ORRRRO.",
                ".OOKKOO.",
                ".OOKKOO.",
                "..OOOO..",
                "........",
            ],
            [
                "KKKKKKKK",
                "........",
                "..RR.RR.",
                ".RRRRRRR",
                ".RRRRRRR",
                "..RRRRR.",
                "...RRR..",
                "....R...",
            ],
            [
                "KKKKKKKK",
                "....G...",
                "...GDG..",
                "..GGDGG.",
                ".GGGDGGG",
                "..GGDGG.",
                "....D...",
                "....D...",
            ],
            [
                "KKKKKKKK",
                "....W...",
                "..WWKWW.",
                ".WWKWWKW",
                "..KOOOK.",
                "..KOOOK.",
                "...KOK..",
                "....K...",
            ],
        )
        if german else
        (
            [
                "KKKKKKKK",
                "....O...",
                "...OOO..",
                "..OOYOO.",
                ".OOYYYOO",
                "..OOYOO.",
                "...OOO..",
                "....O...",
            ],
            [
                "KKKKKKKK",
                "........",
                "..RR.RR.",
                ".RRRRRRR",
                ".RRRRRRR",
                "..RRRRR.",
                "...RRR..",
                "....R...",
            ],
            [
                "KKKKKKKK",
                "....G...",
                "...GGG..",
                "..GGGGG.",
                ".GGGGGGG",
                ".GG.G.GG",
                "....G...",
                "...GGG..",
            ],
            [
                "KKKKKKKK",
                "...KKK..",
                "...KKK..",
                ".KK.K.KK",
                ".KKKKKKK",
                ".KK.K.KK",
                "....K...",
                "...KKK..",
            ],
        )
    )
    for art in open_arts:
        add_tile(make_grid(art, open_cmap))

    # Hand-card ranks on white paper (CARD_BG = 9):
    # Turnier: 7, 8, 9, D, K, 10, A, B  |  Deutsch: 7, 8, 9, O, K, 10, A, U
    rank_order = ["7", "8", "9", "O", "K", "10", "A", "U"] if german else ["7", "8", "9", "D", "K", "10", "A", "B"]
    names["TILE_HAND_RANK_BASE"] = len(tiles)
    for ink in (6, 10, 3, 0):
        for rname in rank_order:
            grid = [[CARD_BG] * 8 for _ in range(8)]
            for x in range(8):
                grid[0][x] = 0
            for y in range(8):
                grid[y][0] = 0
            grid[0][0] = 2
            g = HAND_RANKS[rname]
            for gy in range(7):
                for gx in range(6):
                    if g[gy][gx] == "1":
                        grid[1 + gy][2 + gx] = ink
            add_tile(grid)

    names["TILE_HC_TOPM"] = add_tile([[0] * 8] + [[CARD_BG] * 8 for _ in range(7)])
    g = [[0] * 8] + [[CARD_BG] * 6 + [14, 0] for _ in range(7)]
    g[0][7] = 2
    names["TILE_HC_TOPR"] = add_tile(g)

    names["TILE_HC_MIDL"] = add_tile([[0] + [CARD_BG] * 7 for _ in range(8)])
    names["TILE_HC_MIDM"] = add_tile([[CARD_BG] * 8 for _ in range(8)])
    names["TILE_HC_MIDR"] = add_tile([[CARD_BG] * 6 + [14, 0] for _ in range(8)])

    g = [[0] + [CARD_BG] * 7 for _ in range(6)] + [[0] + [14] * 7, [2] + [0] * 7]
    names["TILE_HC_BOTL"] = add_tile(g)
    g = [[CARD_BG] * 8 for _ in range(6)] + [[14] * 8, [0] * 8]
    names["TILE_HC_BOTM"] = add_tile(g)
    g = [[CARD_BG] * 6 + [14, 0] for _ in range(6)] + [[14] * 7 + [0], [0] * 7 + [2]]
    names["TILE_HC_BOTR"] = add_tile(g)

    # Floating Overlay Dialog Box border tiles (gold/wood border over dark green)
    cmap_dlg = {"G": 2, "D": 1, "K": 0, "O": 6, "Y": 7, "W": 4}
    names["TILE_DLG_TL"] = add_tile(make_grid([
        "GGKKKKKK", "GKOOOOOO", "GKOYWWWW", "GKOWKKKK",
        "GKOWKDDD", "GKOWKDDD", "GKOWKDDD", "GKOWKDDD",
    ], cmap_dlg))
    names["TILE_DLG_T"] = add_tile(make_grid([
        "KKKKKKKK", "OOOOOOOO", "WWWWWWWW", "KKKKKKKK",
        "DDDDDDDD", "DDDDDDDD", "DDDDDDDD", "DDDDDDDD",
    ], cmap_dlg))
    names["TILE_DLG_TR"] = add_tile(make_grid([
        "KKKKKKGG", "OOOOOOKG", "WWWWYOKG", "KKKKWOKG",
        "DDDKWOKG", "DDDKWOKG", "DDDKWOKG", "DDDKWOKG",
    ], cmap_dlg))
    names["TILE_DLG_L"] = add_tile(make_grid(["GKOWKDDD"] * 8, cmap_dlg))
    names["TILE_DLG_R"] = add_tile(make_grid(["DDDKWOKD"] * 8, cmap_dlg))
    names["TILE_DLG_BL"] = add_tile(make_grid([
        "GKOWKDDD", "GKOWKDDD", "GKOWKDDD", "GKOWKKKK",
        "GKOYWWWW", "GKOOOOOO", "GGKKKKKK", "GGGDDDDD",
    ], cmap_dlg))
    names["TILE_DLG_B"] = add_tile(make_grid([
        "DDDDDDDD", "DDDDDDDD", "DDDDDDDD", "KKKKKKKK",
        "WWWWWWWW", "OOOOOOOO", "KKKKKKKK", "DDDDDDDD",
    ], cmap_dlg))
    names["TILE_DLG_BR"] = add_tile(make_grid([
        "DDDKWOKD", "DDDKWOKD", "DDDKWOKD", "KKKKWOKD",
        "WWWWYOKD", "OOOOOOKD", "KKKKKKDD", "DDDDDDDG",
    ], cmap_dlg))

    names["TILE_HC_TRUMP"] = add_tile(make_grid([
        "KKKKKKKK", "WWWWOWWW", "WWWYYYWW", "WWYYYYYW",
        "WWWYYYWW", "WWOWWWOW", "WWWWWWWW", "WWWWWWWW",
    ], cmap_card))

    names["TILE_HC_MARK"] = add_tile(make_grid([
        "KWWWWWWW", "KWWWWWWR", "KWWWWWRR", "KWRWWWRW",
        "KWRRWRWW", "KWWRRRWW", "KWWWRWWW", "KWWWWWWW",
    ], cmap_card))

    cmap_felt = {".": 2, "O": 6, "Y": 7, "R": 10, "K": 0}
    names["TILE_SOLO_CROWN"] = add_tile(make_grid([
        "........", ".Y.YY.Y.", ".Y.YY.Y.", ".YYYYYY.",
        ".YRYRYR.", ".OOOOOO.", ".KKKKKK.", "........",
    ], cmap_felt))

    names["TILE_SLOT_TL"] = add_tile([
        [1, 1, 1, 1, 2, 1, 1, 2],
        [1, 2, 2, 2, 2, 2, 2, 2],
        [1, 2, 2, 2, 2, 2, 2, 2],
        [1, 2, 2, 2, 2, 2, 2, 2],
        [2, 2, 2, 2, 2, 2, 2, 2],
        [1, 2, 2, 2, 2, 2, 2, 2],
        [1, 2, 2, 2, 2, 2, 2, 2],
        [2, 2, 2, 2, 2, 2, 2, 2],
    ])

    # Active-turn bright golden slot corner (clearly shows whose turn it is!)
    names["TILE_SLOT_ACT_TL"] = add_tile([
        [7, 7, 7, 7, 7, 6, 2, 7],
        [7, 6, 6, 6, 2, 2, 2, 2],
        [7, 6, 2, 2, 2, 2, 2, 2],
        [7, 6, 2, 2, 2, 2, 2, 2],
        [7, 2, 2, 2, 2, 2, 2, 2],
        [6, 2, 2, 2, 2, 2, 2, 2],
        [2, 2, 2, 2, 2, 2, 2, 2],
        [7, 2, 2, 2, 2, 2, 2, 2],
    ])

    cmap_spr = {".": 0, "G": 6, "W": 15, "R": 11}
    names["SPR_CURSOR_DOWN"] = add_tile(make_grid([
        "..GGGG..", "..GWWG..", "..GWWG..", "GGWWWWGG",
        ".GWWWWG.", "..GWWG..", "...GG...", "........",
    ], cmap_spr))
    names["SPR_CURSOR_RIGHT"] = add_tile(make_grid([
        ".GG.....", ".GWG....", ".GWWG...", ".GWWWG..",
        ".GWWG...", ".GWG....", ".GG.....", "........",
    ], cmap_spr))
    names["SPR_CURSOR_LEFT"] = add_tile(make_grid([
        ".....GG.", "....GWG.", "...GWWG.", "..GWWWG.",
        "...GWWG.", "....GWG.", ".....GG.", "........",
    ], cmap_spr))

    assert len(tiles) <= 168, f"Too many UI tiles ({len(tiles)} > 168)!"
    return tiles, names, grids


def format_c_array(name, data, per_line=16):
    lines = [f"const unsigned char {name}[{len(data)}] = {{"]
    for i in range(0, len(data), per_line):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + per_line])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def sms_rgb_byte(r2, g2, b2):
    return (r2 & 3) | ((g2 & 3) << 2) | ((b2 & 3) << 4)


def main():
    root_dir = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    src_dir = os.path.join(root_dir, "src")
    os.makedirs(src_dir, exist_ok=True)

    suits = [
        ("diamond", "KARO"),
        ("heart", "HERZ"),
        ("spade", "PIK"),
        ("club", "KREUZ"),
    ]
    ranks = ["7", "8", "9", "D", "K", "10", "A", "B"]

    all_card_images = []
    all_card_tiles = []

    print(f"Generating 32 crisp pixel-art {CARD_W}x{CARD_H} Skatblatt cards + card back...")
    for s_en, s_de in suits:
        for r_de in ranks:
            if r_de in ("B", "D", "K"):
                px = make_court_card(s_en, r_de)
            else:
                px = make_number_card(s_en, r_de)
            all_card_images.append((f"{s_de}_{r_de}", px))
            all_card_tiles.append(image_to_sms_tiles(px, CARD_W, CARD_H))

    cover_px = make_card_back()
    all_card_images.append(("COVER", cover_px))
    all_card_tiles.append(image_to_sms_tiles(cover_px, CARD_W, CARD_H))

    # Second Deck: Altenburger Deutsches Blatt (Schellen, Herz, Gruen, Eichel) -> Banks 8..12!
    de_ranks = ["7", "8", "9", "O", "K", "10", "A", "U"]
    de_card_images = []
    de_card_tiles = []
    print(f"Generating 32 Altenburger Deutsches Blatt {CARD_W}x{CARD_H} cards + card back...")
    for s_en, s_de in suits:
        for r_de in de_ranks:
            if r_de in ("U", "O", "K"):
                px = make_de_court_card(s_en, r_de)
            else:
                px = make_de_number_card(s_en, r_de)
            de_card_images.append((f"DE_{s_de}_{r_de}", px))
            de_card_tiles.append(image_to_sms_tiles(px, CARD_W, CARD_H))

    de_cover_px = make_de_card_back()
    de_card_images.append(("DE_COVER", de_cover_px))
    de_card_tiles.append(image_to_sms_tiles(de_cover_px, CARD_W, CARD_H))

    num_banks = (len(all_card_tiles) + CARDS_PER_BANK - 1) // CARDS_PER_BANK
    bank_sizes = []
    for b_idx in range(num_banks):
        bank_num = 2 + b_idx
        start = b_idx * CARDS_PER_BANK
        end = min(len(all_card_tiles), start + CARDS_PER_BANK)
        blob = b"".join(all_card_tiles[start:end])
        bank_sizes.append((bank_num, len(blob)))
        with open(os.path.join(src_dir, f"bank{bank_num}_cards.c"), "w", encoding="ascii") as f:
            f.write(f"/* Auto-generated {CARD_W}x{CARD_H} Turnierbild cards {start}..{end - 1} (ROM Bank {bank_num}) */\n\n")
            f.write(format_c_array(f"card_tiles_bank{bank_num}", blob))
            f.write("\n")

    de_bank_sizes = []
    for b_idx in range(num_banks):
        bank_num = 8 + b_idx
        start = b_idx * CARDS_PER_BANK
        end = min(len(de_card_tiles), start + CARDS_PER_BANK)
        blob = b"".join(de_card_tiles[start:end])
        de_bank_sizes.append((bank_num, len(blob)))
        with open(os.path.join(src_dir, f"bank{bank_num}_cards_de.c"), "w", encoding="ascii") as f:
            f.write(f"/* Auto-generated {CARD_W}x{CARD_H} Altenburger German cards {start}..{end - 1} (ROM Bank {bank_num}) */\n\n")
            f.write(format_c_array(f"card_tiles_de_bank{bank_num}", blob))
            f.write("\n")

    ui_tiles, tile_names, ui_grids = build_ui_tiles(german=False)
    ui_tiles_de, tile_names_de, _ = build_ui_tiles(german=True)
    assert tile_names == tile_names_de, "Turnier & German UI tile indices must match!"
    ui_blob = b"".join(ui_tiles)
    ui_blob_de = b"".join(ui_tiles_de)
    bg_pal_bytes = bytes(sms_rgb_byte(*c) for c in BG_PALETTE_2BIT)
    bg_pal_dr_bytes = bytes(sms_rgb_byte(*c) for c in BG_PALETTE_DRUECKEN_2BIT)
    spr_pal_bytes = bytes(sms_rgb_byte(*c) for c in SPR_PALETTE_2BIT)
    spr_pal_new_bytes = bytes(sms_rgb_byte(*c) for c in SPR_PALETTE_NEW_SKAT_2BIT)

    ascii_map = [0] * 64
    for idx, ch in enumerate(FONT_CHARS):
        ascii_map[ord(ch) - 32] = idx

    with open(os.path.join(src_dir, "ui_gfx.c"), "w", encoding="ascii") as f:
        f.write("/* Auto-generated SMS Palettes & Compact Font ASCII Map (Bank 0/1) */\n\n")
        f.write(format_c_array("bg_palette", bg_pal_bytes))
        f.write("\n\n")
        f.write(format_c_array("bg_palette_druecken", bg_pal_dr_bytes))
        f.write("\n\n")
        f.write(format_c_array("spr_palette", spr_pal_bytes))
        f.write("\n\n")
        f.write(format_c_array("spr_palette_new_skat", spr_pal_new_bytes))
        f.write("\n\n")
        f.write(format_c_array("font_ascii_map", bytes(ascii_map)))
        f.write("\n")

    with open(os.path.join(src_dir, "bank7_ui.c"), "w", encoding="ascii") as f:
        f.write("/* Auto-generated SMS UI Tilesets: Turnierbild + Altenburger Deutsch (ROM Bank 7) */\n\n")
        f.write(format_c_array("ui_tiles", ui_blob))
        f.write("\n\n")
        f.write(format_c_array("ui_tiles_de", ui_blob_de))
        f.write("\n")

    with open(os.path.join(src_dir, "gfx.h"), "w", encoding="ascii") as f:
        f.write("#ifndef GFX_H\n#define GFX_H\n\n")
        f.write(f"#define CARD_TILE_W      {CARD_TW}\n")
        f.write(f"#define CARD_TILE_H      {CARD_TH}\n")
        f.write(f"#define CARD_TILES_COUNT {CARD_TILES}\n")
        f.write(f"#define CARD_BYTES_SIZE  {CARD_BYTES}\n")
        f.write(f"#define CARDS_PER_BANK   {CARDS_PER_BANK}\n")
        f.write(f"#define CARD_ID_BACK     32\n\n")
        f.write(f"#define VRAM_SLOT_0      168\n")
        f.write(f"#define VRAM_SLOT_1      238\n")
        f.write(f"#define VRAM_SLOT_2      308\n")
        f.write(f"#define VRAM_SLOT_BACK   378\n\n")
        f.write(f"#define UI_TILES_COUNT   {len(ui_tiles)}\n")
        f.write(f"#define UI_TILES_SIZE    {len(ui_blob)}\n\n")
        for k, v in tile_names.items():
            f.write(f"#define {k:<20} {v}\n")
        f.write("\nextern const unsigned char bg_palette[16];\n")
        f.write("extern const unsigned char bg_palette_druecken[16];\n")
        f.write("extern const unsigned char spr_palette[16];\n")
        f.write("extern const unsigned char spr_palette_new_skat[16];\n")
        f.write("extern const unsigned char font_ascii_map[64];\n")
        f.write(f"extern const unsigned char ui_tiles[{len(ui_blob)}];\n")
        f.write(f"extern const unsigned char ui_tiles_de[{len(ui_blob_de)}];\n")
        for bank_num, sz in bank_sizes:
            f.write(f"extern const unsigned char card_tiles_bank{bank_num}[{sz}];\n")
        for bank_num, sz in de_bank_sizes:
            f.write(f"extern const unsigned char card_tiles_de_bank{bank_num}[{sz}];\n")
        f.write("\n#endif\n")

    if len(sys.argv) >= 3 and sys.argv[1] in ("--preview", "--preview-de"):
        preview_path = sys.argv[2]
        imgs = de_card_images if sys.argv[1] == "--preview-de" else all_card_images
        cols, rows, pad = 9, 4, 4
        sw = cols * (CARD_W + pad) + pad
        sh = rows * (CARD_H + pad) + pad
        sheet = [2] * (sw * sh)
        for idx, (label, px) in enumerate(imgs):
            r = idx // 8 if idx < 32 else 0
            c = idx % 8 if idx < 32 else 8
            ox = pad + c * (CARD_W + pad)
            oy = pad + r * (CARD_H + pad)
            for y in range(CARD_H):
                for x in range(CARD_W):
                    sheet[(oy + y) * sw + (ox + x)] = px[y * CARD_W + x]
        write_png(preview_path, sw, sh, sheet, PALETTE_RGB8)
        print(f"Wrote crisp card sheet to {preview_path}")

    print(f"Done! Turnier (Banks 2..6) + Deutsch (Banks 8..12), Bank7 UI={len(ui_blob) + len(ui_blob_de)}B ({len(ui_tiles)}/168 tiles)")


if __name__ == "__main__":
    main()
