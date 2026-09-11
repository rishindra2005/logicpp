#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// RAM (Random Access Memory)
// ============================================================================
class RAM : public Component {
public:
    enum class Mode : uint8_t {
        Asynchronous = 0,
        Synchronous  = 1
    };

    RAM(ComponentId id, Netlist& netlist, uint8_t addr_width = 8,
        uint8_t data_width = 8, Mode mode = Mode::Asynchronous);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] uint8_t address_width() const noexcept { return addr_width_; }
    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }
    [[nodiscard]] Mode mode() const noexcept { return mode_; }

    void write(uint64_t addr, const LogicVector& val);
    [[nodiscard]] LogicVector read(uint64_t addr) const;

private:
    void sync_properties();
    void allocate_storage();

    PinId   clk_pin_{InvalidPinId};
    PinId   addr_pin_{InvalidPinId};
    PinId   din_pin_{InvalidPinId};
    PinId   we_pin_{InvalidPinId};
    PinId   oe_pin_{InvalidPinId};
    PinId   dout_pin_{InvalidPinId};

    uint8_t addr_width_{8};
    uint8_t data_width_{8};
    Mode    mode_{Mode::Asynchronous};
    Logic4  prev_clk_{Logic4::Zero};

    bool                                      dense_{true};
    std::vector<LogicVector>                  dense_mem_;
    std::unordered_map<uint64_t, LogicVector> sparse_mem_;
};

// ============================================================================
// ROM (Read-Only Memory)
// ============================================================================
class ROM : public Component {
public:
    ROM(ComponentId id, Netlist& netlist, uint8_t addr_width = 8,
        uint8_t data_width = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t address_width() const noexcept { return addr_width_; }
    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }

    void load_inline_hex(const std::vector<std::string>& hex_tokens);
    bool load_hex_file(const std::string& filepath);
    void set_data(uint64_t addr, const LogicVector& val);
    [[nodiscard]] LogicVector get_data(uint64_t addr) const;

private:
    void sync_properties();
    void allocate_storage();

    PinId   addr_pin_{InvalidPinId};
    PinId   dout_pin_{InvalidPinId};
    PinId   cs_pin_{InvalidPinId};

    uint8_t                  addr_width_{8};
    uint8_t                  data_width_{8};
    std::vector<LogicVector> data_;
};

} // namespace logicpp::core
