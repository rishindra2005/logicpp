# LogiCPP

A digital logic design and simulation suite in C++20 and Qt 6: a discrete-event simulation core with no GUI dependencies, a Verilog-2001 subset parser/exporter, a Qt schematic editor, a headless CLI, and a visual verifier used for automated GUI checks.

## What is in it

| Target | Source | What it does |
|---|---|---|
| `logicpp_core` | `src/core` | Event-driven simulator: two-phase (evaluate/commit) delta cycles, configurable propagation delays, oscillation breaker, 4-state logic (0, 1, Z, X) with IEEE 1164 9-state resolution for tri-state buses, 1 to 64-bit buses, gates, plexers, arithmetic, registers/memory, I/O |
| `logicpp_verilog` | `src/verilog` | Verilog-2001 lexer, parser and behavioral evaluator, embedded Verilog component, synthesizable Verilog export and netlist import |
| `logicpp_adapter` | `src/adapter` | Qt signal/slot bridge over the core's observer interface |
| `logicpp-gui` | `src/gui` | Multi-sheet schematic editor: orthogonal wire routing, live wire colouring by logic state, poke tool, waveform scope, Verilog editor |
| `logicpp-cli` | `src/cli` | Headless runner: `run`, `truth-table`, `export-verilog`, `import-verilog`, `render`, VCD waveform dump |
| `logicpp-verifier` | `src/verifier` | Offscreen Qt tool that replays JSON scenarios (synthetic mouse events) and saves PNG screenshots |

The core library is deliberately independent of Qt, so it can be built and tested without a GUI stack. Architecture and the full feature inventory are in `PROJECT.md`.

## Build

Requires CMake 3.20+, a C++20 compiler, and Qt 6 (Core, Gui, Widgets, Svg, SvgWidgets, Test) for the GUI/adapter/verifier. Each subsystem has a CMake option (`BUILD_VERILOG`, `BUILD_ADAPTER`, `BUILD_CLI`, `BUILD_GUI`, `BUILD_VERIFIER`, `BUILD_TESTING`).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build
```

Core-only (no Qt): `-DBUILD_ADAPTER=OFF -DBUILD_GUI=OFF -DBUILD_VERIFIER=OFF`.

## Tests

- C++ unit/adversarial tests under `tests/unit`, registered with CTest.
- A Python end-to-end suite under `tests/e2e` (`run_all.sh`) that drives only the CLI and the verifier, with expected results taken from outside oracles: Icarus Verilog (`iverilog`/`vvp`) for Verilog behaviour, the VCD grammar for waveforms, and PNG signatures for renders. Strategy is described in `TEST_INFRA.md`. The e2e circuits include an 8-bit CPU running a Pong program (`tests/e2e/verilog/cpu_8bit_pong.v`) and a UART transmitter/receiver.

The repository is about 38.7k lines of C++ (`.cpp`/`.hpp`, counted with `wc -l`). Test pass counts are not recorded in this repo; run the suites to get them.

## Status

Feature-complete against the original requirement list in `ORIGINAL_REQUEST.md`, still being polished. The project was built with an AI-agent swarm, and the requirement documents and test infrastructure reflect that workflow. Linux is the only platform used.
