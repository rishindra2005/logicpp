#pragma once

#include "logicpp/core/component.hpp"

namespace logicpp::core {

void register_wiring_components(ComponentRegistry& reg);
void register_gate_components(ComponentRegistry& reg);
void register_plexer_components(ComponentRegistry& reg);
void register_arithmetic_components(ComponentRegistry& reg);
void register_sequential_components(ComponentRegistry& reg);
void register_memory_components(ComponentRegistry& reg);
void register_io_display_components(ComponentRegistry& reg);
void register_microarch_components(ComponentRegistry& reg);

void register_all_components(ComponentRegistry& reg);

} // namespace logicpp::core
