"""장작 패는 소리 합성 (numpy만 사용). 결과는 WorkData/Campfire/audio/의 SW_AxeStrike_1~3.wav, SW_WoodSplit_1~3.wav

    "C:/Program Files/Blender Foundation/Blender 4.5/4.5/python/bin/python.exe" ArtSource/Audio/Campfire/chop_sounds.py

- 타격: 날이 닿는 짧은 잡음 + 그루터기의 낮은 울림 + 토막의 '턱' 하는 울림
- 쪼개짐: 타격 위에 섬유가 연달아 끊기는 잡음과 가벼워진 조각의 높은 울림
"""
import os
import wave

import numpy as np

RATE = 48000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../WorkData/Campfire/audio")


def band(noise, lo, hi):
    """주파수 영역에서 완만하게 자른 잡음"""
    spec = np.fft.rfft(noise)
    f = np.fft.rfftfreq(len(noise), 1.0 / RATE)
    spec *= 1.0 / np.sqrt(1.0 + (lo / np.maximum(f, 1.0)) ** 6) / np.sqrt(1.0 + (f / hi) ** 6)
    out = np.fft.irfft(spec, len(noise))
    return out / np.abs(out).max()


def modes(t, start, items):
    """맞아서 울리는 물체: (주파수, 세기, 감쇠 시간)의 합"""
    x = np.maximum(t - start, 0.0)
    on = (t >= start) * (1.0 - np.exp(-x / 0.0006))
    return on * sum(a * np.exp(-x / d) * np.sin(2.0 * np.pi * f * x) for f, a, d in items)


def burst(rng, t, start, decay, lo, hi):
    x = np.maximum(t - start, 0.0)
    return (t >= start) * np.exp(-x / decay) * band(rng.standard_normal(len(t)), lo, hi)


def strike(rng, t, tune):
    ring = [(f * tune * rng.uniform(0.98, 1.02), a, d) for f, a, d in
            ((74, 0.8, 0.055), (118, 1.0, 0.06), (205, 0.75, 0.042), (338, 0.55, 0.03), (560, 0.38, 0.02), (905, 0.2, 0.013), (1480, 0.1, 0.008))]
    return modes(t, 0.002, ring) + 0.55 * burst(rng, t, 0.0, 0.006, 700, 5200) + 0.28 * burst(rng, t, 0.003, 0.03, 180, 1100)


def split(rng, t, tune):
    out = 0.5 * strike(rng, t, tune)
    #결이 끊기는 소리: 앞쪽에 몰린 짧은 알갱이
    at = 0.004

    for i in range(rng.integers(9, 13)):
        out += rng.uniform(0.8, 1.8) * np.exp(-i * 0.16) * burst(rng, t, at, rng.uniform(0.002, 0.007), rng.uniform(700, 1500), rng.uniform(3500, 7500))
        at += rng.exponential(0.006) + 0.0015

    #갈라져 가벼워진 조각이 튀며 울림
    for start, level in ((0.012, 0.9), (rng.uniform(0.03, 0.045), 0.45)):
        out += level * modes(t, start, [(f * tune * rng.uniform(0.96, 1.04), a, d) for f, a, d in
                                        ((430, 0.8, 0.034), (690, 1.0, 0.028), (1120, 0.6, 0.018), (1830, 0.35, 0.011), (2700, 0.16, 0.007))])

    return out


def outdoor(rng, x):
    """마당의 짧은 되울림: 땅과 집 벽에서 돌아오는 약한 소리"""
    n = int(0.22 * RATE)
    tail = rng.standard_normal(n) * np.exp(-np.arange(n) / (0.045 * RATE))
    tail = band(tail, 200, 2200) * np.exp(-np.arange(n) / (0.045 * RATE))
    size = len(x) + n
    wet = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(tail, size), size)[:len(x)]
    return x + 0.09 * wet / np.abs(wet).max() * np.abs(x).max()


def save(name, x, peak):
    x = np.tanh(1.3 * x / np.abs(x).max())
    fade = int(0.03 * RATE)
    x[-fade:] *= np.linspace(1.0, 0.0, fade)
    x *= peak / np.abs(x).max()

    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x * 32767.0).astype("<i2").tobytes())

    spec = np.abs(np.fft.rfft(x)) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / RATE)
    print(f"{name}: {len(x) / RATE:.2f}s, centroid {(spec * f).sum() / spec.sum():.0f} Hz, rms {np.sqrt((x ** 2).mean()):.3f}")


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)

    for i, tune in enumerate((1.0, 0.94, 1.07), 1):
        rng = np.random.default_rng(100 + i)
        save(f"SW_AxeStrike_{i}", outdoor(rng, strike(rng, np.arange(int(0.5 * RATE)) / RATE, tune)), 0.8)
        save(f"SW_WoodSplit_{i}", outdoor(rng, split(rng, np.arange(int(0.65 * RATE)) / RATE, tune)), 0.89)
