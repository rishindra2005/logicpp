cmake_minimum_required(VERSION 3.20)
project(logicpp
    VERSION 1.0.0
    DESCRIPTION "LogiCPP Digital Logic EDA Simulation Suite"
    LANGUAGES CXX
)

# Enforce C++20 standard across all targets
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile commands for language servers (clangd, ccls)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler Warning Flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Woverloaded-virtual
        -Wno-unused-parameter
    )
endif()

# Build Options for Subsystems
option(BUILD_TESTING "Build LogiCPP unit and integration tests" ON)
option(BUILD_VERILOG "Build Verilog-2001 subsystem (logicpp_verilog)" ON)
option(BUILD_ADAPTER "Build Qt 6 simulation adapter (logicpp_adapter)" ON)
option(BUILD_CLI "Build headless command-line interface (logicpp-cli)" ON)
option(BUILD_GUI "Build Qt 6 desktop EDA application (logicpp-gui)" ON)
option(BUILD_VERIFIER "Build dedicated visual verifier (logicpp-verifier)" ON)

# ==============================================================================
# Target 1: liblogicpp_core (Pure C++20, ZERO Qt / GUI Dependencies)
# ==============================================================================
add_library(logicpp_core STATIC
    src/core/src/types.cpp
    src/core/src/netlist.cpp
    src/core/src/component.cpp
    src/core/src/event_queue.cpp
    src/core/src/engine.cpp
    src/core/src/components/wiring.cpp
    src/core/src/components/gates.cpp
    src/core/src/components/plexers.cpp
    src/core/src/components/arithmetic.cpp
    src/core/src/components/sequential.cpp
    src/core/src/components/memory.cpp
    src/core/src/components/io_displays.cpp
    src/core/src/components/microarch.cpp
    src/core/src/components/register_components.cpp
)

target_include_directories(logicpp_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/core/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(logicpp_core PUBLIC cxx_std_20)

# ==============================================================================
# Target 2: liblogicpp_verilog (Pure C++20 Verilog-2001 Subsystem - Future M3)
# ==============================================================================
if(BUILD_VERILOG AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/src/lexer.cpp")
    add_library(logicpp_verilog STATIC
        src/verilog/src/lexer.cpp
        src/verilog/src/parser.cpp
        src/verilog/src/ast.cpp
        src/verilog/src/evaluator.cpp
        src/verilog/src/verilog_component.cpp
        src/verilog/src/exporter.cpp
        src/verilog/src/importer.cpp
    )

    target_include_directories(logicpp_verilog PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/include>
        $<INSTALL_INTERFACE:include>
    )

    target_link_libraries(logicpp_verilog PUBLIC logicpp_core)
    target_compile_features(logicpp_verilog PUBLIC cxx_std_20)
endif()

# ==============================================================================
# Target 3: logicpp-cli (Headless CLI Tool - Milestone 5)
# ==============================================================================
if(BUILD_CLI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/cli/main.cpp")
    find_package(Qt6 6.5 COMPONENTS Core Gui REQUIRED)

    add_executable(logicpp-cli
        src/cli/main.cpp
        src/cli/cli_parser.cpp
        src/cli/circuit_loader.cpp
        src/cli/vcd_dumper.cpp
        src/cli/truth_table.cpp
        src/cli/renderer.cpp
        src/cli/repl.cpp
    )

    target_include_directories(logicpp-cli PRIVATE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/cli>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/core/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/include>
    )

    target_link_libraries(logicpp-cli PRIVATE
        logicpp_core
        Qt6::Core
        Qt6::Gui
    )
    if(TARGET logicpp_verilog)
        target_link_libraries(logicpp-cli PRIVATE logicpp_verilog)
    endif()

    target_compile_features(logicpp-cli PUBLIC cxx_std_20)
endif()

# ==============================================================================
# Target 4 & 5: Qt 6 Subsystems (Adapter, GUI & Verifier - Future M4 / M6)
# ==============================================================================
if(BUILD_ADAPTER OR BUILD_GUI OR BUILD_VERIFIER)
    find_package(Qt6 6.5 COMPONENTS
        Core
        Gui
        Widgets
        Svg
        SvgWidgets
        Test
    )

    if(Qt6_FOUND)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/adapter/src/simulation_controller.cpp")
            add_library(logicpp_adapter STATIC
                src/adapter/include/logicpp/adapter/simulation_controller.hpp
                src/adapter/src/simulation_controller.cpp
                src/adapter/src/simulation_worker.hpp
                src/adapter/src/simulation_worker.cpp
            )
            target_include_directories(logicpp_adapter PUBLIC
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/adapter/include>
                $<INSTALL_INTERFACE:include>
            )
            target_link_libraries(logicpp_adapter PUBLIC
                logicpp_core
                Qt6::Core
            )
            if(TARGET logicpp_verilog)
                target_link_libraries(logicpp_adapter PUBLIC logicpp_verilog)
            endif()
            set_target_properties(logicpp_adapter PROPERTIES
                AUTOMOC ON
                CXX_STANDARD 20
                CXX_STANDARD_REQUIRED ON
            )
        endif()

        if(BUILD_GUI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/gui/main_window.cpp")
            add_library(logicpp_gui_lib STATIC
                src/gui/canvas/schematic_scene.cpp
                src/gui/canvas/schematic_view.cpp
                src/gui/canvas/tabbed_canvas.cpp
                src/gui/canvas/cad_wire_router.cpp
                src/gui/items/component_item.cpp
                src/gui/items/wire_item.cpp
                src/gui/items/solder_dot_item.cpp
                src/gui/items/symbol_renderer.cpp
                src/gui/tools/tool_manager.cpp
                src/gui/tools/select_tool.cpp
                src/gui/tools/wire_tool.cpp
                src/gui/tools/poke_tool.cpp
                src/gui/panels/project_explorer.cpp
                src/gui/panels/component_palette.cpp
                src/gui/panels/property_inspector.cpp
                src/gui/panels/waveform_view.cpp
                src/gui/panels/verilog_syntax_highlighter.cpp
                src/gui/panels/verilog_editor_dock.cpp
                src/gui/dialogs/memory_hex_editor_dialog.cpp
                src/gui/serialization/circuit_serializer.cpp
                src/gui/main_window.cpp
            )
            target_include_directories(logicpp_gui_lib PUBLIC
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/gui>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/gui/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/core/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/adapter/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/include>
                $<INSTALL_INTERFACE:include>
            )
            target_link_libraries(logicpp_gui_lib PUBLIC
                logicpp_core
                logicpp_adapter
                Qt6::Core
                Qt6::Gui
                Qt6::Widgets
            )
            if(TARGET logicpp_verilog)
                target_link_libraries(logicpp_gui_lib PUBLIC logicpp_verilog)
            endif()
            set_target_properties(logicpp_gui_lib PROPERTIES
                AUTOMOC ON
                AUTOUIC ON
                AUTORCC ON
                CXX_STANDARD 20
                CXX_STANDARD_REQUIRED ON
            )

            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/gui/main.cpp")
                add_executable(logicpp-gui
                    src/gui/main.cpp
                )
                target_link_libraries(logicpp-gui PRIVATE
                    logicpp_gui_lib
                )
                set_target_properties(logicpp-gui PROPERTIES
                    AUTOMOC ON
                    CXX_STANDARD 20
                    CXX_STANDARD_REQUIRED ON
                )
            endif()
        endif()

        if(BUILD_VERIFIER AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/verifier/main.cpp")
            add_executable(logicpp-verifier
                src/verifier/main.cpp
                src/verifier/scenario_runner.cpp
                src/verifier/synthetic_input.cpp
                src/verifier/screenshot.cpp
                src/verifier/report_generator.cpp
                src/verifier/verifier_repl.cpp
            )
            target_include_directories(logicpp-verifier PRIVATE
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/verifier>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/gui>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/gui/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/core/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/adapter/include>
                $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/include>
            )
            target_link_libraries(logicpp-verifier PRIVATE
                logicpp_gui_lib
                logicpp_adapter
                logicpp_core
                Qt6::Core
                Qt6::Gui
                Qt6::Widgets
                Qt6::Test
            )
            if(TARGET logicpp_verilog)
                target_link_libraries(logicpp-verifier PRIVATE logicpp_verilog)
            endif()
            set_target_properties(logicpp-verifier PROPERTIES
                AUTOMOC ON
                CXX_STANDARD 20
                CXX_STANDARD_REQUIRED ON
            )
        endif()
    endif()
endif()

# ==============================================================================
# Unit & Integration Tests (CTest)
# ==============================================================================
if(BUILD_TESTING)
    include(CTest)
    enable_testing()
    add_subdirectory(tests/unit)

    if(BUILD_CLI AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/unit/cli_tests.cpp")
        find_package(Qt6 6.5 COMPONENTS Core Gui REQUIRED)

        add_executable(logicpp_cli_tests
            tests/unit/cli_tests.cpp
            src/cli/cli_parser.cpp
            src/cli/circuit_loader.cpp
            src/cli/vcd_dumper.cpp
            src/cli/truth_table.cpp
            src/cli/renderer.cpp
            src/cli/repl.cpp
        )

        target_include_directories(logicpp_cli_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/unit
            ${CMAKE_CURRENT_SOURCE_DIR}/src/cli
            ${CMAKE_CURRENT_SOURCE_DIR}/src/core/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src/verilog/include
        )

        target_link_libraries(logicpp_cli_tests PRIVATE
            logicpp_core
            Qt6::Core
            Qt6::Gui
        )
        if(TARGET logicpp_verilog)
            target_link_libraries(logicpp_cli_tests PRIVATE logicpp_verilog)
        endif()

        set_target_properties(logicpp_cli_tests PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
        )

        add_test(NAME CliUnitTests COMMAND logicpp_cli_tests)
        set_tests_properties(CliUnitTests PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QPA_PLATFORM=offscreen"
        )
    endif()
endif()
