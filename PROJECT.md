# Project: LogiCPP

## Architecture
LogiCPP is a modular, high-performance digital logic EDA suite written in modern C++20 and Qt 6. It consists of decoupled layers:

1. **`liblogicpp_core` (R1 & R2)**:
   - Pure C++20 discrete-event simulation engine with zero GUI/Qt dependencies.
   - Two-phase delta cycle queue (Evaluation -> Commit) with configurable propagation delays and dual-threshold loop oscillation breaker.
   - 4-state logic (`0`, `1`, `Z`, `X`) and IEEE 1164 9-state resolution for tri-state bus contention and pull resistors.
   - Bit-sliced multi-bit bus representation (1 to 64 bits).
   - Flat cache-friendly ID-based component/netlist data structures (`ComponentId`, `NetId`, `PinId`) with DSU tunnel elaboration.
   - Comprehensive digital component library (Wiring, Gates, Plexers, Arithmetic, Sequential/Memory, I/O & Displays) and Advanced Microarchitecture Pack (Register File, ALU, Memory Bus Controller, PC Sequencer).
   - Decoupled observer interface (`ISimulationListener`) for external event notifications.

2. **`liblogicpp_verilog` (R3)**:
   - Self-contained pure C++20 Verilog-2001 lexer, AST parser, and behavioral event evaluator (no external compiler runtime dependencies).
   - Embedded Verilog HDL schematic component with dynamic port extraction and pin reconciliation.
   - Synthesizable Verilog-2001 exporter with hierarchical netlist support, verified against standard `iverilog`.
   - Structural and behavioral Verilog netlist importer.

3. **`liblogicpp_adapter` (GUI/Simulation Bridge)**:
   - Qt-aware adapter translating core observer callbacks into Qt signals/slots (`SimulationController : public QObject`).
   - Thread-safe simulation control, play/pause/step, clock frequency regulation.

4. **`logicpp-gui` (R4)**:
   - Qt 6 desktop application with multi-sheet tabbed schematic canvas (`QGraphicsScene`, `QGraphicsView`).
   - Manual segment-by-segment 90-degree orthogonal CAD wire router with automatic solder junction dots ($\deg \ge 3$).
   - Live 4-state wire color coding (Bright Green=1, Dark Green=0, Blue=Z, Red=X, Amber=U) and visual bus thickness.
   - Dual-mode tools: CAD Select/Wire Tool vs Poke Tool (interactive toggling, RAM hex editing, live probe HUD).
   - Project Explorer, Component Palette, Property Inspector, Timing Waveform Scope, and Embedded Verilog Editor.

5. **`logicpp-cli` (R5)**:
   - Pure headless CLI utility linking `liblogicpp_core` and `liblogicpp_verilog`.
   - Simulation runner, delta and clock tick stepping, batch execution.
   - Boolean truth-table generator (`logicpp-cli truth-table`).
   - IEEE 1364 VCD waveform dumper.
   - Verilog import and synthesizable export CLI commands.
   - Headless schematic-to-PNG rasterizer.

6. **`logicpp-verifier` (R6)**:
   - Dedicated headless and offscreen (`QT_QPA_PLATFORM=offscreen`) verification tool.
   - Programmatic mouse event synthesis via `QTest` for component dragging, CAD wire routing, and Poke tool interaction.
   - High-resolution PNG screenshot capture to an artifacts directory.
   - Interactive REPL shell and JSON scenario script executor.
   - Automated visual report generator with embedded step-by-step screenshots for agent inspection and automated validation.

---

## Feature Inventory
| # | Feature | Description | Milestone | Source |
|---|---------|-------------|-----------|--------|
| 1 | Discrete-Event Simulation Queue | Two-phase event queue with deterministic priority ordering and delta cycles | M1 | ORIGINAL_REQUEST §R1 |
| 2 | Delta Cycle Scheduling | Micro-step delta cycle progression for causal combinational and sequential updates | M1 | ORIGINAL_REQUEST §R1 |
| 3 | Configurable Propagation Delays | Transport/inertial delay timing support per component | M1 | ORIGINAL_REQUEST §R1 |
| 4 | Loop Oscillation Breaker | Dual threshold (per-net toggle limit + max delta cycle limit) setting state to X and preventing infinite loops | M1 | ORIGINAL_REQUEST §R1 |
| 5 | 4-State & 9-State IEEE 1164 Logic | 4-state (`0`, `1`, `Z`, `X`) plus 9-state resolution for multi-driver tri-state buses and pull-up/down resistors | M1 | ORIGINAL_REQUEST §R1 |
| 6 | Bit-Sliced Multi-Bit Buses | 1 to 64-bit multi-bit buses evaluated with bitwise operations | M1 | ORIGINAL_REQUEST §R1 |
| 7 | Zero-GUI Decoupling (`liblogicpp_core`) | Core library compiles with zero Qt/X11 dependencies; observer pattern for notifications | M1 | ORIGINAL_REQUEST §R1 |
| 8 | Wiring & Primitives | Input/Output/Tri-State Pins, Bus Splitter/Merger, Tunnels (DSU resolved), Probes, Clocks, Constants, Pull Resistors, VCC, GND, Bit Extender | M2 | ORIGINAL_REQUEST §R2 |
| 9 | Gates & Configurable Plexers | AND, OR, NOT, NAND, NOR, XOR, XNOR, Buffer, Tri-State Buffer (2-32 inputs, inverted inputs); MUX, DEMUX, Decoder, Priority Encoder, Bit Selector | M2 | ORIGINAL_REQUEST §R2 |
| 10 | Arithmetic Components | Multi-bit Adder, Subtractor, Multiplier, Divider, Negator, Comparator (Signed/Unsigned), Shifter | M2 | ORIGINAL_REQUEST §R2 |
| 11 | Sequential & Memory | D/T/JK/SR Flip-Flops, Multi-bit Registers (load/clear), Shift Registers, Counters, Synchronous/Asynchronous RAM, ROM with Hex parser | M2 | ORIGINAL_REQUEST §R2 |
| 12 | I/O & Displays | Pushbuttons, Toggle Switches, DIP Switches, LEDs, 7-Segment Displays, Hex Digit Displays, Dot Matrix, TTY Terminal | M2 | ORIGINAL_REQUEST §R2 |
| 13 | Register File | Dual-read/single-write configurable register count & width, R0 hardwired zero option, write forwarding | M2 | ORIGINAL_REQUEST §R2 |
| 14 | 4-Flag ALU | Arithmetic Logic Unit with Zero, Sign, Carry, Overflow status flags | M2 | ORIGINAL_REQUEST §R2 |
| 15 | Memory Bus Controller | Harvard / Von Neumann bus interface with MMIO address decoding | M2 | ORIGINAL_REQUEST §R2 |
| 16 | Program Counter Sequencer | Configurable width, reset address, branching, jumping, and sequential increment | M2 | ORIGINAL_REQUEST §R2 |
| 17 | Pure C++ Verilog-2001 Lexer & Parser | Recursive-descent Pratt parser for Verilog-2001 grammar subset (modules, ports, nets, parameters, assign, always, if, case) | M3 | ORIGINAL_REQUEST §R3 |
| 18 | Verilog Behavioral Event Evaluator | Pure C++ evaluator simulating Verilog AST in lockstep with discrete-event queue without external compilers | M3 | ORIGINAL_REQUEST §R3 |
| 19 | Embedded Verilog HDL Schematic Component | Editable code block on canvas with dynamic port extraction and pin reconciliation | M3 | ORIGINAL_REQUEST §R3 |
| 20 | Synthesizable Verilog Export | Clean synthesizable Verilog-2001 export for schematics and subcircuits, verified with `iverilog` | M3 | ORIGINAL_REQUEST §R3 |
| 21 | Verilog Import | Parsing external `.v` modules into schematic subcircuits and embedded components | M3 | ORIGINAL_REQUEST §R3 |
| 22 | Multi-Sheet Tabbed EDA Canvas | Tabbed schematic sheets, smooth pan, zoom, and strict 10px grid-snapping | M4 | ORIGINAL_REQUEST §R4 |
| 23 | CAD Orthogonal Wire Router | Manual segment-by-segment 90-degree corner placement with live preview and segment splitting | M4 | ORIGINAL_REQUEST §R4 |
| 24 | Automatic Solder Junction Dots | Solder dots automatically placed at wire vertices where degree >= 3; corners (deg 2) have no dot | M4 | ORIGINAL_REQUEST §R4 |
| 25 | Live 4-State Wire Color Coding | Bright Green=1, Dark Green=0, Blue=Z, Red=X, Amber=U with multi-bit bus thickness | M4 | ORIGINAL_REQUEST §R4 |
| 26 | Dual-Mode CAD Tools | CAD Select/Wire Tool vs Poke Tool (interactive toggles, live probing HUD, RAM/ROM hex editing) | M4 | ORIGINAL_REQUEST §R4 |
| 27 | EDA Desktop Panels | Project Explorer tree, Component Palette, Property Inspector, Waveform Viewer Scope, Embedded Verilog Editor | M4 | ORIGINAL_REQUEST §R4 |
| 28 | Headless Simulation Stepping | CLI execution of simulations, delta cycles, and clock ticks | M5 | ORIGINAL_REQUEST §R5 |
| 29 | Truth Table Generation | CLI `truth-table` command computing exhaustive boolean combinations | M5 | ORIGINAL_REQUEST §R5 |
| 30 | VCD Waveform Dumper | Standard IEEE 1364 VCD export for waveform visualization in tools like GTKWave | M5 | ORIGINAL_REQUEST §R5 |
| 31 | CLI Verilog Import/Export | Headless commands to export schematics to Verilog or import `.v` files | M5 | ORIGINAL_REQUEST §R5 |
| 32 | Headless PNG Rasterizer | Rendering schematic circuits directly to PNG images without a GUI display | M5 | ORIGINAL_REQUEST §R5 |
| 33 | Offscreen Visual Verifier | Running `logicpp-verifier` offscreen (`QT_QPA_PLATFORM=offscreen`) | M6 | ORIGINAL_REQUEST §R6 |
| 34 | Synthetic Event Injection | Programmatic mouse click/drag injection via `QTest` for wiring, component placement, and poking | M6 | ORIGINAL_REQUEST §R6 |
| 35 | High-Resolution PNG Screenshots | Automated screenshot capture saving directly to artifacts folder | M6 | ORIGINAL_REQUEST §R6 |
| 36 | Interactive REPL & JSON Scenario Scripts | CLI shell (`poke Pin Value`, `step N`, `screenshot`) and automated scenario runner | M6 | ORIGINAL_REQUEST §R6 |
| 37 | Visual Verification Report | Comprehensive HTML/Markdown visual report with embedded screenshots for automated agent inspection | M6 | ORIGINAL_REQUEST §R6 |
| 38 | E2E Test Suite (Tiers 1-4) | Comprehensive opaque-box test suite covering all features, boundaries, combinations, and application workloads | E2E | ORIGINAL_REQUEST §Acceptance |
| 39 | Adversarial Coverage Hardening (Tier 5) | White-box stress testing and edge-case hardening | E2E | Acceptance Criteria |

---

## Milestones
| # | Name | Scope | Dependencies | Status |
|---|------|-------|-------------|--------|
| E2E | E2E Testing Suite | Independent opaque-box test runner and Tiers 1-4 test suite derived from ORIGINAL_REQUEST | none | READY |
| M1 | Core Simulation Engine | `liblogicpp_core`: Discrete-event queue, delta cycles, 4/9-state logic, contention, buses, zero-Qt | none | DONE |
| M2 | Component Library & Microarch Pack | Primitives, Gates, Plexers, Arithmetic, Sequential, Memory, I/O models, Register File, ALU, Bus Controller, PC | M1 | DONE |
| M3 | Self-Contained Verilog-2001 Subsystem | `liblogicpp_verilog`: Pure C++20 Lexer, Pratt Parser, Behavioral Evaluator, VerilogComponent, Exporter, Importer, Unit & E2E tests | M1, M2 | DONE |
| M4-M6 | GUI, CLI, Verifier | Descheduled per User Directive (Terminate upon M3 Gate Pass) | N/A | DESCHEDULED |


---

## Interface Contracts

### `liblogicpp_core` ↔ `liblogicpp_verilog`
- Data Types: `logicpp::LogicValue`, `logicpp::LogicVector` (1-64 bits, IEEE 1164 9-state and 4-state).
- Event Scheduling: `logicpp::SimulationEngine::schedule_event(SimTime time, uint32_t delta, Callback cb)`.
- Port Evaluation: `VerilogComponent::evaluate()` executes during the active evaluation phase; updates commit via NBA queue in lockstep with delta cycle progression.
- Error Handling: `std::expected<void, VerilogParseError>` for compilation; runtime evaluation errors set signals to `LogicValue::X` and invoke `ISimulationListener::on_runtime_error()`.

### `liblogicpp_core` ↔ `liblogicpp_adapter` (GUI/CLI bridge)
- Observer Interface:
  ```cpp
  class ISimulationListener {
  public:
      virtual ~ISimulationListener() = default;
      virtual void on_net_state_changed(NetId net, const LogicVector& val) = 0;
      virtual void on_delta_cycle_finished(uint32_t delta) = 0;
      virtual void on_step_finished(SimTime current_time) = 0;
      virtual void on_oscillation_detected(NetId net, uint32_t toggle_count) = 0;
      virtual void on_error(std::string_view msg) = 0;
  };
  ```
- Controller Interface: `SimulationController` wraps `SimulationEngine` with Qt signals/slots without contaminating `liblogicpp_core` with Qt headers.

### `liblogicpp_core` ↔ `logicpp-gui` / `logicpp-verifier`
- Coordinate System & Canvas: 10px grid. All pin connection points snap to integer multiples of 10.
- Netlist Model: Schematic netlist is a hypergraph of components and connected nets. Wire routing geometry (orthogonal segments and solder junctions) is saved alongside the netlist in JSON format.
- Visual Pin State: Wire segments query net state from `SimulationEngine` to render colors (Bright Green=1, Dark Green=0, Blue=Z, Red=X, Amber=U) and line thickness (1px for 1-bit, 3px for multi-bit buses).

---

## Code Layout
```
/home/rishi/Desktop/tmp/logic/
├── CMakeLists.txt                      # Root CMake build configuration
├── src/
│   ├── core/                           # liblogicpp_core (zero Qt dependencies)
│   │   ├── include/logicpp/core/       # Public core headers
│   │   │   ├── types.hpp               # LogicState (4-state & 9-state), LogicVector
│   │   │   ├── event_queue.hpp         # Discrete-event queue & delta cycles
│   │   │   ├── engine.hpp              # SimulationEngine
│   │   │   ├── netlist.hpp             # Net, Pin, Port, DSU net elaboration
│   │   │   ├── component.hpp           # Component base class & registry
│   │   │   ├── listener.hpp            # ISimulationListener observer interface
│   │   │   └── components/             # Component headers (gates, plexers, memory, etc.)
│   │   └── src/                        # Core implementation files
│   ├── verilog/                        # liblogicpp_verilog (pure C++20 Verilog subsystem)
│   │   ├── include/logicpp/verilog/    # Public Verilog headers
│   │   │   ├── lexer.hpp               # Verilog-2001 lexer & token stream
│   │   │   ├── parser.hpp              # Pratt AST parser
│   │   │   ├── ast.hpp                 # AST nodes hierarchy
│   │   │   ├── evaluator.hpp           # Behavioral event evaluator
│   │   │   ├── exporter.hpp            # Synthesizable Verilog export
│   │   │   └── importer.hpp            # Verilog netlist import
│   │   └── src/                        # Verilog implementation files
│   ├── adapter/                        # liblogicpp_adapter (Qt ↔ Core bridge)
│   │   ├── include/logicpp/adapter/    # Controller & Qt signal wrappers
│   │   └── src/
│   ├── gui/                            # logicpp-gui (Qt 6 desktop application)
│   │   ├── canvas/                     # QGraphicsScene, QGraphicsView, CAD router
│   │   ├── items/                      # ComponentItem, WireItem, SolderDotItem
│   │   ├── tools/                      # SelectTool, WireTool, PokeTool
│   │   ├── dialogs/                    # Hex editor, Verilog editor dock
│   │   ├── panels/                     # ComponentPalette, PropertyInspector, WaveformView
│   │   └── main.cpp
│   ├── cli/                            # logicpp-cli (headless command-line interface)
│   │   └── main.cpp
│   └── verifier/                       # logicpp-verifier (visual verifier & test loop)
│       ├── offscreen_runner.hpp        # QTest event injection & headless canvas
│       ├── screenshot.hpp              # PNG capture
│       ├── scenario_runner.hpp         # JSON scenario executor
│       ├── repl.hpp                    # Interactive REPL shell
│       └── main.cpp
├── tests/
│   ├── e2e/                            # Opaque-box E2E test suite (Tiers 1-4)
│   │   ├── test_runner.py / .sh        # Automated E2E test harness
│   │   ├── tier1_features/             # Tier 1 feature tests
│   │   ├── tier2_boundaries/           # Tier 2 boundary tests
│   │   ├── tier3_combinations/         # Tier 3 cross-feature tests
│   │   └── tier4_workloads/            # Tier 4 application scenarios
│   ├── unit/                           # Unit tests for core, components, verilog
│   └── verifier_scenarios/             # Verification scenario scripts & reports
└── artifacts/                          # Visual reports, screenshots, VCD dumps
```
