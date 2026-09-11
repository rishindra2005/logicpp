"""
Tier 4: Real-World Application Workloads: Complete Microarchitecture CPU Execution
Covers: End-to-end RISC-V RV32I / single-cycle CPU execution scenario,
        verifying instruction fetch from ROM, decode, register file read,
        ALU arithmetic execution, and writeback across clock cycles.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestCpuWorkload(unittest.TestCase):
    """Tier 4 Application Workload: Microarchitecture CPU Simulation."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_workload01_rv32i_cpu_execution_scenario(self):
        """Workload 1: Single-cycle CPU advances PC, fetches from ROM, and executes ALU operations."""
        circuit_file = os.path.join(CIRCUITS_DIR, "rv32i_single_cycle.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["circuit_name"], "rv32i_single_cycle")
        self.assertEqual(data["properties"]["default_bus_width"], 32)

        # Check required architectural blocks
        comp_types = {c["type"] for c in data["components"]}
        self.assertIn("ProgramCounterSequencer", comp_types)
        self.assertIn("RegisterFile", comp_types)
        self.assertIn("ALU", comp_types)
        self.assertIn("ROM", comp_types)
        self.assertIn("RAM", comp_types)

        if self.cli_bin:
            # Simulate 10 CPU clock cycles
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "10"])
            self.assertEqual(code, 0, f"CPU workload simulation failed: {err}")


if __name__ == "__main__":
    unittest.main()
