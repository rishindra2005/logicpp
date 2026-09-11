#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// RegisterFile
// ============================================================================
class RegisterFile : public Component {
public:
    RegisterFile(ComponentId id, Netlist& netlist, uint32_t reg_count = 32,
                 uint8_t data_width = 32);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint32_t register_count() const noexcept { return reg_count_; }
    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }
    [[nodiscard]] uint8_t address_width() const noexcept { return addr_width_; }

    [[nodiscard]] LogicVector get_register(size_t index) const;
    void set_register(size_t index, const LogicVector& val);

private:
    void sync_properties();
    [[nodiscard]] LogicVector compute_read_port(const LogicVector& raddr_vec,
                                                Logic4 wen_val,
                                                const LogicVector& waddr_vec,
                                                const LogicVector& wdata_vec) const;

    PinId   clk_pin_{InvalidPinId};
    PinId   raddr1_pin_{InvalidPinId};
    PinId   raddr2_pin_{InvalidPinId};
    PinId   waddr_pin_{InvalidPinId};
    PinId   wen_pin_{InvalidPinId};
    PinId   rdata1_pin_{InvalidPinId};
    PinId   rdata2_pin_{InvalidPinId};
    PinId   wdata_pin_{InvalidPinId};

    uint32_t                 reg_count_{32};
    uint8_t                  data_width_{32};
    uint8_t                  addr_width_{5};
    bool                     zero_register_zero_{true};
    bool                     write_forwarding_{true};
    std::vector<LogicVector> registers_;
    Logic4                   prev_clk_{Logic4::Zero};
};

// ============================================================================
// Alu (4-Flag ALU)
// ============================================================================
class Alu : public Component {
public:
    Alu(ComponentId id, Netlist& netlist, uint8_t data_width = 32);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }

private:
    void sync_properties();

    PinId   a_pin_{InvalidPinId};
    PinId   b_pin_{InvalidPinId};
    PinId   op_pin_{InvalidPinId};
    PinId   out_pin_{InvalidPinId};
    PinId   z_pin_{InvalidPinId};
    PinId   n_pin_{InvalidPinId};
    PinId   c_pin_{InvalidPinId};
    PinId   v_pin_{InvalidPinId};

    uint8_t data_width_{32};
};

// ============================================================================
// MemoryBusController
// ============================================================================
class MemoryBusController : public Component {
public:
    MemoryBusController(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint64_t rom_base() const noexcept { return rom_base_; }
    [[nodiscard]] uint64_t rom_size() const noexcept { return rom_size_; }
    [[nodiscard]] uint64_t ram_base() const noexcept { return ram_base_; }
    [[nodiscard]] uint64_t ram_size() const noexcept { return ram_size_; }
    [[nodiscard]] uint64_t mmio_base() const noexcept { return mmio_base_; }
    [[nodiscard]] uint64_t mmio_size() const noexcept { return mmio_size_; }

private:
    void sync_properties();

    PinId    clk_pin_{InvalidPinId};
    PinId    cpu_addr_pin_{InvalidPinId};
    PinId    cpu_wdata_pin_{InvalidPinId};
    PinId    cpu_req_pin_{InvalidPinId};
    PinId    cpu_we_pin_{InvalidPinId};
    PinId    ram_cs_pin_{InvalidPinId};
    PinId    rom_cs_pin_{InvalidPinId};
    PinId    mmio_cs_pin_{InvalidPinId};

    uint64_t rom_base_{0x00000000};
    uint64_t rom_size_{0x00010000};
    uint64_t ram_base_{0x10000000};
    uint64_t ram_size_{0x00040000};
    uint64_t mmio_base_{0x20000000};
    uint64_t mmio_size_{0x00001000};
};

// ============================================================================
// ProgramCounterSequencer
// ============================================================================
class ProgramCounterSequencer : public Component {
public:
    ProgramCounterSequencer(ComponentId id, Netlist& netlist, uint8_t width = 32);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint64_t pc() const noexcept { return current_pc_; }
    void set_pc(uint64_t val) noexcept { current_pc_ = val; }
    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId    clk_pin_{InvalidPinId};
    PinId    reset_pin_{InvalidPinId};
    PinId    branch_taken_pin_{InvalidPinId};
    PinId    branch_offset_pin_{InvalidPinId};
    PinId    jump_target_pin_{InvalidPinId};
    PinId    jump_en_pin_{InvalidPinId};
    PinId    pc_out_pin_{InvalidPinId};
    PinId    stall_pin_{InvalidPinId};

    uint8_t  width_{32};
    uint64_t reset_address_{0};
    uint32_t increment_bytes_{4};
    uint64_t current_pc_{0};
    Logic4   prev_clk_{Logic4::Zero};
};

} // namespace logicpp::core
