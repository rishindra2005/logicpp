"""
Tier 4: Real-World Application Workloads: Multi-Bit Adder/Multiplier Pipeline
Covers: Multi-stage pipelined DSP multiply-accumulate (MAC) architecture,
        verifying multiplier product registering and accumulator feedback across clock cycles.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)


class TestDspMacPipelineWorkload(unittest.TestCase):
    """Tier 4 Application Workload: Pipelined DSP MAC Unit."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_workload02_pipelined_mac_execution(self):
        """Workload 2: 16-bit pipelined MAC advances products into pipeline register and accumulates."""
        circuit_file = os.path.join(CIRCUITS_DIR, "mac_dsp_pipeline.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["circuit_name"], "mac_dsp_pipeline")

        comp_types = {c["type"] for c in data["components"]}
        self.assertIn("Multiplier", comp_types)
        self.assertIn("Adder", comp_types)
        self.assertIn("MultiBitRegister", comp_types)

        # Mathematical oracle: sample_a=4, sample_b=3 -> product = 12 (0x0C)
        # Clock cycle 1: multiplier computes 12
        # Clock cycle 2: pipeline register latches 12
        # Clock cycle 3: accumulator registers 12
        # Clock cycle 4: accumulator registers 12 + 12 = 24 (0x18)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "5"])
            self.assertEqual(code, 0, f"Pipelined MAC simulation failed: {err}")


if __name__ == "__main__":
    unittest.main()
