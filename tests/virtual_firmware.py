#!/usr/bin/env python3
"""Run the compiled .fwsc in the Virtual FM-1 and check audio and flash."""
import array
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import wave
import zlib

FM1 = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(FM1 / "tools"))
import project as importer


def boot(flash, keys, ms, take, strict=False, check_deadlines=False, max_block_us=None):
    emulator = FM1 / "emulator/fm1-emu-0.5.1-linux-x86_64/fm1-live"
    audio = flash.with_name(f"{take}.raw")
    env = {**os.environ, "FM1_BENCH_KEYS": keys, "FM1_BENCH_WAV": str(audio)}
    env.pop("FM1_BENCH_NOKEYS", None)
    if strict:
        env["FM1_STRICT"] = "1"
    if check_deadlines or max_block_us is not None:
        ram = audio.with_suffix(".ram")
        env["FM1_DUMPRAM"] = str(ram)
    subprocess.run([str(emulator), "--fwsc", str(FM1 / "app/build/blacklang.fwsc"),
                    "--mhz", "360", "--flash", str(flash), "--bench", str(ms)],
                   cwd=flash.parent, env=env, check=True)
    if check_deadlines or max_block_us is not None:
        disassembly = (FM1 / "app/build/blacklang.dis").read_text()
        address = re.search(r"<fm1b_dbg : ([0-9a-f]+) >", disassembly)
        assert address, "Audio diagnostics symbol is missing"
        offset = int(address[1], 16) - 0x1C00000
        magic, halves, max_us, _, _, late = struct.unpack_from("<6I", ram.read_bytes(), offset)
        assert magic == 0x44424731 and halves > 0, "Audio diagnostics were not initialized"
        assert late == 0, f"{take} missed {late} audio deadlines (slowest block {max_us} us)"
        if max_block_us is not None:
            assert max_us <= max_block_us, f"{take} took {max_us} us, expected no more than {max_block_us} us"
        print(f"{take}: no missed audio deadlines, slowest block {max_us} us", flush=True)
    return array.array("h", audio.read_bytes())


def peak(audio, start, end):
    return max(map(abs, audio[round(start * 88200):round(end * 88200)]), default=0)


with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    importer.VIRTUAL_DIR = directory
    flash = directory / "blacklang-virtual-flash.bin"
    audio = boot(flash,
                 "850:pot:790,1000:ENV,1190:ENV^,1280:GLO,1400:14@110,1650:14^,1740:GLO^,"
                 "2000:PLAY,2120:PLAY^,2200:HOME,2360:HOME^,2500:HOME,2600:PLAY,2750:PLAY^,2790:HOME^,"
                 "2850:GLO,2970:GLO^,3070:SCL,3210:SCL^,3350:e0:2,3500:e2:-1,3650:e3:-1,"
                 "3800:e4:-1,3950:e5:-2,4110:SAVE,4290:SAVE^",
                 4800, "edit", strict=True)
    assert peak(audio, 0, 1.5) == 0, "Sound before PLAY"
    assert peak(audio, 1.5, 2.6) > 1000, "Editor PLAY did not launch the unarmed pattern"
    image = flash.read_bytes()
    offset = importer.PROJECT_FLASH[0]
    magic, sequence, length, crc = struct.unpack_from("<4sIII", image, offset)
    assert (magic, sequence, length) == (b"FMF1", 1, importer.PROJECT_SIZE)
    data = image[offset + 32:offset + 32 + length]
    assert zlib.crc32(data) == crc and struct.unpack_from("<I", data, 8 + 44)[0] & 127 == 110
    detail_offset = importer.CLIP_OFFSET + 8 * importer.CLIPS + importer.TRACKS * (16 + importer.PATTERNS * 24) + 1076
    detail_offset += 8 * (1 + (detail_offset - importer.PROJECT_FIRST) // importer.PROJECT_STRIDE)
    assert struct.unpack_from("<4B", data, detail_offset) == (46, 126, 126, 0), "Mixer knob assignments were not saved"
    audio = boot(flash, "850:pot:790,1400:PLAY,1700:PLAY^", 2600, "reload")
    assert peak(audio, 0, 2.6) > 1000

    legacy_flash = directory / "legacy.bin"
    legacy_image = bytearray(image)
    first, second, region_size = importer.PROJECT_FLASH
    for base in (first, second):
        legacy_image[base:base + region_size] = b"\xff" * region_size
    pattern = struct.pack("<12B", 1, 0, 16, 0, 104, 64, 56, 42, 0, 0, 0, 0)
    pattern += bytes(32) + struct.pack("<I", 60 << 7) * 64
    old = bytearray(struct.pack("<4sHBB", b"BBL2", 117, 0, 0) + pattern * 32 + bytes(512 + 128 + 768))
    struct.pack_into("<I", old, 8 + 44, (60 << 7) | 101)
    old_base = 0x97000
    old_head = struct.pack("<4sIII", b"FMF1", 5, len(old), zlib.crc32(old))
    legacy_image[old_base:old_base + 20] = old_head + struct.pack("<I", zlib.crc32(old_head))
    legacy_image[old_base + 32:old_base + 32 + len(old)] = old
    legacy_flash.write_bytes(legacy_image)
    audio = boot(legacy_flash, "850:pot:790,1200:PLAY,1320:PLAY^,1650:HOME,1750:PLAY,1880:PLAY^,1920:HOME^,"
                 "2050:SAVE,2180:SAVE^", 3000, "legacy-migration")
    assert peak(audio, 0.8, 1.8) > 1000, "Legacy slot did not play"
    upgraded = legacy_flash.read_bytes()
    assert struct.unpack_from("<4sII", upgraded, first) == (b"FMF1", 1, importer.PROJECT_SIZE)
    assert struct.unpack_from("<4sH", upgraded, first + 32) == (b"BBL5", 117)
    assert upgraded[old_base:old_base + 32 + len(old)] == legacy_image[old_base:old_base + 32 + len(old)]

    with wave.open(str(directory / "sample.wav"), "wb") as audio_file:
        audio_file.setparams((1, 2, 22050, 0, "NONE", ""))
        audio_file.writeframes(b"".join(struct.pack("<h", round(25000 * math.sin(2 * math.pi * 440 * i / 22050)))
                                        for i in range(4411)))
    desktop = directory / "mixed.json"
    desktop.write_text(json.dumps({
        "patterns": [{"name": "Sample", "sample": "sample.wav", "activeSteps": [1], "steps": 16},
                     {"name": "Lead", "source": "fm", "activeSteps": [9], "steps": 16}],
        "layout": [{"trackName": "A", "patterns": ["Sample"], "pan": 0},
                   {"trackName": "B", "patterns": ["Lead"], "pan": 1}],
    }))
    imported = importer.convert(desktop, sample_format="mulaw")
    importer.load_virtual(*imported)
    audio = boot(flash, "850:pot:790,1200:PLAY,1330:PLAY^,1450:21,1580:21^,"
                 "1690:PLAY,1880:PLAY^", 4800, "mixed")
    assert max(map(abs, audio[::2])) > 1000, "Imported sample did not reach the left channel"
    assert max(map(abs, audio[1::2])) > 1000, "FM synth did not reach the right channel"
    assert peak(audio, 0, 0.8) == 0, "Sound before PLAY"

    with wave.open(str(directory / "sample-polyphony.wav"), "wb") as audio_file:
        audio_file.setparams((1, 2, 22050, 0, "NONE", ""))
        audio_file.writeframes(b"".join(struct.pack("<h", round(10000 * math.sin(2 * math.pi * 300 * i / 22050)))
                                        for i in range(44100)))
    desktop.write_text(json.dumps({
        "patterns": [{"name": "Lead", "source": "sample", "sample": "sample-polyphony.wav", "steps": 16}],
        "layout": [{"trackName": "Lead", "patterns": ["Lead"]}],
    }))
    importer.load_virtual(*importer.convert(desktop))
    notes = ",".join(f"{1130 + i * 12}:m90{35 + i:02x}64" for i in range(32))
    audio = boot(flash, "850:pot:1000,940:ENV,1050:ENV^," + notes, 1900, "sample-polyphony",
                 strict=True, check_deadlines=True, max_block_us=2300)
    assert peak(audio, 1.6, 1.85) > 1000, "The held sample voices did not reach the output"

    heavy = {"bpm": 210, "patterns": [], "layout": [], "arrangement": []}
    for i in range(8):
        name = f"FM6 {i + 1}"
        heavy["patterns"].append({
            "name": name, "source": "fm6", "steps": 64, "decay": 0.76, "tone": 0.65, "shape": (i + 2) / 10,
            "activeSteps": list(range(1, 65)), "stepPitches": {str(s): i * 2 - 14 + s % 3 for s in range(1, 65)},
        })
        heavy["layout"].append({"title": name, "trackName": name, "patterns": [name]})
        heavy["arrangement"].append({"trackName": name, "clips": [
            {"patternName": name, "startBeat": 0, "lengthBeats": 4},
        ]})
    desktop.write_text(json.dumps(heavy))
    importer.load_virtual(*importer.convert(desktop))
    play_arrangement = "850:pot:1000,940:SEQ,1100:SEQ^,1180:PLAY,1400:PLAY^"
    audio = boot(flash, play_arrangement, 1900, "fm6-load", strict=True, check_deadlines=True)
    assert len(audio) > 128000, "Too few frames in the eight-track FM test"
    assert 10000 < max(map(abs, audio)) < 32000, "Unexpected level in the eight-track FM6 test"

    for pattern in heavy["patterns"]:
        pattern["source"] = "fm"
    desktop.write_text(json.dumps(heavy))
    importer.load_virtual(*importer.convert(desktop))
    audio = boot(flash, play_arrangement, 1900, "fm2-load", strict=True, check_deadlines=True)
    assert len(audio) > 128000 and 10000 < max(map(abs, audio)) < 32000, "Unexpected FM2 stress output"

    sound_bank = ("supersaw", "pulse-stack", "bowed-string", "reed-pipe", "grain-cloud",
                  "vosim", "wave-terrain", "electric-tines")
    for pattern, source in zip(heavy["patterns"], sound_bank):
        pattern["source"] = source
    desktop.write_text(json.dumps(heavy))
    importer.load_virtual(*importer.convert(desktop))
    audio = boot(flash, play_arrangement, 1900, "synth-load", strict=True, check_deadlines=True)
    assert len(audio) > 128000 and max(map(abs, audio)) > 5000, "New synth arrangement did not play"

    preset_flash = directory / "presets.bin"
    boot(preset_flash, "1000:SCL,1170:SCL^,1260:GLO,1400:SCL,1550:SCL^,1630:GLO^,"
         "1760:SCL,1920:SCL^,2020:GLO,2150:SCL,2300:SCL^,2380:GLO^,"
         "2500:SAVE,2670:SAVE^,2800:SCL,2960:SCL^", 3400, "save-user-preset", strict=True)
    preset_region = preset_flash.read_bytes()[0xDE000:0xE0000]
    assert b"BLP1" in preset_region and b"User 01" in preset_region, "User preset bank did not reach flash"

    boot(preset_flash, "1000:SCL,1170:SCL^,1260:GLO,1400:SCL,1550:SCL^,1630:GLO^,"
         "1760:ARP,1930:ARP^,2060:SCL,2210:SCL^,2340:ENV,2500:ENV^,"
         "2620:GLO,2760:14@110,2900:14^,2970:GLO^,3120:FX,3270:FX^,"
         "3380:GLO,3510:SCL,3660:SCL^,3720:GLO^,3840:ARP,4000:ARP^,"
         "4120:SCL,4270:SCL^,4380:SAVE,4540:SAVE^", 4800, "save-step-preset", strict=True)
    image = preset_flash.read_bytes()
    magic, sequence, length, crc = struct.unpack_from("<4sIII", image, offset)
    assert (magic, sequence, length) == (b"FMF1", 1, importer.PROJECT_SIZE)
    data = image[offset + 32:offset + 32 + length]
    assert zlib.crc32(data) == crc and data[:4] == b"BBL7" and data[7] == 1
    assert data[8] == 1 and data[8 + 12 + 1] == 28, "Loaded user preset did not set the pattern FM patch"
    audio = boot(preset_flash, "850:pot:790,1400:PLAY,1700:PLAY^", 2600, "reload-step-preset", strict=True)
    assert peak(audio, 1.1, 2.6) > 1000, "Project with a saved step preset did not reload"

print("Virtual FM-1 passed preset persistence, mixer editing, legacy migration, and eight-track synth stress tests.")
