#!/usr/bin/env python3
"""Audition every source through the FM-1 audio callback and check the FM routings."""
from array import array
import math
from pathlib import Path
import subprocess
import tempfile
import wave

FM1 = Path(__file__).resolve().parents[1]

# Stored source IDs in the order the physical ALGO encoder presents them.
NEW_SYNTHS = tuple(range(33, 43))
KITS = tuple(range(43, 49))
MENU = (0, 1, *range(6, 13), 2, *range(13, 27), *NEW_SYNTHS, 3, 4, 5, *range(27, 33), *KITS)
FM_ENGINES = (1, *range(6, 13))


def capture(directory):
    first_source = f"spin ALGO -{len(MENU)}"
    commands = ["wait 650", "master 4096", "tap ENV", first_source]
    for i, engine in enumerate(MENU):
        if i:
            commands.append("spin ALGO 1")
        commands.extend((f"expect source {engine}", f"wav engine-{engine}.wav",
                         "midi 90 3C 70", "wait 170", "midi 80 3C 00", "wavstop", "wait 500"))
    commands.extend((first_source, "spin ALGO 1", "press GLO", "tap SEL", "release GLO", "spin K1 16", "wav fm-ratio.wav",
                     "midi 90 3C 70", "wait 170", "midi 80 3C 00", "wavstop", "wait 500", "tap ENV"))
    commands.extend((first_source, "press GLO", "spin ALGO 1", "release GLO",
                     "expect source 1", "press GLO", "spin K4 53", "release GLO", "expect shape 53",
                     "press GLO", "spin ALGO 1", "release GLO", "expect source 2",
                     "press GLO", "spin ALGO 1", "release GLO", "expect source 3",
                     "tap SAVE", "reboot", "wait 650", "expect source 3", "expect shape 53"))
    commands.append("tap SEL")
    for engine, count, knobs in (
        (2, 8, ("spin K1 86", "spin K2 47", "spin K3 71")),
        (3, 7, ("spin K1 70", "spin K2 105")),
        (16, 6, ("spin K1 100",)),
        (20, 8, ("spin K1 -40", "spin K2 25", "spin K3 50")),
        (22, 8, ("spin K1 86", "spin K2 80", "spin K3 50")),
        (23, 8, ("spin K1 60", "spin K2 89", "spin K3 64")),
        (24, 8, ("spin K1 58", "spin K2 70", "spin K3 78")),
        (33, 8, ("spin K1 -84", "spin K2 32", "spin K3 72")),
        (34, 8, ("spin K1 62", "spin K2 54", "spin K3 78")),
        (37, 8, ("spin K1 62", "spin K2 -32", "spin K3 79")),
        (42, 8, ("spin K1 82", "spin K2 52", "spin K3 -60")),
    ):
        commands.extend((first_source, f"spin ALGO {MENU.index(engine)}", f"expect param_count {count}"))
        for take, setup in (("default", ()), ("edited", (f"spin SELECT {5 if engine == 37 else 4}", *knobs))):
            commands.extend((*setup, f"wav extra-{engine}-{take}.wav", "midi 90 3C 70", "wait 170",
                             "midi 80 3C 00", "wavstop", "wait 500"))
    commands.extend(("tap SAVE", "reboot", "wait 650", "expect source 42", "expect engine_param_1 110"))
    commands.extend(("tap SEL", first_source, "spin ALGO 1", "expect param_count 16", "spin PRESET 3",
                     "expect param_first 13", "spin K1 32", "spin K4 38", "expect fm_op2_decay 38",
                     "wav fm-operators.wav", "midi 90 3C 70", "wait 235", "midi 80 3C 00", "wavstop",
                     "tap SAVE", "reboot", "wait 650", "expect fm_op2_decay 38"))
    for engine in (35, 36):
        commands.extend(("tap ENV", "tap SEL", first_source, f"spin ALGO {MENU.index(engine)}"))
        for take, velocity in (("soft", "20"), ("hard", "78")):
            commands.extend(("wait 500", f"wav velocity-{engine}-{take}.wav", f"midi 90 3C {velocity}",
                             "wait 170", "midi 80 3C 00", "wavstop"))
    script = directory / "engines.txt"
    script.write_text("\n".join(commands) + "\n")
    result = subprocess.run([str(FM1 / "app/build/host/blacklang_host"), str(script), str(directory)],
                            capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)


with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    capture(root)
    fm_audio = []
    new_audio = []
    for engine in MENU:
        with wave.open(str(root / f"engine-{engine}.wav"), "rb") as stream:
            pcm = array("h", stream.readframes(stream.getnframes()))[::2]
        peak = max(map(abs, pcm))
        assert peak > 175, f"Source {engine} is too quiet ({peak})"
        if engine in FM_ENGINES:
            # Compare normalized attack and sustain traces, so loudness alone cannot distinguish algorithms.
            pcm = pcm[1000:6000]
            energy = math.sqrt(sum(x * x for x in pcm))
            assert energy > 0
            normalized = [x / energy for x in pcm]
            for previous, reference in fm_audio:
                similarity = abs(sum(x * y for x, y in zip(normalized, reference)))
                assert similarity < 0.96, f"FM sources {previous} and {engine} sound alike ({similarity:.3f})"
            fm_audio.append((engine, normalized))
        elif engine in (*NEW_SYNTHS, *KITS):
            pcm = pcm[1000:6000]
            energy = math.sqrt(sum(x * x for x in pcm))
            assert energy > 0
            normalized = [x / energy for x in pcm]
            for previous, reference in new_audio:
                similarity = abs(sum(x * y for x, y in zip(normalized, reference)))
                assert similarity < 0.98, f"New synth sources {previous} and {engine} were too similar"
            new_audio.append((engine, normalized))

    with wave.open(str(root / "fm-ratio.wav"), "rb") as stream:
        changed = array("h", stream.readframes(stream.getnframes()))[::2][1000:6000]
    energy = math.sqrt(sum(x * x for x in changed))
    assert energy > 0
    similarity = abs(sum((x / energy) * y for x, y in zip(changed, dict(fm_audio)[1])))
    assert similarity < 0.90, "Editing the carrier ratio did not change the FM waveform"

    for engine in (2, 3, 16, 20, 22, 23, 24, 33, 34, 37, 42):
        takes = []
        for take in ("default", "edited"):
            with wave.open(str(root / f"extra-{engine}-{take}.wav"), "rb") as stream:
                takes.append(array("h", stream.readframes(stream.getnframes()))[::2])
        reference, changed = takes
        distance = sum((a - b) ** 2 for a, b in zip(reference, changed))
        assert distance > 0.05 * sum(a * a for a in reference), f"Engine {engine} extra controls did not change its sound"

    stereo_ratios = []
    for take in ("default", "edited"):
        with wave.open(str(root / f"extra-33-{take}.wav"), "rb") as stream:
            pcm = array("h", stream.readframes(stream.getnframes()))
        # The pattern's center pan is 64/127, so compensate for its small gain imbalance.
        stereo_ratios.append(sum((a * 127.0 / 126.0 - b) ** 2 for a, b in zip(pcm[::2], pcm[1::2])) /
                             sum(sample * sample for sample in pcm))
    assert stereo_ratios[0] > 0.02 and stereo_ratios[1] < 0.00001, stereo_ratios

    with wave.open(str(root / "fm-operators.wav"), "rb") as stream:
        pcm = array("h", stream.readframes(stream.getnframes()))[::2]
    assert max(map(abs, pcm[5200:9000])) > 2 * max(map(abs, pcm[100:800])), "Operator attack did not change the onset"

    for engine in (35, 36):
        takes = []
        for take in ("soft", "hard"):
            with wave.open(str(root / f"velocity-{engine}-{take}.wav"), "rb") as stream:
                pcm = array("h", stream.readframes(stream.getnframes()))[::2][800:6400]
            energy = math.sqrt(sum(x * x for x in pcm))
            takes.append([x / energy for x in pcm])
        assert sum((a - b) ** 2 for a, b in zip(*takes)) > 0.01, f"Engine {engine} velocity only changed gain"

print(f"Verified all {len(MENU)} sources, {len(FM_ENGINES)} FM routings, operator envelopes, and velocity-sensitive waveguides.")
