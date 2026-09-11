#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <memory>
#include <optional>
#include <variant>
#include <limits>
#include <algorithm>
#include <numeric>
#include "logicpp/core/types.hpp"

namespace logicpp::core {

// Forward declarations
class Component;

// ============================================================================
// Pin & Port Definitions
// ============================================================================
enum class PinDirection : uint8_t {
    Input,
    Output,
    InOut
};

[[nodiscard]] constexpr std::string_view to_string(PinDirection dir) noexcept {
    switch (dir) {
        case PinDirection::Input:  return "Input";
        case PinDirection::Output: return "Output";
        case PinDirection::InOut:  return "InOut";
    }
    return "Unknown";
}

struct Pin {
    PinId        id{InvalidPinId};
    ComponentId  component_id{InvalidComponentId};
    uint16_t     index_in_component{0};
    PinDirection direction{PinDirection::Input};
    uint8_t      bit_width{1};
    NetId        connected_net{InvalidNetId};
    bool         is_inverted{false}; // Inversion bubble on schematic
    bool         is_adaptive{false}; // Adaptive bus width
    std::string  name;

    [[nodiscard]] constexpr bool is_driver() const noexcept {
        return direction == PinDirection::Output || direction == PinDirection::InOut;
    }

    [[nodiscard]] constexpr bool is_reader() const noexcept {
        return direction == PinDirection::Input || direction == PinDirection::InOut;
    }
};

struct Port {
    std::string  name;
    PinDirection direction{PinDirection::Input};
    uint8_t      bit_width{1};
    PinId        pin_id{InvalidPinId};
    bool         is_inverted{false};
    bool         is_adaptive{false};
};

// ============================================================================
// Net Definition
// ============================================================================
struct Net {
    NetId                    id{InvalidNetId};
    std::string              name;
    uint8_t                  bit_width{1};
    PullMode                 pull_mode{PullMode::None};
    LogicVector              current_value{1, Logic4::Z};
    uint32_t                 toggle_count_in_tick{0};

    // Elaborated fast simulation connection arrays
    std::vector<PinId>       driver_pins;         // Pins actively driving this net
    std::vector<PinId>       reader_pins;         // Pins observing this net
    std::vector<ComponentId> reader_components;   // Unique reader components to notify
};

// ============================================================================
// Disjoint Set Union (DSU) with Path Compression & Union by Rank
// ============================================================================
class DisjointSetUnion {
public:
    explicit DisjointSetUnion(size_t initial_size = 0) {
        if (initial_size > 0) {
            resize(initial_size);
        }
    }

    void resize(size_t size) {
        parent_.resize(size);
        rank_.assign(size, 0);
        std::iota(parent_.begin(), parent_.end(), 0U);
    }

    size_t add_element() {
        size_t id = parent_.size();
        parent_.push_back(static_cast<uint32_t>(id));
        rank_.push_back(0);
        return id;
    }

    [[nodiscard]] uint32_t find(uint32_t x) noexcept {
        if (x >= parent_.size()) return x;
        if (parent_[x] == x) return x;
        return parent_[x] = find(parent_[x]); // Path compression
    }

    bool unite(uint32_t x, uint32_t y) noexcept {
        uint32_t root_x = find(x);
        uint32_t root_y = find(y);
        if (root_x == root_y) return false;

        // Union by rank
        if (rank_[root_x] < rank_[root_y]) {
            parent_[root_x] = root_y;
        } else if (rank_[root_x] > rank_[root_y]) {
            parent_[root_y] = root_x;
        } else {
            parent_[root_y] = root_x;
            rank_[root_x]++;
        }
        return true;
    }

    [[nodiscard]] bool connected(uint32_t x, uint32_t y) noexcept {
        return find(x) == find(y);
    }

    [[nodiscard]] size_t size() const noexcept {
        return parent_.size();
    }

private:
    std::vector<uint32_t> parent_;
    std::vector<uint8_t> rank_;
};

// ============================================================================
// Elaboration Types & Diagnostics
// ============================================================================
enum class ElaborationErrorKind : uint8_t {
    BitWidthMismatch,
    ConflictingPullResistors,
    DanglingDriver,
    InvalidPinId,
    Unknown
};

struct ElaborationError {
    ElaborationErrorKind kind{ElaborationErrorKind::Unknown};
    std::string          message;
    PinId                pin_a{InvalidPinId};
    PinId                pin_b{InvalidPinId};
    NetId                net_id{InvalidNetId};
};

struct ElaborationResult {
    bool                          success{true};
    std::vector<ElaborationError> errors;
    std::vector<std::string>      warnings;

    [[nodiscard]] bool has_errors() const noexcept { return !errors.empty(); }
    [[nodiscard]] bool has_warnings() const noexcept { return !warnings.empty(); }
};

// 2D Point for schematic wire routing junctions
struct Point2D {
    int32_t x{0};
    int32_t y{0};

    constexpr auto operator<=>(const Point2D&) const noexcept = default;
};

struct Point2DHash {
    size_t operator()(const Point2D& p) const noexcept {
        uint64_t ux = static_cast<uint32_t>(p.x);
        uint64_t uy = static_cast<uint32_t>(p.y);
        return static_cast<size_t>((ux * 73856093ULL) ^ (uy * 19349663ULL));
    }
};

struct WireSegment {
    Point2D start;
    Point2D end;
    uint8_t bit_width{1};
};

// ============================================================================
// Netlist Class
// ============================================================================
class Netlist {
public:
    Netlist() = default;
    ~Netlist() = default;

    Netlist(const Netlist&) = delete;
    Netlist& operator=(const Netlist&) = delete;
    Netlist(Netlist&&) noexcept = default;
    Netlist& operator=(Netlist&&) noexcept = default;

    // Component registration
    ComponentId add_component(std::unique_ptr<Component> component);
    [[nodiscard]] Component* get_component(ComponentId id) noexcept;
    [[nodiscard]] const Component* get_component(ComponentId id) const noexcept;
    [[nodiscard]] size_t component_count() const noexcept { return components_.size(); }
    [[nodiscard]] const std::vector<std::unique_ptr<Component>>& components() const noexcept { return components_; }

    // Pin registration & lookup
    PinId allocate_pin(ComponentId comp_id, uint16_t index, PinDirection dir,
                       uint8_t width, std::string name, bool inverted = false);
    [[nodiscard]] Pin* get_pin(PinId id) noexcept;
    [[nodiscard]] const Pin* get_pin(PinId id) const noexcept;
    [[nodiscard]] size_t pin_count() const noexcept { return pins_.size(); }
    [[nodiscard]] const std::vector<Pin>& pins() const noexcept { return pins_; }

    // Net creation & inspection
    NetId create_net(std::string name, uint8_t width = 1, PullMode pull = PullMode::None);
    [[nodiscard]] Net* get_net(NetId id) noexcept;
    [[nodiscard]] const Net* get_net(NetId id) const noexcept;
    [[nodiscard]] size_t net_count() const noexcept { return nets_.size(); }
    [[nodiscard]] const std::vector<Net>& nets() const noexcept { return nets_; }
    [[nodiscard]] std::vector<Net>& nets() noexcept { return nets_; }

    // Explicit connection
    void connect_pin_to_net(PinId pin_id, NetId net_id);

    // Schematic Elaboration Primitives
    void register_tunnel(std::string_view name, PinId pin_id);
    void add_wire_segment(Point2D start, Point2D end, uint8_t bit_width = 1);
    void attach_pin_to_coordinate(PinId pin_id, Point2D coord);

    // The Elaboration Engine: unifies wires, tunnels, and constructs simulation graph
    ElaborationResult elaborate();

    // Reset netlist state
    void clear();

private:
    std::vector<std::unique_ptr<Component>> components_;
    std::vector<Pin>                        pins_;
    std::vector<Net>                        nets_;

    // Elaboration temporary tables
    std::unordered_map<std::string, std::vector<PinId>>          tunnels_;
    std::vector<WireSegment>                                     wire_segments_;
    std::unordered_map<Point2D, std::vector<PinId>, Point2DHash> pin_coordinates_;
};

} // namespace logicpp::core

namespace logicpp {
    using Net               = core::Net;
    using DisjointSetUnion  = core::DisjointSetUnion;
    using ElaborationResult = core::ElaborationResult;
    using Netlist           = core::Netlist;
} // namespace logicpp

