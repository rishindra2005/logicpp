"""
Tier 2: Multi-Driver Contention Resolution & Tri-State Tests
Covers: 0 vs 1 conflict -> X, all-Z floating, single active driver transparency,
        weak pull-up/pull-down resolution, and forcing override of weak pulls.
"""

import os
import unittest
from tests.e2e.common import (
    CIRCUITS_DIR, find_binary, run_cli_command, validate_circuit_json
)
from tests.e2e.oracles.bus_resolver import (
    resolve_drivers, resolve_two, resolve_4state
)


class TestContentionResolutionBoundaries(unittest.TestCase):
    """Tier 2 Boundary Tests for Multi-Driver Contention and Pull Resistors."""

    def setUp(self):
        self.cli_bin = find_binary("logicpp-cli")

    def test_contention01_forcing_0_vs_1_conflict(self):
        """Contention 1: Two active drivers (0 and 1) on same net resolve to Forcing Unknown (X)."""
        # IEEE 1164 Oracle
        self.assertEqual(resolve_two('0', '1'), 'X')
        self.assertEqual(resolve_4state(['0', '1']), 'X')

    def test_contention02_all_drivers_high_impedance_z(self):
        """Contention 2: When all tri-state drivers are disabled, net resolves to High-Z (Z)."""
        self.assertEqual(resolve_drivers(['Z', 'Z', 'Z']), 'Z')
        self.assertEqual(resolve_4state(['Z', 'Z', 'Z']), 'Z')

    def test_contention03_single_active_driver_with_floating_peers(self):
        """Contention 3: One active driver (0 or 1) with any number of High-Z drivers resolves to active value."""
        self.assertEqual(resolve_drivers(['Z', '0', 'Z']), '0')
        self.assertEqual(resolve_drivers(['Z', '1', 'Z']), '1')
        self.assertEqual(resolve_4state(['Z', '1', 'Z']), '1')

    def test_contention04_weak_pullup_resolves_floating_z(self):
        """Contention 4: Floating net with PullUp resistor resolves to Weak 1 (H)."""
        self.assertEqual(resolve_two('Z', 'H'), 'H')
        self.assertEqual(resolve_two('Z', 'L'), 'L')

    def test_contention05_forcing_driver_overrides_pullup(self):
        """Contention 5: Strong forcing driver (0) overrides Weak PullUp (H), resolving to 0."""
        self.assertEqual(resolve_two('0', 'H'), '0')
        self.assertEqual(resolve_two('1', 'L'), '1')

        circuit_file = os.path.join(CIRCUITS_DIR, "tristate_bus.json")
        validate_circuit_json(circuit_file)
        if self.cli_bin:
            code, out, err = run_cli_command(["run", circuit_file, "--assert", "BUS_OUT=1"])
            self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
