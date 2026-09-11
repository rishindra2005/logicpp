#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// InputPin
// ============================================================================
class InputPin : public Component {
public:
    InputPin(ComponentId id, Netlist& netlist, uint8_t width = 1,
             const LogicVector& default_val = LogicVector(1, Logic4::Zero));

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void set_value(SimulationEngine& sim, const LogicVector& val);
    void set_value(const LogicVector& val);
    [[nodiscard]] const LogicVector& value() const noexcept { return val_; }
    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId       out_pin_{InvalidPinId};
    uint8_t     width_{1};
    LogicVector val_{1, Logic4::Zero};
};

// ============================================================================
// OutputPin
// ============================================================================
class OutputPin : public Component {
public:
    OutputPin(ComponentId id, Netlist& netlist, uint8_t width = 1);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] const LogicVector& value() const noexcept { return val_; }
    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    PinId       in_pin_{InvalidPinId};
    uint8_t     width_{1};
    LogicVector val_{1, Logic4::Z};
};

// ============================================================================
// TriStatePin
// ============================================================================
class TriStatePin : public Component {
public:
    TriStatePin(ComponentId id, Netlist& netlist, uint8_t width = 1,
                bool has_control_pins = false);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void set_output_enable(bool enable) noexcept { output_enabled_ = enable; }
    void set_value(const LogicVector& val) { val_ = val; }
    [[nodiscard]] const LogicVector& read_value() const noexcept { return read_val_; }

private:
    PinId       io_pin_{InvalidPinId};
    PinId       in_pin_{InvalidPinId};
    PinId       oe_pin_{InvalidPinId};
    PinId       out_pin_{InvalidPinId};

    uint8_t     width_{1};
    bool        has_control_pins_{false};
    bool        output_enabled_{false};
    LogicVector val_{1, Logic4::Zero};
    LogicVector read_val_{1, Logic4::Z};
};

// ============================================================================
// BusSplitter
// ============================================================================
class BusSplitter : public Component {
public:
    BusSplitter(ComponentId id, Netlist& netlist, uint8_t input_width = 2,
                uint8_t fanout = 2);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t input_width() const noexcept { return input_width_; }
    [[nodiscard]] uint8_t fanout() const noexcept { return fanout_; }

private:
    PinId              in_pin_{InvalidPinId};
    std::vector<PinId> out_pins_;
    uint8_t            input_width_{2};
    uint8_t            fanout_{2};
    uint8_t            slice_width_{1};
};

// ============================================================================
// BusMerger
// ============================================================================
class BusMerger : public Component {
public:
    BusMerger(ComponentId id, Netlist& netlist, uint8_t inputs = 2,
              uint8_t input_width = 1, uint8_t output_width = 2);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t input_count() const noexcept { return inputs_; }
    [[nodiscard]] uint8_t input_width() const noexcept { return input_width_; }
    [[nodiscard]] uint8_t output_width() const noexcept { return output_width_; }

private:
    std::vector<PinId> in_pins_;
    PinId              out_pin_{InvalidPinId};
    uint8_t            inputs_{2};
    uint8_t            input_width_{1};
    uint8_t            output_width_{2};
};

// ============================================================================
// Tunnel
// ============================================================================
class Tunnel : public Component {
public:
    Tunnel(ComponentId id, Netlist& netlist, std::string label = "TUNNEL",
           uint8_t width = 1);

    void reset(SimulationEngine&) override {}
    void evaluate(SimulationEngine&) override {}
    void commit(SimulationEngine&) override {}

    [[nodiscard]] const std::string& label() const noexcept { return label_; }
    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    PinId       pin_{InvalidPinId};
    std::string label_{"TUNNEL"};
    uint8_t     width_{1};
};

// ============================================================================
// Probe
// ============================================================================
class Probe : public Component {
public:
    Probe(ComponentId id, Netlist& netlist, uint8_t width = 1,
          std::string radix = "bin");

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] const LogicVector& value() const noexcept { return val_; }
    [[nodiscard]] std::string formatted_value() const;

private:
    PinId       in_pin_{InvalidPinId};
    uint8_t     width_{1};
    std::string radix_{"bin"};
    LogicVector val_{1, Logic4::Z};
};

// ============================================================================
// ClockGenerator
// ============================================================================
class ClockGenerator : public Component {
public:
    ClockGenerator(ComponentId id, Netlist& netlist, uint32_t high_ticks = 1,
                   uint32_t low_ticks = 1, double frequency_hz = 1000.0,
                   uint8_t start_state = 0);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void toggle(SimulationEngine& sim);
    void set_state(bool st, SimulationEngine& sim);
    [[nodiscard]] bool state() const noexcept { return state_; }

private:
    void schedule_next_toggle(SimulationEngine& sim);
    void sync_properties();

    PinId    clk_pin_{InvalidPinId};
    uint32_t high_ticks_{1};
    uint32_t low_ticks_{1};
    double   frequency_hz_{1000.0};
    bool     state_{false};
};

// ============================================================================
// Constant
// ============================================================================
class Constant : public Component {
public:
    Constant(ComponentId id, Netlist& netlist, uint8_t width = 1,
             uint64_t val = 1);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] const LogicVector& value() const noexcept { return val_; }

private:
    void sync_properties();

    PinId       out_pin_{InvalidPinId};
    uint8_t     width_{1};
    LogicVector val_{1, Logic4::One};
};

// ============================================================================
// PullResistor
// ============================================================================
class PullResistor : public Component {
public:
    PullResistor(ComponentId id, Netlist& netlist,
                 PullMode mode = PullMode::PullUp);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine&) override {}
    void commit(SimulationEngine&) override {}

    [[nodiscard]] PullMode pull_mode() const noexcept { return mode_; }

private:
    PinId    pin_{InvalidPinId};
    PullMode mode_{PullMode::PullUp};
};

// ============================================================================
// VCC and GND
// ============================================================================
class VCC : public Component {
public:
    explicit VCC(ComponentId id, Netlist& netlist, uint8_t width = 1);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

private:
    PinId   out_pin_{InvalidPinId};
    uint8_t width_{1};
};

class GND : public Component {
public:
    explicit GND(ComponentId id, Netlist& netlist, uint8_t width = 1);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

private:
    PinId   out_pin_{InvalidPinId};
    uint8_t width_{1};
};

// ============================================================================
// BitExtender
// ============================================================================
class BitExtender : public Component {
public:
    BitExtender(ComponentId id, Netlist& netlist, uint8_t input_width = 1,
                uint8_t output_width = 8, std::string extension_type = "zero");

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] uint8_t input_width() const noexcept { return input_width_; }
    [[nodiscard]] uint8_t output_width() const noexcept { return output_width_; }
    [[nodiscard]] const std::string& extension_type() const noexcept { return extension_type_; }

private:
    PinId       in_pin_{InvalidPinId};
    PinId       out_pin_{InvalidPinId};
    uint8_t     input_width_{1};
    uint8_t     output_width_{8};
    std::string extension_type_{"zero"};
};

} // namespace logicpp::core
