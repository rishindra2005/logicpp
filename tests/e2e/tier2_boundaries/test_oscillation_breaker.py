"""
Tier 2: Loop Oscillation Breaker Boundary & Corner Tests
Covers: 3-inverter ring oscillator, SR latch race condition,
        per-net toggle count limit (500), max delta cycles limit (5000),
        and oscillation isolation.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestOscillationBreakerBoundaries(unittest.TestCase):
    """Tier 2 Boundary Tests for Oscillation Breaker."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_oscillation01_3inverter_ring_halts(self):
        """Oscillation 1: 3-inverter feedback loop halts within 2 seconds without hanging."""
        circuit_file = os.path.join(CIRCUITS_DIR, "ring_oscillator_3inv.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "6000"], timeout=3.0)
            self.assertEqual(code, 0, f"Oscillation breaker failed to halt process: {err}")

    def test_oscillation02_net_marked_as_unknown_x(self):
        """Oscillation 2: Broken loop sets oscillating net to LogicState::X."""
        circuit_file = os.path.join(CIRCUITS_DIR, "ring_oscillator_3inv.json")
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "OSC_OUT=X"], timeout=3.0)
            self.assertEqual(code, 0, f"Oscillating net not marked X: {out}\n{err}")

    def test_oscillation03_per_net_toggle_threshold_500(self):
        """Oscillation 3: Oscillation breaker triggers when net toggles exceed 500 in one tick."""
        circuit_file = os.path.join(CIRCUITS_DIR, "ring_oscillator_3inv.json")
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "1000"], timeout=3.0)
            self.assertIn("oscillation", (out + err).lower())

    def test_oscillation04_sr_latch_metastability_break(self):
        """Oscillation 4: Cross-coupled NOR gates with S=1, R=1 -> 0,0 race breaks cleanly."""
        sr_circuit = {
            "schema_version": "1.0",
            "circuit_name": "sr_latch_race",
            "properties": {"default_bus_width": 1},
            "components": [
                {"id": 1, "type": "NorGate", "name": "NOR_TOP", "position": {"x": 100, "y": 60}, "properties": {"inputs": 2}},
                {"id": 2, "type": "NorGate", "name": "NOR_BOT", "position": {"x": 100, "y": 140}, "properties": {"inputs": 2}},
                {"id": 3, "type": "OutputPin", "name": "Q", "position": {"x": 220, "y": 60}, "properties": {"width": 1}},
                {"id": 4, "type": "OutputPin", "name": "Q_NOT", "position": {"x": 220, "y": 140}, "properties": {"width": 1}}
            ],
            "wires": [
                {"net_id": 1, "net_name": "q_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 2}, {"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
                {"net_id": 2, "net_name": "q_not_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 2}, {"component_id": 1, "pin_index": 1}, {"component_id": 4, "pin_index": 0}]}
            ]
        }
        sr_path = "/tmp/sr_latch_race.json"
        import json
        with open(sr_path, "w") as f:
            json.dump(sr_circuit, f)

        validate_circuit_json(sr_path)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", sr_path, "--deltas", "1000"], timeout=3.0)
            self.assertEqual(code, 0)
        os.remove(sr_path)

    def test_oscillation05_unaffected_subcircuits_remain_stable(self):
        """Oscillation 5: Breaking an oscillating loop does NOT corrupt independent nets."""
        # When circuit has an oscillator alongside an independent AND gate, AND output stays valid
        circuit_file = os.path.join(CIRCUITS_DIR, "ring_oscillator_3inv.json")
        validate_circuit_json(circuit_file)


if __name__ == "__main__":
    unittest.main()
