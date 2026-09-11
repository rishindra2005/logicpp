#include "logicpp/verilog/verilog_component.hpp"
#include "logicpp/verilog/lexer.hpp"
#include "logicpp/verilog/parser.hpp"
#include <unordered_set>
#include <algorithm>

namespace logicpp::verilog {

VerilogComponent::VerilogComponent(core::ComponentId id, core::Netlist& netlist, std::string_view source_code)
    : core::Component(id, "VerilogComponent") {
    if (!source_code.empty()) {
        auto res = compile_and_reconcile(netlist, source_code);
        if (!res) {
            has_compile_error_ = true;
            compile_error_ = res.error();
        }
    }
}

expected<void, std::string> VerilogComponent::compile_and_reconcile(core::Netlist& netlist, std::string_view source_code) {
    Lexer lexer(source_code);
    auto tokens_res = lexer.tokenize();
    if (!tokens_res) {
        return unexpected("Lexer error: " + tokens_res.error().message);
    }

    Parser parser(std::move(*tokens_res));
    auto file_res = parser.parse_source_file();
    if (!file_res) {
        return unexpected("Parser error: " + file_res.error().message);
    }

    if (file_res->modules.empty()) {
        return unexpected("No modules found in Verilog source");
    }

    auto new_ast = std::make_unique<ast::ModuleNode>(std::move(file_res->modules.front()));

    // Reconcile ports
    std::vector<core::Port> old_ports = ports_;
    std::vector<core::Port> new_ports;
    std::vector<core::PinId> new_pin_ids;
    std::unordered_set<core::PinId> preserved_pins;

    for (size_t i = 0; i < new_ast->ports.size(); ++i) {
        const auto& pdecl = new_ast->ports[i];
        core::PinDirection dir = (pdecl.direction == ast::PortDirection::Output) ? core::PinDirection::Output :
                                 (pdecl.direction == ast::PortDirection::InOut)  ? core::PinDirection::InOut :
                                                                                  core::PinDirection::Input;
        uint8_t bw = pdecl.range.has_value() ? pdecl.range->resolved_width : 1;

        auto old_it = std::find_if(old_ports.begin(), old_ports.end(), [&](const core::Port& p) {
            return p.name == pdecl.name;
        });

        if (old_it != old_ports.end()) {
            core::PinId pid = old_it->pin_id;
            preserved_pins.insert(pid);
            core::Pin* pin = netlist.get_pin(pid);
            if (pin) {
                pin->direction = dir;
                pin->bit_width = bw;
                pin->index_in_component = static_cast<uint16_t>(i);
            }
            new_pin_ids.push_back(pid);
            new_ports.push_back(core::Port{
                .name = pdecl.name,
                .direction = dir,
                .bit_width = bw,
                .pin_id = pid,
                .is_inverted = false
            });
        } else {
            core::PinId pid = netlist.allocate_pin(id_, static_cast<uint16_t>(i), dir, bw, pdecl.name, false);
            preserved_pins.insert(pid);
            new_pin_ids.push_back(pid);
            new_ports.push_back(core::Port{
                .name = pdecl.name,
                .direction = dir,
                .bit_width = bw,
                .pin_id = pid,
                .is_inverted = false
            });
        }
    }

    // Detach unpreserved old pins
    for (const auto& old_p : old_ports) {
        if (!preserved_pins.contains(old_p.pin_id)) {
            core::Pin* pin = netlist.get_pin(old_p.pin_id);
            if (pin) {
                if (pin->connected_net != core::InvalidNetId) {
                    core::Net* net = netlist.get_net(pin->connected_net);
                    if (net) {
                        std::erase(net->driver_pins, old_p.pin_id);
                        std::erase(net->reader_pins, old_p.pin_id);
                        bool has_other_reader = false;
                        for (core::PinId rpid : net->reader_pins) {
                            const auto* rpin = netlist.get_pin(rpid);
                            if (rpin && rpin->component_id == id_) {
                                has_other_reader = true;
                                break;
                            }
                        }
                        if (!has_other_reader) {
                            std::erase(net->reader_components, id_);
                        }
                    }
                }
                pin->connected_net = core::InvalidNetId;
            }
        }
    }

    ports_ = std::move(new_ports);
    pin_ids_ = std::move(new_pin_ids);
    module_name_ = new_ast->name;
    source_code_ = std::string(source_code);
    ast_module_ = std::move(new_ast);
    evaluator_ = std::make_unique<VerilogEvaluator>(*ast_module_);

    has_compile_error_ = false;
    compile_error_.clear();

    sync_properties(netlist);
    return {};
}

expected<void, std::string> VerilogComponent::set_source(core::Netlist& netlist, std::string_view source_code) {
    auto res = compile_and_reconcile(netlist, source_code);
    if (!res) {
        has_compile_error_ = true;
        compile_error_ = res.error();
        return res;
    }
    return {};
}

void VerilogComponent::sync_properties(core::Netlist&) {
    set_property("module_name", module_name_);
    set_property("source_code", source_code_);
}

void VerilogComponent::reset(core::SimulationEngine& sim) {
    if (has_compile_error_ || !evaluator_) {
        for (const auto& port : ports_) {
            if (port.direction != core::PinDirection::Input) {
                sim.stage_pin_value(port.pin_id, core::LogicVector::all_x(port.bit_width));
            }
        }
        return;
    }

    evaluator_->initialize();
    for (const auto& port : ports_) {
        if (port.direction == core::PinDirection::Input || port.direction == core::PinDirection::InOut) {
            evaluator_->set_input(port.name, sim.get_pin_value(port.pin_id));
        }
    }
    evaluator_->evaluate_active();

    for (const auto& port : ports_) {
        if (port.direction != core::PinDirection::Input) {
            sim.stage_pin_value(port.pin_id, evaluator_->get_output(port.name));
        }
    }
}

void VerilogComponent::evaluate(core::SimulationEngine& sim) {
    if (has_compile_error_ || !evaluator_) {
        for (const auto& port : ports_) {
            if (port.direction != core::PinDirection::Input) {
                sim.stage_pin_value(port.pin_id, core::LogicVector::all_x(port.bit_width));
            }
        }
        return;
    }

    // 1. Ingest input pins
    for (const auto& port : ports_) {
        if (port.direction == core::PinDirection::Input || port.direction == core::PinDirection::InOut) {
            evaluator_->set_input(port.name, sim.get_pin_value(port.pin_id));
        }
    }

    // 2. Active phase evaluation
    evaluator_->evaluate_active();

    // 3. Stage combinational outputs
    for (const auto& port : ports_) {
        if (port.direction == core::PinDirection::Output || port.direction == core::PinDirection::InOut) {
            if (!evaluator_->is_registered_output(port.name)) {
                sim.stage_pin_value(port.pin_id, evaluator_->get_output(port.name));
            }
        }
    }
}

void VerilogComponent::commit(core::SimulationEngine& sim) {
    if (has_compile_error_ || !evaluator_) return;

    // 4. Commit non-blocking assignments
    evaluator_->commit_nba();

    // 5. Stage registered outputs
    for (const auto& port : ports_) {
        if (port.direction == core::PinDirection::Output || port.direction == core::PinDirection::InOut) {
            if (evaluator_->is_registered_output(port.name)) {
                sim.stage_pin_value(port.pin_id, evaluator_->get_output(port.name));
            }
        }
    }

    // 6. Latch history
    evaluator_->latch_previous_values();
}

void register_verilog_component(core::ComponentRegistry& reg) {
    reg.register_configured_factory("VerilogComponent", [](core::ComponentId id, core::Netlist& netlist, const core::PropertyMap& props) {
        std::string src;
        auto it = props.find("source_code");
        if (it != props.end() && std::holds_alternative<std::string>(it->second)) {
            src = std::get<std::string>(it->second);
        }
        return std::make_unique<VerilogComponent>(id, netlist, src);
    });
}

namespace {
struct AutoRegVerilogComponent {
    AutoRegVerilogComponent() {
        register_verilog_component(core::ComponentRegistry::instance());
    }
};
static AutoRegVerilogComponent s_auto_reg_vlog;
} // namespace

} // namespace logicpp::verilog
