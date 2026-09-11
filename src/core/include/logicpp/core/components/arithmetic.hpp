#pragma once

#include <cstdint>
#include <string>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// Adder
// ============================================================================
class Adder : public Component {
public:
    Adder(ComponentId id, Netlist& netlist, uint8_t width = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId   a_pin_{InvalidPinId};
    PinId   b_pin_{InvalidPinId};
    PinId   cin_pin_{InvalidPinId};
    PinId   sum_pin_{InvalidPinId};
    PinId   cout_pin_{InvalidPinId};
    uint8_t width_{8};
};

// ============================================================================
// Subtractor
// ============================================================================
class Subtractor : public Component {
public:
    Subtractor(ComponentId id, Netlist& netlist, uint8_t width = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId   a_pin_{InvalidPinId};
    PinId   b_pin_{InvalidPinId};
    PinId   bin_pin_{InvalidPinId};
    PinId   diff_pin_{InvalidPinId};
    PinId   bout_pin_{InvalidPinId};
    uint8_t width_{8};
};

// ============================================================================
// Multiplier
// ============================================================================
class Multiplier : public Component {
public:
    Multiplier(ComponentId id, Netlist& netlist, uint8_t width = 8,
               uint8_t output_width = 0);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] uint8_t output_width() const noexcept { return output_width_; }

private:
    void sync_properties();

    PinId   a_pin_{InvalidPinId};
    PinId   b_pin_{InvalidPinId};
    PinId   prod_pin_{InvalidPinId};
    uint8_t width_{8};
    uint8_t output_width_{16};
};

// ============================================================================
// Divider
// ============================================================================
class Divider : public Component {
public:
    Divider(ComponentId id, Netlist& netlist, uint8_t width = 8,
            bool is_signed = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] bool is_signed() const noexcept { return is_signed_; }

private:
    void sync_properties();

    PinId   num_pin_{InvalidPinId};
    PinId   den_pin_{InvalidPinId};
    PinId   quot_pin_{InvalidPinId};
    PinId   rem_pin_{InvalidPinId};
    uint8_t width_{8};
    bool    is_signed_{false};
};

// ============================================================================
// Negator
// ============================================================================
class Negator : public Component {
public:
    Negator(ComponentId id, Netlist& netlist, uint8_t width = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId   in_pin_{InvalidPinId};
    PinId   out_pin_{InvalidPinId};
    uint8_t width_{8};
};

// ============================================================================
// Comparator
// ============================================================================
class Comparator : public Component {
public:
    Comparator(ComponentId id, Netlist& netlist, uint8_t width = 8,
               bool is_signed = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] bool is_signed() const noexcept { return is_signed_; }

private:
    void sync_properties();

    PinId   a_pin_{InvalidPinId};
    PinId   b_pin_{InvalidPinId};
    PinId   lt_pin_{InvalidPinId};
    PinId   eq_pin_{InvalidPinId};
    PinId   gt_pin_{InvalidPinId};
    uint8_t width_{8};
    bool    is_signed_{false};
};

// ============================================================================
// Shifter
// ============================================================================
class Shifter : public Component {
public:
    enum class Mode : uint8_t {
        SLL = 0,
        SRL = 1,
        SRA = 2,
        ROL = 3,
        ROR = 4
    };

    Shifter(ComponentId id, Netlist& netlist, uint8_t width = 8,
            Mode default_mode = Mode::SLL);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] Mode mode() const noexcept { return mode_; }

private:
    void sync_properties();

    PinId   data_in_pin_{InvalidPinId};
    PinId   shamt_pin_{InvalidPinId};
    PinId   dir_pin_{InvalidPinId};
    PinId   data_out_pin_{InvalidPinId};
    uint8_t width_{8};
    uint8_t shamt_width_{3};
    Mode    mode_{Mode::SLL};
};

} // namespace logicpp::core
