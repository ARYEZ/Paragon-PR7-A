"""Make a PR7-I / PR7-A guitar folder from Metal GTX's recordings (Unreal Instruments' free SFZ guitar).

    python metal_gtx_to_pr7.py "path/to/UI_METAL-GTX" "path/to/new guitar folder"
    python metal_gtx_to_pr7.py ... --side left              (one of the two double-tracked guitars: see SIDES)
    python metal_gtx_to_pr7.py ... --no-velocity-filter     (every dynamic unfiltered)

Then in PR7-A (or PR7-I): RENDERS page, CHOOSE FOLDER..., pick the new folder.

Writes the takes exactly as PR7's own importer does (RenderImport.cpp, RenderList.cpp):
  - Sustain/s{string}_f{fret:02}_l{layer}_{d|u}_r{rr}.wav and Mute/... : string 0 = low A .. 6 = high E,
    frets 0-24 of the drop-A 7-string (A1 E2 A2 D3 G3 B3 E4), so notes A1 to E6;
  - mono, 24-bit, at the recordings' rate (44.1 kHz);
  - the pick (the first sample at a tenth of the peak, the importer's onset) 30 ms in (prerollSeconds),
    the take as long as the importer's (30 ms + the list's hold + 80 ms: sustain 4.11 s, palm mute 1.11 s),
    a 1 ms fade in and a 30 ms fade out.

What goes where:
  - every string and fret plays Metal GTX's recordings of that note (Sus_Down / Sus_Up for down / up
    strokes, Mute_Down / Mute_Up for palm mutes); a note it didn't record (palm mutes above E5) is left
    out, and PR7 borrows the nearest fret on the string, as it does for any gap;
  - ROUND-ROBINS: Metal GTX's stereo is double-tracked (two performances), so a stereo note gives 6
    different mono recordings a stroke (3 takes x left / right), mono notes (F5 up) 3. Every one is kept
    (PR7 0.7.6 loads up to 8 a stroke for sustain too; before it, only 2 sustains a stroke loaded), each
    dynamic's slots filled in turn, rotated per string so the same note on two strings doesn't start on
    the same recording;
  - SIDES (--side left / right): measured, the left and right of each file are different performances, not
    a copy (lined up and subtracted they leave -5 to -14 dB, as two separate takes do; a copy would leave
    under -40 dB), with a different 3-21 ms offset each note. So each side alone is a guitar of its own,
    3 takes a stroke: load the left folder in one PR7 and the right in the other for a real double track.
    Mono recordings (a few up strokes) go in both;
  - DYNAMICS: Metal GTX recorded one dynamic and makes softer notes darker with a 2-pole low-pass that
    follows velocity (cutoff=30, fil_veltrack=9600: 30 Hz x 2^(8 x velocity / 127)). Each PR7 dynamic gets
    that filter at its list velocity (sustain 45 / 85 / 118, palm mute 13 / 38 / 64 / 89 / 115), as
    sforzando would play the note at that velocity. PR7's own velocity-to-volume does the loudness;
  - LEVELS: Metal GTX plays palm mutes 4 dB louder than sustains (volume=4); kept, with headroom: sustain
    at -4.5 dB, palm mute at -0.5 dB.

NOISES (PR7 0.6.0's noise folders, NoiseLists.cpp / NoiseImport.cpp):
  - Release/s{string}_f{fret:02}_r{n}.wav: Metal GTX's release recordings (style 1 "Basic", its default;
    --release-style 2-4 for Hard, Aggressive, Aggressive 2), each at every string and fret that sounds
    its note (they're recorded on 14 notes; PR7 borrows the nearest fret on the string for the others, at
    the note's pitch, as Metal GTX stretches them); left and right channels as separate recordings;
  - FretNoise/n###.wav: Metal GTX's slide noises (16 finger-on-string squeaks), played in turn on F#0;
  - cut as PR7's noise importer cuts: 5 ms before the onset, at most 0.6 s (fret noise 0.5 s), the silent
    end trimmed (60 dB under the peak, then 10 ms), 1 ms / 30 ms fades;
  - levels as Metal GTX plays them against its sustains: releases at -16.5 dB (volume=-110 with CC25 at
    its default 108), slide noise at -30 dB, both less the sustains' 4.5 dB of headroom above. PR7's
    RELEASE NOISE and FRET NOISE knobs set them from there.
  - Left empty: PowerRelease (Metal GTX has no power-chord releases: PR7 plays each string's own) and
    Unpitched (no scrapes mixed into releases). --no-noises skips all of this.

Not converted (yet): the hard-hit and long layers, Metal GTX's other articulations.
Needs numpy, scipy and soundfile (pip install numpy scipy soundfile).
"""

import argparse
import os
import re
import sys

import numpy as np
import soundfile as sf
from scipy import signal

OPEN = [33, 40, 45, 50, 55, 59, 64]          # guitar/Tuning.h: A1 E2 A2 D3 G3 B3 E4
FRETS = 24
PREROLL, TAIL = 0.03, 0.08                   # RenderImport.h
SPEC = {                                     # RenderList.cpp: velocities, round-robins, hold
    "Sustain": dict(vel=[45, 85, 118], rr=2, hold=4.0, folders=("Sus_Down", "Sus_Up"), gain_db=-4.5),
    "Mute": dict(vel=[13, 38, 64, 89, 115], rr=8, hold=1.0, folders=("Mute_Down", "Mute_Up"), gain_db=-0.5),
}
NAMES = ["c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"]


def note_num(s):
    m = re.fullmatch(r"([a-g]#?)(-?\d+)", s.lower())
    return NAMES.index(m.group(1)) + (int(m.group(2)) + 1) * 12


def channels_for(chans, side):
    if chans < 2 or side == "both":
        return list(range(chans))
    return [0] if side == "left" else [1]


def recordings(samples, folder, side="both"):
    """{note: [(file, channel), ...]}: each take's channels as separate recordings (left first, then right)."""
    found = {}
    for f in sorted(os.listdir(os.path.join(samples, folder))):
        m = re.fullmatch(rf"([a-g]#?-?\d+)_{folder}(\d+)\.flac", f, re.I)
        if m:
            found.setdefault(note_num(m.group(1)), []).append((int(m.group(2)), os.path.join(samples, folder, f)))
    out = {}
    for n, takes in found.items():
        takes.sort()
        chans = sf.info(takes[0][1]).channels
        out[n] = [(path, c) for c in channels_for(chans, side) for _, path in takes]
    return out


def cut(path, channel, hold, cutoff, gain_db, cache):
    if path not in cache:
        cache.clear()   # one file's channels at a time
        cache[path] = sf.read(path, always_2d=True, dtype="float64")
    data, sr = cache[path]
    x = data[:, channel].copy()
    if cutoff is not None and cutoff < 0.45 * sr:
        x = signal.sosfilt(signal.butter(2, cutoff, "lowpass", fs=sr, output="sos"), x)
    window = x[: int(0.5 * sr)]
    peak = np.max(np.abs(window))
    onset = int(np.argmax(np.abs(window) >= 0.1 * peak)) if peak > 0 else 0
    pad = int(round(PREROLL * sr)) - onset
    x = np.concatenate([np.zeros(pad), x]) if pad > 0 else x[-pad:]
    length = int(round((PREROLL + hold + TAIL) * sr))
    x = np.concatenate([x, np.zeros(max(0, length - len(x)))])[:length]
    fi, fo = max(1, int(round(0.001 * sr))), max(1, int(round(0.03 * sr)))
    x[:fi] *= np.arange(fi) / fi
    x[-fo:] *= np.arange(fo)[::-1] / fo
    x *= 10 ** (gain_db / 20)
    return np.clip(x, -1.0, 1.0), sr, float(np.max(np.abs(x)))


SUSTAIN_DB = SPEC["Sustain"]["gain_db"]
RELEASE_DB = -110 + 110 * 108 / 127      # Release*.sfz: volume=-110, gain_cc25=110, set_cc25=108
SLIDE_NOISE_DB = -30.0                   # FX_Slide_Noise.sfz: volume=-30
NOISE_PRE, NOISE_CUT, FRET_CUT = 0.005, 0.6, 0.5   # NoiseImport.h: preSeconds, cutSeconds, fretCutSeconds


def noise_cut(x, sr, max_seconds, gain_db):
    """One noise as PR7's noise importer cuts it (NoiseImport.cpp)."""
    peak = np.max(np.abs(x))
    if peak <= 0:
        return None
    onset = int(np.argmax(np.abs(x) >= 0.1 * peak))
    pad = int(round(NOISE_PRE * sr)) - onset
    x = np.concatenate([np.zeros(pad), x]) if pad > 0 else x[-pad:]
    x = x[: int(round(max_seconds * sr))].copy()
    loud = np.nonzero(np.abs(x) >= peak * 1e-3)[0]
    end = int(np.clip((loud[-1] + 1 if len(loud) else len(x)) + int(0.01 * sr), min(len(x), int(0.1 * sr)), len(x)))
    x = x[:end]
    fi, fo = max(1, int(round(0.001 * sr))), max(1, int(round(0.03 * sr)))
    x[: min(fi, end)] *= np.arange(min(fi, end)) / fi
    x[end - min(fo, end):] *= np.arange(min(fo, end))[::-1] / fo
    return np.clip(x * 10 ** (gain_db / 20), -1.0, 1.0)


def write_noises(samples, out, style, side="both"):
    folder, tag = f"Release{style}", f"Rel{style}"
    os.makedirs(os.path.join(out, "Release"), exist_ok=True)
    rel = {}
    for f in sorted(os.listdir(os.path.join(samples, folder))):
        m = re.fullmatch(rf"([a-g]#?-?\d+)_{tag}_(\d+)\.flac", f, re.I)
        if m:
            rel.setdefault(note_num(m.group(1)), []).append((int(m.group(2)), os.path.join(samples, folder, f)))
    count, positions = 0, 0
    for string, open_note in enumerate(OPEN):
        for fret in range(FRETS + 1):
            n = open_note + fret
            if n not in rel:
                continue
            positions += 1
            index = 0
            for _, path in sorted(rel[n]):
                data, sr = sf.read(path, always_2d=True, dtype="float64")
                for ch in channels_for(data.shape[1], side):   # double-tracked: each side its own recording
                    x = noise_cut(data[:, ch], sr, NOISE_CUT, RELEASE_DB + SUSTAIN_DB)
                    if x is not None:
                        sf.write(os.path.join(out, "Release", f"s{string}_f{fret:02d}_r{index}.wav"), x, sr, subtype="PCM_24")
                        index += 1
                        count += 1
    print(f"Release (style {style}): {count} recordings at {positions} string/fret positions "
          f"(notes {', '.join(NAMES[n % 12].upper() + str(n // 12 - 1) for n in sorted(rel))})")

    os.makedirs(os.path.join(out, "FretNoise"), exist_ok=True)
    noise_dir = os.path.join(samples, "Noise", "Slide_Noise")
    files = sorted((f for f in os.listdir(noise_dir) if f.lower().endswith(".flac")),
                   key=lambda f: int(re.sub(r"\D", "", f) or 0))
    index = 0
    for f in files:
        data, sr = sf.read(os.path.join(noise_dir, f), always_2d=True, dtype="float64")
        mono = data.mean(axis=1) if side == "both" or data.shape[1] < 2 else data[:, 0 if side == "left" else 1]
        x = noise_cut(mono, sr, FRET_CUT, SLIDE_NOISE_DB + SUSTAIN_DB)
        if x is not None:
            sf.write(os.path.join(out, "FretNoise", f"n{index:03d}.wav"), x, sr, subtype="PCM_24")
            index += 1
    print(f"FretNoise: {index} slide noises")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("metal_gtx", help='the "UI_METAL-GTX" folder (with Samples inside)')
    ap.add_argument("out", help="the guitar folder to write (made if missing)")
    ap.add_argument("--no-velocity-filter", action="store_true", help="leave every dynamic unfiltered")
    ap.add_argument("--no-noises", action="store_true", help="skip the release and fret noises")
    ap.add_argument("--side", choices=["both", "left", "right"], default="both",
                    help="both: every recording (6 a stroke); left / right: one double-tracked guitar (3 a stroke)")
    ap.add_argument("--release-style", type=int, default=1, choices=[1, 2, 3, 4],
                    help="Metal GTX's release style: 1 Basic (its default), 2 Hard, 3 Aggressive, 4 Aggressive 2")
    a = ap.parse_args()
    samples = os.path.join(a.metal_gtx, "Samples")
    if not os.path.isdir(os.path.join(samples, "Sus_Down")):
        sys.exit(f"No Samples/Sus_Down in {a.metal_gtx}: is it the UI_METAL-GTX folder?")

    written, loudest, missing = 0, 0.0, []
    for art, s in SPEC.items():
        os.makedirs(os.path.join(a.out, art), exist_ok=True)
        for stroke, folder in zip("du", s["folders"]):
            recs = recordings(samples, folder, a.side)
            jobs = []   # grouped by file so each is read once
            for string, open_note in enumerate(OPEN):
                for fret in range(FRETS + 1):
                    n = open_note + fret
                    if n not in recs:
                        missing.append((art, folder, n))
                        continue
                    r = recs[n]
                    for layer, vel in enumerate(s["vel"]):
                        used = []
                        slots = min(8, len(r))   # PR7 0.7.6: up to 8 a stroke (the list's own count no limit)
                        for rr in range(slots):
                            pick = r[(layer * slots + rr + string) % len(r)]
                            if pick in used:
                                continue   # never the same recording twice in one dynamic: PR7 steps through what's there
                            used.append(pick)
                            name = f"s{string}_f{fret:02d}_l{layer}_{stroke}_r{len(used) - 1}.wav"
                            jobs.append((pick, vel, os.path.join(a.out, art, name)))
            cache = {}
            for (path, ch), vel, dest in sorted(jobs):
                cutoff = None if a.no_velocity_filter else 30.0 * 2 ** (8.0 * vel / 127.0)
                x, sr, pk = cut(path, ch, s["hold"], cutoff, s["gain_db"], cache)
                sf.write(dest, x, sr, subtype="PCM_24")
                written += 1
                loudest = max(loudest, pk)
            print(f"{art} {folder}: {len(jobs)} takes", flush=True)
    gaps = sorted({(art, n) for art, _, n in missing})
    print(f"wrote {written} takes to {a.out}; loudest peak {20 * np.log10(loudest):.1f} dBFS")
    if not a.no_noises:
        write_noises(samples, a.out, a.release_style, a.side)
    if gaps:
        names = lambda ns: ", ".join(sorted({NAMES[n % 12].upper() + str(n // 12 - 1) for n in ns}, key=note_num))
        for art in SPEC:
            ns = [n for aa, n in gaps if aa == art]
            if ns:
                print(f"  {art}: no recordings of {names(ns)} (PR7 borrows the nearest fret on the string)")


if __name__ == "__main__":
    main()
