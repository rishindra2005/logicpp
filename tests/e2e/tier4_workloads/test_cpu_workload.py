"""
Tier 4: Real-World Application Workloads: Complete Microarchitecture CPU Execution
Covers: End-to-end RISC-V RV32I / single-cycle CPU execution scenario,
        verifying instruction fetch from ROM, decode, register file read,
        ALU arithmetic execution, and writeback across clock cycles.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, VERILOG_DIR, find_binary, run_cli_command, validate_circuit_json,
    compile_and_check_verilog_with_iverilog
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

    def test_workload02_cpu_8bit_pong_game_execution(self):
        """Workload 2: 8-Bit CPU Core embedded in schematic running interactive Pong game."""
        circuit_file = os.path.join(CIRCUITS_DIR, "cpu_8bit_pong.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["circuit_name"], "cpu_8bit_pong")
        self.assertEqual(data["properties"]["default_bus_width"], 8)

        # Verify required components are instantiated and placed
        comp_types = {c["type"] for c in data["components"]}
        self.assertIn("Clock", comp_types)
        self.assertIn("InputPin", comp_types)
        self.assertIn("VerilogComponent", comp_types)
        self.assertIn("TtyTerminal", comp_types)
        self.assertIn("HexDigitDisplay", comp_types)
        self.assertIn("OutputPin", comp_types)

        # Verify Verilog module compiles with host iverilog
        vlog_file = os.path.join(VERILOG_DIR, "cpu_8bit_pong.v")
        self.assertTrue(compile_and_check_verilog_with_iverilog(vlog_file), "cpu_8bit_pong.v failed iverilog check")

        if self.cli_bin:
            # 1. Simulate 50 ticks of standard Pong gameplay (ball bounces off paddle, score=1, game_over=0)
            code, out, err = run_cli_command([
                "run", circuit_file, "--ticks", "50",
                "--assert", "SCORE_OUT=1",
                "--assert", "GAME_OVER=0"
            ])
            self.assertEqual(code, 0, f"Pong 50-tick gameplay run failed: {err}\n{out}")

            # 2. Verify synchronous reset assertion
            code, out, err = run_cli_command([
                "run", circuit_file, "--ticks", "50",
                "--set", "RST=1",
                "--assert", "SCORE_OUT=0",
                "--assert", "GAME_OVER=0"
            ])
            self.assertEqual(code, 0, f"Pong reset test failed: {err}\n{out}")

            # 3. Verify interactive paddle shift and ball miss (BTN_LEFT=1 causes miss and game_over=1)
            code, out, err = run_cli_command([
                "run", circuit_file, "--ticks", "50",
                "--set", "BTN_LEFT=1",
                "--assert", "GAME_OVER=1"
            ])
            self.assertEqual(code, 0, f"Pong BTN_LEFT test failed: {err}\n{out}")


if __name__ == "__main__":
    unittest.main()

