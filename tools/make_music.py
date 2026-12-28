#!/usr/bin/env python3
"""
Generates subtle, warm German Skatstube 3/4 waltz chiptune background music
and crisp UI sound effects in native devkitSMS PSGlib bytecode format.
Outputs:
  - src/bank13_music.c  (ROM Bank 13)
  - src/music.h
"""

import math
import os

PSG_CLOCK = 3579545.0  # NTSC SMS PSG clock


def note_freq(name):
    """Convert note name like 'G4', 'F#4', 'Bb3' to Hz."""
    semitones = {
        "C": 0, "C#": 1, "Db": 1, "D": 2, "D#": 3, "Eb": 3,
        "E": 4, "F": 5, "F#": 6, "Gb": 6, "G": 7, "G#": 8, "Ab": 8,
        "A": 9, "A#": 10, "Bb": 10, "B": 11,
    }
    if len(name) >= 3 and name[1] in ("#", "b"):
        pitch, octave = name[:2], int(name[2:])
    else:
        pitch, octave = name[0], int(name[1:])
    midi = (octave + 1) * 12 + semitones[pitch]
    return 440.0 * (2.0 ** ((midi - 69) / 12.0))


def freq_to_period(hz):
    p = int(round(PSG_CLOCK / (32.0 * hz)))
    return max(1, min(1023, p))


def note_period(name):
    return freq_to_period(note_freq(name))


class PSGStreamBuilder:
    """Encodes frame-by-frame SN76489 register updates into compact PSGlib bytecode."""

    def __init__(self):
        self.frames = []  # list of list of PSG register bytes per frame
        self.last_period = [None, None, None]
        self.last_vol = [15, 15, 15, 15]

    def add_frame(self, ch_state):
        """
        ch_state: dict of {ch: (period_or_None, vol_0_to_15)} for channels 0..2.
        Only writes changed registers so the stream stays tiny.
        """
        ops = []
        for ch in sorted(ch_state.keys()):
            period, vol = ch_state[ch]
            vol = max(0, min(15, int(vol)))
            if period is not None and period > 0 and vol < 15:
                period = max(1, min(1023, int(period)))
                if self.last_period[ch] != period:
                    ops.append(0x80 | (ch << 5) | (period & 0x0F))
                    ops.append(0x40 | ((period >> 4) & 0x3F))
                    self.last_period[ch] = period
            if self.last_vol[ch] != vol:
                ops.append(0x90 | (ch << 5) | vol)
                self.last_vol[ch] = vol
        self.frames.append(ops)

    def encode(self, loop=False):
        out = bytearray()
        if loop:
            out.append(0x01)  # PSGLoop at start

        n = len(self.frames)
        i = 0
        while i < n:
            ops = self.frames[i]
            out.extend(ops)
            # Count consecutive following empty frames to compress with 0x38..0x3F
            empty = 0
            while i + 1 + empty < n and len(self.frames[i + 1 + empty]) == 0 and empty < 7:
                empty += 1
            out.append(0x38 + empty)
            i += 1 + empty

        out.append(0x00)  # PSGEnd (loops to PSGLoop if looping, else stops)
        return bytes(out)


def build_skat_bgm():
    """
    Cozy 16-bar German Skatstube 3/4 Waltz in G Major.
    Tempo: 12 frames per eighth note -> 72 frames per 3/4 bar (~19.2 s loop at 60 Hz).
    Subtle, mellow attenuation (10..15) so it stays pleasant in the background.
    """
    STEP = 12  # frames per eighth note (6 eighths = 1 bar of 3/4)

    # Channel 0: Gentle parlor waltz melody (list of (note_or_None, eighth_len))
    melody = [
        # Bars 1-4: G -> D7 -> G -> G
        ("D4", 1), ("G4", 2), ("B4", 1), ("A4", 1), ("G4", 1),
        ("F#4", 2), ("A4", 2), ("D4", 2),
        ("E4", 2), ("G4", 1), ("F#4", 1), ("E4", 1), ("D4", 1),
        ("G4", 4), (None, 2),
        # Bars 5-8: C -> G -> Am -> D7
        ("E4", 1), ("G4", 2), ("C5", 2), ("B4", 1),
        ("B4", 2), ("D4", 2), ("G4", 2),
        ("A4", 2), ("C5", 1), ("B4", 1), ("A4", 1), ("G4", 1),
        ("F#4", 4), (None, 2),
        # Bars 9-12: Em -> Bm -> C -> G
        ("B4", 2), ("E5", 2), ("D5", 1), ("C5", 1),
        ("B4", 2), ("F#4", 2), ("B4", 2),
        ("C5", 2), ("G4", 1), ("A4", 1), ("B4", 1), ("C5", 1),
        ("B4", 4), (None, 2),
        # Bars 13-16: Am -> D7 -> G -> G (gentle cadence)
        ("A4", 2), ("C5", 2), ("B4", 1), ("A4", 1),
        ("D4", 2), ("F#4", 2), ("A4", 2),
        ("B4", 2), ("A4", 2), ("F#4", 2),
        ("G4", 5), (None, 1),
    ]

    # Chord progression per bar (16 bars): (bass_note, chord_note1, chord_note2)
    chords = [
        ("G3", "B3", "D4"),   # 1: G
        ("D3", "A3", "C4"),   # 2: D7
        ("G3", "B3", "D4"),   # 3: G
        ("G3", "B3", "D4"),   # 4: G
        ("C3", "G3", "E4"),   # 5: C
        ("G3", "B3", "D4"),   # 6: G
        ("A3", "C4", "E4"),   # 7: Am
        ("D3", "A3", "C4"),   # 8: D7
        ("E3", "G3", "B3"),   # 9: Em
        ("B3", "D4", "F#4"),  # 10: Bm
        ("C3", "G3", "E4"),   # 11: C
        ("G3", "B3", "D4"),   # 12: G
        ("A3", "C4", "E4"),   # 13: Am
        ("D3", "A3", "C4"),   # 14: D7
        ("G3", "B3", "D4"),   # 15: G
        ("G3", "B3", "D4"),   # 16: G
    ]

    # Expand melody into per-frame (period, age_in_frames, dur_in_frames)
    mel_frames = []
    for note, eig in melody:
        dur = eig * STEP
        per = note_period(note) if note else None
        for f in range(dur):
            mel_frames.append((per, f, dur))

    total_frames = len(chords) * 6 * STEP
    assert len(mel_frames) == total_frames, f"Melody length {len(mel_frames)} != {total_frames}"

    b = PSGStreamBuilder()
    bar_len = 6 * STEP  # 72 frames per 3/4 bar

    for t in range(total_frames):
        bar = t // bar_len
        pos = t % bar_len  # 0..71
        bass_n, c1_n, c2_n = chords[bar]

        # Channel 0: Gentle melody with soft pluck decay
        m_per, m_age, m_dur = mel_frames[t]
        if m_per is None or m_age >= m_dur - 2:
            c0 = (None, 15)
        else:
            # Soft attenuation: starts at 10, gently decays to 13
            if m_age < 4:
                m_vol = 10
            elif m_age < 12:
                m_vol = 11
            elif m_age < 24:
                m_vol = 12
            else:
                m_vol = 13
            c0 = (m_per, m_vol)

        # Channel 1: Soft waltz "pah-pah" on beats 2 (pos 24) & 3 (pos 48)
        if 24 <= pos < 42:
            age = pos - 24
            vol = 12 if age < 4 else (13 if age < 10 else 14)
            c1 = (note_period(c1_n), vol)
        elif 48 <= pos < 66:
            age = pos - 48
            vol = 12 if age < 4 else (13 if age < 10 else 14)
            c1 = (note_period(c2_n), vol)
        else:
            c1 = (None, 15)

        # Channel 2: Warm bass "oom" on beat 1 (pos 0..20)
        if pos < 20:
            vol = 11 if pos < 5 else (12 if pos < 12 else 13)
            c2 = (note_period(bass_n), vol)
        else:
            c2 = (None, 15)

        b.add_frame({0: c0, 1: c1, 2: c2})

    return b.encode(loop=True)


def build_sfx_seq(notes):
    """
    Build a PSGlib SFX stream on Channel 2 (SFX_CHANNEL2).
    notes: list of (period, vol, frames)
    """
    b = PSGStreamBuilder()
    for period, vol, frames in notes:
        for _ in range(frames):
            b.add_frame({2: (period if period > 0 else None, vol)})
    # Ensure clean mute on final frame
    b.add_frame({2: (None, 15)})
    return b.encode(loop=False)


def format_c_array(name, data, per_line=16):
    lines = [f"const unsigned char {name}[{len(data)}] = {{"]
    for i in range(0, len(data), per_line):
        chunk = ", ".join(f"0x{b:02X}" for b in data[i : i + per_line])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main():
    root_dir = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    src_dir = os.path.join(root_dir, "src")

    bgm = build_skat_bgm()

    sfx_defs = {
        "sfx_cursor_psg":     [(130, 6, 2)],
        "sfx_card_psg":       [(220, 5, 2), (150, 7, 2)],
        "sfx_bid_psg":        [(210, 5, 3), (168, 5, 4)],
        "sfx_error_psg":      [(480, 5, 4), (540, 6, 6)],
        "sfx_trick_win_psg":  [(212, 5, 4), (168, 5, 4), (141, 5, 6)],
        "sfx_trick_lose_psg": [(280, 6, 4), (340, 7, 6)],
        "sfx_round_win_psg":  [(212, 4, 5), (168, 4, 5), (141, 4, 5), (106, 3, 12)],
        "sfx_round_lose_psg": [(250, 5, 6), (300, 5, 6), (375, 5, 12)],
    }
    sfx_blobs = {name: build_sfx_seq(seq) for name, seq in sfx_defs.items()}

    with open(os.path.join(src_dir, "bank13_music.c"), "w", encoding="ascii") as f:
        f.write("/* Auto-generated PSGlib Chiptune Music & SFX (ROM Bank 13) */\n\n")
        f.write(format_c_array("skat_bgm_psg", bgm))
        for name, blob in sfx_blobs.items():
            f.write("\n\n")
            f.write(format_c_array(name, blob))
        f.write("\n")

    with open(os.path.join(src_dir, "music.h"), "w", encoding="ascii") as f:
        f.write("#ifndef MUSIC_H\n#define MUSIC_H\n\n")
        f.write("#define MUSIC_ROM_BANK 13\n\n")
        f.write(f"extern const unsigned char skat_bgm_psg[{len(bgm)}];\n")
        for name, blob in sfx_blobs.items():
            f.write(f"extern const unsigned char {name}[{len(blob)}];\n")
        f.write("\n#endif\n")

    total = len(bgm) + sum(len(v) for v in sfx_blobs.values())
    print(f"Generated PSGlib Bank 13: BGM={len(bgm)}B, 8 SFX={total - len(bgm)}B, Total={total}B")


if __name__ == "__main__":
    main()
