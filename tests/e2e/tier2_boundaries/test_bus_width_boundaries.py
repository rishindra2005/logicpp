"""
Tier 2: Bus Width Boundary & Corner Tests
Covers: 1-bit scalar, 64-bit max width, 0-bit invalid rejection,
        65-bit overflow rejection, and mismatched width connection errors.
"""

import os
import json
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestBusWidthBoundaries(unittest.TestCase):
    """Tier 2 Boundary Tests for Bus Width Limits (1-64 bits)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_boundary01_1bit_scalar_bus(self):
        """Boundary 1: 1-bit bus functions strictly as a scalar logic net."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gates_and_or_xor.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["properties"]["default_bus_width"], 1)

    def test_boundary02_64bit_max_bus(self):
        """Boundary 2: 64-bit maximum bus width handles 0xFFFFFFFFFFFFFFFF without integer overflow."""
        c64_path = "/tmp/circuit_64bit_test.json"
        c64_data = {
            "schema_version": "1.0",
            "circuit_name": "circuit_64bit_test",
            "properties": {"default_bus_width": 64},
            "components": [
                {"id": 1, "type": "InputPin", "name": "IN64", "position": {"x": 40, "y": 60}, "properties": {"width": 64, "default_value": "0xFFFFFFFFFFFFFFFF"}},
                {"id": 2, "type": "OutputPin", "name": "OUT64", "position": {"x": 200, "y": 60}, "properties": {"width": 64}}
            ],
            "wires": [
                {"net_id": 1, "net_name": "net64", "bit_width": 64, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}]}
            ]
        }
        with open(c64_path, "w") as f:
            json.dump(c64_data, f)

        validate_circuit_json(c64_path)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", c64_path, "--assert", "OUT64=0xFFFFFFFFFFFFFFFF"])
            self.assertEqual(code, 0)
        os.remove(c64_path)

    def test_boundary03_0bit_rejection(self):
        """Boundary 3: Width of 0 bits must be rejected as invalid schema/netlist."""
        c0_path = "/tmp/circuit_0bit_invalid.json"
        c0_data = {
            "schema_version": "1.0",
            "circuit_name": "circuit_0bit_invalid",
            "properties": {"default_bus_width": 0},
            "components": [
                {"id": 1, "type": "InputPin", "name": "IN0", "position": {"x": 40, "y": 60}, "properties": {"width": 0}}
            ],
            "wires": [
                {"net_id": 1, "net_name": "net0", "bit_width": 0, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}]}
            ]
        }
        with open(c0_path, "w") as f:
            json.dump(c0_data, f)

        # Oracle validation helper should catch width 0
        with self.assertRaises(AssertionError):
            validate_circuit_json(c0_path)

        if self.cli_bin:
            code, out, err = run_cli_command(["run", c0_path])
            self.assertNotEqual(code, 0, "CLI should reject 0-bit width")
        os.remove(c0_path)

    def test_boundary04_65bit_overflow_rejection(self):
        """Boundary 4: Width exceeding 64 bits (>64) must be rejected with an error."""
        c65_path = "/tmp/circuit_65bit_invalid.json"
        c65_data = {
            "schema_version": "1.0",
            "circuit_name": "circuit_65bit_invalid",
            "properties": {"default_bus_width": 65},
            "components": [
                {"id": 1, "type": "InputPin", "name": "IN65", "position": {"x": 40, "y": 60}, "properties": {"width": 65}}
            ],
            "wires": [
                {"net_id": 1, "net_name": "net65", "bit_width": 65, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}]}
            ]
        }
        with open(c65_path, "w") as f:
            json.dump(c65_data, f)

        with self.assertRaises(AssertionError):
            validate_circuit_json(c65_path)

        if self.cli_bin:
            code, out, err = run_cli_command(["run", c65_path])
            self.assertNotEqual(code, 0, "CLI should reject 65-bit width")
        os.remove(c65_path)

    def test_boundary05_mismatched_width_connection_rejection(self):
        """Boundary 5: Connecting pins of differing widths (e.g. 8-bit to 16-bit) triggers net error."""
        c_mismatch_path = "/tmp/circuit_width_mismatch.json"
        c_data = {
            "schema_version": "1.0",
            "circuit_name": "circuit_width_mismatch",
            "properties": {"default_bus_width": 8},
            "components": [
                {"id": 1, "type": "InputPin", "name": "IN8", "position": {"x": 40, "y": 60}, "properties": {"width": 8}},
                {"id": 2, "type": "OutputPin", "name": "OUT16", "position": {"x": 200, "y": 60}, "properties": {"width": 16}}
            ],
            "wires": [
                {"net_id": 1, "net_name": "mismatched_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}]}
            ]
        }
        with open(c_mismatch_path, "w") as f:
            json.dump(c_data, f)

        if self.cli_bin:
            code, out, err = run_cli_command(["run", c_mismatch_path])
            self.assertNotEqual(code, 0, "CLI should reject mismatched pin-to-wire width")
        os.remove(c_mismatch_path)


if __name__ == "__main__":
    unittest.main()
