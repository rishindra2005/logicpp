#include "logicpp/core/component.hpp"

namespace logicpp::core {

// Empty or static helper definitions for Component and Registry
static_assert(sizeof(ComponentId) == 4, "ComponentId must be 32-bit");

} // namespace logicpp::core
