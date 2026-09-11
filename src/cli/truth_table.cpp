#include "truth_table.hpp"
#include "logicpp/core/components/wiring.hpp"
#include <iomanip>
#include <numeric>
#include <cmath>
#include <iostream>

namespace logicpp::cli {

namespace {

struct PinBinding {
    std::string name;
    core::PinId pin_id;
    uint8_t bit_width;
};

std::string format_value(const core::LogicVector& vec) {
    if (vec.width() == 1) {
        if (vec.is_fully_known()) {
            return std::to_string(*vec.to_uint64());
        }
        return std::string(1, core::to_char(vec.get_bit(0)));
    }
    if (vec.is_fully_known()) {
        return std::to_string(*vec.to_uint64());
    }
    return vec.to_string(false);
}

} // namespace

bool TruthTableGenerator::generate(
    core::SimulationEngine& engine,
    const LoadResult& load_info,
    const TruthTableOptions& options,
    std::ostream& out,
    std::string& error_message
) {
    // 1. Identify input pins
    std::vector<std::string> in_names = options.input_names;
    if (in_names.empty()) {
        in_names = load_info.input_pin_names;
    }

    std::vector<PinBinding> inputs;
    inputs.reserve(in_names.size());
    uint32_t total_input_bits = 0;

    for (const auto& name : in_names) {
        auto pin_opt = load_info.find_pin(name);
        if (!pin_opt) {
            error_message = "Error: Input pin '" + name + "' not found in circuit";
            return false;
        }
        const auto* pin = engine.netlist().get_pin(*pin_opt);
        uint8_t width = pin ? pin->bit_width : 1;
        inputs.push_back(PinBinding{
            .name = name,
            .pin_id = *pin_opt,
            .bit_width = width
        });
        total_input_bits += width;
    }

    if (inputs.empty()) {
        error_message = "Error: No inputs found in circuit for truth table generation";
        return false;
    }

    // 2. Exponential guard against > 16 inputs
    if (total_input_bits > 16 && !options.force) {
        error_message = "Error: Circuit has " + std::to_string(total_input_bits) +
                        " inputs (2^" + std::to_string(total_input_bits) +
                        " combinations). Threshold is 16. Pass --force to execute.";
        return false;
    }

    // 3. Identify output pins
    std::vector<std::string> out_names = options.output_names;
    if (out_names.empty()) {
        out_names = load_info.output_pin_names;
    }

    std::vector<PinBinding> outputs;
    outputs.reserve(out_names.size());
    for (const auto& name : out_names) {
        auto pin_opt = load_info.find_pin(name);
        if (!pin_opt) {
            error_message = "Error: Output pin '" + name + "' not found in circuit";
            return false;
        }
        const auto* pin = engine.netlist().get_pin(*pin_opt);
        uint8_t width = pin ? pin->bit_width : 1;
        outputs.push_back(PinBinding{
            .name = name,
            .pin_id = *pin_opt,
            .bit_width = width
        });
    }

    if (outputs.empty()) {
        error_message = "Error: No outputs found in circuit for truth table generation";
        return false;
    }

    // 4. Combinatorial evaluation
    uint64_t total_combinations = 1ULL << total_input_bits;
    struct RowData {
        std::vector<std::string> in_vals;
        std::vector<std::string> out_vals;
    };
    std::vector<RowData> table_rows;
    table_rows.reserve(static_cast<size_t>(total_combinations));

    for (uint64_t comb = 0; comb < total_combinations; ++comb) {
        uint64_t remaining_bits = comb;

        // Drive inputs
        std::vector<std::string> row_in;
        for (const auto& in_binding : inputs) {
            uint64_t mask = (in_binding.bit_width >= 64) ? ~0ULL : ((1ULL << in_binding.bit_width) - 1);
            uint64_t val = remaining_bits & mask;
            remaining_bits >>= in_binding.bit_width;

            core::LogicVector lv = core::LogicVector::from_uint64(in_binding.bit_width, val);
            auto comp_it = load_info.component_by_name.find(in_binding.name);
            if (comp_it != load_info.component_by_name.end() && comp_it->second) {
                if (auto* in_comp = dynamic_cast<core::InputPin*>(comp_it->second)) {
                    in_comp->set_value(engine, lv);
                }
            }
            engine.poke_pin(in_binding.pin_id, lv);
            row_in.push_back(format_value(lv));
        }

        // Settle discrete-event engine
        uint32_t step_count = 0;
        while (engine.step_delta() && step_count < 1000) {
            step_count++;
        }

        // Read outputs
        std::vector<std::string> row_out;
        for (const auto& out_binding : outputs) {
            core::LogicVector val = engine.get_pin_value(out_binding.pin_id);
            row_out.push_back(format_value(val));
        }

        table_rows.push_back(RowData{
            .in_vals = std::move(row_in),
            .out_vals = std::move(row_out)
        });
    }

    // 5. Formatting
    std::string fmt = options.format;
    if (fmt == "csv") {
        // Output CSV header
        for (size_t i = 0; i < inputs.size(); ++i) {
            out << inputs[i].name << (i + 1 < inputs.size() || !outputs.empty() ? "," : "");
        }
        for (size_t i = 0; i < outputs.size(); ++i) {
            out << outputs[i].name << (i + 1 < outputs.size() ? "," : "");
        }
        out << "\n";

        // Output CSV rows
        for (const auto& row : table_rows) {
            for (size_t i = 0; i < row.in_vals.size(); ++i) {
                out << row.in_vals[i] << (i + 1 < row.in_vals.size() || !row.out_vals.empty() ? "," : "");
            }
            for (size_t i = 0; i < row.out_vals.size(); ++i) {
                out << row.out_vals[i] << (i + 1 < row.out_vals.size() ? "," : "");
            }
            out << "\n";
        }
    } else if (fmt == "markdown") {
        // Output Markdown header
        out << "|";
        for (const auto& in : inputs) out << " " << in.name << " |";
        for (const auto& o : outputs) out << " " << o.name << " |";
        out << "\n|";
        for (size_t i = 0; i < inputs.size() + outputs.size(); ++i) {
            out << " :--- |";
        }
        out << "\n";

        // Output Markdown rows
        for (const auto& row : table_rows) {
            out << "|";
            for (const auto& v : row.in_vals) out << " " << v << " |";
            for (const auto& v : row.out_vals) out << " " << v << " |";
            out << "\n";
        }
    } else {
        // Default ASCII table
        std::vector<size_t> col_widths;
        for (const auto& in : inputs) col_widths.push_back(std::max<size_t>(in.name.size(), 3));
        for (const auto& o : outputs) col_widths.push_back(std::max<size_t>(o.name.size(), 3));

        for (const auto& row : table_rows) {
            for (size_t i = 0; i < row.in_vals.size(); ++i) {
                col_widths[i] = std::max(col_widths[i], row.in_vals[i].size());
            }
            for (size_t i = 0; i < row.out_vals.size(); ++i) {
                size_t c_idx = row.in_vals.size() + i;
                col_widths[c_idx] = std::max(col_widths[c_idx], row.out_vals[i].size());
            }
        }

        auto print_sep = [&]() {
            out << "+";
            for (size_t w : col_widths) {
                out << std::string(w + 2, '-') << "+";
            }
            out << "\n";
        };

        print_sep();
        out << "|";
        for (size_t i = 0; i < inputs.size(); ++i) {
            out << " " << std::left << std::setw(static_cast<int>(col_widths[i])) << inputs[i].name << " |";
        }
        for (size_t i = 0; i < outputs.size(); ++i) {
            size_t c_idx = inputs.size() + i;
            out << " " << std::left << std::setw(static_cast<int>(col_widths[c_idx])) << outputs[i].name << " |";
        }
        out << "\n";
        print_sep();

        for (const auto& row : table_rows) {
            out << "|";
            for (size_t i = 0; i < row.in_vals.size(); ++i) {
                out << " " << std::left << std::setw(static_cast<int>(col_widths[i])) << row.in_vals[i] << " |";
            }
            for (size_t i = 0; i < row.out_vals.size(); ++i) {
                size_t c_idx = row.in_vals.size() + i;
                out << " " << std::left << std::setw(static_cast<int>(col_widths[c_idx])) << row.out_vals[i] << " |";
            }
            out << "\n";
        }
        print_sep();
    }

    return true;
}

} // namespace logicpp::cli
