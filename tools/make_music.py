#!/usr/bin/env python3
"""Writes the game's original chiptune-style music loops to assets/audio/*.wav (16-bit mono, 22.05 kHz).
Everything here is composed for this game; run it again to regenerate the files. Needs numpy."""
import sys, wave
import numpy as np

SR = 44100          # render rate (the files are written at half of it)
OUT = 22050

def midi(n): return 440.0 * 2 ** ((n - 69) / 12.0)

class Mix:
    def __init__(self, bars, bpm, beats=4):
        self.spb = 60.0 / bpm
        self.length = bars * beats * self.spb
        self.n = int((self.length + 3.0) * SR)  # tail
        self.buf = np.zeros(self.n)
        self.rng = np.random.default_rng(7)
        self.loop_n = int(self.length * SR)

    def put(self, start_beat, sig, gain):
        i = int(start_beat * self.spb * SR)
        j = min(self.n, i + len(sig))
        if i < self.n: self.buf[i:j] += sig[:j - i] * gain

    def tone(self, kind, f, dur_beats, vel=0.5, a=0.004, d=0.0, duty=0.5, vib=0.0, rel=0.06):
        dur = dur_beats * self.spb
        t = np.arange(int((dur + rel) * SR)) / SR
        ph = f * t + (vib * np.sin(2 * np.pi * 5.2 * t) * 0.01 * f * t if vib else 0)
        if kind == 'pulse': w = np.where((ph % 1.0) < duty, 1.0, -1.0)
        elif kind == 'tri': w = 2 * np.abs(2 * (ph % 1.0) - 1) - 1
        elif kind == 'sine': w = np.sin(2 * np.pi * ph)
        elif kind == 'saw': w = 2 * (ph % 1.0) - 1
        elif kind == 'bell':
            w = (np.sin(2 * np.pi * ph) + 0.5 * np.sin(2 * np.pi * ph * 2.76) * np.exp(-t * 6) + 0.25 * np.sin(2 * np.pi * ph * 5.4) * np.exp(-t * 11))
        else: raise ValueError(kind)
        env = np.minimum(1.0, t / a) * (np.exp(-t * d) if d else 1.0)
        env *= np.clip((dur + rel - t) / rel, 0, 1)
        return w * env * vel

    def note(self, beat, kind, midi_note, dur, vel=0.5, **kw):
        self.put(beat, self.tone(kind, midi(midi_note), dur, vel, **kw), 1.0)

    def drum(self, beat, kind, vel=0.6):
        t = np.arange(int(0.35 * SR)) / SR
        if kind == 'k':
            f = 120 * np.exp(-t * 28) + 42
            s = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 11)
        elif kind == 's':
            s = (self.rng.uniform(-1, 1, len(t)) * np.exp(-t * 22) * 0.8 + np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28) * 0.5)
        else:  # hat
            s = self.rng.uniform(-1, 1, len(t)) * np.exp(-t * 70) * 0.5
            s = s - np.concatenate([[0], s[:-1]])
        self.put(beat, s * vel, 1.0)

    def delay(self, time_beats, fb, mixv):
        d = int(time_beats * self.spb * SR)
        out = self.buf.copy()
        for k in range(1, 6):
            if k * d < self.n: out[k * d:] += self.buf[:self.n - k * d] * (mixv * fb ** (k - 1))
        self.buf = out

    def render(self, name):
        b = self.buf
        head = b[:self.loop_n].copy()
        tail = b[self.loop_n:]
        head[:len(tail)] += tail[:len(head)]       # the tail rings over the start: a seamless loop
        head = head / max(1e-6, np.max(np.abs(head))) * 0.82
        head = np.tanh(head * 1.15) / np.tanh(1.15)
        y = head[: len(head) // 2 * 2].reshape(-1, 2).mean(axis=1)   # 44.1 k -> 22.05 k
        pcm = (y * 32000).astype('<i2')
        with wave.open(name, 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(OUT); w.writeframes(pcm.tobytes())
        print(name, len(pcm) / OUT, 's')

def chord(root, kind):
    return [root + i for i in {'m': (0, 3, 7), 'M': (0, 4, 7), 'd': (0, 3, 6), '7': (0, 4, 7, 10), 'm7': (0, 3, 7, 10), 'M7': (0, 4, 7, 11), 's': (0, 5, 7)}[kind]]

# ------------------------------------------------------------------ title: a soft, lonely ember
def menu(path):
    m = Mix(16, 68)
    prog = [(57, 'm'), (53, 'M7'), (48, 'M'), (55, 'M'), (57, 'm'), (53, 'M7'), (50, 'm'), (52, '7')]
    for bar in range(16):
        root, kind = prog[bar // 2]
        ch = chord(root + 12, kind)
        for i in range(8):                                       # rolling arpeggio of bells
            m.note(bar * 4 + i * 0.5, 'bell', ch[i % len(ch)] + (12 if i % 4 == 3 else 0), 1.0, 0.16, d=2.0)
        m.note(bar * 4, 'tri', root - 12, 3.8, 0.34, a=0.02)       # deep pad / bass
        m.note(bar * 4, 'sine', ch[0], 3.9, 0.10, a=0.4)
        m.note(bar * 4, 'sine', ch[2], 3.9, 0.08, a=0.5)
    mel = [(0, 76, 1.5), (1.5, 72, 0.5), (2, 74, 2), (4, 76, 1), (5, 79, 1), (6, 77, 2),  # first phrase over Am, F
           (8, 76, 1.5), (9.5, 72, 0.5), (10, 71, 2), (12, 74, 1), (13, 76, 1), (14, 79, 2),
           (16, 81, 1.5), (17.5, 79, 0.5), (18, 76, 2), (20, 79, 1), (21, 77, 1), (22, 74, 2),
           (24, 76, 1), (25, 74, 1), (26, 72, 1), (27, 71, 1), (28, 72, 4)]
    for rep in range(2):
        for beat, n, d in mel: m.note(rep * 32 + beat, 'pulse', n, d, 0.17, duty=0.25, vib=0.6, a=0.02, d=0.5)
    m.delay(0.75, 0.55, 0.45)
    m.render(path)

# ------------------------------------------------------------------ the ruins: slow, curious, a little spooky
def ruins(path):
    m = Mix(16, 84)
    prog = [(50, 'm'), (46, 'M'), (48, 'M'), (45, 'm'), (50, 'm'), (46, 'M'), (53, 'M'), (45, '7')]
    for bar in range(16):
        root, kind = prog[bar // 2]
        ch = chord(root + 12, kind)
        for b in range(4):                                       # walking bass
            m.note(bar * 4 + b, 'tri', root - 12 + [0, 7, 12, 7][b], 0.9, 0.36, a=0.01, d=1.5)
        for e in (0.5, 1.5, 2.5, 3.5):                          # off-beat plucks
            m.note(bar * 4 + e, 'pulse', ch[int(e * 2) % len(ch)] + 12, 0.4, 0.10, duty=0.125, d=6)
        if bar % 2 == 0: m.drum(bar * 4 + 2, 'hat', 0.25)
    hook = [(0, 69, 1), (1, 70, 0.5), (1.5, 69, 0.5), (2, 65, 1), (3, 62, 1),
            (4, 65, 1), (5, 67, 0.5), (6, 65, 0.5), (6.5, 64, 0.5), (7, 62, 0.5)]
    for bar0 in (0, 16, 32, 48):
        for beat, n, d in hook: m.note(bar0 + beat, 'pulse', n, d, 0.20, duty=0.5, a=0.01, d=1.2)
    for beat, n, d in [(24, 72, 2), (26, 70, 1), (27, 69, 1), (28, 67, 2), (30, 65, 2), (56, 74, 2), (58, 72, 1), (59, 70, 1), (60, 69, 4)]:
        m.note(beat, 'bell', n, d, 0.18, d=1.2)
    m.delay(0.5, 0.5, 0.35)
    m.render(path)

# ------------------------------------------------------------------ battle: tense, hooky
def battle(path):
    m = Mix(16, 148)
    prog = [(52, 'm'), (52, 'm'), (48, 'M'), (47, 'M'), (52, 'm'), (55, 'M'), (50, 'M'), (47, 'M')]
    for bar in range(16):
        root, kind = prog[bar // 2]
        ch = chord(root + 12, kind)
        for s in range(8):
            m.note(bar * 4 + s * 0.5, 'tri', root - 12 + (12 if s % 4 == 3 else 0), 0.45, 0.42, a=0.003, d=3)
        for s in range(16):                                      # 16th arpeggio under the hook
            m.note(bar * 4 + s * 0.25, 'pulse', ch[s % len(ch)] + 12, 0.25, 0.07, duty=0.125, d=8)
        m.drum(bar * 4, 'k', 0.8); m.drum(bar * 4 + 2, 'k', 0.7); m.drum(bar * 4 + 1, 's', 0.55); m.drum(bar * 4 + 3, 's', 0.55)
        for s in range(8): m.drum(bar * 4 + s * 0.5, 'hat', 0.28)
    A = [(0, 76, 0.5), (0.5, 79, 0.5), (1, 83, 1), (2, 81, 0.5), (2.5, 79, 0.5), (3, 76, 1),
         (4, 76, 0.5), (4.5, 79, 0.5), (5, 84, 1), (6, 83, 0.5), (6.5, 81, 0.5), (7, 79, 1)]
    B = [(0, 83, 1), (1, 84, 0.5), (1.5, 83, 0.5), (2, 79, 2), (4, 81, 1), (5, 83, 0.5), (5.5, 81, 0.5), (6, 76, 2)]
    for bar0 in (8, 16, 40, 48):
        for beat, n, d in A: m.note(bar0 + beat, 'pulse', n, d, 0.22, duty=0.5, a=0.004, d=1.5)
    for bar0 in (24, 32, 56):
        for beat, n, d in B: m.note(bar0 + beat, 'pulse', n, d, 0.22, duty=0.25, a=0.004, d=1.0)
    m.delay(0.375, 0.4, 0.2)
    m.render(path)

# ------------------------------------------------------------------ boss: heavy and fast
def boss(path):
    m = Mix(16, 168)
    prog = [(49, 'm'), (45, 'M'), (47, 'M'), (44, 'M'), (49, 'm'), (52, 'M'), (45, 'M'), (44, '7')]
    for bar in range(16):
        root, kind = prog[bar // 2]
        ch = chord(root + 12, kind)
        for s in range(8):
            m.note(bar * 4 + s * 0.5, 'saw', root - 12, 0.4, 0.22, a=0.003, d=4)
        for s in range(16):
            m.note(bar * 4 + s * 0.25, 'pulse', ch[(s * 2 + (s // 4)) % len(ch)] + 12 + (12 if s % 8 > 5 else 0), 0.22, 0.07, duty=0.25, d=9)
        for b in range(4): m.drum(bar * 4 + b, 'k', 0.85)
        m.drum(bar * 4 + 1, 's', 0.7); m.drum(bar * 4 + 3, 's', 0.7); m.drum(bar * 4 + 3.5, 's', 0.4)
        for s in range(16): m.drum(bar * 4 + s * 0.25, 'hat', 0.2)
    lead = [(0, 73, 0.75), (0.75, 76, 0.75), (1.5, 80, 0.5), (2, 78, 1), (3, 76, 0.5), (3.5, 73, 0.5),
            (4, 73, 0.75), (4.75, 76, 0.75), (5.5, 81, 0.5), (6, 80, 1), (7, 78, 1)]
    for bar0 in (0, 16, 32, 48): 
        for beat, n, d in lead: m.note(bar0 + beat, 'pulse', n, d, 0.22, duty=0.5, a=0.003, d=1.0)
    for beat, n, d in [(8, 85, 2), (10, 83, 1), (11, 81, 1), (12, 80, 2), (14, 78, 2), (24, 85, 2), (26, 88, 1), (27, 85, 1), (28, 83, 4)]:
        m.note(beat + 16, 'bell', n, d, 0.2, d=1.2)
    m.delay(0.357, 0.4, 0.18)
    m.render(path)

# ------------------------------------------------------------------ the glowmere: shimmering, dreamy
def glow(path):
    m = Mix(16, 72)
    prog = [(54, 'M7'), (52, 'm7'), (57, 'M7'), (50, 'M'), (54, 'M7'), (52, 'm7'), (47, 'm7'), (49, '7')]
    for bar in range(16):
        root, kind = prog[bar // 2]
        ch = chord(root + 12, kind)
        for i in range(12):
            m.note(bar * 4 + i / 3.0, 'bell', ch[(i * 5) % len(ch)] + 12 * (i % 3 == 2), 1.0, 0.13, d=2.4)
        m.note(bar * 4, 'tri', root - 12, 3.9, 0.30, a=0.05)
        for k, c in enumerate(ch[:3]): m.note(bar * 4, 'sine', c, 3.9, 0.07, a=0.6)
    mel = [(0, 78, 2), (2, 83, 1), (3, 81, 1), (4, 80, 2), (6, 76, 2), (8, 78, 1), (9, 81, 1), (10, 85, 2), (12, 83, 1), (13, 81, 1), (14, 78, 2),
           (16, 81, 2), (18, 78, 2), (20, 76, 1), (21, 78, 1), (22, 80, 2), (24, 83, 1.5), (25.5, 81, 0.5), (26, 78, 2), (28, 76, 4)]
    for rep in range(2):
        for beat, n, d in mel: m.note(rep * 32 + beat, 'sine', n, d, 0.22, a=0.05, vib=0.8)
    m.delay(0.5, 0.6, 0.5)
    m.render(path)

# ------------------------------------------------------------------ finale: warm, resolved
def finale(path):
    m = Mix(12, 76)
    prog = [(48, 'M'), (55, 'M'), (57, 'm'), (53, 'M'), (48, 'M'), (55, 'M'), (53, 'M'), (55, 's')]
    for bar in range(12):
        root, kind = prog[(bar // 2) % 8] if bar < 8 else prog[4 + (bar - 8)]
        ch = chord(root + 12, kind)
        for i in range(8): m.note(bar * 4 + i * 0.5, 'bell', ch[i % len(ch)] + 12, 1.0, 0.14, d=2.2)
        m.note(bar * 4, 'tri', root - 12, 3.9, 0.30, a=0.05)
        for c in ch: m.note(bar * 4, 'sine', c, 3.9, 0.07, a=0.5)
    mel = [(0, 79, 1), (1, 76, 1), (2, 72, 2), (4, 74, 1), (5, 76, 1), (6, 79, 2), (8, 81, 2), (10, 79, 1), (11, 76, 1), (12, 77, 2), (14, 74, 2),
           (16, 76, 1), (17, 79, 1), (18, 84, 2), (20, 83, 1), (21, 81, 1), (22, 79, 2), (24, 77, 1), (25, 76, 1), (26, 74, 1), (27, 72, 1), (28, 72, 4)]
    for beat, n, d in mel: m.note(beat, 'pulse', n, d, 0.16, duty=0.25, a=0.02, vib=0.6, d=0.6)
    m.delay(0.75, 0.5, 0.4)
    m.render(path)

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'assets/audio'
    menu(f'{out}/music_menu.wav'); ruins(f'{out}/music_ruins.wav'); battle(f'{out}/music_battle.wav')
    boss(f'{out}/music_boss.wav'); glow(f'{out}/music_glow.wav'); finale(f'{out}/music_finale.wav')
