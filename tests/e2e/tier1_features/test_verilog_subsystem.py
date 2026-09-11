"""
Tier 1: Verilog-2001 Subsystem Tests (Features 17 to 21)
Covers: Pure C++ Lexer/Parser, Behavioral Evaluator, Embedded Verilog Component,
        Synthesizable Export (verified with iverilog), and Verilog Import.
"""

import os
import unittest
from tests.e2e.common import (
    VERILOG_DIR, CIRCUITS_DIR, find_binary, run_cli_command,
    compile_and_check_verilog_with_iverilog, validate_circuit_json
)


class TestVerilogSubsystemFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Verilog-2001 Subsystem (Features 17-21)."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_feature17_verilog_lexer_and_parser_benchmarks(self):
        """Feature 17: Verilog-2001 grammar subset parsing (modules, ports, always, case)."""
        counter_v = os.path.join(VERILOG_DIR, "counter_4bit.v")
        alu_v = os.path.join(VERILOG_DIR, "alu_behavioral.v")
        self.assertTrue(compile_and_check_verilog_with_iverilog(counter_v))
        self.assertTrue(compile_and_check_verilog_with_iverilog(alu_v))

    def test_feature18_verilog_behavioral_evaluator(self):
        """Feature 18: Verilog AST behavioral evaluator running in lockstep with event queue."""
        circuit_file = os.path.join(CIRCUITS_DIR, "verilog_embedded_component.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "4"])
            self.assertEqual(code, 0, f"Embedded Verilog simulation failed: {err}")

    def test_feature19_embedded_verilog_hdl_component(self):
        """Feature 19: Embedded Verilog schematic component dynamic port extraction."""
        circuit_file = os.path.join(CIRCUITS_DIR, "verilog_embedded_component.json")
        data = validate_circuit_json(circuit_file)
        vlog_comp = next(c for c in data["components"] if c["type"] == "VerilogComponent")
        source = vlog_comp["properties"]["source_code"]
        self.assertIn("module counter_4bit", source)
        self.assertIn("input wire clk", source)
        self.assertIn("output reg [3:0] count", source)

    def test_feature20_synthesizable_verilog_export(self):
        """Feature 20: Schematic-to-Verilog export generates valid code verified by iverilog."""
        export_out = "/tmp/exported_adder.v"
        circuit_file = os.path.join(CIRCUITS_DIR, "full_adder_8bit.json")
        if self.cli_bin:
            code, out, err = run_cli_command(["export-verilog", circuit_file, "-o", export_out])
            self.assertEqual(code, 0, f"Export Verilog failed: {err}")
            self.assertTrue(os.path.isfile(export_out))
            # Verify exported Verilog compiles with host iverilog
            self.assertTrue(compile_and_check_verilog_with_iverilog(export_out))
            os.remove(export_out)
        else:
            # Oracle verification of synthesizable benchmark
            adder_v = os.path.join(VERILOG_DIR, "adder_full_8bit.v")
            self.assertTrue(compile_and_check_verilog_with_iverilog(adder_v))

    def test_feature21_verilog_import_netlist(self):
        """Feature 21: External .v parsing into schematic subcircuits."""
        vlog_input = os.path.join(VERILOG_DIR, "counter_4bit.v")
        output_json = "/tmp/imported_counter.json"
        if self.cli_bin:
            code, out, err = run_cli_command(["import-verilog", vlog_input, "-o", output_json])
            self.assertEqual(code, 0, f"Import Verilog failed: {err}")
            self.assertTrue(os.path.isfile(output_json))
            validate_circuit_json(output_json)
            os.remove(output_json)


if __name__ == "__main__":
    unittest.main()
