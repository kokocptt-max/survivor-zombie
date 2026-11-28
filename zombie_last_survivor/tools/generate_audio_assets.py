#!/usr/bin/env python3
"""
Generator aset audio WAV ringan (11025 Hz, 16-bit mono PCM) untuk ZOMBIE: LAST SURVIVOR PSP.
Menghasilkan paket efek suara senjata, 7 jenis zombie, 5 kendaraan, cuaca, dan sinyal radio 12 job.
"""
import math
import os
import random
import struct
import wave

SAMPLE_RATE = 11025
OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(__file__)), "assets", "audio")


def write_wav(filename: str, samples):
    path = os.path.join(OUT_DIR, filename)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        frames = bytearray()
        for s in samples:
            clamped = max(-1.0, min(1.0, s))
            frames.extend(struct.pack("<h", int(clamped * 32000)))
        wf.writeframes(bytes(frames))


def synth_tone(dur: float, f0: float, f1: float, noise_mix: float = 0.2, gain: float = 0.7):
    n = int(SAMPLE_RATE * dur)
    rng = random.Random(42)
    phase = 0.0
    out = []
    for i in range(n):
        t = i / max(1, n - 1)
        freq = f0 + (f1 - f0) * t
        phase += 2.0 * math.pi * freq / SAMPLE_RATE
        env = (1.0 - t) * (t / 0.06 if t < 0.06 else 1.0)
        tone = math.sin(phase)
        nz = rng.uniform(-1.0, 1.0)
        out.append((tone * (1.0 - noise_mix) + nz * noise_mix) * env * gain)
    return out


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    presets = {
        "weapon_pistol.wav":        (0.16, 240, 55, 0.85, 0.85),
        "weapon_shotgun.wav":       (0.28, 160, 38, 0.92, 0.92),
        "weapon_rifle.wav":         (0.18, 310, 62, 0.88, 0.88),
        "weapon_soldier_shot.wav":  (0.17, 280, 60, 0.86, 0.78),
        "weapon_reload.wav":        (0.22, 650, 1250, 0.35, 0.55),
        "weapon_empty.wav":         (0.06, 1600, 900, 0.15, 0.50),
        "zombie_normal.wav":        (0.45, 125, 82, 0.38, 0.70),
        "zombie_runner.wav":        (0.32, 240, 165, 0.45, 0.75),
        "zombie_tank.wav":          (0.68, 68, 42, 0.42, 0.90),
        "zombie_screamer.wav":      (0.75, 640, 1120, 0.30, 0.90),
        "zombie_crawler.wav":       (0.38, 175, 115, 0.75, 0.65),
        "zombie_armored.wav":       (0.26, 420, 180, 0.35, 0.70),
        "zombie_special.wav":       (0.55, 310, 520, 0.35, 0.80),
        "vehicle_car_start.wav":    (0.50, 65, 125, 0.35, 0.75),
        "vehicle_moto_start.wav":   (0.42, 110, 220, 0.28, 0.75),
        "vehicle_horn.wav":         (0.30, 415, 415, 0.02, 0.65),
        "vehicle_crash.wav":        (0.32, 120, 35, 0.85, 0.88),
        "env_thunder.wav":          (0.95, 65, 28, 0.92, 0.90),
        "env_alarm.wav":            (0.45, 720, 960, 0.05, 0.70),
        "job_radio_chirp.wav":      (0.14, 1480, 1120, 0.45, 0.55),
    }
    for name, args in presets.items():
        write_wav(name, synth_tone(*args))
    print(f"Generated {len(presets)} WAV assets in {OUT_DIR}")


if __name__ == "__main__":
    main()
