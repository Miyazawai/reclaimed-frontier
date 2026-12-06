import math
import pathlib
import random
import struct
import wave

OUT_DIR = pathlib.Path(r"D:\ReclaimedFrontier\.scratch\RawAssets\Audio")
OUT_DIR.mkdir(parents=True, exist_ok=True)
SR = 44100


def write_wav_mono(path: pathlib.Path, samples):
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SR)
        clipped = [max(-32767, min(32767, int(s * 32767.0))) for s in samples]
        wf.writeframes(struct.pack(f"<{len(clipped)}h", *clipped))


def crossfade_loop(samples, fade_samples=4410):
    n = len(samples)
    out = list(samples)
    for i in range(fade_samples):
        alpha = i / float(fade_samples)
        j = n - fade_samples + i
        out[i] = out[i] * alpha + samples[j] * (1.0 - alpha)
    return out[:-fade_samples]


def gen_forest_wind(rng: random.Random):
    n = SR * 6
    b0 = b1 = b2 = 0.0
    out = []
    for i in range(n):
        t = i / float(SR)
        w = rng.uniform(-1.0, 1.0)
        b0 = 0.996 * b0 + 0.004 * w
        b1 = 0.985 * b1 + 0.015 * w
        b2 = 0.999 * b2 + 0.001 * w
        gust = 0.55 + 0.45 * math.sin(2.0 * math.pi * (t / 6.0) + math.sin(t * 0.7))
        val = (b0 * 4.5 + b1 * 1.8 + b2 * 6.0) * gust * 0.35
        out.append(val)
    write_wav_mono(OUT_DIR / "SFX_ForestWind.wav", crossfade_loop(out))


def gen_creek_flow(rng: random.Random):
    n = SR * 5
    lp = lp2 = 0.0
    out = []
    for i in range(n):
        t = i / float(SR)
        w = rng.uniform(-1.0, 1.0)
        lp = 0.88 * lp + 0.12 * w
        lp2 = 0.97 * lp2 + 0.03 * lp
        bubble = 0.0
        if rng.random() < 0.0012:
            bubble = math.sin(2.0 * math.pi * rng.uniform(550.0, 1400.0) * t) * 0.15
        mod = 0.75 + 0.25 * math.sin(2.0 * math.pi * t * 1.2)
        out.append(((lp - lp2) * 1.4 + lp2 * 1.2) * mod * 0.32 + bubble)
    write_wav_mono(OUT_DIR / "SFX_CreekFlow.wav", crossfade_loop(out))


def gen_rain_loop(rng: random.Random):
    n = SR * 5
    lp = 0.0
    out = []
    for i in range(n):
        w = rng.uniform(-1.0, 1.0)
        lp = 0.82 * lp + 0.18 * w
        drop = rng.uniform(-0.35, 0.35) if rng.random() < 0.015 else 0.0
        out.append(lp * 0.30 + drop * 0.35)
    write_wav_mono(OUT_DIR / "SFX_RainLoop.wav", crossfade_loop(out))


def gen_campfire_crackle(rng: random.Random):
    n = SR * 5
    lp = 0.0
    pop_env = 0.0
    out = []
    for i in range(n):
        w = rng.uniform(-1.0, 1.0)
        lp = 0.96 * lp + 0.04 * w
        if rng.random() < 0.0009:
            pop_env = rng.uniform(0.35, 0.85)
        pop = pop_env * rng.uniform(-1.0, 1.0)
        pop_env *= 0.988
        out.append(lp * 0.55 + pop * 0.5)
    write_wav_mono(OUT_DIR / "SFX_CampfireCrackle.wav", crossfade_loop(out))


def gen_short_sfx(rng: random.Random):
    # Dirt footstep
    n_step = int(SR * 0.18)
    lp = 0.0
    step = []
    for i in range(n_step):
        env = math.exp(-i / (SR * 0.04))
        w = rng.uniform(-1.0, 1.0)
        lp = 0.88 * lp + 0.12 * w
        thump = math.sin(2.0 * math.pi * 95.0 * (i / float(SR))) * math.exp(-i / (SR * 0.025))
        step.append((lp * 0.65 + thump * 0.45) * env * 0.55)
    write_wav_mono(OUT_DIR / "SFX_FootstepDirt.wav", step)

    # Water footstep
    n_ws = int(SR * 0.28)
    lp = 0.0
    ws = []
    for i in range(n_ws):
        env = math.exp(-i / (SR * 0.07))
        w = rng.uniform(-1.0, 1.0)
        lp = 0.72 * lp + 0.28 * w
        ws.append((w - lp * 0.4) * env * 0.45)
    write_wav_mono(OUT_DIR / "SFX_FootstepWater.wav", ws)

    # Axe chop
    n_axe = int(SR * 0.24)
    axe = []
    for i in range(n_axe):
        t = i / float(SR)
        env = math.exp(-i / (SR * 0.035))
        wood = math.sin(2.0 * math.pi * (170.0 * math.exp(-t * 8.0) + 85.0) * t)
        crack = rng.uniform(-0.6, 0.6) * math.exp(-i / (SR * 0.012))
        axe.append((wood * 0.75 + crack) * env * 0.7)
    write_wav_mono(OUT_DIR / "SFX_AxeChop.wav", axe)

    # Build snap
    n_bld = int(SR * 0.20)
    bld = []
    for i in range(n_bld):
        t = i / float(SR)
        env = math.exp(-i / (SR * 0.04))
        knock = math.sin(2.0 * math.pi * 240.0 * t) + 0.5 * math.sin(2.0 * math.pi * 420.0 * t)
        bld.append(knock * env * 0.4)
    write_wav_mono(OUT_DIR / "SFX_BuildSnap.wav", bld)

    # Paper rustle
    n_pap = int(SR * 0.30)
    prev = 0.0
    pap = []
    for i in range(n_pap):
        t = i / float(SR)
        w = rng.uniform(-1.0, 1.0)
        hp = w - prev
        prev = w * 0.85
        env = math.sin(math.pi * (i / float(n_pap))) ** 0.7
        pap.append(hp * env * (0.3 + 0.2 * math.sin(t * 28.0)))
    write_wav_mono(OUT_DIR / "SFX_PaperRustle.wav", pap)

    # Bow shoot
    n_bow = int(SR * 0.26)
    bow = []
    for i in range(n_bow):
        t = i / float(SR)
        env = math.exp(-i / (SR * 0.05))
        twang = math.sin(2.0 * math.pi * (190.0 + 40.0 * math.exp(-t * 15.0)) * t)
        whoosh = rng.uniform(-0.3, 0.3) * math.exp(-i / (SR * 0.025))
        bow.append((twang * 0.55 + whoosh) * env * 0.65)
    write_wav_mono(OUT_DIR / "SFX_BowShoot.wav", bow)

    # Distant Wolf Howl
    n_wolf = int(SR * 1.8)
    wolf = []
    for i in range(n_wolf):
        t = i / float(SR)
        p = i / float(n_wolf)
        freq = 280.0 + 170.0 * math.sin(math.pi * p) - 45.0 * p
        env = math.sin(math.pi * p) ** 0.85
        vib = 1.0 + 0.015 * math.sin(2.0 * math.pi * 5.2 * t)
        tone = math.sin(2.0 * math.pi * freq * vib * t) * 0.65 + math.sin(2.0 * math.pi * freq * 2.0 * vib * t) * 0.2
        breath = rng.uniform(-0.08, 0.08)
        wolf.append((tone + breath) * env * 0.45)
    write_wav_mono(OUT_DIR / "SFX_WolfHowl.wav", wolf)


def main():
    rng = random.Random(20261206)
    gen_forest_wind(rng)
    gen_creek_flow(rng)
    gen_rain_loop(rng)
    gen_campfire_crackle(rng)
    gen_short_sfx(rng)
    print(f"Generated 11 studio WAV audio files in {OUT_DIR}")


if __name__ == "__main__":
    main()
