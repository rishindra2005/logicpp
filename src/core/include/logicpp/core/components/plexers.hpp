#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// Multiplexer (MUX)
// ============================================================================
class Multiplexer : public Component {
public:
    Multiplexer(ComponentId id, Netlist& netlist, size_t input_count = 2,
                uint8_t data_width = 1, bool has_enable = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] size_t input_count() const noexcept { return in_pins_.size(); }
    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }
    [[nodiscard]] uint8_t select_width() const noexcept { return sel_width_; }
    [[nodiscard]] bool has_enable() const noexcept { return has_enable_; }

private:
    std::vector<PinId> in_pins_;
    PinId              sel_pin_{InvalidPinId};
    PinId              en_pin_{InvalidPinId};
    PinId              out_pin_{InvalidPinId};
    uint8_t            data_width_{1};
    uint8_t            sel_width_{1};
    bool               has_enable_{false};
};

// ============================================================================
// Demultiplexer (DEMUX)
// ============================================================================
class Demultiplexer : public Component {
public:
    Demultiplexer(ComponentId id, Netlist& netlist, size_t output_count = 2,
                  uint8_t data_width = 1, bool has_enable = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] size_t output_count() const noexcept { return out_pins_.size(); }
    [[nodiscard]] uint8_t data_width() const noexcept { return data_width_; }
    [[nodiscard]] uint8_t select_width() const noexcept { return sel_width_; }
    [[nodiscard]] bool has_enable() const noexcept { return has_enable_; }

private:
    PinId              in_pin_{InvalidPinId};
    PinId              sel_pin_{InvalidPinId};
    PinId              en_pin_{InvalidPinId};
    std::vector<PinId> out_pins_;
    uint8_t            data_width_{1};
    uint8_t            sel_width_{1};
    bool               has_enable_{false};
};

// ============================================================================
// BinaryDecoder
// ============================================================================
class BinaryDecoder : public Component {
public:
    BinaryDecoder(ComponentId id, Netlist& netlist, uint8_t select_width = 2,
                  bool has_enable = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t select_width() const noexcept { return sel_width_; }
    [[nodiscard]] size_t output_count() const noexcept { return out_pins_.size(); }
    [[nodiscard]] bool has_enable() const noexcept { return has_enable_; }

private:
    PinId              sel_pin_{InvalidPinId};
    PinId              en_pin_{InvalidPinId};
    std::vector<PinId> out_pins_;
    uint8_t            sel_width_{2};
    bool               has_enable_{false};
};

// ============================================================================
// PriorityEncoder
// ============================================================================
class PriorityEncoder : public Component {
public:
    PriorityEncoder(ComponentId id, Netlist& netlist, size_t input_count = 4,
                    bool priority_high = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] size_t input_count() const noexcept { return in_pins_.size(); }
    [[nodiscard]] uint8_t output_width() const noexcept { return out_width_; }
    [[nodiscard]] bool priority_high() const noexcept { return priority_high_; }

private:
    std::vector<PinId> in_pins_;
    PinId              out_pin_{InvalidPinId};
    PinId              valid_pin_{InvalidPinId};
    uint8_t            out_width_{2};
    bool               priority_high_{true};
};

// ============================================================================
// BitSelector
// ============================================================================
class BitSelector : public Component {
public:
    BitSelector(ComponentId id, Netlist& netlist, uint8_t input_width = 8,
                uint8_t output_width = 1);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t input_width() const noexcept { return input_width_; }
    [[nodiscard]] uint8_t output_width() const noexcept { return output_width_; }
    [[nodiscard]] uint8_t select_width() const noexcept { return sel_width_; }

private:
    PinId   in_pin_{InvalidPinId};
    PinId   sel_pin_{InvalidPinId};
    PinId   out_pin_{InvalidPinId};
    uint8_t input_width_{8};
    uint8_t output_width_{1};
    uint8_t sel_width_{3};
};

} // namespace logicpp::core
