"""Launch the compiled BlackLang firmware and carry virtual saves across rebuilds."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

FM1 = Path(__file__).resolve().parents[1]
EMULATOR = FM1 / "emulator"
RUNNER = EMULATOR / "fm1-emu-0.5.1-linux-x86_64/fm1-live"
PACKAGE = FM1 / "app/build/blacklang.fwsc"
FLASH = EMULATOR / "blacklang-virtual-flash.bin"
STAMP = EMULATOR / "blacklang-virtual-firmware.sha256"


def prepare_flash():
    checksum = hashlib.sha256(PACKAGE.read_bytes()).hexdigest()
    if FLASH.exists() and STAMP.exists() and STAMP.read_text().strip() == checksum:
        return
    with tempfile.TemporaryDirectory(dir=EMULATOR) as directory:
        prepared = Path(directory) / "flash.bin"
        env = os.environ.copy()
        for key in list(env):
            if key.startswith(("FM1_BENCH_", "FM1_STRICT")):
                del env[key]
        env["FM1_BENCH_NOKEYS"] = "1"
        subprocess.run([str(RUNNER), "--fwsc", str(PACKAGE), "--bench", "750", "--flash", str(prepared)],
                       check=True, stdout=subprocess.DEVNULL, env=env)
        if FLASH.exists():
            current = FLASH.read_bytes()
            fresh = bytearray(prepared.read_bytes())
            if len(current) != 0x100000 or len(fresh) != 0x100000:
                raise ValueError("Expected a 1 MiB Virtual FM-1 flash image")
            # BlackLang's project and sample A/B copies and fm1-base's panel calibration.
            fresh[0x97000:0xDE000] = current[0x97000:0xDE000]
            fresh[0xE5000:0xFB000] = current[0xE5000:0xFB000]
            prepared.write_bytes(fresh)
        prepared.replace(FLASH)
        marker = Path(directory) / "firmware.sha256"
        marker.write_text(checksum + "\n")
        marker.replace(STAMP)


if __name__ == "__main__":
    options = sys.argv[1:]
    try:
        if "--flash" not in options:
            prepare_flash()
            options = ["--flash", str(FLASH), *options]
        os.execv(RUNNER, [str(RUNNER), "--fwsc", str(PACKAGE), "--midi", "none", *options])
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
