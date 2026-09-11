"""
Independent Authoritative ALU Reference Model
Computes golden outputs and status flags (Z, N, C, V) for LogiCPP 4-Flag ALU.
"""

from typing import Tuple, Dict

# ALU Operation Codes
ALU_ADD = 0x0
ALU_SUB = 0x1
ALU_AND = 0x2
ALU_OR  = 0x3
ALU_XOR = 0x4
ALU_SLL = 0x5
ALU_SRL = 0x6
ALU_SRA = 0x7
ALU_SLT = 0x8


def evaluate_alu(op: int, a: int, b: int, width: int = 32) -> Tuple[int, Dict[str, int]]:
    """
    Evaluates an ALU operation on two inputs 'a' and 'b' of bit-width 'width'.
    Returns (result, flags) where flags contains:
      - 'Z': Zero flag (1 if result == 0 else 0)
      - 'N': Sign/Negative flag (1 if MSB is 1 else 0)
      - 'C': Carry/Borrow flag
      - 'V': Signed Overflow flag
    """
    mask = (1 << width) - 1
    sign_bit = 1 << (width - 1)
    a = a & mask
    b = b & mask

    result = 0
    carry = 0
    overflow = 0

    if op == ALU_ADD:
        raw = a + b
        result = raw & mask
        carry = 1 if (raw > mask) else 0
        # Signed overflow: adding two same signs gives different sign
        a_sign = (a & sign_bit) != 0
        b_sign = (b & sign_bit) != 0
        res_sign = (result & sign_bit) != 0
        overflow = 1 if (a_sign == b_sign and a_sign != res_sign) else 0

    elif op == ALU_SUB:
        raw = a - b
        result = raw & mask
        carry = 1 if (a >= b) else 0  # Standard ARM/x86 carry/no-borrow convention
        a_sign = (a & sign_bit) != 0
        b_sign = (b & sign_bit) != 0
        res_sign = (result & sign_bit) != 0
        overflow = 1 if (a_sign != b_sign and a_sign != res_sign) else 0

    elif op == ALU_AND:
        result = a & b
    elif op == ALU_OR:
        result = a | b
    elif op == ALU_XOR:
        result = a ^ b
    elif op == ALU_SLL:
        shamt = b & (width - 1)
        result = (a << shamt) & mask
    elif op == ALU_SRL:
        shamt = b & (width - 1)
        result = (a >> shamt) & mask
    elif op == ALU_SRA:
        shamt = b & (width - 1)
        # Sign extend before shifting
        is_neg = (a & sign_bit) != 0
        if is_neg:
            extended = a | (~mask)
            shifted = extended >> shamt
            result = shifted & mask
        else:
            result = (a >> shamt) & mask
    elif op == ALU_SLT:
        # Signed less than
        a_signed = a if (a < sign_bit) else a - (1 << width)
        b_signed = b if (b < sign_bit) else b - (1 << width)
        result = 1 if (a_signed < b_signed) else 0
    else:
        raise ValueError(f"Unknown ALU op: {op}")

    zero = 1 if (result == 0) else 0
    sign = 1 if ((result & sign_bit) != 0) else 0

    flags = {
        'Z': zero,
        'N': sign,
        'C': carry,
        'V': overflow
    }
    return result, flags
