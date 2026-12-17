"""Generates Götterfall's sound effects (WAV) and music loops (OGG) from code.

Run from the project folder: python3 tools/make_sound.py   (needs numpy, ffmpeg for the music)
Deterministic: the same seed gives the same files.
"""
from __future__ import annotations

import subprocess
import wave
from pathlib import Path

import numpy as np

RATE = 22050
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


# ---------- sound effects ----------

def tone_run(freqs: tuple[float, ...], step: float, release: float) -> np.ndarray:
    n = int(step * RATE)
    return np.concatenate([np.sin(2 * np.pi * f * t(step)) * env(n, 0.004, release) for f in freqs])


def sfx() -> None:
    n = t(0.12)
    write_wav("hit", lowpass(noise(len(n)), 0.35) * env(len(n), 0.001, 0.03))
    n = t(0.25)
    write_wav("kill", (np.sin(2 * np.pi * np.cumsum(220 * np.exp(-n * 8)) / RATE) + lowpass(noise(len(n)), 0.15))
              * env(len(n), 0.002, 0.07), 0.6)
    n = t(0.08)
    write_wav("soul", np.sin(2 * np.pi * (900 + 900 * n / 0.08) * n) * env(len(n), 0.002, 0.03), 0.35)
    n = t(0.35)
    write_wav("hurt", (saw(110 - 60 * n, n) + noise(len(n)) * 0.5) * env(len(n), 0.002, 0.12), 0.8)
    write_wav("levelup", tone_run((294, 392, 587), 0.11, 0.08), 0.6)
    n = t(0.15)
    write_wav("coin", (np.sin(2 * np.pi * 1320 * n) + 0.5 * np.sin(2 * np.pi * 1980 * n)) * env(len(n), 0.001, 0.05), 0.4)
    n = t(0.05)
    write_wav("tick", lowpass(noise(len(n)), 0.6) * env(len(n), 0.0005, 0.01), 0.5)
    write_wav("win", tone_run((392, 494, 587, 784), 0.14, 0.2), 0.6)
    n = t(1.0)
    write_wav("curse", lowpass(saw(55 + 8 * np.sin(n * 20), n) + saw(58, n), 0.08) * env(len(n), 0.05, 0.5), 0.8)
    n = t(1.6)
    roar = lowpass(saw(48 + 20 * np.exp(-n * 2), n) * (1 + 0.5 * np.sin(2 * np.pi * 7 * n)) + noise(len(n)) * 0.6, 0.12)
    write_wav("roar", roar * env(len(n), 0.08, 0.7), 0.9)
    n = t(2.2)
    write_wav("godfall", drum(2.2, 120, 35, 0.9) + lowpass(noise(len(n)), 0.05) * env(len(n), 0.01, 1.0), 0.9)


# ---------- music ----------

D_MINOR = [146.8, 174.6, 196.0, 220.0, 261.6, 293.7]  # D F G A C D: Norse, dark aeolian
E_PHRYG = [164.8, 174.6, 196.0, 220.0, 246.9, 329.6]  # E F G A B E: Greek, phrygian


def drone(sec: float, root: float) -> np.ndarray:
    tt = t(sec)
    x = saw(root / 2, tt) + 0.7 * saw(root / 2 * 1.003, tt) + 0.4 * saw(root * 0.75, tt)
    return lowpass(x, 0.03) * (0.8 + 0.2 * np.sin(2 * np.pi * tt / sec * 2))


def place(track: np.ndarray, x: np.ndarray, at: float, gain: float) -> None:
    i = int(at * RATE)
    j = min(len(track), i + len(x))
    track[i:j] += x[: j - i] * gain


def theme(sec: float, root: float, scale: list[float], bpm: float, instrument: str, drums: float) -> np.ndarray:
    """Loopable piece: drone, a slow melody from the scale, and frame drums."""
    track = drone(sec, root) * 0.5
    beat = 60.0 / bpm
    for b in range(int(sec / beat)):
        at = b * beat
        if drums > 0.0 and b % 4 == 0:
            place(track, drum(beat * 1.5, 90, 45, 0.25), at, 0.9 * drums)
        elif drums > 0.5 and b % 4 == 2:
            place(track, drum(beat, 160, 70, 0.12), at, 0.5 * drums)
        if b % 2 == 0 and rng.random() < 0.7:
            f = scale[int(rng.integers(len(scale)))] * (2 if rng.random() < 0.25 else 1)
            note = pluck(f, beat * 2.5) if instrument == "lyre" else \
                lowpass(saw(f, t(beat * 2)) * env(int(beat * 2 * RATE), 0.08, beat), 0.08)
            place(track, note, at, 0.35)
    fade = int(beat * 0.5 * RATE)  # soften the loop seam
    track[-fade:] *= np.linspace(1.0, 0.0, fade)
    track[:fade] *= np.linspace(0.0, 1.0, fade)
    return track


def music() -> None:
    write_ogg("music_hub", theme(24.0, 146.8, D_MINOR, 50, "horn", 0.0))
    write_ogg("music_norse", theme(24.0, 146.8, D_MINOR, 70, "horn", 1.0))
    write_ogg("music_greek", theme(24.0, 164.8, E_PHRYG, 72, "lyre", 1.0))
    write_ogg("music_boss", theme(16.0, 110.0, D_MINOR, 120, "horn", 1.4))


if __name__ == "__main__":
    sfx()
    music()
    print("audio written to", OUT)
