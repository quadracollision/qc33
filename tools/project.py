#!/usr/bin/env python3
"""Convert a BlackLang JSON project and its samples for the FM-1."""
import argparse
import contextlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unicodedata
import wave
import zlib


TRACKS = 8
PATTERNS = 16
STEPS = 64
SLICES = 16
CLIPS = 64
PPQ = 96
RATE = 22050
PATTERN_BYTES = 44 + 4 * STEPS
CLIP_OFFSET = 8 + TRACKS * PATTERNS * PATTERN_BYTES
EXTRA_FX = 160
MIX_SLOTS = 4
CHORD_STEPS = 192
MIX_DEFAULTS = ((0, 0, 0), (47, 127, 127), (0, 127, 0), (50, 50, 64), (65, 64, 0),
                (127, 127, 0), (127, 64, 0), (63, 108, 127), (31, 60, 127), (127, 0, 0), (0, 0, 0))
PROJECT_BYTES = (CLIP_OFFSET + 8 * CLIPS + TRACKS * (16 + PATTERNS * 24) + 4 + 6 * EXTRA_FX
                 + TRACKS * (2 + 7 * MIX_SLOTS) + 4 + 8 * CHORD_STEPS)
PROJECT_FIRST = 0xF00 - 32
PROJECT_STRIDE = 0x1000 - 8
PROJECT_SIZE = PROJECT_BYTES + 8 * (1 + (PROJECT_BYTES - PROJECT_FIRST - 1) // PROJECT_STRIDE)
PROJECT_FLASH = (0xE5000, 0xF0000, 0xB000)
BANK_HEADER = 68
BANK_CAPACITY = 0x1F000 - 32
SOURCES = (
    "sample", "fm", "analog", "kick", "snare", "hat",
    "fm-stack", "fm-twin", "fm-feedback", "fm-bell", "fm-brass", "fm6", "fm-fold",
    "pwm", "dual-saw", "sync", "morph", "phase-distortion", "ring-mod", "wavefold",
    "wavetable", "additive", "organ", "pluck", "modal", "formant", "noise",
    "clap", "rim", "tom", "cowbell", "shaker", "cymbal",
    "supersaw", "pulse-stack", "bowed-string", "reed-pipe", "grain-cloud",
    "vosim", "chip", "chaos-pm", "wave-terrain", "electric-tines",
    "studio-kit", "analog-kit", "club-kit", "dust-kit", "metal-kit", "chip-kit",
)
VIRTUAL_DIR = Path(__file__).resolve().parents[1] / "emulator"

def guard_project(data):
    """Leave the update-record signature region erased in each flash sector."""
    out = bytearray(data[:PROJECT_FIRST])
    for offset in range(PROJECT_FIRST, len(data), PROJECT_STRIDE):
        out.extend(b"\xff" * 8)
        out.extend(data[offset:offset + PROJECT_STRIDE])
    return out


def bounded(value, low, high, label):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"{label}: expected an integer in {low}..{high}, got {value!r}")
    return value


def param(value, scale=127):
    return round(max(0.0, min(1.0, float(value))) * scale)


def sample_path(raw, project, folders):
    normal = raw.replace("\\", "/")
    name = Path(normal).name
    for candidate in [project.parent / normal, *(folder / name for folder in folders), project.parent / name, Path(normal)]:
        if candidate.is_file():
            return candidate.resolve()
    raise ValueError(f"Sample {raw!r} is missing. Pass --sample-dir with its exported audio.")


def wav_pcm(path, max_frames):
    with wave.open(str(path), "rb") as wav:
        rate, channels, width, count = wav.getframerate(), wav.getnchannels(), wav.getsampwidth(), wav.getnframes()
        if not 1 <= width <= 4 or not count:
            raise ValueError(f"{path.name}: empty or unsupported WAV")
        size = max(1, round(count * RATE / rate))
        if size > max_frames:
            raise ValueError(f"{path.name}: sample bank is full ({max_frames / RATE:.2f} seconds free)")
        raw = wav.readframes(count)
        if len(raw) != count * width * channels:
            raise ValueError(f"{path.name}: truncated PCM data")

    def mono(frame):
        offset = frame * channels * width
        total = 0
        for channel in range(channels):
            start = offset + channel * width
            total += raw[start] - 128 if width == 1 else int.from_bytes(raw[start:start + width], "little", signed=True)
        return total * (256.0 ** (2 - width)) / channels

    pcm = bytearray(2 * size)
    for frame in range(size):
        position = min(count - 1, frame * rate / RATE)
        start = int(position)
        if rate > RATE:
            end = min(count, (frame + 1) * rate / RATE)
            value = 0.0
            for j in range(start, math.ceil(end)):
                value += mono(j) * (min(end, j + 1) - max(position, j))
            value /= end - position
        else:
            a = mono(start)
            value = a + (mono(min(start + 1, count - 1)) - a) * (position - start)
        struct.pack_into("<h", pcm, 2 * frame, max(-32768, min(32767, round(value))))
    return pcm, count


def decode_sample(path, max_frames):
    try:
        return wav_pcm(path, max_frames)
    except wave.Error:
        pass
    try:
        native_rate = int(subprocess.check_output(
            ["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "stream=sample_rate",
             "-of", "csv=p=0", str(path)], text=True).strip())
        pcm = subprocess.check_output(
            ["ffmpeg", "-v", "error", "-i", str(path), "-map", "0:a:0", "-ac", "1", "-ar", str(RATE),
             "-t", f"{(max_frames + 2) / RATE:.9f}", "-f", "s16le", "-"])
    except FileNotFoundError as error:
        raise ValueError(f"{path.name}: install ffmpeg/ffprobe or use an integer PCM WAV file") from error
    except (subprocess.CalledProcessError, ValueError) as error:
        raise ValueError(f"{path.name}: unable to decode sample") from error
    frames = len(pcm) // 2
    if not frames or frames > max_frames:
        raise ValueError(f"{path.name}: empty sample or sample bank is full ({max_frames / RATE:.2f} seconds free)")
    return pcm, max(1, round(frames * native_rate / RATE))


def step_effects(ids, values, label, warn):
    supported = {1, 2, 3, 4, 5, 6, 8, 16, 17, 18, 19, 20, 21}
    skipped = set(ids) - supported - {0}
    if skipped:
        warn(f"{label}: skipped unknown step FX {sorted(skipped)}")

    effects = []
    for effect in dict.fromkeys(20 if i in (16, 17, 18, 19) else i for i in ids if i in supported):
        if effect == 2:
            effects.append((2, max(1, min(127, round(64 * values.get("200", 1)))), 0))
        elif effect == 3:
            effects.append((3, max(1, min(127, round(values.get("100", 4)))),
                            max(1, min(127, round(32 * values.get("101", 1))))))
        elif effect == 4:
            effects.append((4, param(2 * (values.get("300", 0.5) - 0.5)), 0))
        elif effect in (5, 6):
            index = values.get("400")
            if index is not None:
                effects.append((effect, bounded(int(index), 0, SLICES - 1, label),
                                int(effect == 6 or values.get("401", 0) > 0.5)))
            elif effect == 6:
                effects.append((6, 0, 0))
        elif effect == 8:
            cutoff = values.get("700", 0.5)
            effects.append((8, param(cutoff if cutoff <= 1 else math.log(max(cutoff, 20) / 20, 1000)), 0))
        elif effect == 20:
            if "1301" in values or "1302" in values or any(i in (17, 18) for i in ids):
                warn(f"{label}: envelope keeps attack and release")
            effects.append((7, param(values.get("1300", 0.002) / 0.25), param(values.get("1303", 0.1) / 0.49)))
        elif effect == 21:
            low = (values.get("1400", 0) + values.get("1401", 0)) / 2
            high = (values.get("1403", 0) + values.get("1404", 0)) / 2
            effects.append((9, param((low + 1) / 2), param((high + 1) / 2)))
        else:
            effects.append((effect, 0, 0))
    return effects


def mixer_bytes(mixer, track, warn):
    ids = {10: 1, 14: 2, 15: 3, 21: 4, 22: 5, 23: 6, 24: 7, 25: 8, 9: 9, 8: 10}
    effects = []
    details = bytearray()
    for item in mixer.get("fxChain", []):
        if not item.get("enabled"):
            continue
        source_id = item.get("type")
        if source_id not in ids:
            warn(f"track {track + 1}: skipped unknown mixer FX {source_id}")
            continue
        values = item.get("params", [])

        def get(i, default):
            return values[i] if i < len(values) else default

        effect = ids[source_id]
        if source_id == 9:
            bits = round(max(1, min(24, get(0, 8))))
            rate = round(max(1, min(50, get(1, 4))))
            effects.append((effect, bits, rate))
            details.extend((param(get(2, 1)), 0, 0, 0))
            continue
        if source_id == 8:
            cutoff = param(math.log(max(20, get(0, 1000)) / 20, 1000))
            resonance = param(math.log(max(0.1, get(1, 1)) / 0.1, 100))
            mode = round(max(0, min(2, get(2, 0))))
            effects.append((effect, cutoff, resonance))
            details.extend((mode, 0, 0, 0))
            continue
        if source_id == 10:
            params = (get(2, 0.3), (get(0, 300) - 17.4) / 345.6)
        elif source_id == 14:
            params = (get(2, 0.33), get(0, 0.5))
        elif source_id == 15:
            params = (1 - 1 / max(1, get(1, 4)), (10 ** (get(0, -10) / 20) - 0.065) / 0.381)
        elif source_id == 21:
            gains = values[1:]
            tilt = (gains[-1] - gains[0]) / 24 if len(gains) >= 2 else 0
            params = (1, (1 + tilt) / 2)
        elif source_id == 22:
            params = ((get(0, 3) - 1) / 19, (get(1, 0.8) - 0.35) / 1.15)
        elif source_id == 23:
            params = ((get(0, 5) - 1) / 49, get(1, 0.5))
        elif source_id == 24:
            params = (get(2, 0.5), get(0, 1.5) / 10)
        else:
            params = (get(3, 0.5), get(0, 0.5) / 5)
        amount, color = (param(value) for value in params)
        effects.append((effect, amount, color))
        details.extend((*MIX_DEFAULTS[effect], int(amount == 0)))
    if len(effects) > MIX_SLOTS:
        raise ValueError(f"Track {track + 1} has more than {MIX_SLOTS} mixer effects")
    slots = (bytes((param(mixer.get("volume", 1)), param(mixer.get("pan", 0.5)))) +
             b"".join(bytes(effect) for effect in effects).ljust(MIX_SLOTS * 3, b"\0"))
    return slots, details.ljust(MIX_SLOTS * 4, b"\0")


def pattern_bytes(pattern, get_sample, warn, source_override, index_in_track, track, extra):
    name = pattern["name"]
    length = bounded(pattern.get("steps", 16), 1, STEPS, f"{name} steps")
    sync = bounded(pattern.get("syncBase", 0), 0, STEPS, f"{name} sync base")
    source = source_override.get(name, pattern.get("source", "sample")).lower()
    if source not in SOURCES:
        raise ValueError(f"{name}: unknown source {source!r}")
    slot = original_frames = 0
    if source == "sample":
        slot, original_frames = get_sample(pattern.get("sample", ""))
    volume = param(pattern.get("volume", 1))
    pan = param(pattern.get("pan", 0.5))
    tone = param(pattern.get("tone", 56 / 127))
    decay = param(pattern.get("decay", 42 / 127))
    shape = param(pattern.get("shape", 0))
    markers = list(pattern.get("sliceMarkers", []))
    if len(markers) > SLICES:
        raise ValueError(f"{name}: more than {SLICES} slice markers")
    if markers and source == "sample":
        markers = [round(65535 * bounded(m, 0, original_frames, f"{name} slice") / max(1, original_frames - 1))
                   for m in markers]
        markers = [min(65535, m) for m in markers]
        if markers != sorted(set(markers)):
            raise ValueError(f"{name}: slice markers must be in order and at distinct positions")
    else:
        markers = []
    result = bytearray(struct.pack(
        "<12B16H", SOURCES.index(source), slot, length, sync, volume, pan, tone, decay,
        len(markers), param(2 * pattern.get("fadeIn", 0)), param(2 * pattern.get("fadeOut", 0)), shape,
        *(markers + [0] * (SLICES - len(markers)))))
    active = set(pattern.get("activeSteps", []))
    for step in active:
        bounded(step, 1, STEPS, f"{name} active step")
    for index in range(1, STEPS + 1):
        key = str(index)
        label = f"{name}, step {index}"
        velocity = param(pattern.get("stepVelocities", {}).get(key, 1)) if index in active else 0
        pitch = bounded(pattern.get("stepPitches", {}).get(key, 0), -60, 67, f"{label} pitch")
        effects = step_effects(pattern.get("stepFX", {}).get(key, []),
                               pattern.get("stepFXParams", {}).get(key, {}), label, warn)
        effect, a, b = effects[0] if effects else (0, 0, 0)
        extra.extend((track, index_in_track, index - 1, *remaining) for remaining in effects[1:])
        result.extend(struct.pack("<I", velocity | (pitch + 60) << 7 | effect << 14 | a << 18 | b << 25))
    return result


def arrange(document, patterns):
    tracks = {}
    placement = {}
    clips = []
    assigned = set()

    def track(name, mixer=None):
        if name not in tracks:
            if len(tracks) == TRACKS:
                raise ValueError(f"Project has more than {TRACKS} tracks")
            mixer = mixer or {}
            tracks[name] = {"index": len(tracks), "patterns": [None] * PATTERNS, "mixer": mixer,
                            "title": mixer.get("title", "")}
        return tracks[name]

    def place(name, destination, preferred=None):
        if name not in patterns:
            raise ValueError(f"Project references unknown pattern {name!r}")
        index = destination["index"]
        if (index, name) not in placement:
            slots = destination["patterns"]
            if None not in slots:
                raise ValueError(f"Track {index + 1} has more than {PATTERNS} patterns")
            slot = preferred if preferred is not None and slots[preferred] is None else slots.index(None)
            placement[index, name] = slot
            slots[slot] = name
            assigned.add(name)
        return index, placement[index, name]

    for i, column in enumerate(document.get("layout", [])):
        destination = track(column.get("trackName", f"Track_{i}"), column)
        names = column.get("patterns", [])
        for j, name in enumerate(names[:PATTERNS]):
            if name:
                place(name, destination, j)
        for name in names[PATTERNS:]:
            if name:
                place(name, destination)

    for row in document.get("arrangement", []):
        destination = track(row["trackName"])
        for clip in row.get("clips", []):
            index, slot = place(clip["patternName"], destination)
            start = bounded(round(float(clip["startBeat"]) * PPQ), 0, 0x00FFFFFF, "Clip start")
            duration = bounded(round(float(clip["lengthBeats"]) * PPQ), 1, 65535, "Clip duration")
            clips.append((start, duration, index, slot))

    for name in (name for name in patterns if name not in assigned):
        free = next((t for t in tracks.values() if None in t["patterns"]), None)
        if free is None:
            free = track(f"FM-1 import {len(tracks) + 1}")
        place(name, free)

    if not clips:
        start = 0
        for name in document.get("chain", []):
            match = next(((t, s) for (t, n), s in placement.items() if n == name), None)
            if match is None:
                raise ValueError(f"Chain references unknown pattern {name!r}")
            p = patterns[name]
            length = bounded(p.get("steps", 16), 1, STEPS, f"{name} steps")
            sync = bounded(p.get("syncBase", 0), 0, STEPS, f"{name} sync base") or length
            duration = round(4 * PPQ * length / sync)
            clips.append((start, duration, *match))
            start += duration
    if len(clips) > CLIPS:
        raise ValueError(f"Song exceeds {CLIPS} clips")
    return tracks, clips


def encode_mulaw(pcm):
    output = bytearray(len(pcm) // 2)
    for i, (sample,) in enumerate(struct.iter_unpack("<h", pcm)):
        magnitude = min(32635, abs(sample)) + 132
        exponent = min(7, magnitude.bit_length() - 8)
        fraction = (magnitude >> (exponent + 3)) & 15
        output[i] = 255 ^ ((128 if sample < 0 else 0) | exponent << 4 | fraction)
    return output


def label_bytes(label, size):
    plain = unicodedata.normalize("NFKD", label)
    plain = "".join(c for c in plain if not unicodedata.combining(c))
    plain = "".join(c if c.isprintable() else " " for c in plain)
    return plain.encode("ascii", "replace")[:size - 1].ljust(size, b"\0")


def convert(path, sample_folders=(), bpm_override=None, source_override=None, warn=None, sample_format="pcm"):
    source_override = source_override or {}
    warn = warn or (lambda message: print(f"warning: {message}", file=sys.stderr))
    document = json.loads(path.read_text(encoding="utf-8-sig"))
    definitions = document["patterns"]
    patterns = {p["name"]: p for p in definitions}
    if len(patterns) != len(definitions) or any(not name for name in patterns):
        raise ValueError("Pattern names must be unique and nonempty")
    if source_override.keys() - patterns.keys():
        raise ValueError(f"Unknown source override pattern: {sorted(source_override.keys() - patterns.keys())}")
    tracks, clips = arrange(document, patterns)
    tempos = list(dict.fromkeys(p.get("bpm", 120) or 120 for p in definitions))
    bpm = bpm_override if bpm_override is not None else document.get("bpm", tempos[0] if tempos else 120)
    bounded(bpm, 30, 300, "Project BPM")
    if bpm_override is None and len(tempos) > 1:
        warn(f"several pattern tempos found; using {bpm} BPM. Use --bpm to choose the project tempo")

    pcm = bytearray()
    entries = []
    samples = {}
    stride = 1 if sample_format == "mulaw" else 2

    def get_sample(raw):
        if not raw:
            raise ValueError("A sample pattern has no audio path. Supply its audio or pass --source PATTERN=SOURCE.")
        resolved = sample_path(raw, path, sample_folders)
        if resolved not in samples:
            if len(samples) == TRACKS:
                raise ValueError(f"Sample bank exceeds {TRACKS} distinct samples")
            data, original_frames = decode_sample(resolved, (BANK_CAPACITY - BANK_HEADER - len(pcm)) // stride)
            entries.append((BANK_HEADER + len(pcm), len(data) // 2))
            samples[resolved] = len(samples), original_frames
            pcm.extend(encode_mulaw(data) if stride == 1 else data)
        return samples[resolved]

    project = bytearray(struct.pack("<4sHBB", b"BBL4", bpm, len(clips), 0))
    track_labels, pattern_labels = bytearray(), bytearray()
    track_mixes, track_details = bytearray(), bytearray()
    extra = []
    for index in range(TRACKS):
        t = next((item for item in tracks.values() if item["index"] == index), {"patterns": [], "mixer": {}})
        track_labels.extend(label_bytes(t.get("title") or "", 16))
        mixer = t["mixer"]
        slots, details = mixer_bytes(mixer, index, warn)
        track_mixes.extend(slots)
        track_details.extend(details)
        for slot in range(PATTERNS):
            if slot < len(t["patterns"]) and t["patterns"][slot] is not None:
                name = t["patterns"][slot]
                project.extend(pattern_bytes(patterns[name], get_sample, warn, source_override, slot, index, extra))
                pattern_labels.extend(label_bytes(name, 24))
            else:
                project.extend(struct.pack("<12B", 1, 0, 16, 0, 104, 64, 56, 42, 0, 0, 0, 0))
                project.extend(bytes(2 * SLICES) + struct.pack("<I", 60 << 7) * STEPS)
                pattern_labels.extend(bytes(24))
    for clip in clips:
        project.extend(struct.pack("<IHBB", *clip))
    project.extend(bytes(8 * (CLIPS - len(clips))))
    project.extend(track_labels + pattern_labels)
    if len(extra) > EXTRA_FX:
        raise ValueError(f"Project exceeds {EXTRA_FX} additional step effects")
    project.extend(struct.pack("<HH", len(extra), 0))
    for entry in extra:
        project.extend(bytes(entry))
    project.extend(bytes((EXTRA_FX - len(extra)) * 6))
    project.extend(track_mixes)
    project.extend(track_details)
    project.extend(bytes(4 + 8 * CHORD_STEPS))
    project = guard_project(project)
    assert len(project) == PROJECT_SIZE
    bank = bytearray(b"BLK2" if stride == 1 else b"BLK1")
    for entry in entries:
        bank.extend(struct.pack("<II", *entry))
    bank.extend(bytes(8 * (TRACKS - len(entries))))
    bank.extend(pcm)
    return project, bank


def load_virtual(project, bank):
    """Replace the two BlackLang files in the emulator's private flash image."""
    import fcntl

    path = VIRTUAL_DIR / "blacklang-virtual-flash.bin"
    if not path.is_file():
        raise ValueError("Initialize the virtual FM-1 first with fm1/tools/play-emulator.sh --bench 750")
    with (VIRTUAL_DIR / "blacklang-virtual.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as error:
            raise ValueError("Close the virtual FM-1 before importing a project") from error
        flash = bytearray(path.read_bytes())
        if len(flash) != 0x100000:
            raise ValueError("Expected a 1 MiB Virtual FM-1 flash image")
        for a, b, size, payload in [(*PROJECT_FLASH, project), (0x9D000, 0xBC000, 0x1F000, bank)]:
            flash[a:a + size] = b"\xff" * size
            flash[b:b + size] = b"\xff" * size
            head = struct.pack("<4sIII", b"FMF1", 1, len(payload), zlib.crc32(payload))
            flash[a:a + 20] = head + struct.pack("<I", zlib.crc32(head))
            flash[a + 32:a + 32 + len(payload)] = payload
        with tempfile.NamedTemporaryFile(dir=VIRTUAL_DIR, delete=False) as target:
            temporary = Path(target.name)
            try:
                target.write(flash)
                target.close()
                temporary.replace(path)
            finally:
                with contextlib.suppress(FileNotFoundError):
                    temporary.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("output", type=Path, help="directory for project.bl1 and samples.blk")
    parser.add_argument("--sample-dir", action="append", default=[], type=Path)
    parser.add_argument("--bpm", type=int)
    parser.add_argument("--virtual", action="store_true", help="also load the project into BlackLang's Virtual FM-1")
    parser.add_argument("--sample-format", choices=("pcm", "mulaw"), default="pcm",
                        help="16-bit PCM or 8-bit mu-law with twice the capacity")
    parser.add_argument("--source", action="append", default=[], metavar="PATTERN=SOURCE",
                        help=f"change a pattern's source ({', '.join(SOURCES)})")
    args = parser.parse_args()
    try:
        sources = dict(item.rsplit("=", 1) for item in args.source)
        project, bank = convert(args.project, args.sample_dir, args.bpm, sources, sample_format=args.sample_format)
        args.output.mkdir(parents=True, exist_ok=True)
        (args.output / "project.bl1").write_bytes(project)
        (args.output / "samples.blk").write_bytes(bank)
        if args.virtual:
            load_virtual(project, bank)
    except (OSError, ValueError, KeyError, TypeError, OverflowError, EOFError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Wrote {args.output / 'project.bl1'} and {args.output / 'samples.blk'}")
    if args.virtual:
        print(f"Loaded Virtual FM-1 flash at {VIRTUAL_DIR / 'blacklang-virtual-flash.bin'}")


if __name__ == "__main__":
    main()
