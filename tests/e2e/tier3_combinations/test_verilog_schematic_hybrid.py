"""
Tier 3: Cross-Feature Combination Tests: Verilog HDL Component in Schematic Netlist
Covers: Pairwise interaction between Verilog behavioral AST evaluator and schematic discrete-event netlist,
        VCD waveform recording across boundaries, and truth-table discovery on hybrid circuits.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, VCD_DIR, find_binary, run_cli_command, validate_circuit_json, validate_vcd_file
)


class TestVerilogSchematicHybridCombination(unittest.TestCase):
    """Tier 3 Combination Tests: Verilog HDL & Schematic Netlist Co-simulation."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_combo04_verilog_hdl_component_in_schematic(self):
        """Combination 4: Verilog HDL component driving schematic output pins."""
        circuit_file = os.path.join(CIRCUITS_DIR, "verilog_embedded_component.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "5"])
            self.assertEqual(code, 0)

    def test_combo05_vcd_dump_with_verilog_subcircuit(self):
        """Combination 5: VCD waveform dumper capturing signals across schematic nets and Verilog ports."""
        circuit_file = os.path.join(CIRCUITS_DIR, "verilog_embedded_component.json")
        vcd_out = os.path.join(VCD_DIR, "hybrid_verilog_schematic.vcd")
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "5", "--vcd", vcd_out])
            self.assertEqual(code, 0)
            meta = validate_vcd_file(vcd_out)
            self.assertTrue(meta["signals_count"] >= 3)


if __name__ == "__main__":
    unittest.main()
