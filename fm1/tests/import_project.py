#!/usr/bin/env python3
"""Exercise the desktop importer and the firmware's real companion protocol."""
import json
import math
from pathlib import Path
import struct
import sys
import tempfile
import wave

FM1 = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(FM1 / "tools"), str(FM1 / "base/tools")]
from fm1_companion import Client, CompanionError, ServeLink
from project import CLIP_OFFSET, PATTERNS, PATTERN_BYTES, PROJECT_FIRST, PROJECT_STRIDE, TRACKS, convert


def check(transport, expression):
    result = transport.cmd(f"expect {expression}")
    assert result[-1].startswith("  ok"), result


def unpack_project(project):
    plain = bytearray(project[:PROJECT_FIRST])
    for offset in range(PROJECT_FIRST, len(project), PROJECT_STRIDE + 8):
        assert project[offset:offset + 8] == b"\xff" * 8
        plain.extend(project[offset + 8:offset + 8 + PROJECT_STRIDE])
    return plain


with tempfile.TemporaryDirectory() as directory:
    directory = Path(directory)
    frames = 8822
    with wave.open(str(directory / "tone.wav"), "wb") as audio:
        audio.setparams((2, 2, 44100, 0, "NONE", ""))
        audio.writeframes(b"".join(struct.pack("<hh", s, s // 2) for s in (
            round(27000 * math.sin(2 * math.pi * 440 * i / 44100)) for i in range(frames))))
    desktop = {
        "patterns": [
            {"name": "Tone", "sample": "C:\\Audio\\tone.wav", "bpm": 117, "steps": 9, "syncBase": 12,
             "activeSteps": [1, 4], "sliceMarkers": [0, 4410],
             "stepPitches": {"1": 3}, "stepVelocities": {"1": 0.8}, "stepFX": {"1": [5, 6]},
             "stepFXParams": {"1": {"400": 1}}},
            {"name": "Lead", "bpm": 117, "steps": 16, "activeSteps": [1, 5, 9, 13],
             "stepPitches": {"1": 0, "5": 4, "9": 7, "13": 12}},
        ],
        "layout": [{"trackName": "Track_0", "title": "Breaks", "patterns": ["Tone"], "pan": 0.15,
                    "fxChain": [{"type": 10, "enabled": True, "params": [120, 0.4, 0.3]},
                                {"type": 9, "enabled": True, "params": [6, 11, 0.25]},
                                {"type": 8, "enabled": True, "params": [20, 1, 2]}]},
                   {"trackName": "Track_1", "title": "Leads", "patterns": ["Lead", "", "Tone"]}],
        "arrangement": [{"trackName": "Track_1",
                         "clips": [{"patternName": "Lead", "startBeat": 1.25, "lengthBeats": 2.75}]}]
    }
    project_path = directory / "desktop.json"
    project_path.write_text(json.dumps(desktop))
    project, bank = convert(project_path, [directory], source_override={"Lead": "fm"})
    assert len(bank) == 68 + frames
    plain = unpack_project(project)
    assert struct.unpack_from("<IHBB", plain, CLIP_OFFSET) == (120, 264, 1, 0)
    names = CLIP_OFFSET + 512
    assert plain[names:].startswith(b"Breaks")
    assert plain[names + TRACKS * 16:].startswith(b"Tone")
    assert plain[names + TRACKS * 16 + (PATTERNS + 2) * 24:].startswith(b"Tone")
    legacy = bytearray(b"BBL3" + plain[4:8])
    for t in range(TRACKS):
        offset = 8 + t * PATTERNS * PATTERN_BYTES
        legacy.extend(plain[offset:offset + 4 * PATTERN_BYTES])
    legacy.extend(plain[CLIP_OFFSET:names + TRACKS * 16])
    for t in range(TRACKS):
        offset = names + TRACKS * 16 + t * PATTERNS * 24
        legacy.extend(plain[offset:offset + 4 * 24])
    mix_offset = names + TRACKS * (16 + PATTERNS * 24)
    assert struct.unpack_from("<6B", plain, mix_offset + 969) == (9, 6, 11, 10, 0, 64)
    assert struct.unpack_from("<8B", plain, mix_offset + 1080) == (32, 0, 0, 0, 2, 0, 0, 0)
    legacy.extend(plain[mix_offset:mix_offset + 1076])
    assert len(legacy) == 12092
    legacy[PROJECT_FIRST + 6:PROJECT_FIRST + 8] = b"AT"

    host = ServeLink([str(FM1 / "app/build/host/blacklang_host"), "--serve"])
    try:
        client = Client(host)
        assert client.hello()["name"] == "BLACKLANG"
        assert [f["name"] for f in client.files()] == ["project.bl1", "samples.blk"]
        client.write(1, bank, chunk=31, stop_after=512)
        assert client.write(1, bank) > 0
        client.write(0, legacy, chunk=31)
        assert client.read(0) == legacy
        check(host, "bpm 117")
        check(host, "mix_extra 47")
        host.cmd("turn 0 1")
        host.run(70)
        check(host, "track 2")
        check(host, "source 1")
        host.cmd("turn 2 15")
        host.run(70)
        check(host, "focused_slot 16")
        check(host, "selected_velocity 0")
        host.cmd("turn 0 -1")
        host.run(70)
        client.write(0, project)
        assert client.read(1) == bank
        assert client.read(0) == project

        check(host, "bpm 117")
        check(host, "source 0")
        check(host, "bank_frames 4411")
        check(host, "selected_pitch 3")
        check(host, "selected_velocity 102")
        check(host, "slices 2")
        check(host, "effect 5")
        check(host, "fx_count 2")
        check(host, "mix_effect 1")
        check(host, "mix_pan 19")
        check(host, "song_clips 1")

        _, compressed = convert(project_path, [directory], source_override={"Lead": "fm"}, sample_format="mulaw")
        assert len(compressed) == 68 + frames // 2
        assert compressed[:4] == b"BLK2"
        client.write(1, compressed)
        assert client.read(1) == compressed
        check(host, "bank_frames 4411")
        client.write(1, bank)

        host.cmd("turn 0 1")
        host.run(70)
        check(host, "track 2")
        check(host, "source 1")

        for file, payload in [(0, project), (1, bank)]:
            damaged = bytearray(payload)
            damaged[0] ^= 0xFF
            try:
                client.write(file, damaged)
            except CompanionError:
                pass
            else:
                raise AssertionError(f"Invalid data installed in file {file}")
            assert client.read(file) == payload

        host.cmd("buttons 1024")
        host.run(100)
        check(host, "active_slot 1")
        check(host, "playing 1")
        try:
            client.write(0, project)
        except CompanionError as error:
            assert error.code == "busy", error
        else:
            raise AssertionError("Project write was accepted while playing")
    finally:
        host.close()

print("Desktop conversion, split and resumed sample upload, readback, and validation passed.")
