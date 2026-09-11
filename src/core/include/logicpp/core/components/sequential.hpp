#pragma once

#include <cstdint>
#include <string>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// DFlipFlop
// ============================================================================
class DFlipFlop : public Component {
public:
    DFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] Logic4 current_q() const noexcept { return current_q_; }

private:
    void sync_properties();

    PinId   clk_pin_{InvalidPinId};
    PinId   d_pin_{InvalidPinId};
    PinId   en_pin_{InvalidPinId};
    PinId   q_pin_{InvalidPinId};
    PinId   qn_pin_{InvalidPinId};
    PinId   rst_pin_{InvalidPinId};
    PinId   set_pin_{InvalidPinId};

    bool    rising_edge_{true};
    Logic4  prev_clk_{Logic4::Zero};
    Logic4  current_q_{Logic4::Zero};
    Logic4  next_q_{Logic4::Zero};
};

// ============================================================================
// TFlipFlop
// ============================================================================
class TFlipFlop : public Component {
public:
    TFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] Logic4 current_q() const noexcept { return current_q_; }

private:
    void sync_properties();

    PinId   clk_pin_{InvalidPinId};
    PinId   t_pin_{InvalidPinId};
    PinId   en_pin_{InvalidPinId};
    PinId   q_pin_{InvalidPinId};
    PinId   qn_pin_{InvalidPinId};
    PinId   rst_pin_{InvalidPinId};
    PinId   set_pin_{InvalidPinId};

    bool    rising_edge_{true};
    Logic4  prev_clk_{Logic4::Zero};
    Logic4  current_q_{Logic4::Zero};
    Logic4  next_q_{Logic4::Zero};
};

// ============================================================================
// JKFlipFlop
// ============================================================================
class JKFlipFlop : public Component {
public:
    JKFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] Logic4 current_q() const noexcept { return current_q_; }

private:
    void sync_properties();

    PinId   clk_pin_{InvalidPinId};
    PinId   j_pin_{InvalidPinId};
    PinId   k_pin_{InvalidPinId};
    PinId   en_pin_{InvalidPinId};
    PinId   q_pin_{InvalidPinId};
    PinId   qn_pin_{InvalidPinId};
    PinId   rst_pin_{InvalidPinId};
    PinId   set_pin_{InvalidPinId};

    bool    rising_edge_{true};
    Logic4  prev_clk_{Logic4::Zero};
    Logic4  current_q_{Logic4::Zero};
    Logic4  next_q_{Logic4::Zero};
};

// ============================================================================
// SRFlipFlop
// ============================================================================
class SRFlipFlop : public Component {
public:
    SRFlipFlop(ComponentId id, Netlist& netlist, bool rising_edge = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] Logic4 current_q() const noexcept { return current_q_; }

private:
    void sync_properties();

    PinId   clk_pin_{InvalidPinId};
    PinId   s_pin_{InvalidPinId};
    PinId   r_pin_{InvalidPinId};
    PinId   en_pin_{InvalidPinId};
    PinId   q_pin_{InvalidPinId};
    PinId   qn_pin_{InvalidPinId};
    PinId   rst_pin_{InvalidPinId};
    PinId   set_pin_{InvalidPinId};

    bool    rising_edge_{true};
    Logic4  prev_clk_{Logic4::Zero};
    Logic4  current_q_{Logic4::Zero};
    Logic4  next_q_{Logic4::Zero};
};

// ============================================================================
// Register (MultiBitRegister)
// ============================================================================
class Register : public Component {
public:
    Register(ComponentId id, Netlist& netlist, uint8_t width = 8, bool async_clear = true);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] const LogicVector& current_q() const noexcept { return current_q_; }

private:
    void sync_properties();

    PinId       clk_pin_{InvalidPinId};
    PinId       d_pin_{InvalidPinId};
    PinId       q_pin_{InvalidPinId};
    PinId       load_pin_{InvalidPinId};
    PinId       clear_pin_{InvalidPinId};

    uint8_t     width_{8};
    bool        async_clear_{true};
    Logic4      prev_clk_{Logic4::Zero};
    LogicVector current_q_{8, Logic4::Zero};
    LogicVector next_q_{8, Logic4::Zero};
};

// ============================================================================
// ShiftRegister
// ============================================================================
class ShiftRegister : public Component {
public:
    enum class Direction : uint8_t {
        Left = 0,
        Right = 1
    };

    ShiftRegister(ComponentId id, Netlist& netlist, uint8_t width = 8,
                  Direction dir = Direction::Left);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] Direction direction() const noexcept { return dir_; }
    [[nodiscard]] const LogicVector& current_state() const noexcept { return current_state_; }

private:
    void sync_properties();

    PinId       clk_pin_{InvalidPinId};
    PinId       sin_pin_{InvalidPinId};
    PinId       pout_pin_{InvalidPinId};
    PinId       sout_pin_{InvalidPinId};
    PinId       din_pin_{InvalidPinId};
    PinId       load_pin_{InvalidPinId};
    PinId       en_pin_{InvalidPinId};

    uint8_t     width_{8};
    Direction   dir_{Direction::Left};
    Logic4      prev_clk_{Logic4::Zero};
    LogicVector current_state_{8, Logic4::Zero};
    LogicVector next_state_{8, Logic4::Zero};
};

// ============================================================================
// BinaryCounter
// ============================================================================
class BinaryCounter : public Component {
public:
    enum class Direction : uint8_t {
        Up = 0,
        Down = 1
    };

    BinaryCounter(ComponentId id, Netlist& netlist, uint8_t width = 8,
                  Direction dir = Direction::Up);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine& sim) override;

    [[nodiscard]] uint8_t width() const noexcept { return width_; }
    [[nodiscard]] uint64_t count() const noexcept { return count_; }

private:
    void sync_properties();

    PinId     clk_pin_{InvalidPinId};
    PinId     reset_pin_{InvalidPinId};
    PinId     en_pin_{InvalidPinId};
    PinId     count_pin_{InvalidPinId};
    PinId     rco_pin_{InvalidPinId};
    PinId     up_down_pin_{InvalidPinId};
    PinId     load_pin_{InvalidPinId};
    PinId     din_pin_{InvalidPinId};

    uint8_t   width_{8};
    Direction dir_{Direction::Up};
    Logic4    prev_clk_{Logic4::Zero};
    uint64_t  count_{0};
    uint64_t  next_count_{0};
    bool      rco_{false};
};

} // namespace logicpp::core
