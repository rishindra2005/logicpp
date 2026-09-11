#!/usr/bin/env python3
"""
Generates canonical circuit JSON test vectors for LogiCPP E2E testing.
"""

import json
import os

CIRCUIT_DIR = os.path.dirname(os.path.abspath(__file__))


def write_circuit(filename, data):
    path = os.path.join(CIRCUIT_DIR, filename)
    with open(path, "w") as f:
        json.dump(data, f, indent=2)
    print(f"Generated {path}")


def gen_all():
    # 1. nand_nor_xnor.json
    write_circuit("nand_nor_xnor.json", {
        "schema_version": "1.0",
        "circuit_name": "nand_nor_xnor",
        "properties": {"default_bus_width": 1},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_A", "position": {"x": 40, "y": 60}, "properties": {"width": 1, "default_value": 0}},
            {"id": 2, "type": "InputPin", "name": "IN_B", "position": {"x": 40, "y": 140}, "properties": {"width": 1, "default_value": 0}},
            {"id": 3, "type": "NandGate", "name": "NAND1", "position": {"x": 160, "y": 60}, "properties": {"inputs": 2}},
            {"id": 4, "type": "NorGate", "name": "NOR1", "position": {"x": 160, "y": 140}, "properties": {"inputs": 2}},
            {"id": 5, "type": "XnorGate", "name": "XNOR1", "position": {"x": 160, "y": 220}, "properties": {"inputs": 2}},
            {"id": 6, "type": "OutputPin", "name": "OUT_NAND", "position": {"x": 280, "y": 60}, "properties": {"width": 1}},
            {"id": 7, "type": "OutputPin", "name": "OUT_NOR", "position": {"x": 280, "y": 140}, "properties": {"width": 1}},
            {"id": 8, "type": "OutputPin", "name": "OUT_XNOR", "position": {"x": 280, "y": 220}, "properties": {"width": 1}}
        ],
        "wires": [
            {
                "net_id": 1, "net_name": "net_a", "bit_width": 1,
                "segments": [{"x1": 60, "y1": 60, "x2": 140, "y2": 60}],
                "junctions": [],
                "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 0}, {"component_id": 5, "pin_index": 0}]
            },
            {
                "net_id": 2, "net_name": "net_b", "bit_width": 1,
                "segments": [{"x1": 60, "y1": 140, "x2": 140, "y2": 140}],
                "junctions": [],
                "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}, {"component_id": 4, "pin_index": 1}, {"component_id": 5, "pin_index": 1}]
            },
            {"net_id": 3, "net_name": "out_nand", "bit_width": 1, "segments": [{"x1": 200, "y1": 60, "x2": 260, "y2": 60}], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 6, "pin_index": 0}]},
            {"net_id": 4, "net_name": "out_nor", "bit_width": 1, "segments": [{"x1": 200, "y1": 140, "x2": 260, "y2": 140}], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 2}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 5, "net_name": "out_xnor", "bit_width": 1, "segments": [{"x1": 200, "y1": 220, "x2": 260, "y2": 220}], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 2}, {"component_id": 8, "pin_index": 0}]}
        ]
    })

    # 2. gate_32_inputs.json
    write_circuit("gate_32_inputs.json", {
        "schema_version": "1.0",
        "circuit_name": "gate_32_inputs",
        "properties": {"default_bus_width": 32},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_BUS", "position": {"x": 40, "y": 100}, "properties": {"width": 32, "default_value": "0xFFFFFFFF"}},
            {"id": 2, "type": "BusSplitter", "name": "SPLIT", "position": {"x": 120, "y": 100}, "properties": {"input_width": 32, "fanout": 32}},
            {"id": 3, "type": "AndGate", "name": "AND32", "position": {"x": 260, "y": 80}, "properties": {"inputs": 32}},
            {"id": 4, "type": "OrGate", "name": "OR32", "position": {"x": 260, "y": 200}, "properties": {"inputs": 32}},
            {"id": 5, "type": "OutputPin", "name": "OUT_AND", "position": {"x": 360, "y": 80}, "properties": {"width": 1}},
            {"id": 6, "type": "OutputPin", "name": "OUT_OR", "position": {"x": 360, "y": 200}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "bus_in", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}]},
            {"net_id": 2, "net_name": "and_out", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 32}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 3, "net_name": "or_out", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 32}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 3. tristate_bus.json
    write_circuit("tristate_bus.json", {
        "schema_version": "1.0",
        "circuit_name": "tristate_bus",
        "properties": {"default_bus_width": 1},
        "components": [
            {"id": 1, "type": "InputPin", "name": "DATA0", "position": {"x": 40, "y": 40}, "properties": {"width": 1, "default_value": 0}},
            {"id": 2, "type": "InputPin", "name": "OE0", "position": {"x": 40, "y": 80}, "properties": {"width": 1, "default_value": 0}},
            {"id": 3, "type": "TriStateBuffer", "name": "TRI0", "position": {"x": 140, "y": 60}, "properties": {"width": 1, "active_low_enable": False}},
            {"id": 4, "type": "InputPin", "name": "DATA1", "position": {"x": 40, "y": 140}, "properties": {"width": 1, "default_value": 1}},
            {"id": 5, "type": "InputPin", "name": "OE1", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 0}},
            {"id": 6, "type": "TriStateBuffer", "name": "TRI1", "position": {"x": 140, "y": 160}, "properties": {"width": 1, "active_low_enable": False}},
            {"id": 7, "type": "PullResistor", "name": "PULL_UP", "position": {"x": 220, "y": 20}, "properties": {"pull_direction": "up"}},
            {"id": 8, "type": "OutputPin", "name": "BUS_OUT", "position": {"x": 280, "y": 110}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "data0_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "oe0_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "data1_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 0}, {"component_id": 6, "pin_index": 0}]},
            {"net_id": 4, "net_name": "oe1_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 0}, {"component_id": 6, "pin_index": 1}]},
            {
                "net_id": 5, "net_name": "shared_bus", "bit_width": 1,
                "segments": [
                    {"x1": 200, "y1": 60, "x2": 240, "y2": 60},
                    {"x1": 240, "y1": 60, "x2": 240, "y2": 160},
                    {"x1": 200, "y1": 160, "x2": 240, "y2": 160},
                    {"x1": 240, "y1": 110, "x2": 270, "y2": 110}
                ],
                "junctions": [{"x": 240, "y": 60}, {"x": 240, "y": 110}, {"x": 240, "y": 160}],
                "connected_pins": [
                    {"component_id": 3, "pin_index": 2},
                    {"component_id": 6, "pin_index": 2},
                    {"component_id": 7, "pin_index": 0},
                    {"component_id": 8, "pin_index": 0}
                ]
            }
        ]
    })

    # 4. full_adder_8bit.json
    write_circuit("full_adder_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "full_adder_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_A", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x00"}},
            {"id": 2, "type": "InputPin", "name": "IN_B", "position": {"x": 40, "y": 120}, "properties": {"width": 8, "default_value": "0x00"}},
            {"id": 3, "type": "InputPin", "name": "CIN", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 0}},
            {"id": 4, "type": "Adder", "name": "ADDER0", "position": {"x": 160, "y": 100}, "properties": {"width": 8}},
            {"id": 5, "type": "OutputPin", "name": "SUM", "position": {"x": 280, "y": 90}, "properties": {"width": 8}},
            {"id": 6, "type": "OutputPin", "name": "COUT", "position": {"x": 280, "y": 140}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_a", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_b", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_cin", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 2}]},
            {"net_id": 4, "net_name": "net_sum", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 5, "net_name": "net_cout", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 4}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 5. subtractor_8bit.json
    write_circuit("subtractor_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "subtractor_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_A", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x00"}},
            {"id": 2, "type": "InputPin", "name": "IN_B", "position": {"x": 40, "y": 120}, "properties": {"width": 8, "default_value": "0x00"}},
            {"id": 3, "type": "InputPin", "name": "BIN", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 0}},
            {"id": 4, "type": "Subtractor", "name": "SUB0", "position": {"x": 160, "y": 100}, "properties": {"width": 8}},
            {"id": 5, "type": "OutputPin", "name": "DIFF", "position": {"x": 280, "y": 90}, "properties": {"width": 8}},
            {"id": 6, "type": "OutputPin", "name": "BOUT", "position": {"x": 280, "y": 140}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_a", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_b", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_bin", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 2}]},
            {"net_id": 4, "net_name": "net_diff", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 5, "net_name": "net_bout", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 4}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 6. multiplier_8bit.json
    write_circuit("multiplier_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "multiplier_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_A", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x0A"}},
            {"id": 2, "type": "InputPin", "name": "IN_B", "position": {"x": 40, "y": 140}, "properties": {"width": 8, "default_value": "0x05"}},
            {"id": 3, "type": "Multiplier", "name": "MUL0", "position": {"x": 160, "y": 100}, "properties": {"width": 8}},
            {"id": 4, "type": "OutputPin", "name": "PROD", "position": {"x": 280, "y": 100}, "properties": {"width": 16}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_a", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_b", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_prod", "bit_width": 16, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}]}
        ]
    })

    # 7. divider_8bit.json
    write_circuit("divider_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "divider_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "NUMERATOR", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x2A"}},
            {"id": 2, "type": "InputPin", "name": "DENOMINATOR", "position": {"x": 40, "y": 140}, "properties": {"width": 8, "default_value": "0x07"}},
            {"id": 3, "type": "Divider", "name": "DIV0", "position": {"x": 160, "y": 100}, "properties": {"width": 8}},
            {"id": 4, "type": "OutputPin", "name": "QUOTIENT", "position": {"x": 280, "y": 80}, "properties": {"width": 8}},
            {"id": 5, "type": "OutputPin", "name": "REMAINDER", "position": {"x": 280, "y": 140}, "properties": {"width": 8}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_num", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_den", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_quot", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 4, "net_name": "net_rem", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]}
        ]
    })

    # 8. comparator_8bit.json
    write_circuit("comparator_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "comparator_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "IN_A", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x10"}},
            {"id": 2, "type": "InputPin", "name": "IN_B", "position": {"x": 40, "y": 140}, "properties": {"width": 8, "default_value": "0x20"}},
            {"id": 3, "type": "Comparator", "name": "COMP0", "position": {"x": 160, "y": 100}, "properties": {"width": 8, "mode": "unsigned"}},
            {"id": 4, "type": "OutputPin", "name": "LT", "position": {"x": 280, "y": 60}, "properties": {"width": 1}},
            {"id": 5, "type": "OutputPin", "name": "EQ", "position": {"x": 280, "y": 100}, "properties": {"width": 1}},
            {"id": 6, "type": "OutputPin", "name": "GT", "position": {"x": 280, "y": 140}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_a", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_b", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_lt", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 4, "net_name": "net_eq", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 5, "net_name": "net_gt", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 4}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 9. shifter_8bit.json
    write_circuit("shifter_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "shifter_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "DATA_IN", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x01"}},
            {"id": 2, "type": "InputPin", "name": "SHAMT", "position": {"x": 40, "y": 120}, "properties": {"width": 3, "default_value": "0x3"}},
            {"id": 3, "type": "InputPin", "name": "DIR", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 0}},
            {"id": 4, "type": "Shifter", "name": "SHIFT0", "position": {"x": 160, "y": 100}, "properties": {"width": 8}},
            {"id": 5, "type": "OutputPin", "name": "DATA_OUT", "position": {"x": 280, "y": 100}, "properties": {"width": 8}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_in", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_shamt", "bit_width": 3, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_dir", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 2}]},
            {"net_id": 4, "net_name": "net_out", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]}
        ]
    })

    # 10. d_flipflop.json
    write_circuit("d_flipflop.json", {
        "schema_version": "1.0",
        "circuit_name": "d_flipflop",
        "properties": {"default_bus_width": 1},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 60}, "properties": {"frequency_hz": 1000}},
            {"id": 2, "type": "InputPin", "name": "D", "position": {"x": 40, "y": 120}, "properties": {"width": 1, "default_value": 1}},
            {"id": 3, "type": "InputPin", "name": "ENABLE", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 1}},
            {"id": 4, "type": "DFlipFlop", "name": "DFF0", "position": {"x": 160, "y": 100}, "properties": {"trigger": "rising_edge", "has_enable": True, "has_async_reset": True}},
            {"id": 5, "type": "OutputPin", "name": "Q", "position": {"x": 280, "y": 80}, "properties": {"width": 1}},
            {"id": 6, "type": "OutputPin", "name": "Q_NOT", "position": {"x": 280, "y": 140}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "net_clk", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 2, "net_name": "net_d", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 3, "net_name": "net_en", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 2}]},
            {"net_id": 4, "net_name": "net_q", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 5, "net_name": "net_q_not", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 4}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 11. binary_counter_8bit.json
    write_circuit("binary_counter_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "binary_counter_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 60}, "properties": {"frequency_hz": 1000}},
            {"id": 2, "type": "InputPin", "name": "RESET", "position": {"x": 40, "y": 120}, "properties": {"width": 1, "default_value": 0}},
            {"id": 3, "type": "InputPin", "name": "ENABLE", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 1}},
            {"id": 4, "type": "BinaryCounter", "name": "COUNT0", "position": {"x": 160, "y": 100}, "properties": {"width": 8, "direction": "up"}},
            {"id": 5, "type": "OutputPin", "name": "COUNT_VAL", "position": {"x": 280, "y": 100}, "properties": {"width": 8}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 2, "net_name": "rst_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 3, "net_name": "en_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 2}]},
            {"net_id": 4, "net_name": "count_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 3}, {"component_id": 5, "pin_index": 0}]}
        ]
    })

    # 12. shift_register_16bit.json
    write_circuit("shift_register_16bit.json", {
        "schema_version": "1.0",
        "circuit_name": "shift_register_16bit",
        "properties": {"default_bus_width": 16},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 60}, "properties": {"frequency_hz": 1000}},
            {"id": 2, "type": "InputPin", "name": "SERIAL_IN", "position": {"x": 40, "y": 120}, "properties": {"width": 1, "default_value": 1}},
            {"id": 3, "type": "ShiftRegister", "name": "SR0", "position": {"x": 160, "y": 90}, "properties": {"width": 16, "direction": "left"}},
            {"id": 4, "type": "OutputPin", "name": "PARALLEL_OUT", "position": {"x": 280, "y": 90}, "properties": {"width": 16}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "sin_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "pout_net", "bit_width": 16, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}]}
        ]
    })

    # 13. ram_async_8bit.json
    write_circuit("ram_async_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "ram_async_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "ADDR", "position": {"x": 40, "y": 60}, "properties": {"width": 8, "default_value": "0x04"}},
            {"id": 2, "type": "InputPin", "name": "DIN", "position": {"x": 40, "y": 120}, "properties": {"width": 8, "default_value": "0xAB"}},
            {"id": 3, "type": "InputPin", "name": "WE", "position": {"x": 40, "y": 180}, "properties": {"width": 1, "default_value": 0}},
            {"id": 4, "type": "InputPin", "name": "OE", "position": {"x": 40, "y": 240}, "properties": {"width": 1, "default_value": 1}},
            {"id": 5, "type": "RAM", "name": "RAM0", "position": {"x": 160, "y": 120}, "properties": {"address_width": 8, "data_width": 8, "mode": "asynchronous"}},
            {"id": 6, "type": "OutputPin", "name": "DOUT", "position": {"x": 280, "y": 120}, "properties": {"width": 8}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "addr_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 2, "net_name": "din_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 5, "pin_index": 1}]},
            {"net_id": 3, "net_name": "we_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 5, "pin_index": 2}]},
            {"net_id": 4, "net_name": "oe_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 0}, {"component_id": 5, "pin_index": 3}]},
            {"net_id": 5, "net_name": "dout_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 4}, {"component_id": 6, "pin_index": 0}]}
        ]
    })

    # 14. rom_hex_8bit.json
    write_circuit("rom_hex_8bit.json", {
        "schema_version": "1.0",
        "circuit_name": "rom_hex_8bit",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "InputPin", "name": "ADDR", "position": {"x": 40, "y": 80}, "properties": {"width": 4, "default_value": "0x0"}},
            {"id": 2, "type": "ROM", "name": "ROM0", "position": {"x": 160, "y": 80}, "properties": {"address_width": 4, "data_width": 8, "data": ["0x10", "0x20", "0x30", "0x40", "0x50", "0x60", "0x70", "0x80", "0x90", "0xA0", "0xB0", "0xC0", "0xD0", "0xE0", "0xF0", "0xFF"]}},
            {"id": 3, "type": "OutputPin", "name": "DATA_OUT", "position": {"x": 280, "y": 80}, "properties": {"width": 8}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "addr_net", "bit_width": 4, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 2, "pin_index": 0}]},
            {"net_id": 2, "net_name": "dout_net", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 1}, {"component_id": 3, "pin_index": 0}]}
        ]
    })

    # 15. ring_oscillator_3inv.json
    write_circuit("ring_oscillator_3inv.json", {
        "schema_version": "1.0",
        "circuit_name": "ring_oscillator_3inv",
        "properties": {"default_bus_width": 1},
        "components": [
            {"id": 1, "type": "NotGate", "name": "INV1", "position": {"x": 100, "y": 100}, "properties": {}},
            {"id": 2, "type": "NotGate", "name": "INV2", "position": {"x": 180, "y": 100}, "properties": {}},
            {"id": 3, "type": "NotGate", "name": "INV3", "position": {"x": 260, "y": 100}, "properties": {}},
            {"id": 4, "type": "OutputPin", "name": "OSC_OUT", "position": {"x": 340, "y": 100}, "properties": {"width": 1}}
        ],
        "wires": [
            {
                "net_id": 1, "net_name": "loop_feedback", "bit_width": 1,
                "segments": [
                    {"x1": 300, "y1": 100, "x2": 320, "y2": 100},
                    {"x1": 320, "y1": 100, "x2": 320, "y2": 40},
                    {"x1": 320, "y1": 40, "x2": 60, "y2": 40},
                    {"x1": 60, "y1": 40, "x2": 60, "y2": 100},
                    {"x1": 60, "y1": 100, "x2": 80, "y2": 100}
                ],
                "junctions": [{"x": 320, "y": 100}],
                "connected_pins": [{"component_id": 3, "pin_index": 1}, {"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]
            },
            {"net_id": 2, "net_name": "n1_to_n2", "bit_width": 1, "segments": [{"x1": 140, "y1": 100, "x2": 160, "y2": 100}], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 1}, {"component_id": 2, "pin_index": 0}]},
            {"net_id": 3, "net_name": "n2_to_n3", "bit_width": 1, "segments": [{"x1": 220, "y1": 100, "x2": 240, "y2": 100}], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 1}, {"component_id": 3, "pin_index": 0}]}
        ]
    })

    # 16. uarch_alu_regfile.json
    write_circuit("uarch_alu_regfile.json", {
        "schema_version": "1.0",
        "circuit_name": "uarch_alu_regfile",
        "properties": {"default_bus_width": 32},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 1000000}},
            {"id": 2, "type": "InputPin", "name": "RS1_ADDR", "position": {"x": 40, "y": 90}, "properties": {"width": 5, "default_value": "0x01"}},
            {"id": 3, "type": "InputPin", "name": "RS2_ADDR", "position": {"x": 40, "y": 140}, "properties": {"width": 5, "default_value": "0x02"}},
            {"id": 4, "type": "InputPin", "name": "RD_ADDR", "position": {"x": 40, "y": 190}, "properties": {"width": 5, "default_value": "0x03"}},
            {"id": 5, "type": "InputPin", "name": "REG_WE", "position": {"x": 40, "y": 240}, "properties": {"width": 1, "default_value": 1}},
            {"id": 6, "type": "InputPin", "name": "ALU_OP", "position": {"x": 40, "y": 290}, "properties": {"width": 4, "default_value": "0x0"}},
            {
                "id": 7, "type": "RegisterFile", "name": "RF0", "position": {"x": 180, "y": 140},
                "properties": {"register_count": 32, "data_width": 32, "zero_register_zero": True, "write_forwarding": True}
            },
            {
                "id": 8, "type": "ALU", "name": "ALU0", "position": {"x": 360, "y": 140},
                "properties": {"data_width": 32}
            },
            {"id": 9, "type": "OutputPin", "name": "ALU_RES", "position": {"x": 500, "y": 120}, "properties": {"width": 32}},
            {"id": 10, "type": "OutputPin", "name": "FLAG_Z", "position": {"x": 500, "y": 160}, "properties": {"width": 1}},
            {"id": 11, "type": "OutputPin", "name": "FLAG_N", "position": {"x": 500, "y": 200}, "properties": {"width": 1}},
            {"id": 12, "type": "OutputPin", "name": "FLAG_C", "position": {"x": 500, "y": 240}, "properties": {"width": 1}},
            {"id": 13, "type": "OutputPin", "name": "FLAG_V", "position": {"x": 500, "y": 280}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 2, "net_name": "rs1_net", "bit_width": 5, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 7, "pin_index": 1}]},
            {"net_id": 3, "net_name": "rs2_net", "bit_width": 5, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 7, "pin_index": 2}]},
            {"net_id": 4, "net_name": "rd_net", "bit_width": 5, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 0}, {"component_id": 7, "pin_index": 3}]},
            {"net_id": 5, "net_name": "we_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 0}, {"component_id": 7, "pin_index": 4}]},
            {"net_id": 6, "net_name": "rdata1_to_alu_a", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 7, "pin_index": 5}, {"component_id": 8, "pin_index": 0}]},
            {"net_id": 7, "net_name": "rdata2_to_alu_b", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 7, "pin_index": 6}, {"component_id": 8, "pin_index": 1}]},
            {"net_id": 8, "net_name": "alu_op_net", "bit_width": 4, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 0}, {"component_id": 8, "pin_index": 2}]},
            {
                "net_id": 9, "net_name": "alu_out_writeback", "bit_width": 32,
                "segments": [],
                "junctions": [],
                "connected_pins": [
                    {"component_id": 8, "pin_index": 3},
                    {"component_id": 7, "pin_index": 7},
                    {"component_id": 9, "pin_index": 0}
                ]
            },
            {"net_id": 10, "net_name": "fz_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 8, "pin_index": 4}, {"component_id": 10, "pin_index": 0}]},
            {"net_id": 11, "net_name": "fn_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 8, "pin_index": 5}, {"component_id": 11, "pin_index": 0}]},
            {"net_id": 12, "net_name": "fc_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 8, "pin_index": 6}, {"component_id": 12, "pin_index": 0}]},
            {"net_id": 13, "net_name": "fv_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 8, "pin_index": 7}, {"component_id": 13, "pin_index": 0}]}
        ]
    })

    # 17. uarch_pc_sequencer.json
    write_circuit("uarch_pc_sequencer.json", {
        "schema_version": "1.0",
        "circuit_name": "uarch_pc_sequencer",
        "properties": {"default_bus_width": 32},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 1000000}},
            {"id": 2, "type": "InputPin", "name": "RESET", "position": {"x": 40, "y": 90}, "properties": {"width": 1, "default_value": 0}},
            {"id": 3, "type": "InputPin", "name": "BRANCH_TAKEN", "position": {"x": 40, "y": 140}, "properties": {"width": 1, "default_value": 0}},
            {"id": 4, "type": "InputPin", "name": "BRANCH_OFFSET", "position": {"x": 40, "y": 190}, "properties": {"width": 32, "default_value": "0x00000008"}},
            {"id": 5, "type": "InputPin", "name": "JUMP_TARGET", "position": {"x": 40, "y": 240}, "properties": {"width": 32, "default_value": "0x00001000"}},
            {"id": 6, "type": "InputPin", "name": "JUMP_EN", "position": {"x": 40, "y": 290}, "properties": {"width": 1, "default_value": 0}},
            {
                "id": 7, "type": "ProgramCounterSequencer", "name": "PC0", "position": {"x": 200, "y": 150},
                "properties": {"width": 32, "reset_address": "0x00000000", "increment_bytes": 4}
            },
            {"id": 8, "type": "OutputPin", "name": "PC_OUT", "position": {"x": 380, "y": 150}, "properties": {"width": 32}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 2, "net_name": "rst_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 7, "pin_index": 1}]},
            {"net_id": 3, "net_name": "br_taken_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 7, "pin_index": 2}]},
            {"net_id": 4, "net_name": "br_off_net", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 0}, {"component_id": 7, "pin_index": 3}]},
            {"net_id": 5, "net_name": "jmp_tgt_net", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 0}, {"component_id": 7, "pin_index": 4}]},
            {"net_id": 6, "net_name": "jmp_en_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 0}, {"component_id": 7, "pin_index": 5}]},
            {"net_id": 7, "net_name": "pc_out_net", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 7, "pin_index": 6}, {"component_id": 8, "pin_index": 0}]}
        ]
    })

    # 18. uarch_mem_controller.json
    write_circuit("uarch_mem_controller.json", {
        "schema_version": "1.0",
        "circuit_name": "uarch_mem_controller",
        "properties": {"default_bus_width": 32},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 1000000}},
            {"id": 2, "type": "InputPin", "name": "CPU_ADDR", "position": {"x": 40, "y": 90}, "properties": {"width": 32, "default_value": "0x10000000"}},
            {"id": 3, "type": "InputPin", "name": "CPU_WDATA", "position": {"x": 40, "y": 140}, "properties": {"width": 32, "default_value": "0x12345678"}},
            {"id": 4, "type": "InputPin", "name": "CPU_REQ", "position": {"x": 40, "y": 190}, "properties": {"width": 1, "default_value": 1}},
            {"id": 5, "type": "InputPin", "name": "CPU_WE", "position": {"x": 40, "y": 240}, "properties": {"width": 1, "default_value": 0}},
            {
                "id": 6, "type": "MemoryBusController", "name": "MBC0", "position": {"x": 200, "y": 150},
                "properties": {
                    "architecture": "Harvard",
                    "rom_base": "0x00000000", "rom_size": "0x00010000",
                    "ram_base": "0x10000000", "ram_size": "0x00040000",
                    "mmio_base": "0x20000000", "mmio_size": "0x00001000"
                }
            },
            {"id": 7, "type": "OutputPin", "name": "RAM_CS", "position": {"x": 380, "y": 90}, "properties": {"width": 1}},
            {"id": 8, "type": "OutputPin", "name": "ROM_CS", "position": {"x": 380, "y": 140}, "properties": {"width": 1}},
            {"id": 9, "type": "OutputPin", "name": "MMIO_CS", "position": {"x": 380, "y": 190}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 6, "pin_index": 0}]},
            {"net_id": 2, "net_name": "addr_net", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 6, "pin_index": 1}]},
            {"net_id": 3, "net_name": "wdata_net", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 6, "pin_index": 2}]},
            {"net_id": 4, "net_name": "req_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 0}, {"component_id": 6, "pin_index": 3}]},
            {"net_id": 5, "net_name": "we_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 0}, {"component_id": 6, "pin_index": 4}]},
            {"net_id": 6, "net_name": "ram_cs_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 5}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 7, "net_name": "rom_cs_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 6}, {"component_id": 8, "pin_index": 0}]},
            {"net_id": 8, "net_name": "mmio_cs_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 7}, {"component_id": 9, "pin_index": 0}]}
        ]
    })

    # 19. verilog_embedded_component.json
    write_circuit("verilog_embedded_component.json", {
        "schema_version": "1.0",
        "circuit_name": "verilog_embedded_component",
        "properties": {"default_bus_width": 4},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 60}, "properties": {"frequency_hz": 1000}},
            {"id": 2, "type": "InputPin", "name": "RST", "position": {"x": 40, "y": 120}, "properties": {"width": 1, "default_value": 0}},
            {
                "id": 3, "type": "VerilogComponent", "name": "VLOG_COUNTER", "position": {"x": 160, "y": 80},
                "properties": {
                    "module_name": "counter_4bit",
                    "source_code": "module counter_4bit(\n    input wire clk,\n    input wire rst,\n    output reg [3:0] count\n);\nalways @(posedge clk or posedge rst) begin\n    if (rst) count <= 4'b0000;\n    else count <= count + 1'b1;\nend\nendmodule"
                }
            },
            {"id": 4, "type": "OutputPin", "name": "COUNT_OUT", "position": {"x": 300, "y": 90}, "properties": {"width": 4}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}]},
            {"net_id": 2, "net_name": "rst_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "count_net", "bit_width": 4, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 2}, {"component_id": 4, "pin_index": 0}]}
        ]
    })

    # 20. rv32i_single_cycle.json (Tier 4 CPU application workload)
    write_circuit("rv32i_single_cycle.json", {
        "schema_version": "1.0",
        "circuit_name": "rv32i_single_cycle",
        "properties": {"default_bus_width": 32, "clock_frequency_hz": 1000000},
        "components": [
            {"id": 1, "type": "Clock", "name": "SYS_CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 1000000}},
            {"id": 2, "type": "InputPin", "name": "SYS_RST", "position": {"x": 40, "y": 80}, "properties": {"width": 1, "default_value": 0}},
            {"id": 3, "type": "ProgramCounterSequencer", "name": "PC", "position": {"x": 120, "y": 100}, "properties": {"width": 32, "reset_address": "0x00000000", "increment_bytes": 4}},
            {"id": 4, "type": "ROM", "name": "INSTR_MEM", "position": {"x": 260, "y": 100}, "properties": {"address_width": 10, "data_width": 32, "init_data_hex": "fibonacci.hex"}},
            {"id": 5, "type": "RegisterFile", "name": "REG_FILE", "position": {"x": 400, "y": 100}, "properties": {"register_count": 32, "data_width": 32, "zero_register_zero": True, "write_forwarding": True}},
            {"id": 6, "type": "ALU", "name": "EXEC_ALU", "position": {"x": 560, "y": 100}, "properties": {"data_width": 32}},
            {"id": 7, "type": "RAM", "name": "DATA_MEM", "position": {"x": 700, "y": 100}, "properties": {"address_width": 10, "data_width": 32, "mode": "synchronous"}},
            {"id": 8, "type": "OutputPin", "name": "PROG_COUNTER_OUT", "position": {"x": 840, "y": 60}, "properties": {"width": 32}},
            {"id": 9, "type": "OutputPin", "name": "ALU_RESULT_OUT", "position": {"x": 840, "y": 120}, "properties": {"width": 32}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 3, "pin_index": 0}, {"component_id": 5, "pin_index": 0}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 2, "net_name": "rst_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 3, "pin_index": 1}]},
            {"net_id": 3, "net_name": "pc_to_imem", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 6}, {"component_id": 4, "pin_index": 0}, {"component_id": 8, "pin_index": 0}]},
            {"net_id": 4, "net_name": "rf_rdata1_to_alu_a", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 5}, {"component_id": 6, "pin_index": 0}]},
            {"net_id": 5, "net_name": "rf_rdata2_to_alu_b", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 6}, {"component_id": 6, "pin_index": 1}]},
            {"net_id": 6, "net_name": "alu_out_to_dmem", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 3}, {"component_id": 7, "pin_index": 0}, {"component_id": 9, "pin_index": 0}]}
        ]
    })

    # 21. mac_dsp_pipeline.json (Tier 4 Arithmetic Workload)
    write_circuit("mac_dsp_pipeline.json", {
        "schema_version": "1.0",
        "circuit_name": "mac_dsp_pipeline",
        "properties": {"default_bus_width": 16},
        "components": [
            {"id": 1, "type": "Clock", "name": "CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 1000000}},
            {"id": 2, "type": "InputPin", "name": "SAMPLE_A", "position": {"x": 40, "y": 80}, "properties": {"width": 16, "default_value": "0x0004"}},
            {"id": 3, "type": "InputPin", "name": "SAMPLE_B", "position": {"x": 40, "y": 140}, "properties": {"width": 16, "default_value": "0x0003"}},
            {"id": 4, "type": "Multiplier", "name": "STAGE1_MUL", "position": {"x": 160, "y": 100}, "properties": {"width": 16}},
            {"id": 5, "type": "MultiBitRegister", "name": "PIPE_REG1", "position": {"x": 280, "y": 100}, "properties": {"width": 32}},
            {"id": 6, "type": "Adder", "name": "STAGE2_ACC", "position": {"x": 400, "y": 100}, "properties": {"width": 32}},
            {"id": 7, "type": "MultiBitRegister", "name": "ACC_REG", "position": {"x": 520, "y": 100}, "properties": {"width": 32}},
            {"id": 8, "type": "OutputPin", "name": "ACC_OUT", "position": {"x": 640, "y": 100}, "properties": {"width": 32}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "clk_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 5, "pin_index": 0}, {"component_id": 7, "pin_index": 0}]},
            {"net_id": 2, "net_name": "mul_a", "bit_width": 16, "segments": [], "junctions": [], "connected_pins": [{"component_id": 2, "pin_index": 0}, {"component_id": 4, "pin_index": 0}]},
            {"net_id": 3, "net_name": "mul_b", "bit_width": 16, "segments": [], "junctions": [], "connected_pins": [{"component_id": 3, "pin_index": 0}, {"component_id": 4, "pin_index": 1}]},
            {"net_id": 4, "net_name": "mul_out", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 2}, {"component_id": 5, "pin_index": 1}]},
            {"net_id": 5, "net_name": "pipe_out", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 2}, {"component_id": 6, "pin_index": 0}]},
            {"net_id": 6, "net_name": "acc_feed", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 7, "pin_index": 2}, {"component_id": 6, "pin_index": 1}, {"component_id": 8, "pin_index": 0}]},
            {"net_id": 7, "net_name": "add_out", "bit_width": 32, "segments": [], "junctions": [], "connected_pins": [{"component_id": 6, "pin_index": 3}, {"component_id": 7, "pin_index": 1}]}
        ]
    })

    # 22. uart_loopback.json (Tier 4 Serial Communications)
    write_circuit("uart_loopback.json", {
        "schema_version": "1.0",
        "circuit_name": "uart_loopback",
        "properties": {"default_bus_width": 8},
        "components": [
            {"id": 1, "type": "Clock", "name": "BAUD_CLK", "position": {"x": 40, "y": 40}, "properties": {"frequency_hz": 115200}},
            {"id": 2, "type": "InputPin", "name": "TX_DATA", "position": {"x": 40, "y": 90}, "properties": {"width": 8, "default_value": "0x55"}},
            {"id": 3, "type": "InputPin", "name": "TX_START", "position": {"x": 40, "y": 140}, "properties": {"width": 1, "default_value": 1}},
            {"id": 4, "type": "ShiftRegister", "name": "UART_TX", "position": {"x": 180, "y": 90}, "properties": {"width": 10, "direction": "right"}},
            {"id": 5, "type": "ShiftRegister", "name": "UART_RX", "position": {"x": 340, "y": 90}, "properties": {"width": 10, "direction": "right"}},
            {"id": 6, "type": "OutputPin", "name": "RX_DATA", "position": {"x": 480, "y": 90}, "properties": {"width": 8}},
            {"id": 7, "type": "OutputPin", "name": "RX_READY", "position": {"x": 480, "y": 140}, "properties": {"width": 1}}
        ],
        "wires": [
            {"net_id": 1, "net_name": "baud_net", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 1, "pin_index": 0}, {"component_id": 4, "pin_index": 0}, {"component_id": 5, "pin_index": 0}]},
            {"net_id": 2, "net_name": "tx_line", "bit_width": 1, "segments": [], "junctions": [], "connected_pins": [{"component_id": 4, "pin_index": 2}, {"component_id": 5, "pin_index": 1}]},
            {"net_id": 3, "net_name": "rx_out", "bit_width": 8, "segments": [], "junctions": [], "connected_pins": [{"component_id": 5, "pin_index": 2}, {"component_id": 6, "pin_index": 0}]}
        ]
    })


if __name__ == "__main__":
    gen_all()
