"""The Last Transmission: synthesised radio sounds (self-made, no AI, no samples).

Writes 16-bit 48 kHz mono WAVs:
  A_FN_Radio_Incoming      squelch open, three pips, a band-limited static bed, squelch tail (everyone, 2D)
  A_FN_Radio_Transmit      key click, carrier warble under static, unkey (3D at the transmitter)
  A_FN_Radio_Open          relay click + short crackle (panel opens)
  A_FN_Radio_Close         squelch tail (panel closes)
  A_FN_Radio_Static_Loop   soft seamless static hum near a transmitter
Run: python make_radio_sounds.py
"""
import os, wave
import numpy as np

SR = 48000
OUT = os.path.dirname(os.path.abspath(__file__))
rng = np.random.default_rng(16)


def t(sec):
    return np.arange(int(SR * sec)) / SR


def bandpass(x, lo, hi):
    """Two one-pole filters: high-pass at lo, low-pass at hi (radio voice band)."""
    a_hp = np.exp(-2 * np.pi * lo / SR)
    a_lp = np.exp(-2 * np.pi * hi / SR)
    y = np.zeros_like(x); prev_x = 0.0; prev_y = 0.0
    for i, v in enumerate(x):
        prev_y = a_hp * (prev_y + v - prev_x); prev_x = v; y[i] = prev_y
    z = np.zeros_like(y); s = 0.0
    for i, v in enumerate(y):
        s = (1 - a_lp) * v + a_lp * s; z[i] = s
    return z


def crackle(n, density=0.002):
    c = np.zeros(n)
    idx = rng.random(n) < density
    c[idx] = rng.uniform(-1, 1, idx.sum())
    return bandpass(c, 800, 6000) * 3


def env(n, a, r):
    e = np.ones(n)
    na, nr = int(a * SR), int(r * SR)
    if na: e[:na] = np.linspace(0, 1, na)
    if nr: e[-nr:] = np.linspace(1, 0, nr)
    return e


def static(sec, lo=300, hi=3400):
    n = int(SR * sec)
    return bandpass(rng.normal(0, 1, n), lo, hi)


def tone(sec, f, wobble=0.0):
    x = t(sec)
    ph = 2 * np.pi * f * x + wobble * np.sin(2 * np.pi * 5.5 * x)
    return np.sin(ph) + 0.25 * np.sin(2 * ph)   # a little harmonic = cheap speaker


def click(sec=0.012):
    n = int(SR * sec)
    return np.exp(-np.arange(n) / (SR * 0.002)) * rng.uniform(-1, 1, n)


def place(dst, src, at):
    i = int(at * SR)
    j = min(len(dst), i + len(src))
    dst[i:j] += src[:j - i]


def norm(x, peak=0.8):
    m = np.max(np.abs(x)) or 1
    return x / m * peak


def save(name, x):
    x = np.clip(x, -1, 1)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print(name, f"{len(x) / SR:.2f}s")


# Incoming: open squelch, three pips (the network's "attention" call), bed of static, tail.
L = 2.4
x = np.zeros(int(SR * L))
place(x, click(), 0.0)
place(x, static(0.18) * env(int(SR * .18), .005, .05) * 0.9, 0.0)
for k in range(3):
    p = tone(0.085, 1180) * env(int(SR * .085), .004, .02)
    place(x, bandpass(p, 300, 3400) * 1.6, 0.25 + k * 0.16)
bed = static(1.8) * 0.18 * env(int(SR * 1.8), .05, .5)
place(x, bed, 0.55)
place(x, crackle(int(SR * 1.8)) * 0.5, 0.55)
place(x, static(0.22) * env(int(SR * .22), .002, .2) * 0.8, 2.15)   # squelch tail
save("A_FN_Radio_Incoming", norm(x, 0.85))

# Transmit at the set: key click, warbling carrier under static, unkey click.
L = 1.6
x = np.zeros(int(SR * L))
place(x, click() * 1.2, 0.0)
car = bandpass(tone(1.3, 920, wobble=1.2), 300, 3000) * env(int(SR * 1.3), .02, .1) * 0.6
place(x, car, 0.05)
place(x, static(1.4) * 0.35 * env(int(SR * 1.4), .01, .2), 0.03)
place(x, crackle(int(SR * 1.4)) * 0.4, 0.03)
place(x, click() * 1.2, 1.45)
save("A_FN_Radio_Transmit", norm(x, 0.9))

# Panel open: relay clunk + crackle.
x = np.zeros(int(SR * 0.45))
thump = np.sin(2 * np.pi * 90 * t(0.06)) * np.exp(-t(0.06) / 0.015)
place(x, thump * 0.8, 0.0)
place(x, click() * 0.8, 0.0)
place(x, static(0.4) * 0.35 * env(int(SR * .4), .005, .3), 0.02)
place(x, crackle(int(SR * .4), 0.006) * 0.6, 0.02)
save("A_FN_Radio_Open", norm(x, 0.7))

# Panel close: short squelch tail.
x = static(0.28) * env(int(SR * .28), .002, .25)
place(x, click() * 0.8, 0.0)
save("A_FN_Radio_Close", norm(x, 0.6))

# Loop: soft static with a 50 Hz mains hum; crossfaded ends so it loops cleanly.
L = 6.0
n = int(SR * L)
x = static(L + 0.5, 250, 2800)[:n + int(SR * .5)] * 0.25
x += np.sin(2 * np.pi * 50 * t(L + 0.5)) * 0.08 + np.sin(2 * np.pi * 100 * t(L + 0.5)) * 0.03
x += crackle(len(x), 0.0008) * 0.4
fade = int(SR * 0.5)
head, body, tail = x[:fade], x[:n], x[n:n + fade]
w = np.linspace(0, 1, fade)
body = body.copy()
body[:fade] = head * w + tail * (1 - w)
save("A_FN_Radio_Static_Loop", norm(body, 0.5))
