"""
Independent IEEE 1164 9-State and 4-State Bus Resolution Oracle.
Validates multi-driver bus contention, tri-state drivers, and pull resistors.
"""

from typing import List

# IEEE 1164 States
# Index: 0='U', 1='X', 2='0', 3='1', 4='Z', 5='W', 6='L', 7='H', 8='-'
STATE_CHARS = ['U', 'X', '0', '1', 'Z', 'W', 'L', 'H', '-']
CHAR_TO_INDEX = {c: i for i, c in enumerate(STATE_CHARS)}

# IEEE 1164 9x9 Resolution Table
# Columns/Rows: U, X, 0, 1, Z, W, L, H, -
IEEE_1164_TABLE = [
    # U    X    0    1    Z    W    L    H    -
    ['U', 'U', 'U', 'U', 'U', 'U', 'U', 'U', 'U'],  # U
    ['U', 'X', 'X', 'X', 'X', 'X', 'X', 'X', 'X'],  # X
    ['U', 'X', '0', 'X', '0', '0', '0', '0', 'X'],  # 0
    ['U', 'X', 'X', '1', '1', '1', '1', '1', 'X'],  # 1
    ['U', 'X', '0', '1', 'Z', 'W', 'L', 'H', 'X'],  # Z
    ['U', 'X', '0', '1', 'W', 'W', 'W', 'W', 'X'],  # W
    ['U', 'X', '0', '1', 'L', 'W', 'L', 'W', 'X'],  # L
    ['U', 'X', '0', '1', 'H', 'W', 'W', 'H', 'X'],  # H
    ['U', 'X', 'X', 'X', 'X', 'X', 'X', 'X', 'X'],  # -
]


def resolve_two(s1: str, s2: str) -> str:
    """Resolves two IEEE 1164 states."""
    idx1 = CHAR_TO_INDEX.get(s1.upper(), 1)
    idx2 = CHAR_TO_INDEX.get(s2.upper(), 1)
    return IEEE_1164_TABLE[idx1][idx2]


def resolve_drivers(drivers: List[str]) -> str:
    """Resolves a list of driving states on a single net."""
    if not drivers:
        return 'Z'
    resolved = drivers[0]
    for d in drivers[1:]:
        resolved = resolve_two(resolved, d)
    return resolved


def resolve_4state(drivers: List[str]) -> str:
    """
    Resolves simplified 4-state logic (0, 1, Z, X).
    Z is overridden by 0 or 1.
    0 and 1 together conflict to X.
    All Z -> Z.
    """
    has_0 = False
    has_1 = False
    has_x = False

    for d in drivers:
        d = d.upper()
        if d == 'X':
            has_x = True
        elif d == '0':
            has_0 = True
        elif d == '1':
            has_1 = True
        elif d == 'Z':
            pass
        else:
            has_x = True

    if has_x or (has_0 and has_1):
        return 'X'
    if has_0:
        return '0'
    if has_1:
        return '1'
    return 'Z'
