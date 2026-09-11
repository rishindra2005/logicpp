#include "logicpp/core/components/register_components.hpp"
#include "logicpp/core/components/property_utils.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/plexers.hpp"
#include "logicpp/core/components/arithmetic.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/core/components/microarch.hpp"
#include <sstream>

namespace logicpp::core {

void register_wiring_components(ComponentRegistry& reg) {
    reg.register_configured_factory("InputPin", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint64_t def_u = get_prop_uint64(props, "default_value", 0);
        LogicVector def_val = LogicVector::from_uint64(w, def_u);
        return std::make_unique<InputPin>(id, netlist, w, def_val);
    });

    reg.register_configured_factory("OutputPin", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<OutputPin>(id, netlist, w);
    });

    reg.register_configured_factory("TriStatePin", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        bool ctrl = get_prop_bool(props, "has_control_pins", false);
        return std::make_unique<TriStatePin>(id, netlist, w, ctrl);
    });

    reg.register_configured_factory("BusSplitter", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t in_w = static_cast<uint8_t>(get_prop_uint64(props, "input_width", 2));
        uint8_t fo = static_cast<uint8_t>(get_prop_uint64(props, "fanout", 2));
        return std::make_unique<BusSplitter>(id, netlist, in_w, fo);
    });

    reg.register_configured_factory("BusMerger", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t in_c = static_cast<uint8_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t in_w = static_cast<uint8_t>(get_prop_uint64(props, "input_width", 1));
        uint8_t out_w = static_cast<uint8_t>(get_prop_uint64(props, "output_width", static_cast<uint64_t>(in_c * in_w)));
        return std::make_unique<BusMerger>(id, netlist, in_c, in_w, out_w);
    });

    reg.register_configured_factory("Tunnel", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string label = get_prop_string(props, "label", "TUNNEL");
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<Tunnel>(id, netlist, std::move(label), w);
    });

    reg.register_configured_factory("Probe", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        std::string rad = get_prop_string(props, "radix", "bin");
        return std::make_unique<Probe>(id, netlist, w, std::move(rad));
    });

    auto clock_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint32_t ht = static_cast<uint32_t>(get_prop_uint64(props, "high_ticks", 1));
        uint32_t lt = static_cast<uint32_t>(get_prop_uint64(props, "low_ticks", 1));
        double freq = get_prop_double(props, "frequency_hz", 1000.0);
        uint8_t start = static_cast<uint8_t>(get_prop_uint64(props, "start_state", 0));
        return std::make_unique<ClockGenerator>(id, netlist, ht, lt, freq, start);
    };
    reg.register_configured_factory("ClockGenerator", clock_factory);
    reg.register_configured_factory("Clock", clock_factory);

    reg.register_configured_factory("Constant", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint64_t val = get_prop_uint64(props, "value", 1);
        return std::make_unique<Constant>(id, netlist, w, val);
    });

    reg.register_configured_factory("PullResistor", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string dir = get_prop_string(props, "pull_direction", "up");
        PullMode mode = (dir == "down" || dir == "DOWN") ? PullMode::PullDown : PullMode::PullUp;
        if (dir == "none" || dir == "NONE") mode = PullMode::None;
        return std::make_unique<PullResistor>(id, netlist, mode);
    });

    reg.register_configured_factory("VCC", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<VCC>(id, netlist, w);
    });

    reg.register_configured_factory("GND", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<GND>(id, netlist, w);
    });

    reg.register_configured_factory("BitExtender", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t in_w = static_cast<uint8_t>(get_prop_uint64(props, "input_width", 1));
        uint8_t out_w = static_cast<uint8_t>(get_prop_uint64(props, "output_width", 8));
        std::string ext = get_prop_string(props, "extension_type", "zero");
        return std::make_unique<BitExtender>(id, netlist, in_w, out_w, std::move(ext));
    });
}

void register_gate_components(ComponentRegistry& reg) {
    auto and_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<AndGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("AndGate", and_factory);
    reg.register_configured_factory("AND", and_factory);

    auto or_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<OrGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("OrGate", or_factory);
    reg.register_configured_factory("OR", or_factory);

    auto xor_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<XorGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("XorGate", xor_factory);
    reg.register_configured_factory("XOR", xor_factory);

    auto nand_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<NandGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("NandGate", nand_factory);
    reg.register_configured_factory("NAND", nand_factory);

    auto nor_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<NorGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("NorGate", nor_factory);
    reg.register_configured_factory("NOR", nor_factory);

    auto xnor_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        uint32_t inv = static_cast<uint32_t>(get_prop_uint64(props, "inverted_inputs_mask", 0));
        return std::make_unique<XnorGate>(id, netlist, in_c, w, inv);
    };
    reg.register_configured_factory("XnorGate", xnor_factory);
    reg.register_configured_factory("XNOR", xnor_factory);

    auto not_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<NotGate>(id, netlist, w);
    };
    reg.register_configured_factory("NotGate", not_factory);
    reg.register_configured_factory("NOT", not_factory);
    reg.register_configured_factory("Inverter", not_factory);

    auto buf_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        return std::make_unique<BufferGate>(id, netlist, w);
    };
    reg.register_configured_factory("BufferGate", buf_factory);
    reg.register_configured_factory("Buffer", buf_factory);

    reg.register_configured_factory("TriStateBuffer", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 1));
        bool al = get_prop_bool(props, "active_low_enable", false);
        return std::make_unique<TriStateBuffer>(id, netlist, w, al);
    });
}

void register_plexer_components(ComponentRegistry& reg) {
    auto mux_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 2));
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", get_prop_uint64(props, "width", 1)));
        bool en = get_prop_bool(props, "has_enable", false);
        return std::make_unique<Multiplexer>(id, netlist, in_c, dw, en);
    };
    reg.register_configured_factory("Multiplexer", mux_factory);
    reg.register_configured_factory("MUX", mux_factory);

    auto demux_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t out_c = static_cast<size_t>(get_prop_uint64(props, "outputs", 2));
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", get_prop_uint64(props, "width", 1)));
        bool en = get_prop_bool(props, "has_enable", false);
        return std::make_unique<Demultiplexer>(id, netlist, out_c, dw, en);
    };
    reg.register_configured_factory("Demultiplexer", demux_factory);
    reg.register_configured_factory("DEMUX", demux_factory);

    auto dec_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t sw = static_cast<uint8_t>(get_prop_uint64(props, "select_width", 2));
        bool en = get_prop_bool(props, "has_enable", false);
        return std::make_unique<BinaryDecoder>(id, netlist, sw, en);
    };
    reg.register_configured_factory("BinaryDecoder", dec_factory);
    reg.register_configured_factory("Decoder", dec_factory);

    reg.register_configured_factory("PriorityEncoder", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        size_t in_c = static_cast<size_t>(get_prop_uint64(props, "inputs", 4));
        bool pr = (get_prop_string(props, "priority", "high") == "high");
        return std::make_unique<PriorityEncoder>(id, netlist, in_c, pr);
    });

    reg.register_configured_factory("BitSelector", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t in_w = static_cast<uint8_t>(get_prop_uint64(props, "input_width", get_prop_uint64(props, "width", 8)));
        uint8_t out_w = static_cast<uint8_t>(get_prop_uint64(props, "output_width", 1));
        return std::make_unique<BitSelector>(id, netlist, in_w, out_w);
    });
}

void register_arithmetic_components(ComponentRegistry& reg) {
    auto adder_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        return std::make_unique<Adder>(id, netlist, w);
    };
    reg.register_configured_factory("Adder", adder_factory);
    reg.register_configured_factory("FullAdder", adder_factory);

    reg.register_configured_factory("Subtractor", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        return std::make_unique<Subtractor>(id, netlist, w);
    });

    reg.register_configured_factory("Multiplier", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        uint8_t ow = static_cast<uint8_t>(get_prop_uint64(props, "output_width", 0));
        return std::make_unique<Multiplier>(id, netlist, w, ow);
    });

    reg.register_configured_factory("Divider", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        bool is_s = (get_prop_string(props, "mode", "unsigned") == "signed");
        return std::make_unique<Divider>(id, netlist, w, is_s);
    });

    reg.register_configured_factory("Negator", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        return std::make_unique<Negator>(id, netlist, w);
    });

    reg.register_configured_factory("Comparator", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        bool is_s = (get_prop_string(props, "mode", "unsigned") == "signed");
        return std::make_unique<Comparator>(id, netlist, w, is_s);
    });

    auto shifter_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        std::string m = get_prop_string(props, "mode", "sll");
        auto mode = Shifter::Mode::SLL;
        if (m == "srl") mode = Shifter::Mode::SRL;
        else if (m == "sra") mode = Shifter::Mode::SRA;
        else if (m == "rol") mode = Shifter::Mode::ROL;
        else if (m == "ror") mode = Shifter::Mode::ROR;
        return std::make_unique<Shifter>(id, netlist, w, mode);
    };
    reg.register_configured_factory("Shifter", shifter_factory);
    reg.register_configured_factory("BarrelShifter", shifter_factory);
}

void register_sequential_components(ComponentRegistry& reg) {
    reg.register_configured_factory("DFlipFlop", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string trig = get_prop_string(props, "trigger", "rising_edge");
        bool rising = (trig != "falling_edge");
        return std::make_unique<DFlipFlop>(id, netlist, rising);
    });

    reg.register_configured_factory("TFlipFlop", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string trig = get_prop_string(props, "trigger", "rising_edge");
        bool rising = (trig != "falling_edge");
        return std::make_unique<TFlipFlop>(id, netlist, rising);
    });

    reg.register_configured_factory("JKFlipFlop", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string trig = get_prop_string(props, "trigger", "rising_edge");
        bool rising = (trig != "falling_edge");
        return std::make_unique<JKFlipFlop>(id, netlist, rising);
    });

    reg.register_configured_factory("SRFlipFlop", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        std::string trig = get_prop_string(props, "trigger", "rising_edge");
        bool rising = (trig != "falling_edge");
        return std::make_unique<SRFlipFlop>(id, netlist, rising);
    });

    auto reg_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        bool ac = get_prop_bool(props, "async_clear", true);
        return std::make_unique<Register>(id, netlist, w, ac);
    };
    reg.register_configured_factory("Register", reg_factory);
    reg.register_configured_factory("MultiBitRegister", reg_factory);

    reg.register_configured_factory("ShiftRegister", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        std::string dir_s = get_prop_string(props, "direction", "left");
        auto dir = (dir_s == "right") ? ShiftRegister::Direction::Right : ShiftRegister::Direction::Left;
        return std::make_unique<ShiftRegister>(id, netlist, w, dir);
    });

    reg.register_configured_factory("BinaryCounter", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        std::string dir_s = get_prop_string(props, "direction", "up");
        auto dir = (dir_s == "down") ? BinaryCounter::Direction::Down : BinaryCounter::Direction::Up;
        return std::make_unique<BinaryCounter>(id, netlist, w, dir);
    });
}

void register_memory_components(ComponentRegistry& reg) {
    reg.register_configured_factory("RAM", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t aw = static_cast<uint8_t>(get_prop_uint64(props, "address_width", 8));
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", 8));
        std::string m = get_prop_string(props, "mode", "asynchronous");
        auto mode = (m == "synchronous") ? RAM::Mode::Synchronous : RAM::Mode::Asynchronous;
        return std::make_unique<RAM>(id, netlist, aw, dw, mode);
    });

    reg.register_configured_factory("ROM", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t aw = static_cast<uint8_t>(get_prop_uint64(props, "address_width", 8));
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", 8));
        auto rom = std::make_unique<ROM>(id, netlist, aw, dw);
        auto it = props.find("data");
        if (it != props.end() && std::holds_alternative<std::string>(it->second)) {
            std::istringstream iss(std::get<std::string>(it->second));
            std::vector<std::string> tokens;
            std::string t;
            while (iss >> t) tokens.push_back(t);
            rom->load_inline_hex(tokens);
        }
        auto it_f = props.find("init_data_hex");
        if (it_f != props.end() && std::holds_alternative<std::string>(it_f->second)) {
            rom->load_hex_file(std::get<std::string>(it_f->second));
        }
        return rom;
    });
}

void register_io_display_components(ComponentRegistry& reg) {
    reg.register_configured_factory("PushButton", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<PushButton>(id, netlist);
    });

    reg.register_configured_factory("ToggleSwitch", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<ToggleSwitch>(id, netlist);
    });

    reg.register_configured_factory("DipSwitch", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 8));
        return std::make_unique<DipSwitch>(id, netlist, w);
    });

    reg.register_configured_factory("Led", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<Led>(id, netlist);
    });

    reg.register_configured_factory("SevenSegmentDisplay", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<SevenSegmentDisplay>(id, netlist);
    });

    reg.register_configured_factory("HexDigitDisplay", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<HexDigitDisplay>(id, netlist);
    });

    reg.register_configured_factory("DotMatrixDisplay", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t r = static_cast<uint8_t>(get_prop_uint64(props, "rows", 8));
        uint8_t c = static_cast<uint8_t>(get_prop_uint64(props, "cols", 8));
        return std::make_unique<DotMatrixDisplay>(id, netlist, r, c);
    });

    reg.register_configured_factory("TtyTerminal", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<TtyTerminal>(id, netlist);
    });
}

void register_microarch_components(ComponentRegistry& reg) {
    reg.register_configured_factory("RegisterFile", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint32_t rc = static_cast<uint32_t>(get_prop_uint64(props, "register_count", 32));
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", 32));
        return std::make_unique<RegisterFile>(id, netlist, rc, dw);
    });

    auto alu_factory = [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t dw = static_cast<uint8_t>(get_prop_uint64(props, "data_width", 32));
        return std::make_unique<Alu>(id, netlist, dw);
    };
    reg.register_configured_factory("ALU", alu_factory);
    reg.register_configured_factory("Alu", alu_factory);

    reg.register_configured_factory("MemoryBusController", [](ComponentId id, Netlist& netlist, const PropertyMap&) {
        return std::make_unique<MemoryBusController>(id, netlist);
    });

    reg.register_configured_factory("ProgramCounterSequencer", [](ComponentId id, Netlist& netlist, const PropertyMap& props) {
        uint8_t w = static_cast<uint8_t>(get_prop_uint64(props, "width", 32));
        return std::make_unique<ProgramCounterSequencer>(id, netlist, w);
    });
}

void register_all_components(ComponentRegistry& reg) {
    register_wiring_components(reg);
    register_gate_components(reg);
    register_plexer_components(reg);
    register_arithmetic_components(reg);
    register_sequential_components(reg);
    register_memory_components(reg);
    register_io_display_components(reg);
    register_microarch_components(reg);
}

} // namespace logicpp::core
