"""
Truth Table Oracle & Verification Utilities.
Generates authoritative truth tables and verifies CLI truth-table output.
"""

from typing import List, Dict, Tuple, Optional


def generate_truth_table_2in(gate: str) -> List[Tuple[int, int, int]]:
    """
    Returns exhaustive [(inA, inB, outY)] for basic 2-input gates.
    """
    gate = gate.upper()
    table = []
    for a in [0, 1]:
        for b in [0, 1]:
            if gate == "AND":
                y = a & b
            elif gate == "OR":
                y = a | b
            elif gate == "XOR":
                y = a ^ b
            elif gate == "NAND":
                y = 1 ^ (a & b)
            elif gate == "NOR":
                y = 1 ^ (a | b)
            elif gate == "XNOR":
                y = 1 ^ (a ^ b)
            else:
                raise ValueError(f"Unknown gate type: {gate}")
            table.append((a, b, y))
    return table


def generate_full_adder_table() -> List[Tuple[int, int, int, int, int]]:
    """
    Returns exhaustive [(A, B, CIN, SUM, COUT)] for 1-bit full adder.
    """
    table = []
    for a in [0, 1]:
        for b in [0, 1]:
            for cin in [0, 1]:
                s = (a ^ b) ^ cin
                cout = (a & b) | (cin & (a ^ b))
                table.append((a, b, cin, s, cout))
    return table


def parse_cli_truth_table(output_text: str) -> List[Dict[str, int]]:
    """
    Parses table/CSV/markdown output from 'logicpp-cli truth-table'.
    Returns a list of dict rows: [{'A': 0, 'B': 0, 'Y': 0}, ...]
    """
    rows = []
    lines = [line.strip() for line in output_text.splitlines() if line.strip()]
    header = None

    for line in lines:
        # Ignore horizontal separator lines
        if set(line).issubset({'+', '-', '|', ' '}) and '+' in line:
            continue
        if line.startswith('|') and line.endswith('|'):
            parts = [p.strip() for p in line.strip('|').split('|')]
            if header is None:
                header = parts
            else:
                # Value row
                row_dict = {}
                for k, v in zip(header, parts):
                    try:
                        row_dict[k] = int(v, 0)
                    except ValueError:
                        row_dict[k] = v  # Handle X or Z or other states
                rows.append(row_dict)
        elif ',' in line:
            # CSV line
            parts = [p.strip() for p in line.split(',')]
            if header is None:
                header = parts
            else:
                row_dict = {}
                for k, v in zip(header, parts):
                    try:
                        row_dict[k] = int(v, 0)
                    except ValueError:
                        row_dict[k] = v
                rows.append(row_dict)

    return rows
