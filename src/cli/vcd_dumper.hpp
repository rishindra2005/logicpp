#pragma once

#include <string>
#include <string_view>
#include <fstream>
#include <unordered_map>
#include "logicpp/core/listener.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/types.hpp"

namespace logicpp::cli {

class VcdDumper : public core::ISimulationListener {
public:
    VcdDumper() = default;
    ~VcdDumper() override;

    bool open(const std::string& filepath, const core::Netlist& netlist, std::string_view timescale = "1ns");
    void close();
    [[nodiscard]] bool is_open() const noexcept { return is_open_; }

    // ISimulationListener callbacks
    void on_net_state_changed(core::NetId net_id, const core::LogicVector& new_value) override;
    void on_time_advanced(core::SimTime new_time, core::DeltaCycle delta) override;
    void on_step_finished(core::SimTime current_time) override;

    // Helper: generate unique base-94 ASCII token
    static std::string generate_identifier(size_t index);

private:
    std::ofstream file_;
    core::SimTime last_time_{0};
    bool is_open_{false};
    std::unordered_map<core::NetId, std::string> net_identifiers_;
    std::unordered_map<core::NetId, uint8_t> net_widths_;
};

} // namespace logicpp::cli
