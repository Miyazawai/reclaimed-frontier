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


def gen_milestone2_soundscape(rng: random.Random):
    # 1. Daytime Birds & Breeze Loop (8s seamless)
    n_day = SR * 8
    day = [0.0] * n_day
    lp = 0.0
    for i in range(n_day):
        w = rng.uniform(-1.0, 1.0)
        lp = 0.97 * lp + 0.03 * w
        day[i] = lp * 0.22
    for _ in range(18):
        start = rng.randint(SR // 2, n_day - SR // 2)
        f0 = rng.uniform(1950.0, 3400.0)
        dur = int(SR * rng.uniform(0.08, 0.18))
        for j in range(dur):
            if start + j < n_day:
                p = j / float(dur)
                t = j / float(SR)
                env = math.sin(math.pi * p) ** 1.5
                f = f0 * (1.0 + 0.28 * math.sin(p * math.pi * 2.0))
                day[start + j] += math.sin(2.0 * math.pi * f * t) * env * 0.14
    write_wav_mono(OUT_DIR / "SFX_DayBirdsLoop.wav", crossfade_loop(day, 8820))

    # 2. Night Crickets & Distant Owl Loop (8s seamless)
    n_night = SR * 8
    night = []
    lp = 0.0
    for i in range(n_night):
        t = i / float(SR)
        w = rng.uniform(-1.0, 1.0)
        lp = 0.985 * lp + 0.015 * w
        pulse = max(0.0, math.sin(2.0 * math.pi * 2.4 * t)) ** 4
        chirp = math.sin(2.0 * math.pi * 4150.0 * t) * math.sin(2.0 * math.pi * 28.0 * t) * pulse * 0.065
        night.append(lp * 0.25 + chirp)
    for owl_start in (int(SR * 2.2), int(SR * 5.8)):
        dur = int(SR * 0.45)
        for j in range(dur):
            if owl_start + j < n_night:
                t = j / float(SR)
                env = math.sin(math.pi * (j / float(dur)))
                night[owl_start + j] += math.sin(2.0 * math.pi * (375.0 - 45.0 * (j / float(dur))) * t) * env * 0.16
    write_wav_mono(OUT_DIR / "SFX_NightCricketsLoop.wav", crossfade_loop(night, 8820))

    # 3. Wood & Rock Footsteps (4-surface audio fidelity)
    n_ws = int(SR * 0.18)
    wood_step = []
    for i in range(n_ws):
        t = i / float(SR)
        env = math.exp(-i / (SR * 0.032))
        body = math.sin(2.0 * math.pi * 135.0 * t) * 0.55 + math.sin(2.0 * math.pi * 285.0 * t) * 0.25
        wood_step.append((body + rng.uniform(-0.12, 0.12) * math.exp(-i / (SR * 0.01))) * env * 0.65)
    write_wav_mono(OUT_DIR / "SFX_FootstepWood.wav", wood_step)

    rock_step = []
    prev = 0.0
    for i in range(n_ws):
        w = rng.uniform(-1.0, 1.0)
        hp = w - 0.55 * prev
        prev = w
        env = math.exp(-i / (SR * 0.028))
        rock_step.append((hp * 0.6 + math.sin(2.0 * math.pi * 110.0 * (i / float(SR))) * 0.3) * env * 0.58)
    write_wav_mono(OUT_DIR / "SFX_FootstepRock.wav", rock_step)

    # 4. Rolling Thunderclap (3.6s)
    n_th = int(SR * 3.6)
    lp1 = lp2 = 0.0
    thunder = []
    for i in range(n_th):
        t = i / float(SR)
        crack = math.exp(-t * 9.0) * rng.uniform(-1.0, 1.0) * 0.85
        rumble_in = rng.uniform(-1.0, 1.0) * (1.0 + 0.45 * math.sin(t * 7.5))
        lp1 = 0.992 * lp1 + 0.008 * rumble_in
        lp2 = 0.985 * lp2 + 0.015 * lp1
        env = min(1.0, t / 0.04) * math.exp(-t * 0.85)
        thunder.append((crack + lp2 * 14.0) * env * 0.55)
    write_wav_mono(OUT_DIR / "SFX_ThunderClap.wav", thunder)

    # 5. Water Splash, Arrow Impact, Skinning Knife & Emergency VHF Radio Static
    n_spl = int(SR * 0.35)
    lp = 0.0
    spl = []
    for i in range(n_spl):
        w = rng.uniform(-1.0, 1.0)
        lp = 0.65 * lp + 0.35 * w
        env = math.exp(-i / (SR * 0.085))
        spl.append((w - 0.3 * lp) * env * 0.52)
    write_wav_mono(OUT_DIR / "SFX_WaterSplash.wav", spl)

    n_arr = int(SR * 0.16)
    arr = [math.sin(2.0 * math.pi * (210.0 - 90.0 * (i / float(n_arr))) * (i / float(SR))) * math.exp(-i / (SR * 0.025)) * 0.72 for i in range(n_arr)]
    write_wav_mono(OUT_DIR / "SFX_ArrowImpact.wav", arr)

    n_rad = int(SR * 1.4)
    rad = []
    for i in range(n_rad):
        t = i / float(SR)
        beep = 1.0 if int(t * 5.0) % 2 == 0 else 0.0
        tone = math.sin(2.0 * math.pi * 880.0 * t) * beep * 0.18
        rad.append((rng.uniform(-0.16, 0.16) + tone) * math.sin(math.pi * (i / float(n_rad))) ** 0.4)
    write_wav_mono(OUT_DIR / "SFX_RadioStatic.wav", rad)

    # 6. Four Restrained Minimalist Music Stems (14s seamless loops)
    n_mus = SR * 14
    def write_pad(fname, freqs, pulse_hz=0.14, pluck=False):
        buf = []
        for i in range(n_mus):
            t = i / float(SR)
            mod = 0.62 + 0.38 * math.sin(2.0 * math.pi * pulse_hz * t)
            acc = 0.0
            for idx, f in enumerate(freqs):
                if pluck:
                    note_t = (t - idx * 1.75) % 7.0
                    env_p = math.exp(-note_t * 1.2) if note_t >= 0 else 0.0
                    acc += (math.sin(2.0 * math.pi * f * t) + 0.35 * math.sin(4.0 * math.pi * f * t)) * env_p * 0.22
                else:
                    acc += math.sin(2.0 * math.pi * f * t * (1.0 + 0.002 * math.sin(t * 2.5))) * (0.20 / (idx + 1))
            buf.append(acc * mod * 0.75)
        write_wav_mono(OUT_DIR / fname, crossfade_loop(buf, 17640))

    write_pad("MUS_MainMenu_Strings.wav", [110.0, 164.81, 220.0, 261.63], pulse_hz=0.09, pluck=False)
    write_pad("MUS_Watchtower_Swell.wav", [146.83, 220.0, 293.66, 369.99], pulse_hz=0.12, pluck=False)
    write_pad("MUS_StormNight_Pulse.wav", [73.42, 110.0, 116.54, 146.83], pulse_hz=0.28, pluck=False)
    write_pad("MUS_DuskCamp_Guitar.wav", [196.0, 246.94, 293.66, 392.0], pulse_hz=0.15, pluck=True)


def main():
    rng = random.Random(20261206)
    gen_forest_wind(rng)
    gen_creek_flow(rng)
    gen_rain_loop(rng)
    gen_campfire_crackle(rng)
    gen_short_sfx(rng)
    gen_milestone2_soundscape(rng)
    print(f"Generated 23 studio WAV audio files in {OUT_DIR}")


if __name__ == "__main__":
    main()
