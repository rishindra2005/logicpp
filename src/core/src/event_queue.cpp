#include "logicpp/core/event_queue.hpp"

namespace logicpp::core {

// Explicit compilation unit for EventQueue
static_assert(sizeof(EventKey) == 24, "EventKey size invariant");

} // namespace logicpp::core
