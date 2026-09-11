#include "logicpp/core/components/memory.hpp"
#include "logicpp/core/components/property_utils.hpp"
#include <fstream>
#include <sstream>
#include <iostream>

namespace logicpp::core {

// ============================================================================
// RAM
// ============================================================================
RAM::RAM(ComponentId id, Netlist& netlist, uint8_t addr_width,
         uint8_t data_width, Mode mode)
    : Component(id, "RAM"),
      addr_width_(addr_width ? addr_width : 1),
      data_width_(data_width ? data_width : 1),
      mode_(mode) {
    if (mode_ == Mode::Synchronous) {
        clk_pin_ = add_port(netlist, "clk", PinDirection::Input, 1);
    }
    addr_pin_ = add_port(netlist, "addr", PinDirection::Input,  addr_width_);
    din_pin_  = add_port(netlist, "din",  PinDirection::Input,  data_width_);
    we_pin_   = add_port(netlist, "we",   PinDirection::Input,  1);
    oe_pin_   = add_port(netlist, "oe",   PinDirection::Input,  1);
    dout_pin_ = add_port(netlist, "dout", PinDirection::Output, data_width_);

    allocate_storage();
}

void RAM::allocate_storage() {
    if (addr_width_ <= 16) {
        dense_ = true;
        size_t entries = 1ULL << addr_width_;
        dense_mem_.assign(entries, LogicVector(data_width_, Logic4::Zero));
    } else {
        dense_ = false;
        sparse_mem_.clear();
    }
}

void RAM::sync_properties() {
    if (const auto* p = get_property("mode")) {
        std::string s = parse_string_from_prop(*p, "");
        if (s == "synchronous") mode_ = Mode::Synchronous;
        else if (s == "asynchronous") mode_ = Mode::Asynchronous;
    }
}

void RAM::write(uint64_t addr, const LogicVector& val) {
    if (dense_) {
        if (addr < dense_mem_.size()) {
            dense_mem_[addr] = val;
        }
    } else {
        sparse_mem_[addr] = val;
    }
}

LogicVector RAM::read(uint64_t addr) const {
    if (dense_) {
        if (addr < dense_mem_.size()) {
            return dense_mem_[addr];
        }
        return LogicVector(data_width_, Logic4::Zero);
    }
    auto it = sparse_mem_.find(addr);
    if (it != sparse_mem_.end()) {
        return it->second;
    }
    return LogicVector(data_width_, Logic4::Zero);
}

void RAM::reset(SimulationEngine& sim) {
    sync_properties();
    if (dense_) {
        for (auto& cell : dense_mem_) {
            cell = LogicVector(data_width_, Logic4::Zero);
        }
    } else {
        sparse_mem_.clear();
    }
    prev_clk_ = Logic4::Zero;
    evaluate(sim);
}

void RAM::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 we = sim.get_pin_value(we_pin_)[0];
    Logic4 oe = sim.get_pin_value(oe_pin_)[0];
    const auto& addr_vec = sim.get_pin_value(addr_pin_);

    if (mode_ == Mode::Asynchronous) {
        if (we == Logic4::One && addr_vec.is_fully_known()) {
            uint64_t addr = addr_vec.to_uint64().value();
            write(addr, sim.get_pin_value(din_pin_));
        }
    } else {
        Logic4 cur_clk = sim.get_pin_value(clk_pin_)[0];
        bool is_edge = (prev_clk_ == Logic4::Zero && cur_clk == Logic4::One);
        if (is_edge && we == Logic4::One && addr_vec.is_fully_known()) {
            uint64_t addr = addr_vec.to_uint64().value();
            write(addr, sim.get_pin_value(din_pin_));
        }
        prev_clk_ = cur_clk;
    }

    // Output drive: default active if oe unconnected (Z) or 1
    if (oe != Logic4::Zero) {
        if (addr_vec.is_fully_known()) {
            uint64_t addr = addr_vec.to_uint64().value();
            sim.stage_pin_value(dout_pin_, read(addr));
        } else {
            sim.stage_pin_value(dout_pin_, LogicVector::all_x(data_width_));
        }
    } else {
        sim.stage_pin_value(dout_pin_, LogicVector::all_z(data_width_));
    }
}

void RAM::commit(SimulationEngine&) {}

// ============================================================================
// ROM
// ============================================================================
ROM::ROM(ComponentId id, Netlist& netlist, uint8_t addr_width, uint8_t data_width)
    : Component(id, "ROM"),
      addr_width_(addr_width ? addr_width : 1),
      data_width_(data_width ? data_width : 1) {
    addr_pin_ = add_port(netlist, "addr", PinDirection::Input,  addr_width_);
    dout_pin_ = add_port(netlist, "dout", PinDirection::Output, data_width_);
    cs_pin_   = add_port(netlist, "cs",   PinDirection::Input,  1);

    allocate_storage();
}

void ROM::allocate_storage() {
    size_t entries = 1ULL << (addr_width_ <= 16 ? addr_width_ : 16);
    data_.assign(entries, LogicVector(data_width_, Logic4::Zero));
}

void ROM::sync_properties() {
    if (const auto* p = get_property("data")) {
        if (std::holds_alternative<std::string>(*p)) {
            std::string s = std::get<std::string>(*p);
            std::istringstream iss(s);
            std::string token;
            uint64_t addr = 0;
            while (iss >> token && addr < data_.size()) {
                try {
                    uint64_t val = std::stoull(token, nullptr, 16);
                    data_[addr++] = LogicVector::from_uint64(data_width_, val);
                } catch (...) {}
            }
        }
    }
    if (const auto* p = get_property("init_data_hex")) {
        std::string fname = parse_string_from_prop(*p, "");
        if (!fname.empty()) {
            load_hex_file(fname);
        }
    }
}

void ROM::load_inline_hex(const std::vector<std::string>& hex_tokens) {
    for (size_t i = 0; i < hex_tokens.size() && i < data_.size(); ++i) {
        try {
            uint64_t val = std::stoull(hex_tokens[i], nullptr, 16);
            data_[i] = LogicVector::from_uint64(data_width_, val);
        } catch (...) {}
    }
}

bool ROM::load_hex_file(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::string alt = "tests/e2e/circuits/" + filepath;
        file.open(alt);
    }
    if (!file.is_open()) {
        std::string alt2 = "tests/e2e/workloads/" + filepath;
        file.open(alt2);
    }
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    uint64_t base_addr = 0;
    bool is_intel_hex = false;

    // Check first non-empty line
    while (std::getline(file, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t' || line.back() == '\n')) {
            line.pop_back();
        }
        size_t start = 0;
        while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) {
            start++;
        }
        if (start > 0) {
            line.erase(0, start);
        }

        if (line.empty() || line[0] == '#' || (line.size() >= 2 && line[0] == '/' && line[1] == '/')) continue;
        if (line[0] == ':') {
            is_intel_hex = true;
        }
        break;
    }

    file.clear();
    file.seekg(0);

    if (is_intel_hex) {
        while (std::getline(file, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t' || line.back() == '\n')) {
                line.pop_back();
            }
            size_t start = 0;
            while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) {
                start++;
            }
            if (start > 0) {
                line.erase(0, start);
            }

            if (line.empty() || line[0] == '#' || (line.size() >= 2 && line[0] == '/' && line[1] == '/')) continue;
            if (line[0] != ':') {
                return false;
            }
            if (line.size() < 9) {
                return false;
            }

            try {
                size_t byte_count = std::stoul(line.substr(1, 2), nullptr, 16);
                uint64_t address = std::stoull(line.substr(3, 4), nullptr, 16);
                uint32_t record_type = static_cast<uint32_t>(std::stoul(line.substr(7, 2), nullptr, 16));

                if (record_type == 0x01) { // EOF
                    break;
                }
                if (record_type == 0x02) { // Extended segment address
                    if (line.size() < 13) {
                        return false;
                    }
                    base_addr = std::stoull(line.substr(9, 4), nullptr, 16) << 4;
                    continue;
                }
                if (record_type == 0x04) { // Extended linear address
                    if (line.size() < 13) {
                        return false;
                    }
                    base_addr = std::stoull(line.substr(9, 4), nullptr, 16) << 16;
                    continue;
                }
                if (record_type == 0x00) { // Data
                    if (line.size() < 9 + byte_count * 2) {
                        return false;
                    }
                    uint64_t full_addr = base_addr + address;
                    uint8_t bytes_per_word = static_cast<uint8_t>((data_width_ + 7) / 8);
                    if (bytes_per_word == 0) bytes_per_word = 1;

                    for (size_t b = 0; b < byte_count; b += bytes_per_word) {
                        uint64_t word_val = 0;
                        for (uint8_t wb = 0; wb < bytes_per_word && (b + wb) < byte_count; ++wb) {
                            size_t byte_offset = 9 + (b + wb) * 2;
                            if (byte_offset + 2 <= line.size()) {
                                uint32_t byte_val = static_cast<uint32_t>(std::stoul(line.substr(byte_offset, 2), nullptr, 16));
                                word_val |= (static_cast<uint64_t>(byte_val) << (wb * 8));
                            } else {
                                return false;
                            }
                        }
                        uint64_t word_addr = (full_addr + b) / bytes_per_word;
                        if (word_addr < data_.size()) {
                            data_[word_addr] = LogicVector::from_uint64(data_width_, word_val);
                        }
                    }
                } else if (record_type > 0x05) {
                    return false;
                }
            } catch (const std::exception&) {
                return false;
            }
        }
    } else {
        // Raw hex whitespace tokens
        uint64_t addr = 0;
        std::string token;
        while (file >> token) {
            if (token.empty() || token[0] == '#' || (token.size() >= 2 && token[0] == '/' && token[1] == '/')) {
                std::string dummy;
                std::getline(file, dummy);
                continue;
            }
            try {
                uint64_t val = std::stoull(token, nullptr, 16);
                if (addr < data_.size()) {
                    data_[addr++] = LogicVector::from_uint64(data_width_, val);
                }
            } catch (...) {}
        }
    }
    return true;
}

void ROM::set_data(uint64_t addr, const LogicVector& val) {
    if (addr < data_.size()) {
        data_[addr] = val;
    }
}

LogicVector ROM::get_data(uint64_t addr) const {
    if (addr < data_.size()) {
        return data_[addr];
    }
    return LogicVector(data_width_, Logic4::Zero);
}

void ROM::reset(SimulationEngine& sim) {
    sync_properties();
    evaluate(sim);
}

void ROM::evaluate(SimulationEngine& sim) {
    sync_properties();
    Logic4 cs = sim.get_pin_value(cs_pin_)[0];
    if (cs == Logic4::Zero) {
        sim.stage_pin_value(dout_pin_, LogicVector::all_z(data_width_));
        return;
    }

    const auto& addr_vec = sim.get_pin_value(addr_pin_);
    if (!addr_vec.is_fully_known()) {
        sim.stage_pin_value(dout_pin_, LogicVector::all_x(data_width_));
        return;
    }

    uint64_t addr = addr_vec.to_uint64().value();
    sim.stage_pin_value(dout_pin_, get_data(addr));
}

} // namespace logicpp::core
