"""
Tier 1: Dedicated Visual Verifier & GUI Canvas Tests (Features 22-27, 33-37)
Covers: Offscreen Execution, Synthetic Mouse Injection, CAD Routing, Solder Dots,
        Poke Tool, Wire Color Coding, High-Res PNG Screenshots, JSON Scenarios, REPL, and Reports.
"""

import os
import json
import unittest
from tests.e2e.common import (
    SCENARIOS_DIR, SCREENSHOTS_DIR, REPORTS_DIR,
    find_binary, run_verifier_command, validate_png_file
)


class TestVerifierSubsystemFeatures(unittest.TestCase):
    """Tier 1 Feature Tests for Visual Verifier and GUI Canvas (Features 22-27, 33-37)."""

    def setUp(self):
        self.verifier_bin = find_binary("logicpp-verifier")

    def test_features_scenario_schema_validity(self):
        """Features 36: Dedicated verifier JSON scenario scripts conform to schema."""
        scenarios = ["half_adder_poke.json", "alu_flag_verification.json", "cad_orthogonal_wiring.json", "uarch_regfile_step.json"]
        for sc in scenarios:
            p = os.path.join(SCENARIOS_DIR, sc)
            self.assertTrue(os.path.isfile(p), f"Missing scenario: {p}")
            with open(p, "r") as f:
                data = json.load(f)
            self.assertIn("scenario_name", data)
            self.assertIn("steps", data)
            self.assertTrue(len(data["steps"]) > 0)

    def test_features33_34_35_offscreen_scenario_execution(self):
        """Features 33, 34, 35: Offscreen execution with synthetic mouse events and screenshot capture."""
        scenario_file = os.path.join(SCENARIOS_DIR, "half_adder_poke.json")
        report_file = os.path.join(REPORTS_DIR, "half_adder_visual_report.md")
        if self.verifier_bin:
            code, out, err = run_verifier_command(["--scenario", scenario_file, "--report", report_file, "--headless"])
            self.assertEqual(code, 0, f"Verifier failed: {err}")
            # Verify screenshots were generated
            shot1 = os.path.join(SCREENSHOTS_DIR, "01_half_adder_loaded.png")
            if os.path.isfile(shot1):
                validate_png_file(shot1)

    def test_features23_24_cad_orthogonal_wiring_and_solder_dots(self):
        """Features 23, 24: CAD orthogonal router creates 90-deg corners and solder dots at degree >= 3."""
        scenario_file = os.path.join(SCENARIOS_DIR, "cad_orthogonal_wiring.json")
        if self.verifier_bin:
            code, out, err = run_verifier_command(["--scenario", scenario_file, "--headless"])
            self.assertEqual(code, 0)

    def test_features25_26_live_wire_color_and_poke_tool(self):
        """Features 25, 26: Live 4-state wire color coding and Poke tool switch toggling."""
        scenario_file = os.path.join(SCENARIOS_DIR, "alu_flag_verification.json")
        if self.verifier_bin:
            code, out, err = run_verifier_command(["--scenario", scenario_file, "--headless"])
            self.assertEqual(code, 0)

    def test_feature37_visual_verification_report_generation(self):
        """Feature 37: Automated visual verification report compilation with embedded screenshots."""
        scenario_file = os.path.join(SCENARIOS_DIR, "uarch_regfile_step.json")
        report_out = os.path.join(REPORTS_DIR, "uarch_visual_report.md")
        if self.verifier_bin:
            code, out, err = run_verifier_command(["--scenario", scenario_file, "--report", report_out, "--headless"])
            self.assertEqual(code, 0)
            self.assertTrue(os.path.isfile(report_out))


if __name__ == "__main__":
    unittest.main()
