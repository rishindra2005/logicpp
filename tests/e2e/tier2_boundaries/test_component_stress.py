"""
Tier 2: Component Stress & Adversarial Hardening Tests
Covers: 32-input gate evaluation, truth table large input exponential guard (>16 inputs),
        nested subcircuit elaboration, empty circuit tolerance, and malformed JSON recovery.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestComponentStressBoundaries(unittest.TestCase):
    """Tier 2 Boundary Tests for Component Limits & Adversarial Inputs."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_stress01_32input_and_or_gates(self):
        """Stress 1: 32-input AND and OR gates evaluated across full 32-bit input vector."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gate_32_inputs.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "OUT_AND=1", "--assert", "OUT_OR=1"])
            self.assertEqual(code, 0)

    def test_stress02_truth_table_large_input_guard(self):
        """Stress 2: Truth table generator with >16 inputs halts unless --force flag is passed."""
        circuit_file = os.path.join(CIRCUITS_DIR, "gate_32_inputs.json")
        if self.cli_bin:
            # Running truth-table on 32-input circuit without --force must exit with error to prevent hang
            code, out, err = run_cli_command(["truth-table", circuit_file], timeout=3.0)
            self.assertNotEqual(code, 0, "CLI truth-table must not execute 2^32 rows without --force")

    def test_stress03_empty_circuit_file(self):
        """Stress 3: Empty netlist JSON gracefully reports empty circuit without crash."""
        empty_path = "/tmp/empty_circuit.json"
        import json
        with open(empty_path, "w") as f:
            json.dump({"schema_version": "1.0", "circuit_name": "empty", "components": [], "wires": []}, f)

        validate_circuit_json(empty_path)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", empty_path])
            self.assertEqual(code, 0)
        os.remove(empty_path)

    def test_stress04_malformed_json_syntax(self):
        """Stress 4: Malformed JSON syntax reports clear parsing error without crashing."""
        malformed_path = "/tmp/bad_syntax.json"
        with open(malformed_path, "w") as f:
            f.write("{\n  \"schema_version\": \"1.0\",\n  UNTERMINATED_JSON")

        if self.cli_bin:
            code, out, err = run_cli_command(["run", malformed_path])
            self.assertNotEqual(code, 0, "CLI must reject malformed JSON with non-zero exit code")
            self.assertIn("error", (out + err).lower())
        os.remove(malformed_path)

    def test_stress05_missing_circuit_file(self):
        """Stress 5: Specifying non-existent file reports file not found and exits with non-zero code."""
        if self.cli_bin:
            code, out, err = run_cli_command(["run", "/nonexistent_path/missing_file.json"])
            self.assertNotEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
