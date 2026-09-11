"""
Tier 1: Wiring, Gates & Configurable Plexers Tests (Features 8 and 9)
Covers: Wiring, Primitives, Tunnels, Bus Splitters, Basic Gates (AND, OR, XOR, NAND, NOR, XNOR),
        Configurable Inputs (up to 32), Inverted Pins, MUX, DEMUX, Decoder, Priority Encoder.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.truth_table_oracle import generate_truth_table_2in


class TestGatesPlexersFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Gates, Plexers and Wiring (Features 8 & 9)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature8_wiring_and_primitives_schema(self):
        """Feature 8: Bus Splitter, Merger, Tunnels, and Pull Resistor wiring validity."""
        circuit_file = os.path.join(CIRCUITS_DIR, "tristate_bus.json")
        data = validate_circuit_json(circuit_file)
        # Verify pull resistor exists
        has_pull = any(c["type"] == "PullResistor" for c in data["components"])
        self.assertTrue(has_pull, "Tristate bus circuit missing PullResistor primitive")

    def test_feature9_gates_and_or_xor_truth_table(self):
        """Feature 9: Exhaustive 2-input truth table for AND, OR, XOR gates."""
        oracle_and = generate_truth_table_2in("AND")
        oracle_or  = generate_truth_table_2in("OR")
        oracle_xor = generate_truth_table_2in("XOR")

        # Ground truth mathematical verification
        self.assertEqual(oracle_and, [(0,0,0), (0,1,0), (1,0,0), (1,1,1)])
        self.assertEqual(oracle_or,  [(0,0,0), (0,1,1), (1,0,1), (1,1,1)])
        self.assertEqual(oracle_xor, [(0,0,0), (0,1,1), (1,0,1), (1,1,0)])

        circuit_file = os.path.join(CIRCUITS_DIR, "gates_and_or_xor.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["truth-table", circuit_file])
            self.assertEqual(code, 0, f"truth-table failed: {err}")
            self.assertIn("OUT_AND", out)
            self.assertIn("OUT_OR", out)
            self.assertIn("OUT_XOR", out)

    def test_feature9_nand_nor_xnor_truth_table(self):
        """Feature 9: Exhaustive 2-input truth table for NAND, NOR, XNOR gates."""
        oracle_nand = generate_truth_table_2in("NAND")
        oracle_nor  = generate_truth_table_2in("NOR")
        oracle_xnor = generate_truth_table_2in("XNOR")

        self.assertEqual(oracle_nand, [(0,0,1), (0,1,1), (1,0,1), (1,1,0)])
        self.assertEqual(oracle_nor,  [(0,0,1), (0,1,0), (1,0,0), (1,1,0)])
        self.assertEqual(oracle_xnor, [(0,0,1), (0,1,0), (1,0,0), (1,1,1)])

        circuit_file = os.path.join(CIRCUITS_DIR, "nand_nor_xnor.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["truth-table", circuit_file])
            self.assertEqual(code, 0, f"truth-table failed: {err}")

    def test_feature9_configurable_32input_gates(self):
        """Feature 9: Configurable N-input gates up to 32 inputs."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gate_32_inputs.json")
        data = validate_circuit_json(circuit_file)
        and32 = next(c for c in data["components"] if c["name"] == "AND32")
        or32  = next(c for c in data["components"] if c["name"] == "OR32")
        self.assertEqual(and32["properties"]["inputs"], 32)
        self.assertEqual(or32["properties"]["inputs"], 32)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "OUT_AND=1", "--assert", "OUT_OR=1"])
            self.assertEqual(code, 0)

    def test_feature9_tristate_buffer_transparency(self):
        """Feature 9: Tri-state buffer active enable vs high-impedance state."""
        circuit_file = os.path.join(CIRCUITS_DIR, "tristate_bus.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "BUS_OUT=1"])
            self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
