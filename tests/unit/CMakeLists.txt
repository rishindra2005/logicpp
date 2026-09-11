add_executable(logicpp_core_tests
    test_main.cpp
    test_types.cpp
    test_event_engine.cpp
    test_netlist_dsu.cpp
    test_components.cpp
)

target_include_directories(logicpp_core_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
)

target_link_libraries(logicpp_core_tests PRIVATE
    logicpp_core
)

add_test(NAME CoreUnitTests COMMAND logicpp_core_tests)

if(TARGET logicpp_verilog)
    add_executable(logicpp_verilog_tests
        verilog_tests.cpp
    )

    target_include_directories(logicpp_verilog_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/verilog/include
    )

    target_link_libraries(logicpp_verilog_tests PRIVATE
        logicpp_verilog
        logicpp_core
    )

    add_test(NAME VerilogUnitTests COMMAND logicpp_verilog_tests)
endif()

if(TARGET logicpp_adapter)
    add_executable(logicpp_adapter_tests
        test_adapter.cpp
    )

    target_include_directories(logicpp_adapter_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/adapter/include
    )

    target_link_libraries(logicpp_adapter_tests PRIVATE
        logicpp_adapter
        logicpp_core
        Qt6::Core
        Qt6::Test
    )

    if(TARGET logicpp_verilog)
        target_link_libraries(logicpp_adapter_tests PRIVATE logicpp_verilog)
    endif()

    set_target_properties(logicpp_adapter_tests PROPERTIES
        AUTOMOC ON
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )

    add_test(NAME AdapterUnitTests COMMAND logicpp_adapter_tests)
endif()

if(TARGET logicpp_gui_lib)
    add_executable(logicpp_gui_tests
        test_gui.cpp
    )

    target_include_directories(logicpp_gui_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/gui
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/gui/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/adapter/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/verilog/include
    )

    target_link_libraries(logicpp_gui_tests PRIVATE
        logicpp_gui_lib
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test
    )

    set_target_properties(logicpp_gui_tests PROPERTIES
        AUTOMOC ON
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )

    add_test(NAME GuiUnitTests COMMAND logicpp_gui_tests)
    set_tests_properties(GuiUnitTests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=generic"
    )
endif()

if(TARGET logicpp_gui_lib AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/verifier_tests.cpp")
    add_executable(logicpp_verifier_tests
        verifier_tests.cpp
        ../../src/verifier/scenario_runner.cpp
        ../../src/verifier/synthetic_input.cpp
        ../../src/verifier/screenshot.cpp
        ../../src/verifier/report_generator.cpp
        ../../src/verifier/verifier_repl.cpp
    )

    target_include_directories(logicpp_verifier_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/verifier
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/gui
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/gui/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/core/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/adapter/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src/verilog/include
    )

    target_link_libraries(logicpp_verifier_tests PRIVATE
        logicpp_gui_lib
        logicpp_adapter
        logicpp_core
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Test
    )

    if(TARGET logicpp_verilog)
        target_link_libraries(logicpp_verifier_tests PRIVATE logicpp_verilog)
    endif()

    set_target_properties(logicpp_verifier_tests PROPERTIES
        AUTOMOC ON
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )

    add_test(NAME VerifierUnitTests COMMAND logicpp_verifier_tests)
    set_tests_properties(VerifierUnitTests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=generic"
    )
endif()

