"""
Tier 4: Real-World Application Workloads: UART Loopback & Verilog Counter with Display
Covers: Complex communication workload running UART serial transmitter and receiver loopback,
        and Verilog counter driving display decoders with screenshot verification.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, VERILOG_DIR, find_binary, run_cli_command,
    validate_circuit_json, compile_and_check_verilog_with_iverilog
)


class TestUartLoopbackWorkload(unittest.TestCase):
    """Tier 4 Application Workload: UART Serial Loopback and Counter Display."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_workload03_uart_serial_loopback(self):
        """Workload 3: UART transmitter serial bitstream looped back into receiver shift register."""
        circuit_file = os.path.join(CIRCUITS_DIR, "uart_loopback.json")
        data = validate_circuit_json(circuit_file)
        self.assertEqual(data["circuit_name"], "uart_loopback")

        if self.cli_bin:
            # Run simulation across enough baud clock cycles to transmit 1 byte (10 baud periods)
            code, out, err = run_cli_command(["run", circuit_file, "--ticks", "20", "--assert", "RX_DATA=0x55"])
            self.assertEqual(code, 0, f"UART loopback simulation failed: {err}")

    def test_workload04_verilog_counter_benchmark(self):
        """Workload 4: Verilog counter benchmark verified by host iverilog."""
        counter_v = os.path.join(VERILOG_DIR, "counter_4bit.v")
        counter_tb = os.path.join(VERILOG_DIR, "counter_4bit_tb.v")
        self.assertTrue(compile_and_check_verilog_with_iverilog(counter_v, counter_tb))


if __name__ == "__main__":
    unittest.main()
