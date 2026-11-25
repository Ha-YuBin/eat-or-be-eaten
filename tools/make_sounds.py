#!/usr/bin/env python3
"""sounds/*.wav 효과음과 배경음악을 직접 합성해서 만드는 스크립트 (하유빈)
외부 음원을 쓰지 않아 저작권 문제가 없음.  실행: python3 tools/make_sounds.py"""
import math, os, random, struct, wave

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "sounds")


def tone(freq, sec, vol=0.35, wave_type="square", decay=0.0, slide_to=None):
    n = int(RATE * sec)
    out, phase = [], 0.0
    for i in range(n):
        t = i / n
        f = freq if slide_to is None else freq + (slide_to - freq) * t
        phase += f / RATE
        x = phase % 1.0
        if wave_type == "square":
            s = 1.0 if x < 0.5 else -1.0
        elif wave_type == "triangle":
            s = 4 * abs(x - 0.5) - 1
        elif wave_type == "noise":
            s = random.uniform(-1, 1)
        else:
            s = math.sin(2 * math.pi * x)
        env = math.exp(-decay * t) if decay else 1.0
        env *= min(1.0, i / 60, (n - i) / 60)        # 딸깍 소리 방지 (앞뒤 페이드)
        out.append(s * vol * env)
    return out


def silence(sec):
    return [0.0] * int(RATE * sec)


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def save(name, samples):
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 32767))
                               for s in samples))


def note(name):
    names = {"C": -9, "D": -7, "E": -5, "F": -4, "G": -2, "A": 0, "B": 2}
    return 440.0 * 2 ** ((names[name[0]] + 12 * (int(name[1:]) - 4)) / 12)


def main():
    random.seed(462)
    os.makedirs(OUT, exist_ok=True)

    save("eat.wav", tone(1320, 0.07, decay=4))                                  # 띡
    save("bonus.wav", tone(988, 0.07) + tone(1568, 0.16, decay=3))              # 띠링
    save("levelup.wav", tone(note("C5"), 0.09) + tone(note("E5"), 0.09)
         + tone(note("G5"), 0.09) + tone(note("C6"), 0.22, decay=3))            # 올라가는 음
    save("poison.wav", tone(220, 0.32, vol=0.4, slide_to=110, decay=1.5))       # 뿌우
    save("freeze.wav", sum((tone(f, 0.05, vol=0.25, wave_type="sine")
                            for f in (2093, 2637, 3136, 2637, 3136, 4186)), [])) # 반짝
    save("pop.wav", mix(tone(0, 0.18, vol=0.45, wave_type="noise", decay=12),
                        tone(140, 0.18, vol=0.45, wave_type="sine", slide_to=50, decay=6)))  # 퍽
    save("over.wav", tone(note("G4"), 0.16) + tone(note("E4"), 0.16)
         + tone(note("C4"), 0.16) + tone(note("C3"), 0.45, decay=2))            # 내려가는 음

    # 배경음악: 140 BPM, 8마디 반복 (멜로디 사각파 + 베이스 삼각파), 작은 소리
    beat = 60 / 140 / 2                                 # 8분음표 길이
    chords = ["C3", "A2", "F2", "G2", "C3", "A2", "F2", "G2"]
    melody = [
        "E5 G5 C6 G5 E5 G5 D5 E5", "C5 E5 A5 E5 C5 E5 B4 C5",
        "A4 C5 F5 C5 A4 C5 G4 A4", "B4 D5 G5 D5 B4 D5 F5 D5",
        "E5 G5 C6 G5 E5 G5 D5 E5", "C5 E5 A5 E5 C5 E5 B4 C5",
        "A4 C5 F5 A5 G5 F5 E5 D5", "D5 B4 G4 B4 D5 G5 F5 D5",
    ]
    mel, bass = [], []
    for bar in range(8):
        for i, m in enumerate(melody[bar].split()):
            mel += tone(note(m), beat * 0.8, vol=0.09, decay=2) + silence(beat * 0.2)
        root = note(chords[bar])
        for i in range(8):
            f = root * (2 if i % 2 else 1)
            bass += tone(f, beat * 0.9, vol=0.14, wave_type="triangle") + silence(beat * 0.1)
    save("bgm.wav", mix(mel, bass))


if __name__ == "__main__":
    main()
