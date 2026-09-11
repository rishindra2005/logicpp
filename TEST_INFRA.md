# LogiCPP E2E Test Infrastructure Specification

**Document Version**: 1.0.0  
**Project**: LogiCPP (C++20 & Qt 6 Digital Logic EDA Suite)  
**Standard**: Opaque-Box Requirement-Driven Testing  
**Status**: ACTIVE  

---

## 1. Test Philosophy

The LogiCPP End-to-End (E2E) test infrastructure is built upon three foundational tenets:

### 1.1 Pure Opaque-Box Testing
All tests interact with LogiCPP strictly from the outside as an external user, tool, or CI agent. Tests interface exclusively through:
1. **Command-Line Interface (`logicpp-cli`)**: Executing subcommands (`run`, `truth-table`, `export-verilog`, `import-verilog`, `render`), passing flags, providing standard input files, and asserting on exit codes, stdout, stderr, and generated artifact files.
2. **Dedicated Visual Verifier (`logicpp-verifier`)**: Submitting declarative JSON scenario scripts and REPL command sequences under offscreen rendering (`QT_QPA_PLATFORM=offscreen`) to verify UI event injection, live probing, CAD routing, and high-resolution PNG captures.
3. **Standard Industry File Formats**: Validating canonical netlist JSON files (`.logicpp`/`.json`), standard IEEE 1364 VCD waveform traces, standard synthesizable Verilog-2001 (`.v`) files, Intel HEX (`.hex`) memory images, and W3C PNG images.

**Zero Coupling to Internal Classes**: The E2E test suite does NOT include internal C++ header files, instantiate private engine classes, or link against internal static libraries. An implementation refactoring that maintains CLI and file-format parity will never break the E2E test suite.

### 1.2 Strict Requirement-Driven Traceability
Every single test case is traced directly to an explicit requirement in `ORIGINAL_REQUEST.md` (R1 through R6) and the 39-feature inventory in `PROJECT.md`. No test exists without an identified requirement source.

### 1.3 Authoritative Expected Output Oracles
Tests never guess expected outcomes or match arbitrary implementation quirks. Expected outputs are derived strictly from authoritative oracles:
- **Boolean Logic & Arithmetic**: Mathematical ground truth (truth tables, two's complement arithmetic, IEEE 754 logic).
- **Verilog RTL**: Industry-standard reference compiler **Icarus Verilog (`iverilog` 12.0)** and runtime **`vvp`**. Synthesizable Verilog exported by LogiCPP is compiled and validated against `iverilog -g2001 -tnull` and compared in simulation.
- **Waveforms**: IEEE 1364-2001 Value Change Dump (VCD) syntax grammar and signal value transition sequences.
- **Visual Artifacts**: W3C PNG file signatures (`\x89PNG\r\n\x1a\n`), IHDR chunks, image dimensions, and offscreen pixel rendering verification.

---

## 2. Feature Inventory Test Mapping (All 39 Features)

| Feature # | Feature Name | Milestone | Requirement Source | Test Tier | Test Case IDs | Verification Method & Oracle Source |
|---|---|---|---|---|---|---|
| 1 | Discrete-Event Simulation Queue | M1 | ORIGINAL_REQUEST §R1 | Tier 1, Tier 2 | `t1_core_01_event_ordering`, `t2_bound_08_delta_cycle_cap` | Event scheduling order verification via CLI delta stepping; causal timestamp sequence |
| 2 | Delta Cycle Scheduling | M1 | ORIGINAL_REQUEST §R1 | Tier 1 | `t1_core_01_event_ordering`, `t1_core_07_propagation_delay` | Two-phase Evaluation -> Commit validation; instantaneous combinational chains |
| 3 | Configurable Propagation Delays | M1 | ORIGINAL_REQUEST §R1 | Tier 1 | `t1_core_07_propagation_delay` | Transport and inertial delay timing assertions via CLI time-stepped simulation |
| 4 | Loop Oscillation Breaker | M1 | ORIGINAL_REQUEST §R1 | Tier 1, Tier 2 | `t1_core_05_oscillation_breaker`, `t2_bound_06_ring_oscillator_3inverter`, `t2_bound_08_delta_cycle_cap`, `t2_bound_09_listener_oscillation_callback`, `t2_bound_10_oscillation_isolation` | Inverter ring oscillator halts at dual threshold (500 net toggles / 5000 deltas); marks net X |
| 5 | 4-State & 9-State IEEE 1164 Logic | M1 | ORIGINAL_REQUEST §R1 | Tier 1, Tier 2 | `t1_core_02_4state_logic`, `t1_core_03_9state_bus_contention`, `t1_core_04_pullup_pulldown`, `t2_bound_11_driver_0_vs_1_conflict`, `t2_bound_12_tristate_all_z_floating`, `t2_bound_13_tristate_one_active_driver`, `t2_bound_14_pullup_on_z_resolves_high`, `t2_bound_15_strong_driver_overrides_pull` | 9x9 IEEE 1164 resolution table; 0 vs 1 conflict -> X; Z + pullup -> H |
| 6 | Bit-Sliced Multi-Bit Buses | M1 | ORIGINAL_REQUEST §R1 | Tier 1, Tier 2 | `t1_core_06_bus_widths`, `t2_bound_01_1bit_scalar_bus`, `t2_bound_02_64bit_max_bus`, `t2_bound_03_invalid_0bit_rejection`, `t2_bound_04_overflow_65bit_rejection`, `t2_bound_05_mismatched_width_connections` | 1-bit to 64-bit multi-bit buses; bitwise operations; width range boundary validation |
| 7 | Zero-GUI Decoupling (`liblogicpp_core`) | M1 | ORIGINAL_REQUEST §R1 | Tier 1 | `t1_cli_01_sim_stepping`, `t1_cli_02_truth_table_generation` | Headless CLI execution without DISPLAY or Qt GUI libraries loaded in core |
| 8 | Wiring & Primitives | M2 | ORIGINAL_REQUEST §R2 | Tier 1 | `t1_plexer_05_bit_selector_splitter`, `t1_core_04_pullup_pulldown`, `t1_gate_05_tristate_buffer` | Input/Output/Tri-State pins, splitters, mergers, tunnels (DSU), probes, pull resistors, constants |
| 9 | Gates & Configurable Plexers | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 2 | `t1_gate_01_basic_and_or_xor`, `t1_gate_02_nand_nor_xnor`, `t1_gate_03_configurable_n_input`, `t1_gate_04_inverted_inputs`, `t1_gate_05_tristate_buffer`, `t1_plexer_01_multiplexer_4to1`, `t1_plexer_02_demux_1to4`, `t1_plexer_03_decoder_3to8`, `t1_plexer_04_priority_encoder_8to3`, `t2_bound_16_gate_32_inputs` | Exhaustive truth tables for 2-32 input gates, inverted inputs, MUX, DEMUX, Decoder, Priority Encoder |
| 10 | Arithmetic Components | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 4 | `t1_arith_01_adder_full_8bit`, `t1_arith_02_subtractor_8bit`, `t1_arith_03_multiplier_8bit`, `t1_arith_04_divider_8bit`, `t1_arith_05_comparator_signed_unsigned`, `t1_arith_06_negator_2s_complement`, `t1_arith_07_barrel_shifter`, `t4_workload_02_pipelined_multiplier_adder` | Multi-bit Adder, Subtractor, Multiplier, Divider (inc. div-by-zero), Negator, Comparator, Shifter |
| 11 | Sequential & Memory | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 2 | `t1_seq_01_d_flipflop`, `t1_seq_02_jk_t_flipflops`, `t1_seq_03_register_multi_bit`, `t1_seq_04_binary_counter_up_down`, `t1_seq_05_shift_register_piso_sipo`, `t1_seq_06_async_ram_read_write`, `t1_seq_07_sync_ram_dual_port`, `t1_seq_08_rom_hex_parser`, `t2_bound_07_sr_latch_metastability` | Clocked D/T/JK/SR flip-flops, Registers, Counters, Async/Sync RAM, Intel HEX ROM parser |
| 12 | I/O & Displays | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 3 | `t1_io_01_pushbutton_led`, `t1_io_02_seven_segment_hex_display`, `t3_combo_03_cad_router_solder_dots_and_poke` | Pushbuttons, Toggle switches, LEDs, 7-Segment displays, Hex digit displays, TTY terminal |
| 13 | Register File | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 3 | `t1_uarch_01_regfile_dual_read_single_write`, `t1_uarch_02_regfile_r0_hardwired_zero`, `t3_combo_01_alu_and_register_file` | Dual-read/single-write ports, R0 hardwired zero invariance, write forwarding |
| 14 | 4-Flag ALU | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 3 | `t1_uarch_03_alu_all_operations`, `t1_uarch_04_alu_status_flags`, `t3_combo_01_alu_and_register_file` | ADD, SUB, AND, OR, XOR, SLL, SRL, SRA, SLT; Zero (Z), Sign (N), Carry (C), Overflow (V) flags |
| 15 | Memory Bus Controller | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 3 | `t1_uarch_06_mem_bus_controller`, `t3_combo_06_memory_bus_controller_with_ram_rom` | Harvard vs Von Neumann bus interface; MMIO address decoding and bus strobe control |
| 16 | Program Counter Sequencer | M2 | ORIGINAL_REQUEST §R2 | Tier 1, Tier 4 | `t1_uarch_05_pc_sequencer`, `t4_workload_01_rv32i_cpu_execution` | Sequential increment (+4), conditional branch offset, jump target register load |
| 17 | Pure C++ Verilog-2001 Lexer & Parser | M3 | ORIGINAL_REQUEST §R3 | Tier 1 | `t1_vlog_01_lexer_tokens`, `t1_vlog_02_parser_ast` | In-memory tokenization and recursive-descent AST construction for Verilog-2001 syntax |
| 18 | Verilog Behavioral Event Evaluator | M3 | ORIGINAL_REQUEST §R3 | Tier 1, Tier 3 | `t1_vlog_03_behavioral_evaluator`, `t3_combo_02_verilog_hdl_in_schematic_netlist` | AST behavioral execution in lockstep with discrete-event queue without external compilers |
| 19 | Embedded Verilog HDL Schematic Component | M3 | ORIGINAL_REQUEST §R3 | Tier 1, Tier 3 | `t1_vlog_06_embedded_hdl_component`, `t3_combo_02_verilog_hdl_in_schematic_netlist` | Dynamic port extraction from Verilog code, pin reconciliation, live canvas re-evaluation |
| 20 | Synthesizable Verilog Export | M3 | ORIGINAL_REQUEST §R3 | Tier 1 | `t1_vlog_04_schematic_to_verilog_export` | Schematic-to-Verilog export verified with `iverilog -g2001 -tnull` |
| 21 | Verilog Import | M3 | ORIGINAL_REQUEST §R3 | Tier 1 | `t1_vlog_05_verilog_import_netlist` | External `.v` parsing into schematic subcircuit netlist |
| 22 | Multi-Sheet Tabbed EDA Canvas | M4 | ORIGINAL_REQUEST §R4 | Tier 1 | `t1_verif_01_offscreen_runner` | Multi-sheet schematic sheets, pan, zoom, 10px grid-snapping |
| 23 | CAD Orthogonal Wire Router | M4 | ORIGINAL_REQUEST §R4 | Tier 1, Tier 3 | `t1_verif_02_synthetic_events`, `t3_combo_03_cad_router_solder_dots_and_poke` | Manual 90-degree orthogonal corner routing with live preview and segment splitting |
| 24 | Automatic Solder Junction Dots | M4 | ORIGINAL_REQUEST §R4 | Tier 1, Tier 3 | `t1_verif_02_synthetic_events`, `t3_combo_03_cad_router_solder_dots_and_poke` | Solder dot placed where degree >= 3; corners (degree 2) have no dot |
| 25 | Live 4-State Wire Color Coding | M4 | ORIGINAL_REQUEST §R4 | Tier 1 | `t1_verif_04_json_scenario_execution` | Bright Green=1, Dark Green=0, Blue=Z, Red=X, Amber=U; bus thickness verification |
| 26 | Dual-Mode CAD Tools | M4 | ORIGINAL_REQUEST §R4 | Tier 1, Tier 3 | `t1_verif_02_synthetic_events`, `t1_verif_05_repl_shell_commands`, `t3_combo_03_cad_router_solder_dots_and_poke` | CAD Select/Wire Tool vs Poke Tool interactive toggling and probing |
| 27 | EDA Desktop Panels | M4 | ORIGINAL_REQUEST §R4 | Tier 1 | `t1_verif_01_offscreen_runner` | Project Explorer, Component Palette, Property Inspector, Waveform Scope, Verilog Editor |
| 28 | Headless Simulation Stepping | M5 | ORIGINAL_REQUEST §R5 | Tier 1 | `t1_cli_01_sim_stepping` | CLI `--ticks` and `--deltas` simulation stepping with pin value assertions |
| 29 | Truth Table Generation | M5 | ORIGINAL_REQUEST §R5 | Tier 1, Tier 2 | `t1_cli_02_truth_table_generation`, `t2_bound_17_truth_table_large_input_guard`, `t3_combo_05_truth_table_of_verilog_subcircuit` | CLI `truth-table` exhaustive combinational exploration; formatting as table/csv/markdown |
| 30 | VCD Waveform Dumper | M5 | ORIGINAL_REQUEST §R5 | Tier 1, Tier 3 | `t1_cli_03_vcd_waveform_dump`, `t3_combo_04_vcd_dump_with_verilog_subcircuit` | Standard IEEE 1364 VCD output validated with syntax and signal transition parser |
| 31 | CLI Verilog Import/Export | M5 | ORIGINAL_REQUEST §R5 | Tier 1 | `t1_cli_04_export_import_cli` | CLI commands `export-verilog` and `import-verilog` executed headlessly |
| 32 | Headless PNG Rasterizer | M5 | ORIGINAL_REQUEST §R5 | Tier 1 | `t1_cli_05_rasterize_png` | CLI `render` command headlessly rasterizing schematic JSON to valid PNG image |
| 33 | Offscreen Visual Verifier | M6 | ORIGINAL_REQUEST §R6 | Tier 1 | `t1_verif_01_offscreen_runner` | `logicpp-verifier` executed under `QT_QPA_PLATFORM=offscreen` without X11 |
| 34 | Synthetic Event Injection | M6 | ORIGINAL_REQUEST §R6 | Tier 1 | `t1_verif_02_synthetic_events` | Programmatic `QTest` mouse click/drag injection for wiring and poking |
| 35 | High-Resolution PNG Screenshots | M6 | ORIGINAL_REQUEST §R6 | Tier 1 | `t1_verif_03_screenshot_capture` | Screenshot capture saving valid high-res PNG into artifacts directory |
| 36 | Interactive REPL & JSON Scenario Scripts | M6 | ORIGINAL_REQUEST §R6 | Tier 1 | `t1_verif_04_json_scenario_execution`, `t1_verif_05_repl_shell_commands` | Interactive REPL (`poke`, `step`, `assert`, `screenshot`) and automated JSON scenario executor |
| 37 | Visual Verification Report | M6 | ORIGINAL_REQUEST §R6 | Tier 1 | `t1_verif_06_visual_report_compilation` | Automated generation of visual verification report with embedded screenshots |
| 38 | E2E Test Suite (Tiers 1-4) | E2E | ORIGINAL_REQUEST §Acceptance | All Tiers | `tests/e2e/test_runner.py` | Complete 4-tier systematic E2E test suite covering all features and workloads |
| 39 | Adversarial Coverage Hardening (Tier 5) | E2E | Acceptance Criteria | Tier 2, Tier 5 | `tests/e2e/tier2_boundaries/*`, fuzzing and boundary stress | White-box stress testing, boundary fuzzing, malformed input rejection |

---

## 3. Test Architecture & Directory Layout

The E2E test suite is located in `tests/e2e/` at the project root:

```
/home/rishi/Desktop/tmp/logic/
├── tests/
│   └── e2e/
│       ├── test_runner.py              # Automated Python 3 test runner orchestrator
│       ├── run_all.sh                  # Shell wrapper script
│       ├── circuits/                   # Canonical circuit JSON netlists
│       │   ├── gates_and2.json
│       │   ├── full_adder_8bit.json
│       │   ├── ring_oscillator_3inv.json
│       │   ├── bus_contention_tri.json
│       │   ├── uarch_alu_regfile.json
│       │   ├── rv32i_single_cycle.json
│       │   └── ...
│       ├── verilog/                    # Verilog benchmarks and reference models
│       │   ├── counter_4bit.v
│       │   ├── alu_behavioral.v
│       │   ├── uart_transceiver.v
│       │   └── ...
│       ├── scenarios/                  # Dedicated verifier JSON scenario scripts
│       │   ├── half_adder_poke.json
│       │   ├── alu_flag_verification.json
│       │   └── cad_orthogonal_wiring.json
│       ├── oracles/                    # Independent Python reference models
│       │   ├── alu_reference.py
│       │   ├── bus_resolver.py
│       │   └── truth_table_oracle.py
│       ├── tier1_features/             # Tier 1 test specifications
│       │   ├── test_core_engine.py
│       │   ├── test_gates_plexers.py
│       │   ├── test_arithmetic.py
│       │   ├── test_sequential_memory.py
│       │   ├── test_microarch_pack.py
│       │   ├── test_verilog_subsystem.py
│       │   ├── test_cli_interface.py
│       │   └── test_verifier_subsystem.py
│       ├── tier2_boundaries/           # Tier 2 boundary & corner specifications
│       │   ├── test_bus_width_boundaries.py
│       │   ├── test_oscillation_breaker.py
│       │   ├── test_contention_resolution.py
│       │   └── test_component_stress.py
│       ├── tier3_combinations/         # Tier 3 cross-feature specifications
│       │   ├── test_uarch_pipeline.py
│       │   ├── test_verilog_schematic_hybrid.py
│       │   └── test_cad_routing_interaction.py
│       └── tier4_workloads/            # Tier 4 real-world application specifications
│           ├── test_cpu_workload.py
│           ├── test_dsp_mac_pipeline.py
│           └── test_uart_loopback.py
└── artifacts/                          # Visual reports, screenshots, VCD traces
    ├── vcd/
    ├── screenshots/
    └── reports/
```

---

## 4. Test Runner Invocation Instructions

The automated test runner is invoked using standard Python 3 (no external pip dependencies required):

```bash
# Run the entire E2E test suite (all tiers)
python3 tests/e2e/test_runner.py

# Run a specific tier (1, 2, 3, or 4)
python3 tests/e2e/test_runner.py --tier 1
python3 tests/e2e/test_runner.py --tier 2
python3 tests/e2e/test_runner.py --tier 3
python3 tests/e2e/test_runner.py --tier 4

# Run tests matching a specific feature ID (1 to 39)
python3 tests/e2e/test_runner.py --feature 14    # Runs 4-Flag ALU tests

# Run tests matching a name pattern
python3 tests/e2e/test_runner.py --filter "alu*"

# Specify custom binary directory (default: build/src/cli and build/src/verifier)
python3 tests/e2e/test_runner.py --bin-dir /home/rishi/Desktop/tmp/logic/build

# Output machine-readable JSON report
python3 tests/e2e/test_runner.py --json-report artifacts/reports/e2e_results.json

# Verbose execution with full stdout/stderr capture
python3 tests/e2e/test_runner.py -v

# Contract validation / Dry-run mode (validates all circuits, Verilog oracles, and scenarios)
python3 tests/e2e/test_runner.py --contract-mode
```

Alternatively, the shell wrapper script can be executed directly:
```bash
./tests/e2e/run_all.sh
```

---

## 5. Pass/Fail Semantics & Coverage Thresholds

### 5.1 Exit Codes
- `0`: All executed tests PASSED.
- `1`: One or more tests FAILED (assertion error, incorrect waveform, invalid exit code).
- `2`: Runner or environment failure (missing required toolchain `iverilog` or python script error).

### 5.2 Test Timeout Policy
- Each CLI execution or Verifier step has a default hard timeout of **5.0 seconds**.
- Tests verifying the oscillation breaker (`t1_core_05`, `t2_bound_06`, `t2_bound_08`) must terminate cleanly within 2.0 seconds via internal loop-breaking thresholds rather than relying on external process kills.

### 5.3 Verilog & Oracle Verification Semantics
- Exported synthesizable Verilog is strictly validated by running:
  ```bash
  iverilog -g2001 -tnull <exported_verilog.v>
  ```
  Zero syntax errors or warnings are permitted.
- Verilog behavioral execution is verified by comparing LogiCPP pin outputs against simulation traces generated by `iverilog` + `vvp`.

### 5.4 Waveform & Rasterization Semantics
- VCD waveforms must begin with `$date`, `$version`, `$timescale 1ns $end`, `$scope`, `$var`, `$enddefinitions $end`, and contain monotonic integer timestamps `#<time>`.
- Headless rasterized PNGs must contain a valid 8-byte PNG signature `89 50 4E 47 0D 0A 1A 0A`, a valid `IHDR` chunk, non-zero positive dimensions, and valid `IDAT` compressed image bytes.

### 5.5 Coverage Thresholds
- **Feature Coverage**: 100% of all 39 features in `PROJECT.md` must have at least one dedicated test case.
- **Tier 1 Quota**: >= 5 tests per feature group (Core, Gates, Arithmetic, Sequential, Microarch, Verilog, CLI, Verifier).
- **Tier 2 Quota**: >= 5 tests per boundary class (Bus widths, Oscillation breaker, Contention resolution, Component limits).
- **Tier 3 Quota**: Multi-feature pairwise integration coverage across core, uarch, verilog, and CAD routing.
- **Tier 4 Quota**: Complete real-world application benchmarks (RV32I CPU, pipelined DSP MAC, UART transceiver).
- **Release Threshold**: 100% test pass rate required for Milestone Final sign-off.
