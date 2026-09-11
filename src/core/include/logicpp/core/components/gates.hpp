#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// GateBase: Common base class for multi-input gates
// ============================================================================
class GateBase : public Component {
public:
    GateBase(ComponentId id, std::string type_name, Netlist& netlist,
             size_t input_count, uint8_t bit_width = 1,
             uint32_t inverted_inputs_mask = 0, bool invert_output = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] size_t input_count() const noexcept { return in_pins_.size(); }
    [[nodiscard]] uint8_t bit_width() const noexcept { return bit_width_; }
    [[nodiscard]] bool invert_output() const noexcept { return invert_output_; }

protected:
    [[nodiscard]] LogicVector get_effective_input(SimulationEngine& sim, size_t index) const {
        LogicVector v = sim.get_pin_value(in_pins_[index]);
        if (index < ports_.size() && ports_[index].is_inverted) {
            return ~v;
        }
        return v;
    }

    virtual LogicVector compute(SimulationEngine& sim) const = 0;

    std::vector<PinId> in_pins_;
    PinId              out_pin_{InvalidPinId};
    uint8_t            bit_width_{1};
    bool               invert_output_{false};
};

// ============================================================================
// AND / NAND
// ============================================================================
class AndGate : public GateBase {
public:
    AndGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
            uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

class NandGate : public GateBase {
public:
    NandGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
             uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

// ============================================================================
// OR / NOR
// ============================================================================
class OrGate : public GateBase {
public:
    OrGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
           uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

class NorGate : public GateBase {
public:
    NorGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
            uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

// ============================================================================
// XOR / XNOR
// ============================================================================
class XorGate : public GateBase {
public:
    XorGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
            uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

class XnorGate : public GateBase {
public:
    XnorGate(ComponentId id, Netlist& netlist, size_t input_count = 2,
             uint8_t bit_width = 1, uint32_t inverted_inputs_mask = 0);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

// ============================================================================
// NOT / BUFFER
// ============================================================================
class NotGate : public GateBase {
public:
    NotGate(ComponentId id, Netlist& netlist, uint8_t bit_width = 1);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

class BufferGate : public GateBase {
public:
    BufferGate(ComponentId id, Netlist& netlist, uint8_t bit_width = 1);

protected:
    LogicVector compute(SimulationEngine& sim) const override;
};

// ============================================================================
// TriStateBuffer
// ============================================================================
class TriStateBuffer : public Component {
public:
    TriStateBuffer(ComponentId id, Netlist& netlist, uint8_t width = 1,
                   bool active_low_enable = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] bool active_low_enable() const noexcept { return active_low_enable_; }

private:
    void sync_properties();

    PinId   in_pin_{InvalidPinId};
    PinId   oe_pin_{InvalidPinId};
    PinId   out_pin_{InvalidPinId};
    uint8_t width_{1};
    bool    active_low_enable_{false};
};

} // namespace logicpp::core
