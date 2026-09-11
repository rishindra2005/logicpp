"""
Common Utilities and Verification Helpers for LogiCPP E2E Test Suite.
Provides black-box execution wrappers, file validators, and oracle bridges.
"""

import os
import sys
import json
import struct
import subprocess
from typing import Optional, Dict, Any, List, Tuple

# Project Paths
PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CIRCUITS_DIR = os.path.join(PROJECT_ROOT, "tests", "e2e", "circuits")
VERILOG_DIR  = os.path.join(PROJECT_ROOT, "tests", "e2e", "verilog")
SCENARIOS_DIR = os.path.join(PROJECT_ROOT, "tests", "e2e", "scenarios")
ARTIFACTS_DIR = os.path.join(PROJECT_ROOT, "artifacts")
VCD_DIR = os.path.join(ARTIFACTS_DIR, "vcd")
SCREENSHOTS_DIR = os.path.join(ARTIFACTS_DIR, "screenshots")
REPORTS_DIR = os.path.join(ARTIFACTS_DIR, "reports")

# Default binary lookup locations
BIN_SEARCH_DIRS = [
    os.path.join(PROJECT_ROOT, "build", "src", "cli"),
    os.path.join(PROJECT_ROOT, "build", "src", "verifier"),
    os.path.join(PROJECT_ROOT, "build", "bin"),
    os.path.join(PROJECT_ROOT, "build"),
]


def find_binary(binary_name: str, custom_dir: Optional[str] = None) -> Optional[str]:
    """Finds binary executable on path or standard build directories."""
    search_dirs = []
    if custom_dir:
        search_dirs.append(custom_dir)
    search_dirs.extend(BIN_SEARCH_DIRS)

    for d in search_dirs:
        p = os.path.join(d, binary_name)
        if os.path.isfile(p) and os.access(p, os.X_OK):
            return p

    # Check system PATH
    system_path = subprocess.run(["which", binary_name], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if system_path.returncode == 0 and system_path.stdout.strip():
        return system_path.stdout.strip()

    return None


def run_cli_command(args: List[str], timeout: float = 5.0, bin_dir: Optional[str] = None) -> Tuple[int, str, str]:
    """
    Executes 'logicpp-cli <args>'.
    Returns (returncode, stdout, stderr).
    """
    cli_bin = find_binary("logicpp-cli", bin_dir)
    if not cli_bin:
        raise FileNotFoundError("logicpp-cli binary not found")

    cmd = [cli_bin] + args
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout, cwd=PROJECT_ROOT)
    return res.returncode, res.stdout, res.stderr


def run_verifier_command(args: List[str], timeout: float = 8.0, bin_dir: Optional[str] = None) -> Tuple[int, str, str]:
    """
    Executes 'logicpp-verifier <args>' under offscreen platform.
    """
    verifier_bin = find_binary("logicpp-verifier", bin_dir)
    if not verifier_bin:
        raise FileNotFoundError("logicpp-verifier binary not found")

    env = os.environ.copy()
    env["QT_QPA_PLATFORM"] = "offscreen"
    cmd = [verifier_bin] + args
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=timeout, cwd=PROJECT_ROOT, env=env)
    return res.returncode, res.stdout, res.stderr


def validate_circuit_json(circuit_path: str) -> Dict[str, Any]:
    """
    Validates that a circuit JSON file is well-formed according to schema.
    """
    with open(circuit_path, "r") as f:
        data = json.load(f)

    assert "schema_version" in data, f"{circuit_path}: Missing 'schema_version'"
    assert "circuit_name" in data, f"{circuit_path}: Missing 'circuit_name'"
    assert "components" in data, f"{circuit_path}: Missing 'components'"
    assert "wires" in data, f"{circuit_path}: Missing 'wires'"

    # Verify components have unique positive IDs
    comp_ids = set()
    for comp in data["components"]:
        cid = comp["id"]
        assert cid not in comp_ids, f"Duplicate component ID: {cid}"
        comp_ids.add(cid)
        assert "type" in comp, f"Component {cid} missing 'type'"
        assert "name" in comp, f"Component {cid} missing 'name'"

    # Verify wire net IDs
    wire_ids = set()
    for wire in data["wires"]:
        wid = wire["net_id"]
        assert wid not in wire_ids, f"Duplicate net ID: {wid}"
        wire_ids.add(wid)
        assert "bit_width" in wire, f"Wire {wid} missing 'bit_width'"
        assert 1 <= wire["bit_width"] <= 64, f"Wire {wid} bit_width out of range [1, 64]"

    return data


def validate_vcd_file(vcd_path: str) -> Dict[str, Any]:
    """
    Validates IEEE 1364 VCD waveform syntax and extracts signal changes.
    """
    assert os.path.isfile(vcd_path), f"VCD file not found: {vcd_path}"
    with open(vcd_path, "r", errors="replace") as f:
        lines = f.readlines()

    assert len(lines) > 5, "VCD file too short"
    content = "".join(lines)

    assert "$date" in content, "Missing $date section in VCD"
    assert "$version" in content, "Missing $version section in VCD"
    assert "$timescale" in content, "Missing $timescale section in VCD"
    assert "$enddefinitions" in content, "Missing $enddefinitions in VCD"

    # Verify timestamps are monotonically non-decreasing
    timestamps = []
    signals_declared = []
    for line in lines:
        line = line.strip()
        if line.startswith("$var"):
            signals_declared.append(line)
        elif line.startswith("#"):
            try:
                t = int(line[1:])
                if timestamps:
                    assert t >= timestamps[-1], f"VCD timestamps not monotonic: {t} < {timestamps[-1]}"
                timestamps.append(t)
            except ValueError:
                pass

    return {
        "signals_count": len(signals_declared),
        "timestamps_count": len(timestamps),
        "start_time": timestamps[0] if timestamps else 0,
        "end_time": timestamps[-1] if timestamps else 0,
    }


def validate_png_file(png_path: str, min_width: int = 10, min_height: int = 10) -> Tuple[int, int]:
    """
    Validates PNG magic bytes, IHDR chunk, and dimensions.
    Returns (width, height).
    """
    assert os.path.isfile(png_path), f"PNG file not found: {png_path}"
    with open(png_path, "rb") as f:
        header = f.read(24)

    assert len(header) >= 24, "PNG file too small"
    # Magic bytes: 89 50 4E 47 0D 0A 1A 0A
    assert header[:8] == b"\x89PNG\r\n\x1a\n", "Invalid PNG magic signature"
    assert header[12:16] == b"IHDR", "Missing IHDR chunk"

    width, height = struct.unpack(">II", header[16:24])
    assert width >= min_width, f"PNG width {width} < expected minimum {min_width}"
    assert height >= min_height, f"PNG height {height} < expected minimum {min_height}"

    return width, height


def compile_and_check_verilog_with_iverilog(*verilog_paths: str) -> bool:
    """
    Validates Verilog syntax using host 'iverilog -g2001 -tnull'.
    """
    res = subprocess.run(
        ["iverilog", "-g2001", "-tnull"] + list(verilog_paths),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )
    if res.returncode != 0:
        raise AssertionError(f"iverilog failed on {verilog_paths}:\n{res.stderr}")
    return True
