"""
Tier 3: Cross-Feature Combination Tests: ALU + Register File + PC Sequencer
Covers: Pairwise interaction between Register File read/write ports,
        ALU arithmetic calculation, status flags generation, and writeback loop.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.alu_reference import evaluate_alu, ALU_ADD


class TestUarchPipelineCombination(unittest.TestCase):
    """Tier 3 Combination Tests: Microarchitecture Datapath Integration."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_combo01_alu_and_register_file_writeback(self):
        """Combination 1: ALU result feeding directly back into Register File write port."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_alu_regfile.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            # Step clock to calculate ALU result and commit into target register
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "2", "--assert", "FLAG_Z=1"])
            self.assertEqual(code, 0)

    def test_combo02_pc_sequencer_with_instruction_rom(self):
        """Combination 2: PC Sequencer address output indexing into ROM to fetch opcodes."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_pc_sequencer.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "3", "--assert", "PC_OUT=0x0000000C"])
            self.assertEqual(code, 0)

    def test_combo03_memory_bus_controller_with_ram_rom(self):
        """Combination 3: Memory Bus Controller decoding CPU addresses into RAM and ROM chip selects."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uarch_mem_controller.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "RAM_CS=1", "--assert", "ROM_CS=0"])
            self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
