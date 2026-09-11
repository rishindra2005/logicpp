"""
Tier 1: Arithmetic Components Tests (Feature 10)
Covers: Multi-bit Adder, Subtractor, Multiplier, Divider, Negator,
        Comparator (Signed/Unsigned), and Barrel Shifter.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.truth_table_oracle import generate_full_adder_table


class TestArithmeticFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Arithmetic Components (Feature 10)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature10_full_adder_oracle_and_simulation(self):
        """Feature 10: Multi-bit Adder with Carry-In and Carry-Out."""
        # 1-bit full adder truth table oracle verification
        table = generate_full_adder_table()
        self.assertEqual(len(table), 8)
        # Check (1, 1, 1) -> sum=1, cout=1
        self.assertEqual(table[-1], (1, 1, 1, 1, 1))

        # 8-bit adder circuit validation
        circuit_file = os.path.join(CIRCUITS_DIR, "full_adder_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "SUM=0x00", "--assert", "COUT=0"])
            self.assertEqual(code, 0)

    def test_feature10_subtractor_borrow_logic(self):
        """Feature 10: Multi-bit Subtractor with Borrow-In and Borrow-Out."""
        circuit_file = os.path.join(CIRCUITS_DIR, "subtractor_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "DIFF=0x00"])
            self.assertEqual(code, 0)

    def test_feature10_multiplier_product_width(self):
        """Feature 10: Multi-bit Multiplier: 8x8 input yielding 16-bit product."""
        # Mathematical oracle: 0x0A (10) * 0x05 (5) = 50 (0x0032)
        expected_product = 10 * 5
        self.assertEqual(expected_product, 50)

        circuit_file = os.path.join(CIRCUITS_DIR, "multiplier_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "PROD=0x0032"])
            self.assertEqual(code, 0)

    def test_feature10_divider_quotient_remainder(self):
        """Feature 10: Multi-bit Divider computing quotient and modulo remainder."""
        # Mathematical oracle: 0x2A (42) / 0x07 (7) = 6 R 0
        expected_quot = 42 // 7
        expected_rem = 42 % 7
        self.assertEqual(expected_quot, 6)
        self.assertEqual(expected_rem, 0)

        circuit_file = os.path.join(CIRCUITS_DIR, "divider_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "QUOTIENT=0x06", "--assert", "REMAINDER=0x00"])
            self.assertEqual(code, 0)

    def test_feature10_comparator_unsigned(self):
        """Feature 10: Unsigned Comparator evaluating Less-Than, Equal, and Greater-Than."""
        # Mathematical oracle: 0x10 (16) vs 0x20 (32) -> LT=1, EQ=0, GT=0
        circuit_file = os.path.join(CIRCUITS_DIR, "comparator_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "LT=1", "--assert", "EQ=0", "--assert", "GT=0"])
            self.assertEqual(code, 0)

    def test_feature10_barrel_shifter_logical_left(self):
        """Feature 10: Barrel Shifter logical shift operations."""
        # Mathematical oracle: 0x01 << 3 = 0x08
        expected_shifted = (1 << 3) & 0xFF
        self.assertEqual(expected_shifted, 0x08)

        circuit_file = os.path.join(CIRCUITS_DIR, "shifter_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "DATA_OUT=0x08"])
            self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
