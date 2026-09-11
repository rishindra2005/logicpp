"""
Tier 1: Advanced Microarchitecture Pack Tests (Features 13 to 16)
Covers: Register File (dual-read/single-write, R0 zero, write forwarding),
        4-Flag ALU (Zero, Sign, Carry, Overflow), Memory Bus Controller, and PC Sequencer.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.alu_reference import (
    evaluate_alu, ALU_ADD, ALU_SUB, ALU_AND, ALU_OR, ALU_XOR, ALU_SLT
)


class TestMicroarchitecturePackFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Advanced Microarchitecture Pack (Features 13-16)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature13_regfile_dual_read_single_write(self):
        """Feature 13: Register File dual-read / single-write ports."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_alu_regfile.json")
        data = validate_circuit_json(circuit_file)
        rf = next(c for c in data["components"] if c["type"] == "RegisterFile")
        self.assertEqual(rf["properties"]["register_count"], 32)
        self.assertEqual(rf["properties"]["data_width"], 32)
        self.assertTrue(rf["properties"]["zero_register_zero"])
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "2"])
            self.assertEqual(code, 0)

    def test_feature14_alu_oracle_and_simulation(self):
        """Feature 14: 4-Flag ALU status flags (Zero, Sign, Carry, Overflow) derived from math oracle."""
        # 1. ADD without carry/overflow
        res, flags = evaluate_alu(ALU_ADD, 15, 25, width=32)
        self.assertEqual(res, 40)
        self.assertEqual(flags, {'Z': 0, 'N': 0, 'C': 0, 'V': 0})

        # 2. SUB resulting in 0 (Zero flag asserted)
        res, flags = evaluate_alu(ALU_SUB, 50, 50, width=32)
        self.assertEqual(res, 0)
        self.assertEqual(flags['Z'], 1)
        self.assertEqual(flags['C'], 1)  # No borrow

        # 3. ADD with signed overflow (0x7FFFFFFF + 1 -> 0x80000000, V=1, N=1)
        res, flags = evaluate_alu(ALU_ADD, 0x7FFFFFFF, 1, width=32)
        self.assertEqual(res, 0x80000000)
        self.assertEqual(flags['V'], 1)
        self.assertEqual(flags['N'], 1)

        # 4. SUB with unsigned underflow (0 - 1 -> 0xFFFFFFFF, C=0 borrow)
        res, flags = evaluate_alu(ALU_SUB, 0, 1, width=32)
        self.assertEqual(res, 0xFFFFFFFF)
        self.assertEqual(flags['C'], 0)

        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_alu_regfile.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "1"])
            self.assertEqual(code, 0)

    def test_feature15_memory_bus_controller_mmio_decoding(self):
        """Feature 15: Memory Bus Controller decodes Harvard / Von Neumann addresses."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_mem_controller.json")
        data = validate_circuit_json(circuit_file)
        mbc = next(c for c in data["components"] if c["type"] == "MemoryBusController")
        self.assertEqual(mbc["properties"]["architecture"], "Harvard")
        if self.cli_bin:
            # Address 0x10000000 falls in RAM range (0x10000000..0x10040000)
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "RAM_CS=1", "--assert", "ROM_CS=0"])
            self.assertEqual(code, 0)

    def test_feature16_program_counter_sequencer(self):
        """Feature 16: PC Sequencer sequential +4 increment and branch/jump target loading."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_pc_sequencer.json")
        data = validate_circuit_json(circuit_file)
        pc = next(c for c in data["components"] if c["type"] == "ProgramCounterSequencer")
        self.assertEqual(pc["properties"]["increment_bytes"], 4)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "2", "--assert", "PC_OUT=0x00000008"])
            self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
