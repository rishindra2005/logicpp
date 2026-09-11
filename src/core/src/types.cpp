#include "logicpp/core/types.hpp"

namespace logicpp::core {

// Explicit sanity checks and instantiations to ensure ABI layout and invariant
static_assert(sizeof(LogicVector) == 32, "LogicVector size must be exactly 32 bytes");
static_assert(std::is_trivially_copyable_v<LogicVector>, "LogicVector must be trivially copyable");

} // namespace logicpp::core
