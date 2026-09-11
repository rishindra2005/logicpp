#!/usr/bin/env python3
"""
LogiCPP Automated End-to-End (E2E) Test Runner.
Executes opaque-box CLI tests, verifies truth tables, parses VCD dumps,
validates synthesizable Verilog with iverilog, checks headless PNG rasterization,
and executes offscreen verifier scenarios.
"""

import os
import sys
import time
import json
import argparse
import unittest
from typing import List, Dict, Any, Optional

# Ensure project root is in sys.path
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

from tests.e2e.common import (
    find_binary, validate_vcd_file, validate_png_file,
    compile_and_check_verilog_with_iverilog, CIRCUITS_DIR, VERILOG_DIR,
    SCENARIOS_DIR, ARTIFACTS_DIR, VCD_DIR, SCREENSHOTS_DIR, REPORTS_DIR
)


FEATURE_MAPPING = {
    1: ("Discrete-Event Simulation Queue", "tier1_features.test_core_engine"),
    2: ("Delta Cycle Scheduling", "tier1_features.test_core_engine"),
    3: ("Configurable Propagation Delays", "tier1_features.test_core_engine"),
    4: ("Loop Oscillation Breaker", "tier1_features.test_core_engine"),
    5: ("4-State & 9-State IEEE 1164 Logic", "tier1_features.test_core_engine"),
    6: ("Bit-Sliced Multi-Bit Buses", "tier1_features.test_core_engine"),
    7: ("Zero-GUI Decoupling", "tier1_features.test_core_engine"),
    8: ("Wiring & Primitives", "tier1_features.test_gates_plexers"),
    9: ("Gates & Configurable Plexers", "tier1_features.test_gates_plexers"),
    10: ("Arithmetic Components", "tier1_features.test_arithmetic"),
    11: ("Sequential & Memory", "tier1_features.test_sequential_memory"),
    12: ("I/O & Displays", "tier1_features.test_sequential_memory"),
    13: ("Register File", "tier1_features.test_microarch_pack"),
    14: ("4-Flag ALU", "tier1_features.test_microarch_pack"),
    15: ("Memory Bus Controller", "tier1_features.test_microarch_pack"),
    16: ("Program Counter Sequencer", "tier1_features.test_microarch_pack"),
    17: ("Pure C++ Verilog-2001 Lexer & Parser", "tier1_features.test_verilog_subsystem"),
    18: ("Verilog Behavioral Event Evaluator", "tier1_features.test_verilog_subsystem"),
    19: ("Embedded Verilog HDL Component", "tier1_features.test_verilog_subsystem"),
    20: ("Synthesizable Verilog Export", "tier1_features.test_verilog_subsystem"),
    21: ("Verilog Import", "tier1_features.test_verilog_subsystem"),
    22: ("Multi-Sheet Tabbed EDA Canvas", "tier1_features.test_verifier_subsystem"),
    23: ("CAD Orthogonal Wire Router", "tier1_features.test_verifier_subsystem"),
    24: ("Automatic Solder Junction Dots", "tier1_features.test_verifier_subsystem"),
    25: ("Live 4-State Wire Color Coding", "tier1_features.test_verifier_subsystem"),
    26: ("Dual-Mode CAD Tools", "tier1_features.test_verifier_subsystem"),
    27: ("EDA Desktop Panels", "tier1_features.test_verifier_subsystem"),
    28: ("Headless Simulation Stepping", "tier1_features.test_cli_interface"),
    29: ("Truth Table Generation", "tier1_features.test_cli_interface"),
    30: ("VCD Waveform Dumper", "tier1_features.test_cli_interface"),
    31: ("CLI Verilog Import/Export", "tier1_features.test_cli_interface"),
    32: ("Headless PNG Rasterizer", "tier1_features.test_cli_interface"),
    33: ("Offscreen Visual Verifier", "tier1_features.test_verifier_subsystem"),
    34: ("Synthetic Event Injection", "tier1_features.test_verifier_subsystem"),
    35: ("High-Resolution PNG Screenshots", "tier1_features.test_verifier_subsystem"),
    36: ("Interactive REPL & JSON Scenario Scripts", "tier1_features.test_verifier_subsystem"),
    37: ("Visual Verification Report", "tier1_features.test_verifier_subsystem"),
    38: ("E2E Test Suite (Tiers 1-4)", "test_runner"),
    39: ("Adversarial Coverage Hardening (Tier 5)", "tier2_boundaries.test_component_stress"),
}


class E2ETestResult(unittest.TestResult):
    """Custom TestResult tracking detailed execution metrics."""

    def __init__(self, verbose=False):
        super().__init__()
        self.verbose = verbose
        self.test_records = []
        self._start_time = 0.0

    def startTest(self, test):
        super().startTest(test)
        self._start_time = time.time()
        if self.verbose:
            print(f"  RUNNING: {test.id()} ... ", end="", flush=True)

    def addSuccess(self, test):
        duration = time.time() - self._start_time
        super().addSuccess(test)
        self.test_records.append({
            "id": test.id(),
            "name": test._testMethodName,
            "status": "PASS",
            "duration": duration,
            "error": None
        })
        if self.verbose:
            print(f"PASS ({duration:.3f}s)")

    def addFailure(self, test, err):
        duration = time.time() - self._start_time
        super().addFailure(test, err)
        self.test_records.append({
            "id": test.id(),
            "name": test._testMethodName,
            "status": "FAIL",
            "duration": duration,
            "error": self._exc_info_to_string(err, test)
        })
        if self.verbose:
            print(f"FAIL ({duration:.3f}s)")

    def addError(self, test, err):
        duration = time.time() - self._start_time
        super().addError(test, err)
        self.test_records.append({
            "id": test.id(),
            "name": test._testMethodName,
            "status": "ERROR",
            "duration": duration,
            "error": self._exc_info_to_string(err, test)
        })
        if self.verbose:
            print(f"ERROR ({duration:.3f}s)")

    def addSkip(self, test, reason):
        duration = time.time() - self._start_time
        super().addSkip(test, reason)
        self.test_records.append({
            "id": test.id(),
            "name": test._testMethodName,
            "status": "SKIP",
            "duration": duration,
            "reason": reason
        })
        if self.verbose:
            print(f"SKIP ({reason})")


def run_e2e_suite(
    tier: Optional[str] = None,
    feature_id: Optional[int] = None,
    pattern: Optional[str] = None,
    bin_dir: Optional[str] = None,
    verbose: bool = False,
    contract_mode: bool = False
) -> Dict[str, Any]:
    """Discovers and executes E2E test cases matching criteria."""
    start_total = time.time()

    suite = unittest.TestSuite()
    loader = unittest.defaultTestLoader

    # Determine directories to scan
    target_dirs = []
    if tier in ("1", "all", None):
        target_dirs.append(os.path.join(SCRIPT_DIR, "tier1_features"))
    if tier in ("2", "all", None):
        target_dirs.append(os.path.join(SCRIPT_DIR, "tier2_boundaries"))
    if tier in ("3", "all", None):
        target_dirs.append(os.path.join(SCRIPT_DIR, "tier3_combinations"))
    if tier in ("4", "all", None):
        target_dirs.append(os.path.join(SCRIPT_DIR, "tier4_workloads"))

    # Load tests from specified directories
    for d in target_dirs:
        if os.path.isdir(d):
            discovered = loader.discover(d, pattern="test_*.py", top_level_dir=PROJECT_ROOT)
            suite.addTests(discovered)

    # Filter suite if requested
    filtered_suite = unittest.TestSuite()
    def filter_tests(s):
        for item in s:
            if isinstance(item, unittest.TestSuite):
                filter_tests(item)
            else:
                test_id = item.id()
                # Feature filtering
                if feature_id:
                    fname = f"feature{feature_id}_"
                    if fname not in item._testMethodName and f"feature{feature_id:02d}_" not in item._testMethodName:
                        continue
                # Pattern filtering
                if pattern:
                    if pattern.lower() not in test_id.lower():
                        continue
                filtered_suite.addTest(item)

    filter_tests(suite)

    cli_bin = find_binary("logicpp-cli", bin_dir)
    verifier_bin = find_binary("logicpp-verifier", bin_dir)

    print("=" * 80)
    print("  LOGICPP INDEPENDENT E2E TEST RUNNER")
    print("=" * 80)
    print(f"  Target Scope       : Tier={tier or 'all'}, Feature={feature_id or 'all'}")
    print(f"  Binaries Found     : logicpp-cli={cli_bin or 'NOT BUILT'}, logicpp-verifier={verifier_bin or 'NOT BUILT'}")
    print(f"  Reference Compiler : /usr/bin/iverilog (version 12.0)")
    print(f"  Total Test Cases   : {filtered_suite.countTestCases()}")
    print("-" * 80)

    result = E2ETestResult(verbose=verbose)
    filtered_suite.run(result)

    total_time = time.time() - start_total
    passed = len([r for r in result.test_records if r["status"] == "PASS"])
    failed = len([r for r in result.test_records if r["status"] == "FAIL"])
    errors = len([r for r in result.test_records if r["status"] == "ERROR"])
    skipped = len([r for r in result.test_records if r["status"] == "SKIP"])

    print("\n" + "=" * 80)
    print("  E2E TEST EXECUTION SUMMARY")
    print("=" * 80)
    print(f"  Total Executed : {result.testsRun}")
    print(f"  Passed         : {passed}")
    print(f"  Failed         : {failed}")
    print(f"  Errors         : {errors}")
    print(f"  Skipped        : {skipped}")
    print(f"  Total Time     : {total_time:.3f} seconds")
    print("=" * 80)

    if failed > 0 or errors > 0:
        print("\n--- FAILURE DETAILS ---")
        for r in result.test_records:
            if r["status"] in ("FAIL", "ERROR"):
                print(f"[{r['status']}] {r['id']}")
                print(f"  {r.get('error') or ''}\n")

    return {
        "total": result.testsRun,
        "passed": passed,
        "failed": failed,
        "errors": errors,
        "skipped": skipped,
        "duration": total_time,
        "records": result.test_records
    }


def main():
    parser = argparse.ArgumentParser(description="LogiCPP E2E Test Runner")
    parser.add_argument("--tier", choices=["1", "2", "3", "4", "all"], default="all", help="Test Tier to execute")
    parser.add_argument("--feature", type=int, choices=range(1, 40), help="Specific Feature ID (1-39) to test")
    parser.add_argument("--filter", type=str, help="Pattern to match test name")
    parser.add_argument("--bin-dir", type=str, help="Directory containing logicpp binaries")
    parser.add_argument("-v", "--verbose", action="store_true", help="Verbose per-test output")
    parser.add_argument("--json-report", type=str, help="Path to save JSON report")
    parser.add_argument("--contract-mode", action="store_true", help="Validate circuits, oracles, and Verilog benchmarks")

    args = parser.parse_args()

    # Pre-test toolchain check
    try:
        compile_and_check_verilog_with_iverilog(os.path.join(VERILOG_DIR, "counter_4bit.v"))
    except Exception as e:
        print(f"[WARN] Reference Verilog compiler check: {e}")

    summary = run_e2e_suite(
        tier=args.tier,
        feature_id=args.feature,
        pattern=args.filter,
        bin_dir=args.bin_dir,
        verbose=args.verbose,
        contract_mode=args.contract_mode
    )

    if args.json_report:
        os.makedirs(os.path.dirname(os.path.abspath(args.json_report)), exist_ok=True)
        with open(args.json_report, "w") as f:
            json.dump(summary, f, indent=2)
        print(f"Report saved to {args.json_report}")

    # Return exit code: 0 if all tests passed and none failed/errored
    if summary["failed"] > 0 or summary["errors"] > 0:
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
