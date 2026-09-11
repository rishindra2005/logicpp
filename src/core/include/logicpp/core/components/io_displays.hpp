#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <optional>
#include "logicpp/core/component.hpp"
#include "logicpp/core/engine.hpp"

namespace logicpp::core {

// ============================================================================
// PushButton
// ============================================================================
class PushButton : public Component {
public:
    PushButton(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void press(SimulationEngine& sim);
    void release(SimulationEngine& sim);
    void set_pressed(bool pressed, SimulationEngine& sim);
    [[nodiscard]] bool is_pressed() const noexcept { return pressed_; }

private:
    void sync_properties();

    PinId out_pin_{InvalidPinId};
    bool  pressed_{false};
    bool  active_high_{true};
    bool  high_z_when_released_{false};
};

// ============================================================================
// ToggleSwitch
// ============================================================================
class ToggleSwitch : public Component {
public:
    ToggleSwitch(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void toggle(SimulationEngine& sim);
    void set_state(bool state, SimulationEngine& sim);
    [[nodiscard]] bool state() const noexcept { return state_; }

private:
    void sync_properties();

    PinId out_pin_{InvalidPinId};
    bool  state_{false};
    bool  high_z_when_off_{false};
    bool  inverted_{false};
};

// ============================================================================
// DipSwitch
// ============================================================================
class DipSwitch : public Component {
public:
    DipSwitch(ComponentId id, Netlist& netlist, uint8_t width = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    void set_value(uint64_t val, SimulationEngine& sim);
    [[nodiscard]] uint64_t value() const noexcept { return value_; }
    void toggle_switch(uint8_t index, SimulationEngine& sim);
    void set_switch(uint8_t index, bool on, SimulationEngine& sim);
    [[nodiscard]] bool get_switch(uint8_t index) const noexcept;
    [[nodiscard]] uint8_t width() const noexcept { return width_; }

private:
    void sync_properties();

    PinId    out_pin_{InvalidPinId};
    uint8_t  width_{8};
    uint64_t value_{0};
    bool     high_z_when_off_{false};
};

// ============================================================================
// Led
// ============================================================================
enum class VisualLedState : uint8_t {
    Off     = 0,
    On      = 1,
    HighZ   = 2,
    Unknown = 3
};

class Led : public Component {
public:
    Led(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] VisualLedState visual_state() const noexcept;
    [[nodiscard]] bool is_lit() const noexcept;
    [[nodiscard]] Logic4 current_logic() const noexcept { return last_val_; }
    [[nodiscard]] const std::string& color() const noexcept { return color_; }

private:
    void sync_properties();

    PinId       in_pin_{InvalidPinId};
    bool        active_high_{true};
    std::string color_{"Red"};
    Logic4      last_val_{Logic4::Z};
};

// ============================================================================
// SevenSegmentDisplay
// ============================================================================
class SevenSegmentDisplay : public Component {
public:
    SevenSegmentDisplay(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] bool is_segment_on(uint8_t seg_idx) const noexcept; // 0=a..6=g, 7=dp
    [[nodiscard]] uint8_t active_mask() const noexcept { return active_mask_; }
    [[nodiscard]] std::optional<char> decode_numeral() const noexcept;
    [[nodiscard]] bool common_anode() const noexcept { return common_anode_; }

private:
    void sync_properties();

    std::array<PinId, 8> seg_pins_{};
    bool                 common_anode_{false};
    uint8_t              active_mask_{0};
};

// ============================================================================
// HexDigitDisplay
// ============================================================================
class HexDigitDisplay : public Component {
public:
    HexDigitDisplay(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] char displayed_char() const noexcept { return displayed_char_; }
    [[nodiscard]] uint8_t segment_bits() const noexcept { return segment_bits_; }
    [[nodiscard]] bool dp_on() const noexcept { return dp_on_; }

private:
    PinId   in_pin_{InvalidPinId};
    PinId   dp_pin_{InvalidPinId};
    char    displayed_char_{'0'};
    uint8_t segment_bits_{0x3F};
    bool    dp_on_{false};
};

// ============================================================================
// DotMatrixDisplay
// ============================================================================
class DotMatrixDisplay : public Component {
public:
    DotMatrixDisplay(ComponentId id, Netlist& netlist, uint8_t rows = 8, uint8_t cols = 8);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] bool is_dot_on(uint8_t row, uint8_t col) const noexcept;
    [[nodiscard]] uint64_t row_bitmask(uint8_t row) const noexcept;
    [[nodiscard]] uint8_t rows() const noexcept { return rows_; }
    [[nodiscard]] uint8_t cols() const noexcept { return cols_; }

private:
    void sync_properties();

    PinId                 row_pin_{InvalidPinId};
    PinId                 col_pin_{InvalidPinId};
    uint8_t               rows_{8};
    uint8_t               cols_{8};
    bool                  row_active_low_{false};
    bool                  col_active_low_{false};
    std::vector<uint32_t> frame_buffer_;
};

// ============================================================================
// TtyTerminal
// ============================================================================
class TtyTerminal : public Component {
public:
    TtyTerminal(ComponentId id, Netlist& netlist);

    void reset(SimulationEngine& sim) override;
    void evaluate(SimulationEngine& sim) override;
    void commit(SimulationEngine&) override {}

    [[nodiscard]] std::string_view buffer_text() const noexcept { return text_buffer_; }
    void clear_buffer() noexcept { text_buffer_.clear(); }

private:
    void sync_properties();

    PinId       clk_pin_{InvalidPinId};
    PinId       data_pin_{InvalidPinId};
    PinId       clear_pin_{InvalidPinId};
    PinId       ready_pin_{InvalidPinId};
    size_t      buffer_capacity_{1024};
    bool        auto_newline_cr_{true};
    std::string text_buffer_;
    Logic4      prev_clk_{Logic4::Zero};
};

} // namespace logicpp::core
