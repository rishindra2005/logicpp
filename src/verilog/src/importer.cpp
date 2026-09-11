#include "logicpp/verilog/importer.hpp"
#include "logicpp/verilog/lexer.hpp"
#include "logicpp/verilog/parser.hpp"
#include "logicpp/verilog/verilog_component.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/gates.hpp"
#include <fstream>
#include <sstream>

namespace logicpp::verilog {

namespace {

std::string escape_json(std::string_view s) {
    std::ostringstream o;
    for (char c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\b': o << "\\b"; break;
            case '\f': o << "\\f"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) <= 0x1f) {
                    // Control characters
                    o << "\\u00" << std::hex << static_cast<int>(static_cast<unsigned char>(c));
                } else {
                    o << c;
                }
        }
    }
    return o.str();
}

} // namespace

expected<std::unique_ptr<core::Netlist>, ImportError> VerilogImporter::import_source(
    std::string_view source
) {
    Lexer lexer(source);
    auto tokens_res = lexer.tokenize();
    if (!tokens_res) {
        return unexpected(ImportError{.message = "Lexer error: " + tokens_res.error().message});
    }

    Parser parser(std::move(*tokens_res));
    auto file_res = parser.parse_source_file();
    if (!file_res) {
        return unexpected(ImportError{.message = "Parser error: " + file_res.error().message});
    }

    if (file_res->modules.empty()) {
        return unexpected(ImportError{.message = "No Verilog modules found in source"});
    }

    const auto& mod = file_res->modules.front();
    auto netlist = std::make_unique<core::Netlist>();

    core::ComponentId next_comp_id = 1;

    // Create EmbeddedVerilogComponent encapsulating the module
    auto vlog_comp = std::make_unique<VerilogComponent>(next_comp_id++, *netlist, source);
    auto* vlog_ptr = vlog_comp.get();
    netlist->add_component(std::move(vlog_comp));

    // For each port in the module, create top-level I/O pin components and connect them
    for (size_t i = 0; i < mod.ports.size(); ++i) {
        const auto& pdecl = mod.ports[i];
        uint8_t w = pdecl.range.has_value() ? pdecl.range->resolved_width : 1;

        core::ComponentId io_comp_id = next_comp_id++;
        std::unique_ptr<core::Component> io_comp;

        if (pdecl.direction == ast::PortDirection::Input) {
            io_comp = std::make_unique<core::InputPin>(io_comp_id, *netlist, w);
        } else if (pdecl.direction == ast::PortDirection::Output) {
            io_comp = std::make_unique<core::OutputPin>(io_comp_id, *netlist, w);
        } else {
            io_comp = std::make_unique<core::TriStatePin>(io_comp_id, *netlist, w);
        }

        io_comp->set_instance_name(pdecl.name);
        core::PinId io_pin_id = io_comp->pins().front();
        netlist->add_component(std::move(io_comp));

        // Create net connecting the I/O pin to the VerilogComponent port pin
        core::NetId nid = netlist->create_net(pdecl.name + "_net", w);
        netlist->connect_pin_to_net(io_pin_id, nid);

        if (i < vlog_ptr->pins().size()) {
            netlist->connect_pin_to_net(vlog_ptr->pins()[i], nid);
        }
    }

    netlist->elaborate();
    return netlist;
}

expected<std::unique_ptr<core::Netlist>, ImportError> VerilogImporter::import_file(
    const std::string& filepath
) {
    std::ifstream f(filepath);
    if (!f.is_open()) {
        return unexpected(ImportError{.message = "Failed to open file: " + filepath});
    }

    std::stringstream buf;
    buf << f.rdbuf();
    return import_source(buf.str());
}

expected<void, ImportError> VerilogImporter::import_to_json_file(
    std::string_view verilog_file_path,
    std::string_view output_json_path
) {
    auto netlist_res = import_file(std::string(verilog_file_path));
    if (!netlist_res) return unexpected(netlist_res.error());

    const auto& netlist = *netlist_res;

    // Read raw source for embedded verilog property
    std::ifstream src_file;
    src_file.open(std::string(verilog_file_path));
    std::stringstream src_buf;
    if (src_file.is_open()) src_buf << src_file.rdbuf();
    std::string raw_source = src_buf.str();

    std::ostringstream j;
    j << "{\n";
    j << "  \"schema_version\": \"1.0\",\n";
    j << "  \"circuit_name\": \"imported_circuit\",\n";
    j << "  \"properties\": {\n";
    j << "    \"default_bus_width\": 1\n";
    j << "  },\n";
    j << "  \"components\": [\n";

    bool first_comp = true;
    for (const auto& comp : netlist->components()) {
        if (!first_comp) j << ",\n";
        first_comp = false;

        j << "    {\n";
        j << "      \"id\": " << comp->id() << ",\n";
        j << "      \"type\": \"" << comp->type_name() << "\",\n";
        j << "      \"name\": \"" << comp->instance_name() << "\",\n";
        j << "      \"position\": { \"x\": 100, \"y\": " << (comp->id() * 50) << " },\n";
        j << "      \"properties\": {\n";

        if (comp->type_name() == "VerilogComponent") {
            auto* vlog = dynamic_cast<const VerilogComponent*>(comp.get());
            std::string src = vlog ? vlog->source_code() : raw_source;
            std::string mod_name = vlog ? vlog->module_name() : "imported";
            j << "        \"module_name\": \"" << mod_name << "\",\n";
            j << "        \"source_code\": \"" << escape_json(src) << "\"\n";
        } else if (comp->type_name() == "InputPin" || comp->type_name() == "OutputPin" || comp->type_name() == "TriStatePin") {
            uint8_t w = comp->pins().empty() ? 1 : netlist->get_pin(comp->pins().front())->bit_width;
            j << "        \"width\": " << static_cast<int>(w) << ",\n";
            j << "        \"default_value\": 0\n";
        } else {
            j << "        \"width\": 1\n";
        }

        j << "      }\n";
        j << "    }";
    }
    j << "\n  ],\n";

    j << "  \"wires\": [\n";
    bool first_wire = true;
    for (const auto& net : netlist->nets()) {
        if (!first_wire) j << ",\n";
        first_wire = false;

        j << "    {\n";
        j << "      \"net_id\": " << net.id << ",\n";
        j << "      \"net_name\": \"" << net.name << "\",\n";
        j << "      \"bit_width\": " << static_cast<int>(net.bit_width) << ",\n";
        j << "      \"segments\": [],\n";
        j << "      \"junctions\": [],\n";
        j << "      \"connected_pins\": [\n";

        bool first_pin = true;
        // Gather all pins connected to this net
        for (const auto& comp : netlist->components()) {
            for (size_t pidx = 0; pidx < comp->pins().size(); ++pidx) {
                const auto* pin = netlist->get_pin(comp->pins()[pidx]);
                if (pin && pin->connected_net == net.id) {
                    if (!first_pin) j << ",\n";
                    first_pin = false;
                    j << "        { \"component_id\": " << comp->id() << ", \"pin_index\": " << pidx << " }";
                }
            }
        }

        j << "\n      ]\n";
        j << "    }";
    }
    j << "\n  ]\n";
    j << "}\n";

    std::ofstream out;
    out.open(std::string(output_json_path));
    if (!out.is_open()) {
        return unexpected(ImportError{.message = "Failed to open output json: " + std::string(output_json_path)});
    }
    out << j.str();
    return {};
}

} // namespace logicpp::verilog
