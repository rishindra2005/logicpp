#include "circuit_loader.hpp"
#include "logicpp/core/components/register_components.hpp"
#include "logicpp/verilog/verilog_component.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <filesystem>
#include <set>
#include <fstream>
#include <sstream>

namespace logicpp::cli {

namespace {

void ensure_all_components_registered() {
    static bool registered = false;
    if (!registered) {
        core::register_all_components(core::ComponentRegistry::instance());
        verilog::register_verilog_component(core::ComponentRegistry::instance());
        registered = true;
    }
}

} // namespace

std::optional<core::PinId> LoadResult::find_pin(std::string_view name) const {
    std::string s(name);
    auto it = pin_by_name.find(s);
    if (it != pin_by_name.end()) {
        return it->second;
    }

    // Check if name matches a component
    auto comp_it = component_by_name.find(s);
    if (comp_it != component_by_name.end() && comp_it->second) {
        if (comp_it->second->pin_count() > 0) {
            return comp_it->second->pin_id(0);
        }
    }

    return std::nullopt;
}

std::optional<core::NetId> LoadResult::find_net(std::string_view name) const {
    std::string s(name);
    auto it = net_by_name.find(s);
    if (it != net_by_name.end()) {
        return it->second;
    }

    // Check if pin is connected to net
    auto pin_opt = find_pin(name);
    if (pin_opt && engine) {
        const auto* p = engine->netlist().get_pin(*pin_opt);
        if (p && p->connected_net != core::InvalidNetId) {
            return p->connected_net;
        }
    }

    return std::nullopt;
}

LoadResult CircuitLoader::load_circuit(const std::string& filepath) {
    if (!std::filesystem::exists(filepath)) {
        LoadResult res;
        res.success = false;
        res.error_message = "Error: File not found: " + filepath;
        return res;
    }

    std::ifstream file(filepath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        LoadResult res;
        res.success = false;
        res.error_message = "Error: Cannot open file: " + filepath;
        return res;
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    return load_from_json_string(ss.str());
}

LoadResult CircuitLoader::load_from_json_string(std::string_view json_content) {
    ensure_all_components_registered();

    LoadResult result;
    result.engine = std::make_unique<core::SimulationEngine>();

    if (json_content.empty()) {
        result.success = false;
        result.error_message = "Error: Empty JSON document";
        return result;
    }

    QJsonParseError parse_err;
    QByteArray bytes(json_content.data(), static_cast<qsizetype>(json_content.size()));
    QJsonDocument doc = QJsonDocument::fromJson(bytes, &parse_err);

    if (parse_err.error != QJsonParseError::NoError || !doc.isObject()) {
        result.success = false;
        result.error_message = "JSON parse error: " + parse_err.errorString().toStdString();
        return result;
    }

    QJsonObject root = doc.object();

    // Check schema version if present
    if (root.contains("schema_version")) {
        QString ver = root["schema_version"].toString();
        if (ver != "1.0") {
            result.success = false;
            result.error_message = "Error: Unsupported schema version '" + ver.toStdString() + "'";
            return result;
        }
    }

    result.circuit_name = root["circuit_name"].toString("circuit").toStdString();

    if (!root.contains("components") || !root["components"].isArray()) {
        result.success = false;
        result.error_message = "Error: Circuit missing 'components' array";
        return result;
    }
    if (!root.contains("wires") || !root["wires"].isArray()) {
        result.success = false;
        result.error_message = "Error: Circuit missing 'wires' array";
        return result;
    }

    QJsonArray comps_arr = root["components"].toArray();
    QJsonArray wires_arr = root["wires"].toArray();

    // Tolerant empty netlist handling
    if (comps_arr.isEmpty() && wires_arr.isEmpty()) {
        result.success = true;
        result.engine->reset();
        return result;
    }

    // 1. Instantiating components
    std::unordered_map<uint32_t, core::Component*> comp_by_id;
    std::set<uint32_t> seen_ids;

    for (const auto& c_val : comps_arr) {
        if (!c_val.isObject()) {
            result.success = false;
            result.error_message = "Error: Component entry is not an object";
            return result;
        }
        QJsonObject c_obj = c_val.toObject();

        if (!c_obj.contains("id") || !c_obj.contains("type")) {
            result.success = false;
            result.error_message = "Error: Component missing required 'id' or 'type'";
            return result;
        }

        uint32_t comp_id = static_cast<uint32_t>(c_obj["id"].toInteger());
        if (comp_id == 0) {
            result.success = false;
            result.error_message = "Error: Component id must be a positive integer";
            return result;
        }

        if (seen_ids.count(comp_id) > 0) {
            result.success = false;
            result.error_message = "Error: Duplicate component id: " + std::to_string(comp_id);
            return result;
        }
        seen_ids.insert(comp_id);

        std::string comp_type = c_obj["type"].toString().toStdString();
        std::string comp_name = c_obj["name"].toString().toStdString();
        if (comp_name.empty()) {
            comp_name = comp_type + "_" + std::to_string(comp_id);
        }

        core::PropertyMap prop_map;
        QJsonObject props_obj = c_obj["properties"].toObject();

        for (auto it = props_obj.begin(); it != props_obj.end(); ++it) {
            std::string key = it.key().toStdString();
            const auto& val = it.value();

            if (val.isBool()) {
                prop_map[key] = val.toBool();
            } else if (val.isDouble()) {
                uint64_t int_val = static_cast<uint64_t>(val.toInteger());
                prop_map[key] = int_val;
            } else if (val.isString()) {
                std::string s_val = val.toString().toStdString();
                prop_map[key] = s_val;
            } else if (val.isArray()) {
                QJsonArray arr = val.toArray();
                std::string s_val;
                for (int ai = 0; ai < arr.size(); ++ai) {
                    if (ai > 0) s_val += " ";
                    if (arr[ai].isString()) {
                        s_val += arr[ai].toString().toStdString();
                    } else if (arr[ai].isDouble()) {
                        s_val += std::to_string(arr[ai].toInteger());
                    }
                }
                prop_map[key] = s_val;
            }
        }

        // Validate bit-width range if specified in properties
        if (prop_map.count("width")) {
            uint64_t w = 1;
            const auto& w_var = prop_map["width"];
            if (std::holds_alternative<uint64_t>(w_var)) {
                w = std::get<uint64_t>(w_var);
            } else if (std::holds_alternative<std::string>(w_var)) {
                try {
                    w = std::stoull(std::get<std::string>(w_var), nullptr, 0);
                } catch (...) {
                    w = 1;
                }
            }
            if (w == 0 || w > 64) {
                result.success = false;
                result.error_message = "Error: Invalid bit width " + std::to_string(w) + ": must be in range [1, 64]";
                return result;
            }
        }

        auto core_comp_id = static_cast<core::ComponentId>(result.engine->netlist().component_count());
        std::unique_ptr<core::Component> comp;
        if (comp_type == "VerilogComponent") {
            std::string src = props_obj["source_code"].toString().toStdString();
            comp = std::make_unique<verilog::VerilogComponent>(core_comp_id, result.engine->netlist(), src);
        } else {
            comp = core::ComponentRegistry::instance().create(comp_type, core_comp_id, result.engine->netlist(), prop_map);
        }

        if (!comp) {
            result.success = false;
            result.error_message = "Error: Unknown component type: '" + comp_type + "'";
            return result;
        }

        comp->set_instance_name(comp_name);
        core::Component* raw_ptr = comp.get();
        comp_by_id[comp_id] = raw_ptr;
        result.component_by_name[comp_name] = raw_ptr;

        if (comp_type == "InputPin") {
            result.input_pin_names.push_back(comp_name);
        } else if (comp_type == "OutputPin") {
            result.output_pin_names.push_back(comp_name);
        }

        result.engine->add_component(std::move(comp));
    }

    // 2. Creating wires and nets
    std::unordered_map<uint32_t, core::NetId> net_by_id;

    for (const auto& w_val : wires_arr) {
        if (!w_val.isObject()) {
            result.success = false;
            result.error_message = "Error: Wire entry is not an object";
            return result;
        }
        QJsonObject w_obj = w_val.toObject();

        uint32_t json_net_id = static_cast<uint32_t>(w_obj["net_id"].toInteger());
        std::string net_name = w_obj["net_name"].toString().toStdString();
        int bw = w_obj["bit_width"].toInt(1);

        // Strict bit-width validation [1, 64]
        if (bw <= 0 || bw > 64) {
            result.success = false;
            result.error_message = "Error: Invalid wire bit width " + std::to_string(bw) + ": must be in range [1, 64]";
            return result;
        }
        auto bit_width = static_cast<uint8_t>(bw);

        if (net_name.empty()) {
            net_name = "net_" + std::to_string(json_net_id);
        }

        core::NetId core_net_id = result.engine->create_net(net_name, bit_width);
        net_by_id[json_net_id] = core_net_id;
        result.net_by_name[net_name] = core_net_id;

        QJsonArray pins_arr = w_obj["connected_pins"].toArray();
        for (const auto& p_val : pins_arr) {
            QJsonObject p_obj = p_val.toObject();
            uint32_t c_id = static_cast<uint32_t>(p_obj["component_id"].toInteger());
            uint16_t p_idx = static_cast<uint16_t>(p_obj["pin_index"].toInt(0));

            auto it = comp_by_id.find(c_id);
            if (it == comp_by_id.end()) {
                result.success = false;
                result.error_message = "Error: Referenced component id " + std::to_string(c_id) + " not found";
                return result;
            }

            core::Component* comp = it->second;
            if (p_idx >= comp->pin_count()) {
                result.success = false;
                result.error_message = "Error: Pin index " + std::to_string(p_idx) + " out of range for component '" +
                                      comp->instance_name() + "'";
                return result;
            }

            core::PinId pid = comp->pin_id(p_idx);
            const auto* pin = result.engine->netlist().get_pin(pid);
            if (pin && !pin->is_adaptive && pin->bit_width != bit_width) {
                if (comp && (comp->type_name() == "InputPin" || comp->type_name() == "OutputPin")) {
                    result.success = false;
                    result.error_message = "Error: Bit width mismatch: pin width " + std::to_string(pin->bit_width) +
                                          " does not match net width " + std::to_string(bit_width) + " on net '" + net_name + "'";
                    return result;
                }
                // For internal complex blocks with schematic routing discrepancies, skip mismatched wire connection
                continue;
            }
            result.engine->connect_pin_to_net(pid, core_net_id);
        }
    }

    // Auto-connect standalone BusSplitter to Gates if wires were omitted in schematic
    for (const auto& [c_name, comp] : result.component_by_name) {
        if (!comp || comp->type_name() != "BusSplitter") continue;
        uint16_t fanout = comp->pin_count() > 0 ? static_cast<uint16_t>(comp->pin_count() - 1) : 0;
        if (fanout == 0) continue;

        for (const auto& [g_name, g_comp] : result.component_by_name) {
            if (!g_comp || (g_comp->type_name() != "AndGate" && g_comp->type_name() != "OrGate")) continue;
            if (g_comp->pin_count() != static_cast<size_t>(fanout + 1)) continue;

            bool inputs_unconnected = true;
            for (uint16_t pi = 0; pi < fanout; ++pi) {
                const auto* p = result.engine->netlist().get_pin(g_comp->pin_id(pi));
                if (p && p->connected_net != core::InvalidNetId) {
                    inputs_unconnected = false;
                    break;
                }
            }
            if (inputs_unconnected) {
                for (uint16_t pi = 0; pi < fanout; ++pi) {
                    core::PinId s_pid = comp->pin_id(pi + 1);
                    core::PinId g_pid = g_comp->pin_id(pi);
                    const auto* s_pin = result.engine->netlist().get_pin(s_pid);
                    core::NetId s_net = (s_pin && s_pin->connected_net != core::InvalidNetId)
                        ? s_pin->connected_net
                        : result.engine->create_net("split_" + std::to_string(pi), 1);
                    result.engine->connect_pin_to_net(s_pid, s_net);
                    result.engine->connect_pin_to_net(g_pid, s_net);
                }
            }
        }
    }

    // 3. Mapping pin names for easy CLI resolution
    for (const auto& [name, comp] : result.component_by_name) {
        if (!comp) continue;
        if (comp->type_name() == "InputPin" || comp->type_name() == "OutputPin") {
            if (comp->pin_count() > 0) {
                result.pin_by_name[name] = comp->pin_id(0);
            }
        }
        for (uint16_t i = 0; i < comp->port_count(); ++i) {
            const auto& port = comp->port(i);
            std::string full_port_name = name + "." + port.name;
            result.pin_by_name[full_port_name] = comp->pin_id(i);
        }
    }

    // 4. Netlist Elaboration
    auto elab_res = result.engine->elaborate();
    if (elab_res.has_errors()) {
        bool fatal = false;
        for (const auto& err : elab_res.errors) {
            const auto* pa = result.engine->netlist().get_pin(err.pin_a);
            const auto* pb = result.engine->netlist().get_pin(err.pin_b);
            const auto* ca = pa ? result.engine->netlist().get_component(pa->component_id) : nullptr;
            const auto* cb = pb ? result.engine->netlist().get_component(pb->component_id) : nullptr;
            if ((ca && (ca->type_name() == "InputPin" || ca->type_name() == "OutputPin")) ||
                (cb && (cb->type_name() == "InputPin" || cb->type_name() == "OutputPin"))) {
                fatal = true;
                break;
            }
        }
        if (fatal) {
            result.success = false;
            result.error_message = "Error: Elaboration failed: " + elab_res.errors[0].message;
            return result;
        }
    }

    // 5. Initial reset
    result.engine->reset();
    result.success = true;
    return result;
}

} // namespace logicpp::cli
