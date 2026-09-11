#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cassert>
#include <filesystem>
#include <cstdlib>

#include <logicpp/core/types.hpp>
#include <logicpp/core/engine.hpp>
#include <logicpp/core/netlist.hpp>
#include <logicpp/core/components/memory.hpp>

using namespace logicpp;
using namespace logicpp::core;

static int g_pass_count = 0;
static int g_fail_count = 0;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (cond) { \
            g_pass_count++; \
        } else { \
            g_fail_count++; \
            std::cerr << "[-] RETEST ASSERTION FAILED [" << __FILE__ << ":" << __LINE__ << "]: " << (msg) << std::endl; \
        } \
    } while(0)

static void settle(SimulationEngine& engine) {
    uint32_t limit = 1000;
    while (engine.step_delta() && limit-- > 0) {}
}

// Helper to write a temporary test file
static void write_file(const std::string& path, const std::string& content) {
    std::ofstream ofs(path, std::ios::binary);
    ofs << content;
    ofs.close();
}

void test_nonexistent_and_empty_files() {
    std::cout << "[+] [SECTION 1] Testing Non-existent and Empty Files..." << std::endl;
    SimulationEngine engine;

    // 1. Non-existent file
    {
        ROM rom(0, engine.netlist(), 8, 32);
        bool res = false;
        bool caught = false;
        try {
            res = rom.load_hex_file("build/non_existent_random_file_12345.hex");
        } catch (...) {
            caught = true;
        }
        TEST_ASSERT(!caught, "Non-existent file must not throw");
        TEST_ASSERT(!res, "Non-existent file must return false");
    }

    // 2. Empty file (0 bytes)
    {
        std::string empty_path = "build/empty_rom_test.hex";
        write_file(empty_path, "");
        ROM rom(0, engine.netlist(), 8, 32);
        bool res = false;
        bool caught = false;
        try {
            res = rom.load_hex_file(empty_path);
        } catch (...) {
            caught = true;
        }
        TEST_ASSERT(!caught, "Empty file must not throw");
        TEST_ASSERT(res, "Empty file defaults to valid empty hex, returning true");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0ULL, "Uninitialized ROM cell at 0 is 0");
    }

    // 3. Comments and whitespace only
    {
        std::string comments_path = "build/comments_only.hex";
        write_file(comments_path, "   \n# comment line 1\n   // comment line 2\n\n\t  \r\n");
        ROM rom(0, engine.netlist(), 8, 32);
        bool res = false;
        bool caught = false;
        try {
            res = rom.load_hex_file(comments_path);
        } catch (...) {
            caught = true;
        }
        TEST_ASSERT(!caught, "Comments-only file must not throw");
        TEST_ASSERT(res, "Comments-only file returns true");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0ULL, "ROM remains zero-initialized");
    }
}

void test_malformed_intel_hex_records() {
    std::cout << "[+] [SECTION 2] Stress-Testing Malformed and Corrupted Intel HEX Records..." << std::endl;
    SimulationEngine engine;

    struct TestCase {
        std::string name;
        std::string content;
        bool expected_return;
    };

    std::vector<TestCase> cases = {
        // Line length < 9
        {"Single colon", ":\n", false},
        {"Colon with 1 digit", ":0\n", false},
        {"Colon with 2 digits", ":00\n", false},
        {"Colon with 4 digits", ":0000\n", false},
        {"Colon with 7 digits", ":0400000\n", false},
        {"Colon with 8 digits", ":04000000\n", false},

        // Invalid hex characters in header fields
        {"Non-hex in byte count", ":ZZ00000000\n", false},
        {"Non-hex in address start", ":00ZZ000000\n", false},
        {"Non-hex in address full", ":00ZZZZ0000\n", false},
        {"Non-hex in record type", ":000000ZZ00\n", false},
        {"Invalid hex character 'G'", ":02000000GG00\n", false},
        {"Punctuation in record type", ":000000??00\n", false},

        // Unknown / unsupported record types
        {"Record type 0x06", ":00000006FA\n", false},
        {"Record type 0x09", ":00000009F7\n", false},
        {"Record type 0xFF", ":000000FF01\n", false},

        // Truncated extended address records (0x02 and 0x04 require size >= 13)
        {"Record 0x02 truncated (size 9)", ":02000002\n", false},
        {"Record 0x02 truncated (size 11)", ":0200000212\n", false},
        {"Record 0x02 truncated (size 12)", ":02000002123\n", false},
        {"Record 0x04 truncated (size 9)", ":02000004\n", false},
        {"Record 0x04 truncated (size 11)", ":0200000412\n", false},
        {"Record 0x04 truncated (size 12)", ":02000004123\n", false},

        // Invalid hex in extended address payload
        {"Record 0x02 invalid hex in payload", ":02000002ZZZZ00\n", false},
        {"Record 0x04 invalid hex in payload", ":02000004YYYY00\n", false},

        // Data record (0x00) payload size violations
        {"Record 0x00 says 4 bytes, gives 0 bytes", ":0400000000\n", false},
        {"Record 0x00 says 4 bytes, gives 1 byte", ":04000000AA00\n", false},
        {"Record 0x00 says 4 bytes, gives 2 bytes", ":04000000AABB00\n", false},
        {"Record 0x00 says 4 bytes, gives 3 bytes", ":04000000AABBCC\n", false},
        {"Record 0x00 non-hex in data payload byte 0", ":01000000ZZ00\n", false},
        {"Record 0x00 non-hex in data payload byte 1", ":02000000AAZZ00\n", false},

        // Non-colon line in Intel HEX stream
        {"Intel hex interrupted by uncoloned text", ":01000000AA55\nNOT_A_RECORD\n:00000001FF\n", false},
        {"Intel hex with leading whitespace before uncoloned text", ":01000000AA55\n   MALFORMED_LINE\n:00000001FF\n", false},
        {"Multiple consecutive colons", ":::040000001122334468\n", false},

        // Extreme stress / boundary strings
        {"Huge garbage line starting with colon", ":" + std::string(2048, 'X') + "\n", false},
        {"Binary null character in header", std::string(":\x00\x00\x00\x00\x00\x00\x00\x00\n", 10), false}
    };

    for (size_t i = 0; i < cases.size(); ++i) {
        const auto& tc = cases[i];
        std::string filepath = "build/malformed_test_" + std::to_string(i) + ".hex";
        write_file(filepath, tc.content);

        ROM rom(0, engine.netlist(), 8, 32);
        bool ret = true;
        bool caught_exc = false;
        try {
            ret = rom.load_hex_file(filepath);
        } catch (const std::exception& e) {
            caught_exc = true;
            std::cerr << "[-] EXCEPTION THROWN for case '" << tc.name << "': " << e.what() << std::endl;
        } catch (...) {
            caught_exc = true;
            std::cerr << "[-] UNKNOWN EXCEPTION THROWN for case '" << tc.name << "'" << std::endl;
        }

        TEST_ASSERT(!caught_exc, ("Case '" + tc.name + "' threw exception").c_str());
        TEST_ASSERT(ret == tc.expected_return, ("Case '" + tc.name + "' return value mismatch (expected " + std::to_string(tc.expected_return) + ", got " + std::to_string(ret) + ")").c_str());
    }
}

void test_valid_intel_hex_and_addressing() {
    std::cout << "[+] [SECTION 3] Testing Valid Intel HEX Files & Addressing Models..." << std::endl;
    SimulationEngine engine;

    // 1. Standard 8-bit ROM, 1-byte data per record
    {
        std::string hex_path = "build/valid_8bit_rom.hex";
        std::string content =
            "# Standard 8-bit ROM Intel Hex\n"
            ":0100000010EF\n"
            ":0100010020DE\n"
            ":0100020030CD\n"
            ":0100030040BC\n"
            ":00000001FF\n";
        write_file(hex_path, content);

        ROM rom(0, engine.netlist(), 4, 8);
        bool ok = rom.load_hex_file(hex_path);
        TEST_ASSERT(ok, "Valid 8-bit Intel HEX loads successfully");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0x10ULL, "Addr 0 == 0x10");
        TEST_ASSERT(rom.get_data(1).to_uint64().value() == 0x20ULL, "Addr 1 == 0x20");
        TEST_ASSERT(rom.get_data(2).to_uint64().value() == 0x30ULL, "Addr 2 == 0x30");
        TEST_ASSERT(rom.get_data(3).to_uint64().value() == 0x40ULL, "Addr 3 == 0x40");
    }

    // 2. 16-bit ROM with 2-byte words (little-endian byte packing)
    {
        std::string hex_path = "build/valid_16bit_rom.hex";
        std::string content =
            ":0400000034127856E8\n" // 0x1234, 0x5678
            ":02000400DEFAB7\n"     // 0xFADE
            ":00000001FF\n";
        write_file(hex_path, content);

        ROM rom(0, engine.netlist(), 4, 16);
        bool ok = rom.load_hex_file(hex_path);
        TEST_ASSERT(ok, "Valid 16-bit Intel HEX loads successfully");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0x1234ULL, "Word 0 == 0x1234");
        TEST_ASSERT(rom.get_data(1).to_uint64().value() == 0x5678ULL, "Word 1 == 0x5678");
        TEST_ASSERT(rom.get_data(2).to_uint64().value() == 0xFADEULL, "Word 2 == 0xFADE");
    }

    // 3. 32-bit ROM with Record 04 (Extended Linear Address)
    {
        std::string hex_path = "build/valid_32bit_rec04.hex";
        std::string content =
            ":020000040000FA\n"     // Base address = 0x0000 << 16 = 0
            ":04000000112233444E\n" // Word at 0x0: 0x44332211
            ":020000040000FA\n"     // Base address = 0x0000 << 16 = 0
            ":04000400556677883E\n" // Word at 0x4 (word index 1): 0x88776655
            ":00000001FF\n";
        write_file(hex_path, content);

        ROM rom(0, engine.netlist(), 8, 32);
        bool ok = rom.load_hex_file(hex_path);
        TEST_ASSERT(ok, "Record 04 32-bit Intel HEX loads successfully");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0x44332211ULL, "Word 0 == 0x44332211");
        TEST_ASSERT(rom.get_data(1).to_uint64().value() == 0x88776655ULL, "Word 1 == 0x88776655");
    }

    // 4. 64-bit ROM with Record 02 (Extended Segment Address)
    {
        std::string hex_path = "build/valid_64bit_rec02.hex";
        std::string content =
            ":020000020000FC\n"             // Base address = 0x0000 << 4 = 0
            ":080000000102030405060708D5\n" // 8 bytes: 0x0807060504030201
            ":00000001FF\n";
        write_file(hex_path, content);

        ROM rom(0, engine.netlist(), 4, 64);
        bool ok = rom.load_hex_file(hex_path);
        TEST_ASSERT(ok, "Record 02 64-bit Intel HEX loads successfully");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0x0807060504030201ULL, "Word 0 matches 64-bit unpack");
    }

    // 5. Raw Hex Whitespace parsing
    {
        std::string raw_path = "build/raw_whitespace.hex";
        std::string content =
            "// Raw hex whitespace test\n"
            "DEADBEEF CAFE0001\n"
            "# Another comment\n"
            "12345678 9ABCDEF0\n";
        write_file(raw_path, content);

        ROM rom(0, engine.netlist(), 4, 32);
        bool ok = rom.load_hex_file(raw_path);
        TEST_ASSERT(ok, "Raw hex whitespace loads successfully");
        TEST_ASSERT(rom.get_data(0).to_uint64().value() == 0xDEADBEEFULL, "Word 0 == 0xDEADBEEF");
        TEST_ASSERT(rom.get_data(1).to_uint64().value() == 0xCAFE0001ULL, "Word 1 == 0xCAFE0001");
        TEST_ASSERT(rom.get_data(2).to_uint64().value() == 0x12345678ULL, "Word 2 == 0x12345678");
        TEST_ASSERT(rom.get_data(3).to_uint64().value() == 0x9ABCDEF0ULL, "Word 3 == 0x9ABCDEF0");
    }
}

void test_rom_discrete_event_simulation_evaluation() {
    std::cout << "[+] [SECTION 4] Testing ROM Component in Full Discrete-Event Simulation..." << std::endl;
    SimulationEngine engine;

    NetId addr_net = engine.create_net("net_addr", 8);
    NetId cs_net   = engine.create_net("net_cs", 1);
    NetId data_net = engine.create_net("net_data", 16);

    auto rom = std::make_unique<ROM>(0, engine.netlist(), 8, 16);

    // Load data via load_inline_hex
    rom->load_inline_hex({"1111", "2222", "3333", "4444"});

    PinId addr_pin = rom->pin_id(0);
    PinId dout_pin = rom->pin_id(1);
    PinId cs_pin   = rom->pin_id(2);

    engine.add_component(std::move(rom));
    engine.connect_pin_to_net(addr_pin, addr_net);
    engine.connect_pin_to_net(dout_pin, data_net);
    engine.connect_pin_to_net(cs_pin, cs_net);

    TEST_ASSERT(engine.elaborate().success, "ROM netlist elaboration succeeded");
    engine.reset();

    // 1. Initial state: CS=0 -> Data should resolve to High-Z (all Z)
    engine.poke_net(cs_net, LogicVector(1, Logic4::Zero));
    engine.poke_net(addr_net, LogicVector::from_uint64(8, 0));
    settle(engine);

    LogicVector data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val == LogicVector::all_z(16), "Data output is High-Z when CS=0");

    // 2. Enable CS=1 -> Data should output word 0 (0x1111)
    engine.poke_net(cs_net, LogicVector(1, Logic4::One));
    engine.poke_net(addr_net, LogicVector::from_uint64(8, 0));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().has_value() && data_val.to_uint64().value() == 0x1111ULL,
                "Data output matches Word 0 (0x1111) when CS=1, Addr=0");

    // 3. Step through Addr = 1, 2, 3
    engine.poke_net(addr_net, LogicVector::from_uint64(8, 1));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().has_value() && data_val.to_uint64().value() == 0x2222ULL, "Addr=1 -> 0x2222");

    engine.poke_net(addr_net, LogicVector::from_uint64(8, 2));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().has_value() && data_val.to_uint64().value() == 0x3333ULL, "Addr=2 -> 0x3333");

    engine.poke_net(addr_net, LogicVector::from_uint64(8, 3));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().has_value() && data_val.to_uint64().value() == 0x4444ULL, "Addr=3 -> 0x4444");

    // 4. Unknown address containing X or Z -> Output should be all X
    engine.poke_net(addr_net, LogicVector(8, Logic4::X));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val == LogicVector::all_x(16), "Addr=XX -> Data resolves to all X");

    // 5. Disable CS -> Output immediately returns to High-Z
    engine.poke_net(cs_net, LogicVector(1, Logic4::Zero));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val == LogicVector::all_z(16), "CS=0 -> Output immediately High-Z");
}

void test_rom_property_hex_loading() {
    std::cout << "[+] [SECTION 5] Testing ROM Dynamic Property Hex Loading..." << std::endl;
    SimulationEngine engine;

    NetId addr_net = engine.create_net("net_addr", 4);
    NetId cs_net   = engine.create_net("net_cs", 1);
    NetId data_net = engine.create_net("net_data", 8);

    auto rom = std::make_unique<ROM>(0, engine.netlist(), 4, 8);
    // Set valid hex property
    rom->set_property("init_data_hex", std::string("build/valid_8bit_rom.hex"));

    PinId addr_pin = rom->pin_id(0);
    PinId dout_pin = rom->pin_id(1);
    PinId cs_pin   = rom->pin_id(2);

    Component* rom_ptr = rom.get();
    engine.add_component(std::move(rom));
    engine.connect_pin_to_net(addr_pin, addr_net);
    engine.connect_pin_to_net(dout_pin, data_net);
    engine.connect_pin_to_net(cs_pin, cs_net);

    TEST_ASSERT(engine.elaborate().success, "ROM property elaboration succeeded");
    engine.reset();

    // Enable CS=1, Addr=0
    engine.poke_net(cs_net, LogicVector(1, Logic4::One));
    engine.poke_net(addr_net, LogicVector::from_uint64(4, 0));
    settle(engine);
    LogicVector data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().value() == 0x10ULL, "Property loaded valid hex word 0 == 0x10");

    engine.poke_net(addr_net, LogicVector::from_uint64(4, 1));
    settle(engine);
    data_val = engine.get_net_value(data_net);
    TEST_ASSERT(data_val.to_uint64().value() == 0x20ULL, "Property loaded valid hex word 1 == 0x20");

    // Now change property to a malformed hex file
    rom_ptr->set_property("init_data_hex", std::string("build/malformed_test_0.hex"));
    bool exc_thrown = false;
    try {
        engine.reset();
        settle(engine);
    } catch (...) {
        exc_thrown = true;
    }
    TEST_ASSERT(!exc_thrown, "Malformed hex property does not throw during simulation reset/evaluate");

    // Change property to non-existent file
    rom_ptr->set_property("init_data_hex", std::string("build/does_not_exist_xyz.hex"));
    try {
        engine.reset();
        settle(engine);
    } catch (...) {
        exc_thrown = true;
    }
    TEST_ASSERT(!exc_thrown, "Non-existent hex property does not throw during simulation reset/evaluate");
}

int main() {
    std::cout << "================================================================" << std::endl;
    std::cout << "  LOGICPP M2 GATE 2 RETEST CHALLENGER: ROM HEX & EVAL HARNESS   " << std::endl;
    std::cout << "================================================================" << std::endl;

    test_nonexistent_and_empty_files();
    test_malformed_intel_hex_records();
    test_valid_intel_hex_and_addressing();
    test_rom_discrete_event_simulation_evaluation();
    test_rom_property_hex_loading();

    std::cout << "================================================================" << std::endl;
    std::cout << "  RETEST SUMMARY: " << (g_pass_count + g_fail_count) << " assertions checked" << std::endl;
    std::cout << "  PASSED: " << g_pass_count << std::endl;
    std::cout << "  FAILED: " << g_fail_count << std::endl;
    std::cout << "================================================================" << std::endl;

    return (g_fail_count == 0) ? 0 : 1;
}
