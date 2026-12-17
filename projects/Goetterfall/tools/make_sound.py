"""Generates Götterfall's sound effects (WAV) and music loops (OGG) from code.

Run from the project folder: python3 tools/make_sound.py   (needs numpy, ffmpeg for the music)
Deterministic: the same seed gives the same files.
"""
from __future__ import annotations

import subprocess
import wave
from pathlib import Path

import numpy as np

RATE = 32000
OUT = Path(__file__).resolve().parent.parent / "audio"
rng = np.random.default_rng(7)


def t(sec: float) -> np.ndarray:
    return np.arange(int(sec * RATE)) / RATE


def env(n: int, attack: float, release: float) -> np.ndarray:
    """Attack/exponential-decay envelope over n samples."""
    a = max(1, int(attack * RATE))
    e = np.exp(-np.arange(n) / max(1.0, release * RATE))
    e[:a] *= np.linspace(0.0, 1.0, a)
    return e


def lowpass(x: np.ndarray, k: float) -> np.ndarray:
    """One-pole low-pass, k in (0, 1]; smaller is darker."""
    y = np.empty_like(x)
    acc = 0.0
    for i, v in enumerate(x):
        acc += k * (v - acc)
        y[i] = acc
    return y


def saw(f: np.ndarray | float, tt: np.ndarray) -> np.ndarray:
    ph = np.cumsum(np.broadcast_to(f, tt.shape) / RATE)
    return 2.0 * (ph % 1.0) - 1.0


def noise(n: int) -> np.ndarray:
    return rng.uniform(-1.0, 1.0, n)


def pluck(freq: float, sec: float, damp: float = 0.996) -> np.ndarray:
    """Karplus-Strong string: lyre / harp."""
    n = int(sec * RATE)
    period = max(2, int(RATE / freq))
    buf = noise(period) * 0.5
    out = np.empty(n)
    for i in range(n):
        out[i] = buf[i % period]
        buf[i % period] = damp * 0.5 * (buf[i % period] + buf[(i + 1) % period])
    return out


def drum(sec: float, f0: float, f1: float, decay: float) -> np.ndarray:
    tt = t(sec)
    f = f1 + (f0 - f1) * np.exp(-tt * 30.0)
    body = np.sin(2 * np.pi * np.cumsum(f) / RATE) * env(len(tt), 0.002, decay)
    return body + lowpass(noise(len(tt)), 0.2) * env(len(tt), 0.001, decay * 0.3) * 0.4


def norm(x: np.ndarray, peak: float = 0.9) -> np.ndarray:
    m = np.max(np.abs(x))
    return x if m == 0 else x * (peak / m)


def write_wav(name: str, x: np.ndarray, peak: float = 0.9) -> Path:
    OUT.mkdir(exist_ok=True)
    path = OUT / f"{name}.wav"
    data = (norm(x, peak) * 32767).astype(np.int16)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())
    return path


def write_ogg(name: str, x: np.ndarray) -> None:
    tmp = write_wav(f"_{name}", x, 0.8)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", str(tmp), "-c:a", "libvorbis", "-q:a", "3",
                    str(OUT / f"{name}.ogg")], check=True)
    tmp.unlink()


def reverb(x: np.ndarray, sec: float, wet: float, loop: bool = False, tone_k: float = 0.25) -> np.ndarray:
    """Convolution with decaying filtered noise (a dark hall). loop: circular, so a loop's tail wraps."""
    ir = lowpass(noise(int(sec * RATE)), tone_k) * np.exp(-np.arange(int(sec * RATE)) / (sec * RATE / 6.0))
    ir /= np.sqrt(np.sum(ir ** 2))
    n = len(x) + len(ir)
    size = 1 << int(np.ceil(np.log2(n)))
    wetx = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)[:n]
    if loop:  # fold the tail back onto the start
        out = wetx[: len(x)].copy()
        out[: n - len(x)] += wetx[len(x):]
        return x + wet * out
    return np.concatenate([x, np.zeros(n - len(x))]) + wet * wetx


def bell(f: float, sec: float, decay: float) -> np.ndarray:
    """Inharmonic partials: chimes, coins, souls."""
    tt = t(sec)
    out = np.zeros(len(tt))
    for ratio, amp, d in ((1.0, 1.0, 1.0), (2.76, 0.5, 0.6), (5.4, 0.25, 0.35), (8.93, 0.12, 0.2)):
        out += amp * np.sin(2 * np.pi * f * ratio * tt) * env(len(tt), 0.001, decay * d)
    return out


def horn(f: float, sec: float, attack: float = 0.05) -> np.ndarray:
    """Detuned saws through a swelling low-pass: brass / war horn."""
    tt = t(sec)
    x = saw(f, tt) + saw(f * 1.004, tt) + 0.5 * saw(f * 0.5, tt)
    e = env(len(tt), attack, sec * 0.7)
    return lowpass(x * e, 0.06) * 1.5


def crunch(sec: float) -> np.ndarray:
    """Bone crack: a few short noise bursts."""
    out = np.zeros(int(sec * RATE))
    for at in (0.0, 0.018, 0.041):
        b = noise(int(0.02 * RATE)) * env(int(0.02 * RATE), 0.0005, 0.006)
        i = int(at * RATE)
        out[i: i + len(b)] += b
    return lowpass(out, 0.5)


# ---------- sound effects ----------

def tone_run(freqs: tuple[float, ...], step: float, release: float) -> np.ndarray:
    n = int(step * RATE)
    return np.concatenate([np.sin(2 * np.pi * f * t(step)) * env(n, 0.004, release) for f in freqs])


def sfx() -> None:
    n = t(0.12)
    thump = np.sin(2 * np.pi * np.cumsum(180 * np.exp(-n * 40) + 60) / RATE) * env(len(n), 0.001, 0.03)
    write_wav("hit", reverb(lowpass(noise(len(n)), 0.35) * env(len(n), 0.001, 0.02) + thump, 0.15, 0.15))
    n = t(0.3)
    body = np.sin(2 * np.pi * np.cumsum(220 * np.exp(-n * 8)) / RATE) * env(len(n), 0.002, 0.07)
    write_wav("kill", reverb(body + crunch(0.3) * 0.8 + lowpass(noise(len(n)), 0.1) * env(len(n), 0.002, 0.1), 0.3, 0.25), 0.6)
    write_wav("soul", reverb(bell(1320, 0.25, 0.08) + 0.5 * bell(1980, 0.25, 0.05), 0.4, 0.4), 0.35)
    n = t(0.4)
    grunt = lowpass((saw(110 - 60 * n, n) + saw(113 - 60 * n, n)) * env(len(n), 0.002, 0.12), 0.2)
    write_wav("hurt", reverb(grunt + crunch(0.4) * 0.6, 0.3, 0.2), 0.8)
    arp = np.concatenate([bell(f, 0.09, 0.2)[: int(0.09 * RATE)] for f in (587, 784, 880)] + [bell(1175, 0.6, 0.4)])
    write_wav("levelup", reverb(arp, 0.8, 0.35), 0.6)
    ping = bell(2093, 0.2, 0.06)
    coin = np.concatenate([ping[: int(0.06 * RATE)], bell(2637, 0.25, 0.08)])
    write_wav("coin", reverb(coin, 0.3, 0.25), 0.4)
    n = t(0.05)
    write_wav("tick", lowpass(noise(len(n)), 0.6) * env(len(n), 0.0005, 0.01), 0.5)
    fan = np.zeros(int(2.0 * RATE))
    for i, f in enumerate((196.0, 247.0, 294.0, 392.0)):
        place(fan, horn(f, 2.0 - i * 0.14, 0.03), i * 0.14, 1.0)
    write_wav("win", reverb(fan, 1.5, 0.4), 0.7)
    n = t(1.2)
    choir = sum(lowpass(saw(f + 3 * np.sin(n * (5 + j)), n), 0.05) for j, f in enumerate((55, 58.3, 82.4)))
    write_wav("curse", reverb(choir * env(len(n), 0.08, 0.5), 1.2, 0.5), 0.8)
    n = t(1.6)
    roar = lowpass(saw(48 + 20 * np.exp(-n * 2), n) * (1 + 0.5 * np.sin(2 * np.pi * 7 * n)) + noise(len(n)) * 0.6, 0.12)
    write_wav("roar", reverb(roar * env(len(n), 0.08, 0.7), 1.5, 0.45), 0.9)
    n = t(2.2)
    # realm ambience, one call each
    n = t(0.35)
    write_wav("frog", reverb(lowpass(saw(95 + 30 * np.sin(2 * np.pi * 18 * n), n), 0.15) * env(len(n), 0.01, 0.1), 0.8, 0.5), 0.5)
    n = t(2.2)
    howl = np.sin(2 * np.pi * np.cumsum(420 + 160 * np.sin(np.pi * n / 2.2) - 80 * n) / RATE)
    write_wav("howl", reverb(howl * env(len(n), 0.4, 0.8), 2.0, 0.6), 0.5)
    n = t(2.5)
    gust = np.sin(np.pi * n / 2.5)  # swell: the brighter filter fades in mid-gust
    wn = noise(len(n))
    write_wav("wind", reverb((lowpass(wn, 0.03) * (1 - gust) + lowpass(wn, 0.08) * gust) * env(len(n), 0.8, 1.0), 1.5, 0.4), 0.6)
    n = t(1.4)
    whisper = sum(lowpass(noise(len(n)), 0.3) * np.sin(2 * np.pi * f * n) for f in (3.0, 4.5))
    write_wav("whisper", reverb(whisper * env(len(n), 0.3, 0.6), 1.8, 0.6), 0.4)
    n = t(0.9)
    cry = np.sin(2 * np.pi * np.cumsum(1900 - 900 * n) / RATE) * (0.6 + 0.4 * np.sin(2 * np.pi * 30 * n))
    write_wav("eagle", reverb(cry * env(len(n), 0.02, 0.5), 1.2, 0.5), 0.4)
    n = t(1.5)
    write_wav("rumble", reverb(lowpass(noise(len(n)), 0.02) * env(len(n), 0.2, 0.8) + crunch(1.5) * 0.3, 1.5, 0.5), 0.7)
    n = t(2.2)
    write_wav("godfall", reverb(drum(2.2, 120, 35, 0.9) + lowpass(noise(len(n)), 0.05) * env(len(n), 0.01, 1.0), 2.0, 0.5), 0.9)


# ---------- music ----------

D_MINOR = [146.8, 174.6, 196.0, 220.0, 261.6, 293.7]  # D F G A C D: Norse, dark aeolian
E_PHRYG = [164.8, 174.6, 196.0, 220.0, 246.9, 329.6]  # E F G A B E: Greek, phrygian
PROG = (0, 5, 6, 4)  # i - VI - VII - v in scale steps (aeolian), roots of the pad chords


def place(track: np.ndarray, x: np.ndarray, at: float, gain: float) -> None:
    """Adds x at time at, wrapping past the end so loops stay seamless."""
    i = int(at * RATE) % len(track)
    k = min(len(x), len(track))
    head = min(k, len(track) - i)
    track[i:i + head] += x[:head] * gain
    track[: k - head] += x[head:k] * gain


def note(scale: list[float], step: int) -> float:
    return scale[step % len(scale)] * 2 ** (step // len(scale))


def pad(f: float, sec: float) -> np.ndarray:
    """Slow choir-like pad: many detuned saws, dark and breathing."""
    tt = t(sec)
    x = sum(saw(f * d, tt) for d in (0.997, 1.0, 1.003, 0.5, 1.5))
    swell = np.sin(np.pi * tt / sec) ** 1.5
    return lowpass(x * swell, 0.03)


def theme(sec: float, root: float, scale: list[float], bpm: float, instrument: str, drums: float, seed: int) -> np.ndarray:
    """Loopable piece: chord pads, a repeating motif with variation, frame drums, hall reverb."""
    r = np.random.default_rng(seed)
    track = np.zeros(int(sec * RATE))
    beat = 60.0 / bpm
    bars = int(sec / (beat * 4))
    scale7 = sorted(set(scale[:-1]))  # scale without octave repeat
    motif = [int(r.integers(0, 6)) for _ in range(4)]
    for bar in range(bars):
        chord = PROG[bar % len(PROG)]
        at = bar * beat * 4
        for k in (0, 2, 4):  # triad from the scale
            place(track, pad(note(scale7, chord + k) / 2, beat * 4.2), at, 0.18)
        place(track, horn(note(scale7, chord) / 4, beat * 4, 0.3), at, 0.25)  # bass
        for b in range(4):
            bt = at + b * beat
            if drums > 0.0 and b == 0:
                place(track, drum(beat * 1.5, 90, 45, 0.25), bt, 0.9 * drums)
            elif drums > 0.0 and b == 2:
                place(track, drum(beat, 150, 70, 0.12), bt, 0.5 * drums)
            if drums > 0.5:
                place(track, drum(beat * 0.5, 300, 180, 0.04), bt + beat * 0.5, 0.25 * drums)
            step = chord + motif[b] + (int(r.integers(-1, 2)) if bar % 4 == 3 else 0)
            if bar % 2 == 1 or b % 2 == 0:
                f = note(scale7, step)
                tone = pluck(f * 2, beat * 2.5) if instrument == "lyre" else horn(f, beat * 1.6, 0.06)
                place(track, tone, bt, 0.3)
    return reverb(track, 2.5, 0.55, loop=True, tone_k=0.15)


def music() -> None:
    write_ogg("music_hub", theme(32.0, 146.8, D_MINOR, 60, "lyre", 0.0, 1))
    write_ogg("music_norse", theme(30.0, 146.8, D_MINOR, 80, "horn", 1.0, 2))
    write_ogg("music_greek", theme(30.0, 164.8, E_PHRYG, 80, "lyre", 1.0, 3))
    write_ogg("music_boss", theme(24.0, 110.0, D_MINOR, 120, "horn", 1.4, 4))


if __name__ == "__main__":
    sfx()
    music()
    print("audio written to", OUT)
