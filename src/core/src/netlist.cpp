#include "logicpp/core/netlist.hpp"
#include "logicpp/core/component.hpp"
#include <map>
#include <unordered_set>

namespace logicpp::core {

ComponentId Netlist::add_component(std::unique_ptr<Component> component) {
    if (!component) return InvalidComponentId;
    ComponentId id = static_cast<ComponentId>(components_.size());
    components_.push_back(std::move(component));
    return id;
}

Component* Netlist::get_component(ComponentId id) noexcept {
    if (id < components_.size() && components_[id] && components_[id]->id() == id) {
        return components_[id].get();
    }
    for (const auto& c : components_) {
        if (c && c->id() == id) return c.get();
    }
    return nullptr;
}

const Component* Netlist::get_component(ComponentId id) const noexcept {
    if (id < components_.size() && components_[id] && components_[id]->id() == id) {
        return components_[id].get();
    }
    for (const auto& c : components_) {
        if (c && c->id() == id) return c.get();
    }
    return nullptr;
}

PinId Netlist::allocate_pin(ComponentId comp_id, uint16_t index, PinDirection dir,
                           uint8_t width, std::string name, bool inverted) {
    PinId id = static_cast<PinId>(pins_.size());
    pins_.push_back(Pin{
        .id = id,
        .component_id = comp_id,
        .index_in_component = index,
        .direction = dir,
        .bit_width = width,
        .connected_net = InvalidNetId,
        .is_inverted = inverted,
        .name = std::move(name)
    });
    return id;
}

Pin* Netlist::get_pin(PinId id) noexcept {
    if (id >= pins_.size()) return nullptr;
    return &pins_[id];
}

const Pin* Netlist::get_pin(PinId id) const noexcept {
    if (id >= pins_.size()) return nullptr;
    return &pins_[id];
}

NetId Netlist::create_net(std::string name, uint8_t width, PullMode pull) {
    NetId id = static_cast<NetId>(nets_.size());
    Net net{
        .id = id,
        .name = std::move(name),
        .bit_width = width,
        .pull_mode = pull,
        .current_value = LogicVector(width, Logic4::Z),
        .toggle_count_in_tick = 0,
        .driver_pins = {},
        .reader_pins = {},
        .reader_components = {}
    };
    net.current_value.apply_pull(pull);
    nets_.push_back(std::move(net));
    return id;
}

Net* Netlist::get_net(NetId id) noexcept {
    if (id >= nets_.size()) return nullptr;
    return &nets_[id];
}

const Net* Netlist::get_net(NetId id) const noexcept {
    if (id >= nets_.size()) return nullptr;
    return &nets_[id];
}

void Netlist::connect_pin_to_net(PinId pin_id, NetId net_id) {
    if (pin_id >= pins_.size() || net_id >= nets_.size()) return;
    if (pins_[pin_id].is_adaptive) {
        pins_[pin_id].bit_width = nets_[net_id].bit_width;
    }
    pins_[pin_id].connected_net = net_id;
    Net& net = nets_[net_id];
    if (pins_[pin_id].is_driver()) {
        if (std::find(net.driver_pins.begin(), net.driver_pins.end(), pin_id) == net.driver_pins.end()) {
            net.driver_pins.push_back(pin_id);
        }
    }
    if (pins_[pin_id].is_reader()) {
        if (std::find(net.reader_pins.begin(), net.reader_pins.end(), pin_id) == net.reader_pins.end()) {
            net.reader_pins.push_back(pin_id);
        }
        ComponentId cid = pins_[pin_id].component_id;
        if (cid != InvalidComponentId &&
            std::find(net.reader_components.begin(), net.reader_components.end(), cid) == net.reader_components.end()) {
            net.reader_components.push_back(cid);
        }
    }
}

void Netlist::register_tunnel(std::string_view name, PinId pin_id) {
    if (pin_id < pins_.size()) {
        tunnels_[std::string(name)].push_back(pin_id);
    }
}

void Netlist::add_wire_segment(Point2D start, Point2D end, uint8_t bit_width) {
    wire_segments_.push_back(WireSegment{start, end, bit_width});
}

void Netlist::attach_pin_to_coordinate(PinId pin_id, Point2D coord) {
    if (pin_id < pins_.size()) {
        pin_coordinates_[coord].push_back(pin_id);
    }
}

ElaborationResult Netlist::elaborate() {
    ElaborationResult result;
    result.success = true;

    // Collect all unique coordinates
    std::unordered_map<Point2D, size_t, Point2DHash> point_indices;
    auto get_point_index = [&](const Point2D& p) -> size_t {
        auto it = point_indices.find(p);
        if (it != point_indices.end()) return it->second;
        size_t idx = point_indices.size();
        point_indices[p] = idx;
        return idx;
    };

    for (const auto& [coord, _] : pin_coordinates_) {
        get_point_index(coord);
    }
    for (const auto& ws : wire_segments_) {
        get_point_index(ws.start);
        get_point_index(ws.end);
    }

    size_t num_pins = pins_.size();
    size_t num_points = point_indices.size();
    DisjointSetUnion dsu(num_pins + num_points);

    // 1. Connect pins to their coordinates
    for (const auto& [coord, p_ids] : pin_coordinates_) {
        size_t p_node = num_pins + point_indices[coord];
        for (PinId pid : p_ids) {
            dsu.unite(pid, static_cast<uint32_t>(p_node));
        }
    }

    // 2. Unify wire segment endpoints
    for (const auto& ws : wire_segments_) {
        size_t n1 = num_pins + point_indices[ws.start];
        size_t n2 = num_pins + point_indices[ws.end];
        dsu.unite(static_cast<uint32_t>(n1), static_cast<uint32_t>(n2));
    }

    // 3. Unify named tunnels
    for (const auto& [_, p_ids] : tunnels_) {
        if (p_ids.size() > 1) {
            for (size_t i = 1; i < p_ids.size(); ++i) {
                dsu.unite(p_ids[0], p_ids[i]);
            }
        }
    }

    // 4. Unify explicit pin-to-net connections
    for (const auto& net : nets_) {
        std::vector<PinId> member_pins;
        for (PinId p : net.driver_pins) member_pins.push_back(p);
        for (PinId p : net.reader_pins) member_pins.push_back(p);
        if (member_pins.size() > 1) {
            for (size_t i = 1; i < member_pins.size(); ++i) {
                dsu.unite(member_pins[0], member_pins[i]);
            }
        }
    }

    // 5. Partition pins deterministically by DSU root
    std::map<uint32_t, std::vector<PinId>> partitions;
    for (PinId pid = 0; pid < num_pins; ++pid) {
        uint32_t root = dsu.find(pid);
        partitions[root].push_back(pid);
    }

    // Clear pin arrays on all existing nets so we can rebuild connections accurately
    for (auto& net : nets_) {
        net.driver_pins.clear();
        net.reader_pins.clear();
        net.reader_components.clear();
        net.toggle_count_in_tick = 0;
    }

    for (const auto& [root, member_pins] : partitions) {
        if (member_pins.empty()) continue;

        // Adapt is_adaptive pins to non-adaptive pins in the partition
        uint8_t resolved_width = 0;
        for (PinId pid : member_pins) {
            if (!pins_[pid].is_adaptive) {
                resolved_width = pins_[pid].bit_width;
                break;
            }
        }
        if (resolved_width > 0) {
            for (PinId pid : member_pins) {
                if (pins_[pid].is_adaptive) {
                    pins_[pid].bit_width = resolved_width;
                }
            }
        }

        // Check bit width consistency
        uint8_t expected_width = pins_[member_pins[0]].bit_width;
        for (PinId pid : member_pins) {
            if (pins_[pid].bit_width != expected_width) {
                result.success = false;
                result.errors.push_back(ElaborationError{
                    .kind = ElaborationErrorKind::BitWidthMismatch,
                    .message = "Bit width mismatch: Pin " + std::to_string(member_pins[0]) +
                               " width " + std::to_string(expected_width) +
                               " vs Pin " + std::to_string(pid) + " width " +
                               std::to_string(pins_[pid].bit_width),
                    .pin_a = member_pins[0],
                    .pin_b = pid,
                    .net_id = InvalidNetId
                });
            }
        }

        // Determine stable target net ID: reuse existing net ID if already assigned
        NetId target_net_id = InvalidNetId;
        for (PinId pid : member_pins) {
            NetId nid = pins_[pid].connected_net;
            if (nid != InvalidNetId && nid < nets_.size()) {
                if (target_net_id == InvalidNetId || nid < target_net_id) {
                    target_net_id = nid;
                }
            }
        }

        // If no net existed, allocate a new one
        if (target_net_id == InvalidNetId) {
            target_net_id = create_net("net_" + std::to_string(nets_.size()), expected_width);
        }

        Net& net = nets_[target_net_id];
        net.bit_width = expected_width;

        // Connect member pins
        for (PinId pid : member_pins) {
            pins_[pid].connected_net = target_net_id;
            if (pins_[pid].is_driver()) {
                net.driver_pins.push_back(pid);
            }
            if (pins_[pid].is_reader()) {
                net.reader_pins.push_back(pid);
                ComponentId cid = pins_[pid].component_id;
                if (cid != InvalidComponentId &&
                    std::find(net.reader_components.begin(), net.reader_components.end(), cid) == net.reader_components.end()) {
                    net.reader_components.push_back(cid);
                }
            }
        }

        net.current_value = LogicVector(net.bit_width, Logic4::Z);
        net.current_value.apply_pull(net.pull_mode);
    }

    return result;
}

void Netlist::clear() {
    components_.clear();
    pins_.clear();
    nets_.clear();
    tunnels_.clear();
    wire_segments_.clear();
    pin_coordinates_.clear();
}

} // namespace logicpp::core
