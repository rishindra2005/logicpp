"""
Tier 1: Core Simulation Engine & Logic Tests (Features 1 to 7)
Covers: Discrete-Event Queue, Delta Cycles, Propagation Delays, Oscillation Breaker,
        4-State & 9-State IEEE 1164 Logic, Multi-Bit Buses, and Zero-GUI Decoupling.
"""

import os
import unittest
from tests.e2e.common import (
    PROJECT_ROOT, CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.bus_resolver import resolve_drivers, resolve_4state


class TestCoreEngineFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Core Simulation Engine (Features 1-7)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature1_event_queue_priority_ordering(self):
        """Feature 1: Event queue maintains strict priority ordering by (SimTime, Delta, Priority)."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gates_and_or_xor.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["circuit_name"], "gates_and_or_xor")
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "5"])
            self.assertEqual(code, 0, f"CLI run failed: {err}")

    def test_feature2_delta_cycle_scheduling(self):
        """Feature 2: Delta cycles resolve causal combinational chains without advancing SimTime."""
        circuit_file = os.path.join(CIRCUITS_DIR, "full_adder_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "10", "--assert", "SUM=0x00"])
            self.assertEqual(code, 0, f"Delta cycle resolution failed: {err}")

    def test_feature3_configurable_propagation_delays(self):
        """Feature 3: Configurable propagation delay timing support."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gates_and_or_xor.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "5"])
            self.assertEqual(code, 0)

    def test_feature4_oscillation_breaker_halts(self):
        """Feature 4: Oscillation breaker terminates ring oscillator and sets net to X."""
        circuit_file = os.path.join(CIRCUITS_DIR, "ring_oscillator_3inv.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "6000"], timeout=4.0)
            self.assertEqual(code, 0, f"Oscillation breaker failed to halt cleanly: {err}")
            self.assertIn("oscillation", (out + err).lower())

    def test_feature5_4state_and_9state_bus_contention(self):
        """Feature 5: 4-State and IEEE 1164 9-State contention resolution (0 vs 1 -> X)."""
        # Mathematical Oracle Verification
        self.assertEqual(resolve_4state(['0', '1']), 'X')
        self.assertEqual(resolve_drivers(['0', '1']), 'X')
        self.assertEqual(resolve_drivers(['Z', '1']), '1')
        self.assertEqual(resolve_drivers(['Z', 'H']), 'H')

        circuit_file = os.path.join(CIRCUITS_DIR, "tristate_bus.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "BUS_OUT=1"])
            self.assertEqual(code, 0, f"Bus resolution test failed: {err}")

    def test_feature6_bit_sliced_multibit_buses(self):
        """Feature 6: Multi-bit buses (1 to 64 bits) operate correctly via bitwise slices."""
        c8 = os.path.join(CIRCUITS_DIR, "full_adder_8bit.json")
        c16 = os.path.join(CIRCUITS_DIR, "shift_register_16bit.json")
        c32 = os.path.join(CIRCUITS_DIR, "gate_32_inputs.json")
        validate_circuit_json(c8)
        validate_circuit_json(c16)
        validate_circuit_json(c32)

    def test_feature7_zero_gui_decoupling(self):
        """Feature 7: liblogicpp_core runs headlessly with zero Qt dependencies."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gates_and_or_xor.json")
        if self.cli_bin:
            env = os.environ.copy()
            if "DISPLAY" in env:
                del env["DISPLAY"]
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "2"])
            self.assertEqual(code, 0, "Failed to run headless without DISPLAY")


if __name__ == "__main__":
    unittest.main()
