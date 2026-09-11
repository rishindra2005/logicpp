#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <variant>
#include "logicpp/core/netlist.hpp"
#include "logicpp/core/event_queue.hpp"

namespace logicpp::core {

class SimulationEngine;

// Base Component Properties
using PropertyValue = std::variant<int64_t, uint64_t, double, bool, std::string>;

class Component {
public:
    virtual ~Component() = default;

    // Component Identity
    [[nodiscard]] ComponentId id() const noexcept { return id_; }
    [[nodiscard]] std::string_view type_name() const noexcept { return type_name_; }
    [[nodiscard]] const std::string& instance_name() const noexcept { return instance_name_; }
    void set_instance_name(std::string name) { instance_name_ = std::move(name); }

    // Pin & Port Queries
    [[nodiscard]] size_t pin_count() const noexcept { return pin_ids_.size(); }
    [[nodiscard]] PinId pin_id(size_t index) const { return pin_ids_.at(index); }
    [[nodiscard]] const std::vector<PinId>& pins() const noexcept { return pin_ids_; }

    [[nodiscard]] size_t port_count() const noexcept { return ports_.size(); }
    [[nodiscard]] const Port& port(size_t index) const { return ports_.at(index); }
    [[nodiscard]] const std::vector<Port>& ports() const noexcept { return ports_; }
    [[nodiscard]] const Port* find_port(std::string_view name) const noexcept {
        for (const auto& p : ports_) {
            if (p.name == name) return &p;
        }
        return nullptr;
    }

    // Simulation Lifecycle
    virtual void reset(SimulationEngine& sim) = 0;
    virtual void evaluate(SimulationEngine& sim) = 0;
    virtual void commit(SimulationEngine& sim) = 0;

    // Property Configuration
    void set_property(std::string key, PropertyValue value) {
        properties_[std::move(key)] = std::move(value);
    }

    [[nodiscard]] const PropertyValue* get_property(std::string_view key) const noexcept {
        auto it = properties_.find(std::string(key));
        return (it != properties_.end()) ? &it->second : nullptr;
    }

    // Delay modeling
    [[nodiscard]] uint64_t propagation_delay() const noexcept { return propagation_delay_; }
    void set_propagation_delay(uint64_t delay) noexcept { propagation_delay_ = delay; }

    [[nodiscard]] DelayModel delay_model() const noexcept { return delay_model_; }
    void set_delay_model(DelayModel model) noexcept { delay_model_ = model; }

protected:
    Component(ComponentId id, std::string type_name, std::string instance_name = "")
        : id_(id), type_name_(std::move(type_name)), instance_name_(std::move(instance_name)) {}

    // Port declaration helper for derived classes
    PinId add_port(Netlist& netlist, std::string name, PinDirection dir,
                   uint8_t bit_width = 1, bool inverted = false) {
        uint16_t pin_idx = static_cast<uint16_t>(pin_ids_.size());
        PinId pid = netlist.allocate_pin(id_, pin_idx, dir, bit_width, name, inverted);
        pin_ids_.push_back(pid);
        ports_.push_back(Port{
            .name = std::move(name),
            .direction = dir,
            .bit_width = bit_width,
            .pin_id = pid,
            .is_inverted = inverted
        });
        return pid;
    }

    ComponentId id_{InvalidComponentId};
    std::string type_name_;
    std::string instance_name_;
    std::vector<PinId> pin_ids_;
    std::vector<Port> ports_;
    std::unordered_map<std::string, PropertyValue> properties_;
    uint64_t propagation_delay_{0};
    DelayModel delay_model_{DelayModel::Inertial};
};

using PropertyMap = std::unordered_map<std::string, PropertyValue>;

// Component Factory Registry
class ComponentRegistry {
public:
    using FactoryFunc = std::function<std::unique_ptr<Component>(ComponentId, Netlist&)>;
    using ConfiguredFactoryFunc = std::function<std::unique_ptr<Component>(
        ComponentId, Netlist&, const PropertyMap&)>;

    static ComponentRegistry& instance() {
        static ComponentRegistry reg;
        return reg;
    }

    void register_factory(std::string type_name, FactoryFunc factory) {
        factories_[type_name] = [f = std::move(factory)](ComponentId id, Netlist& netlist, const PropertyMap&) {
            return f(id, netlist);
        };
    }

    void register_configured_factory(std::string type_name, ConfiguredFactoryFunc factory) {
        factories_[std::move(type_name)] = std::move(factory);
    }

    [[nodiscard]] std::unique_ptr<Component> create(const std::string& type_name,
                                                    ComponentId id, Netlist& netlist,
                                                    const PropertyMap& properties = {}) const {
        auto it = factories_.find(type_name);
        if (it != factories_.end()) {
            auto comp = it->second(id, netlist, properties);
            if (comp) {
                for (const auto& [k, v] : properties) {
                    comp->set_property(k, v);
                }
            }
            return comp;
        }
        return nullptr;
    }

    [[nodiscard]] bool is_registered(const std::string& type_name) const noexcept {
        return factories_.contains(type_name);
    }

    [[nodiscard]] std::vector<std::string> registered_types() const {
        std::vector<std::string> types;
        types.reserve(factories_.size());
        for (const auto& [name, _] : factories_) {
            types.push_back(name);
        }
        return types;
    }

    void clear() {
        factories_.clear();
    }

private:
    ComponentRegistry() = default;
    std::unordered_map<std::string, ConfiguredFactoryFunc> factories_;
};

using ComponentFactory = ComponentRegistry::FactoryFunc;
using ConfiguredComponentFactory = ComponentRegistry::ConfiguredFactoryFunc;

} // namespace logicpp::core

namespace logicpp {
    using PinDirection      = core::PinDirection;
    using Pin               = core::Pin;
    using Port              = core::Port;
    using PropertyValue     = core::PropertyValue;
    using PropertyMap       = core::PropertyMap;
    using Component         = core::Component;
    using ComponentFactory  = core::ComponentFactory;
    using ComponentRegistry = core::ComponentRegistry;
    using ConfiguredComponentFactory = core::ConfiguredComponentFactory;
    using core::to_string;
} // namespace logicpp


