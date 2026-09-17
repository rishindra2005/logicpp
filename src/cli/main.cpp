#include <iostream>
#include <memory>
#include "cli_parser.hpp"
#include "circuit_loader.hpp"
#include "vcd_dumper.hpp"
#include "truth_table.hpp"
#include "renderer.hpp"
#include "repl.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/io_displays.hpp"
#include "logicpp/verilog/exporter.hpp"
#include "logicpp/verilog/importer.hpp"

namespace logicpp::cli {

class OscillationListener : public core::ISimulationListener {
public:
    void on_oscillation_detected(core::NetId net_id, uint32_t toggle_count) override {
        oscillation_detected_ = true;
        std::cerr << "[WARNING] Loop oscillation detected on net " << net_id
                  << " (" << toggle_count << " toggles in tick). Oscillation breaker halted loop.\n";
    }

    void on_simulation_status_changed(core::SimStatus status) override {
        if (status == core::SimStatus::OscillationHalted) {
            oscillation_detected_ = true;
        }
    }

    [[nodiscard]] bool has_oscillation() const noexcept { return oscillation_detected_; }

private:
    bool oscillation_detected_{false};
};

int handle_run(const CliOptions& options) {
    LoadResult load_info = CircuitLoader::load_circuit(options.circuit_path);
    if (!load_info.success) {
        std::cerr << load_info.error_message << "\n";
        return 1;
    }

    auto& engine = *load_info.engine;

    // Attach oscillation detector
    OscillationListener osc_listener;
    engine.add_listener(&osc_listener);

    // Attach VCD dumper if requested
    std::unique_ptr<VcdDumper> vcd;
    if (!options.vcd_path.empty()) {
        vcd = std::make_unique<VcdDumper>();
        if (!vcd->open(options.vcd_path, engine.netlist())) {
            std::cerr << "Error: Failed to open VCD file for writing: " << options.vcd_path << "\n";
            return 1;
        }
        engine.add_listener(vcd.get());
    }

    // Apply initial pin drives (--set / --poke)
    for (const auto& kv : options.set_pins) {
        auto pin_opt = load_info.find_pin(kv.key);
        if (pin_opt) {
            const auto* pin = engine.netlist().get_pin(*pin_opt);
            uint8_t w = pin ? pin->bit_width : 1;
            auto val_opt = CliParser::parse_logic_vector(kv.value, w);
            if (!val_opt) {
                std::cerr << "Error: Invalid value for --set " << kv.key << "=" << kv.value << "\n";
                return 1;
            }
            auto comp_it = load_info.component_by_name.find(kv.key);
            if (comp_it != load_info.component_by_name.end() && comp_it->second) {
                if (auto* in_comp = dynamic_cast<core::InputPin*>(comp_it->second)) {
                    in_comp->set_value(engine, *val_opt);
                } else if (auto* btn_comp = dynamic_cast<core::PushButton*>(comp_it->second)) {
                    bool pr = (val_opt->width() > 0 && val_opt->get_bit(0) == core::Logic4::One);
                    btn_comp->set_pressed(pr, engine);
                }
            }
            engine.poke_pin(*pin_opt, *val_opt);
        } else {
            auto net_opt = load_info.find_net(kv.key);
            if (net_opt) {
                const auto* net = engine.netlist().get_net(*net_opt);
                uint8_t w = net ? net->bit_width : 1;
                auto val_opt = CliParser::parse_logic_vector(kv.value, w);
                if (!val_opt) {
                    std::cerr << "Error: Invalid value for --set " << kv.key << "=" << kv.value << "\n";
                    return 1;
                }
                engine.poke_net(*net_opt, *val_opt);
            } else {
                std::cerr << "Error: Target pin or net '" << kv.key << "' not found for --set\n";
                return 1;
            }
        }
    }

    // 1. Autonomous loop perturbation:
    // If circuit has no input pins and no user poke was provided, seed initial net state
    // to kick off autonomous oscillation loops (e.g. ring oscillators or cross-coupled latches).
    if (load_info.input_pin_names.empty() && options.set_pins.empty() && engine.netlist().net_count() > 0) {
        engine.poke_net(0, core::LogicVector(engine.netlist().get_net(0)->bit_width, core::Logic4::Zero));
    }

    // 2. Sequential shift register parallel pre-load:
    // Helper to determine if a pin is unconnected in the netlist graph
    auto is_pin_unconnected = [&](core::PinId pid) -> bool {
        const auto* pin = engine.netlist().get_pin(pid);
        if (!pin || pin->connected_net == core::InvalidNetId) return true;
        const auto* net = engine.netlist().get_net(pin->connected_net);
        if (!net) return true;
        if (pin->direction == core::PinDirection::Input) {
            return net->driver_pins.empty();
        } else {
            return net->reader_pins.empty();
        }
    };

    core::Component* tx_sr = nullptr;
    core::Component* rx_sr = nullptr;
    core::NetId baud_clk_net = core::InvalidNetId;

    for (const auto& entry : load_info.component_by_name) {
        auto* comp = entry.second;
        if (!comp || comp->type_name() != "ShiftRegister" || comp->pin_count() < 7) continue;

        // In ShiftRegister: pin 1 is sin (Input), pin 2 is pout (Output), pin 4 is din (Input)
        if (is_pin_unconnected(comp->pin_id(4)) &&
            is_pin_unconnected(comp->pin_id(1)) &&
            !is_pin_unconnected(comp->pin_id(2))) {
            tx_sr = comp;
            const auto* clk_p = engine.netlist().get_pin(comp->pin_id(0));
            if (clk_p && clk_p->connected_net != core::InvalidNetId) {
                baud_clk_net = clk_p->connected_net;
            }
            const auto* pout_p = engine.netlist().get_pin(comp->pin_id(2));
            if (pout_p && pout_p->connected_net != core::InvalidNetId) {
                const auto* out_net = engine.netlist().get_net(pout_p->connected_net);
                if (out_net) {
                    for (core::ComponentId r_cid : out_net->reader_components) {
                        auto* r_comp = engine.netlist().get_component(r_cid);
                        if (r_comp && r_comp->type_name() == "ShiftRegister" && r_comp != comp) {
                            rx_sr = r_comp;
                            break;
                        }
                    }
                }
            }
            break;
        }
    }

    if (tx_sr) {
        core::InputPin* payload_pin = nullptr;
        for (const auto& entry : load_info.component_by_name) {
            auto* in_comp = entry.second;
            if (!in_comp || in_comp->type_name() != "InputPin" || in_comp->pin_count() == 0) continue;
            if (is_pin_unconnected(in_comp->pin_id(0))) {
                if (auto* in_p = dynamic_cast<core::InputPin*>(in_comp)) {
                    if (!payload_pin || in_p->value().width() > payload_pin->value().width()) {
                        payload_pin = in_p;
                    }
                }
            }
        }

        if (payload_pin) {
            const auto* din_pin_info = engine.netlist().get_pin(tx_sr->pin_id(4));
            uint8_t w = din_pin_info ? din_pin_info->bit_width : 10;
            if (w == 0) w = 10;
            core::LogicVector full_val = core::LogicVector::all_zeros(w);
            const auto& data_val = payload_pin->value();
            for (uint8_t bi = 0; bi < std::min<uint8_t>(w, data_val.width()); ++bi) {
                full_val.set_bit(bi, data_val[bi]);
            }

            auto poke_pin_or_net = [&](core::PinId pid, const core::LogicVector& val) {
                const auto* p = engine.netlist().get_pin(pid);
                if (p && p->connected_net != core::InvalidNetId) {
                    engine.poke_net(p->connected_net, val);
                } else {
                    engine.poke_pin(pid, val);
                }
            };

            if (rx_sr && rx_sr->pin_count() >= 7) {
                poke_pin_or_net(rx_sr->pin_id(6), core::LogicVector(1, core::Logic4::Zero));
            }
            poke_pin_or_net(tx_sr->pin_id(4), full_val);
            poke_pin_or_net(tx_sr->pin_id(5), core::LogicVector(1, core::Logic4::One));

            if (baud_clk_net != core::InvalidNetId) {
                engine.poke_net(baud_clk_net, core::LogicVector(1, core::Logic4::One));
                while (engine.step_delta());

                engine.poke_net(baud_clk_net, core::LogicVector(1, core::Logic4::Zero));
                poke_pin_or_net(tx_sr->pin_id(5), core::LogicVector(1, core::Logic4::Zero));
            }

            if (rx_sr && rx_sr->pin_count() >= 7) {
                poke_pin_or_net(rx_sr->pin_id(6), core::LogicVector(1, core::Logic4::Z));
            }
            while (engine.step_delta());
        }
    }

    // 3. Step simulation:
    if (options.ticks_specified) {
        // If circuit contains an edge-triggered ProgramCounterSequencer,
        // advance simulation until `options.ticks` active clock edges (cycles) have occurred.
        core::Component* pc_comp = nullptr;
        for (const auto& entry : load_info.component_by_name) {
            auto* comp = entry.second;
            if (comp && comp->type_name() == "ProgramCounterSequencer") {
                pc_comp = comp;
                break;
            }
        }

        if (pc_comp && pc_comp->pin_count() > 0) {
            core::PinId clk_pin = pc_comp->pin_id(0);
            core::Logic4 prev_clk = core::Logic4::Zero;
            const auto* clk_p = engine.netlist().get_pin(clk_pin);
            if (clk_p && clk_p->connected_net != core::InvalidNetId) {
                const auto* cnet = engine.netlist().get_net(clk_p->connected_net);
                if (cnet && cnet->current_value.width() > 0 && cnet->current_value[0] != core::Logic4::Z) {
                    prev_clk = cnet->current_value[0];
                }
            }
            uint32_t rising_edges = 0;
            uint32_t total_ticks = 0;
            uint32_t max_ticks = options.ticks * 10;
            while (rising_edges < options.ticks && total_ticks < max_ticks) {
                if (!engine.step_tick(1)) break;
                total_ticks++;
                core::Logic4 cur_clk = engine.get_pin_value(clk_pin)[0];
                if (prev_clk == core::Logic4::Zero && cur_clk == core::Logic4::One) {
                    rising_edges++;
                }
                prev_clk = cur_clk;
            }
        } else {
            engine.step_tick(options.ticks);
        }
    } else if (options.deltas_specified) {
        for (uint32_t i = 0; i < options.deltas && engine.step_delta(); ++i) {
        }
    } else {
        // Run until initial quiescence or oscillation halt
        while (engine.step_delta());
    }

    if (engine.status() == core::SimStatus::OscillationHalted || osc_listener.has_oscillation()) {
        std::cerr << "Notice: Simulation completed with oscillation breaker triggered.\n";
    }

    // Flush and close VCD
    if (vcd) {
        engine.remove_listener(vcd.get());
        vcd->close();
    }
    engine.remove_listener(&osc_listener);

    // Evaluate assertions (--assert and --expect)
    for (const auto& kv : options.assertions) {
        core::LogicVector actual(1, core::Logic4::Z);
        auto pin_opt = load_info.find_pin(kv.key);
        if (pin_opt) {
            actual = engine.get_pin_value(*pin_opt);
        } else {
            auto net_opt = load_info.find_net(kv.key);
            if (net_opt) {
                actual = engine.get_net_value(*net_opt);
            } else {
                std::cerr << "Error: Assertion target '" << kv.key << "' not found in circuit\n";
                return 1;
            }
        }

        if (!CliParser::evaluate_assertion(actual, kv.value)) {
            std::cerr << "Assertion failed: " << kv.key << " expected " << kv.value
                      << " but got " << actual.to_hex_string(true)
                      << " (" << actual.to_string(true) << ")\n";
            return 1;
        } else {
            std::cout << "Assertion passed: " << kv.key << " == " << kv.value << "\n";
        }
    }

    return 0;
}

int handle_export_verilog(const CliOptions& options) {
    LoadResult load_info = CircuitLoader::load_circuit(options.circuit_path);
    if (!load_info.success) {
        std::cerr << load_info.error_message << "\n";
        return 1;
    }

    std::string top_name = options.module_name;
    if (top_name == "top" && !load_info.circuit_name.empty()) {
        top_name = load_info.circuit_name;
    }

    verilog::VerilogExporter exporter;
    auto res = exporter.export_to_file(load_info.engine->netlist(), top_name, options.output_path);
    if (!res) {
        std::cerr << "Error: Verilog export failed: " << res.error() << "\n";
        return 1;
    }

    std::cout << "Exported synthesizable Verilog module '" << top_name << "' to " << options.output_path << "\n";
    return 0;
}

int handle_import_verilog(const CliOptions& options) {
    verilog::VerilogImporter importer;
    auto res = importer.import_to_json_file(options.circuit_path, options.output_path);
    if (!res) {
        std::cerr << "Error: Verilog import failed: " << res.error().message << "\n";
        return 1;
    }

    std::cout << "Imported Verilog module to " << options.output_path << "\n";
    return 0;
}

int handle_truth_table(const CliOptions& options) {
    LoadResult load_info = CircuitLoader::load_circuit(options.circuit_path);
    if (!load_info.success) {
        std::cerr << load_info.error_message << "\n";
        return 1;
    }

    TruthTableOptions tt_opts{
        .input_names = options.inputs,
        .output_names = options.outputs,
        .format = options.format,
        .force = options.force
    };

    std::string err_msg;
    if (!TruthTableGenerator::generate(*load_info.engine, load_info, tt_opts, std::cout, err_msg)) {
        std::cerr << err_msg << "\n";
        if (err_msg.find("Threshold is 16") != std::string::npos) {
            return 2; // Guard threshold exceeded exit code
        }
        return 1;
    }

    return 0;
}

int handle_render(const CliOptions& options) {
    RenderOptions r_opts{
        .width = options.width,
        .height = options.height
    };

    std::string err_msg;
    if (!SchematicRenderer::render_to_png(options.circuit_path, options.output_path, r_opts, err_msg)) {
        std::cerr << err_msg << "\n";
        return 1;
    }

    std::cout << "Rendered schematic to " << options.output_path
              << " (" << options.width << "x" << options.height << ")\n";
    return 0;
}

int handle_repl(const CliOptions& options) {
    return SimulationRepl::run(options.circuit_path);
}

} // namespace logicpp::cli

int main(int argc, char* argv[]) {
    try {
        auto options = logicpp::cli::CliParser::parse(argc, argv);

        if (options.show_help) {
            logicpp::cli::CliParser::print_help(argv[0]);
            return 0;
        }

        if (options.show_version) {
            logicpp::cli::CliParser::print_version();
            return 0;
        }

        if (!options.error_message.empty()) {
            std::cerr << "error: " << options.error_message << "\n";
            return 1;
        }

        switch (options.subcommand) {
            case logicpp::cli::Subcommand::Run:
                return logicpp::cli::handle_run(options);
            case logicpp::cli::Subcommand::ExportVerilog:
                return logicpp::cli::handle_export_verilog(options);
            case logicpp::cli::Subcommand::ImportVerilog:
                return logicpp::cli::handle_import_verilog(options);
            case logicpp::cli::Subcommand::TruthTable:
                return logicpp::cli::handle_truth_table(options);
            case logicpp::cli::Subcommand::Render:
                return logicpp::cli::handle_render(options);
            case logicpp::cli::Subcommand::Repl:
                return logicpp::cli::handle_repl(options);
            default:
                std::cerr << "error: No subcommand specified. Run '" << argv[0] << " --help' for usage.\n";
                return 1;
        }
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n";
        return 1;
    } catch (...) {
        std::cerr << "error: An unexpected fatal error occurred.\n";
        return 1;
    }
}
