#include "vcd_dumper.hpp"
#include <filesystem>
#include <chrono>
#include <ctime>
#include <iomanip>

namespace logicpp::cli {

std::string VcdDumper::generate_identifier(size_t index) {
    std::string id;
    do {
        id += static_cast<char>(33 + (index % 94));
        index /= 94;
    } while (index > 0);
    return id;
}

VcdDumper::~VcdDumper() {
    close();
}

bool VcdDumper::open(const std::string& filepath, const core::Netlist& netlist, std::string_view timescale) {
    close();

    try {
        std::filesystem::path p(filepath);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    } catch (...) {
        // Continue and attempt to open
    }

    file_.open(filepath, std::ios::out | std::ios::trunc);
    if (!file_.is_open()) {
        return false;
    }
    is_open_ = true;
    last_time_ = 0;
    net_identifiers_.clear();
    net_widths_.clear();

    // 1. Header
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    file_ << "$date\n\t" << std::put_time(std::gmtime(&now_c), "%a %b %d %T %Y") << "\n$end\n";
    file_ << "$version\n\tLogiCPP 1.0.0\n$end\n";
    file_ << "$timescale\n\t" << timescale << "\n$end\n";
    file_ << "$scope module top $end\n";

    // 2. Variable declarations
    size_t id_index = 0;
    for (const auto& net : netlist.nets()) {
        std::string ident = generate_identifier(id_index++);
        net_identifiers_[net.id] = ident;
        net_widths_[net.id] = net.bit_width;

        if (net.bit_width == 1) {
            file_ << "$var wire 1 " << ident << " " << net.name << " $end\n";
        } else {
            file_ << "$var wire " << static_cast<int>(net.bit_width) << " " << ident << " "
                  << net.name << " [" << (net.bit_width - 1) << ":0] $end\n";
        }
    }

    file_ << "$upscope $end\n";
    file_ << "$enddefinitions $end\n";

    // 3. Initial dumpvars at time 0
    file_ << "#0\n$dumpvars\n";
    for (const auto& net : netlist.nets()) {
        const std::string& ident = net_identifiers_[net.id];
        if (net.bit_width == 1) {
            file_ << core::to_char(net.current_value.get_bit(0)) << ident << "\n";
        } else {
            file_ << "b" << net.current_value.to_string(false) << " " << ident << "\n";
        }
    }
    file_ << "$end\n";
    file_.flush();

    return true;
}

void VcdDumper::close() {
    if (is_open_) {
        file_.flush();
        file_.close();
        is_open_ = false;
    }
}

void VcdDumper::on_time_advanced(core::SimTime new_time, core::DeltaCycle) {
    if (!is_open_) return;
    if (new_time > last_time_) {
        last_time_ = new_time;
        file_ << "#" << new_time << "\n";
    }
}

void VcdDumper::on_net_state_changed(core::NetId net_id, const core::LogicVector& new_value) {
    if (!is_open_) return;
    auto it = net_identifiers_.find(net_id);
    if (it == net_identifiers_.end()) return;

    const std::string& ident = it->second;
    if (new_value.width() == 1) {
        file_ << core::to_char(new_value.get_bit(0)) << ident << "\n";
    } else {
        file_ << "b" << new_value.to_string(false) << " " << ident << "\n";
    }
}

void VcdDumper::on_step_finished(core::SimTime) {
    if (is_open_) {
        file_.flush();
    }
}

} // namespace logicpp::cli
