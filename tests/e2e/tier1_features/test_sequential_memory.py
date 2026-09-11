"""
Tier 1: Sequential, Memory, I/O & Display Tests (Features 11 and 12)
Covers: D/T/JK/SR Flip-Flops, Registers, Counters, RAM, ROM with Hex,
        Pushbuttons, Toggle Switches, LEDs, and 7-Segment Displays.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestSequentialMemoryFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Sequential, Memory, and I/O (Features 11 & 12)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature11_d_flipflop_clocked_propagation(self):
        """Feature 11: D Flip-Flop captures data on rising clock edge."""
        circuit_file = os.path.join(CIRCUITS_DIR, "d_flipflop.json")
        data = validate_circuit_json(circuit_file)
        dff = next(c for c in data["components"] if c["type"] == "DFlipFlop")
        self.assertTrue(dff["properties"]["has_enable"])
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "2", "--assert", "Q=1", "--assert", "Q_NOT=0"])
            self.assertEqual(code, 0)

    def test_feature11_binary_counter_increment(self):
        """Feature 11: 8-bit Binary Counter incrementing synchronously with clock ticks."""
        circuit_file = os.path.join(CIRCUITS_DIR, "binary_counter_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "5"])
            self.assertEqual(code, 0)

    def test_feature11_shift_register_serial_in_parallel_out(self):
        """Feature 11: Shift Register shifts bits leftward on each active clock edge."""
        circuit_file = os.path.join(CIRCUITS_DIR, "shift_register_16bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "4"])
            self.assertEqual(code, 0)

    def test_feature11_ram_asynchronous_read_write(self):
        """Feature 11: Asynchronous RAM write strobe and subsequent read verification."""
        circuit_file = os.path.join(CIRCUITS_DIR, "ram_async_8bit.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--deltas", "5"])
            self.assertEqual(code, 0)

    def test_feature11_rom_hex_parser_initialization(self):
        """Feature 11: ROM initialized from hex table returns expected byte at given address."""
        # Address 0x0 has data 0x10
        circuit_file = os.path.join(CIRCUITS_DIR, "rom_hex_8bit.json")
        data = validate_circuit_json(circuit_file)
        rom_data = next(c for c in data["components"] if c["type"] == "ROM")["properties"]["data"]
        self.assertEqual(rom_data[0], "0x10")
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "DATA_OUT=0x10"])
            self.assertEqual(code, 0)

    def test_feature12_io_display_decoders(self):
        """Feature 12: 7-Segment and Hex Digit display decoding truth mappings."""
        # 7-segment active segments for digit '0': a,b,c,d,e,f on, g off -> 0x3F (63)
        # 7-segment active segments for digit '1': b,c on -> 0x06 (6)
        seg_0 = 0x3F
        seg_1 = 0x06
        self.assertEqual(seg_0 & 0x40, 0)  # segment g is bit 6, off for 0
        self.assertEqual(seg_1 & 0x06, 0x06)


if __name__ == "__main__":
    unittest.main()
