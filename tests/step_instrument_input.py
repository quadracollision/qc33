#!/usr/bin/env python3
"""A step key and ALGO can arrive in the same panel scan."""
from pathlib import Path
import sys
import tempfile

FM1 = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(FM1 / "base/tools"))
from fm1_companion import ServeLink


def check(sim, expression):
    result = sim.cmd(f"expect {expression}")
    assert result[-1].startswith("  ok "), result


def select_step(sim, key):
    sim.cmd(f"key {key} 100")
    sim.run(30)
    sim.cmd(f"key {key} 0")
    sim.run(30)


with tempfile.TemporaryDirectory() as directory:
    sim = ServeLink([str(FM1 / "app/build/host/blacklang_host"), "--serve", directory])
    try:
        sim.run(650)
        sim.cmd("buttons 1")  # FX
        sim.run(30)
        sim.cmd("buttons 0")
        sim.run(30)
        check(sim, "selected_step 1")

        sim.cmd("key 2 100")  # Second white key.
        sim.cmd("turn 1 1")  # ALGO.
        sim.run(30)
        check(sim, "selected_step 2")
        check(sim, "step_instrument 44")
        sim.cmd("key 2 0")
        sim.run(30)

        select_step(sim, 0)
        check(sim, "step_instrument 43")
        select_step(sim, 4)
        check(sim, "step_instrument 43")
    finally:
        sim.close()
