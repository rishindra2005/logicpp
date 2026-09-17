#include "logicpp/gui/serialization/circuit_serializer.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/core/components/register_components.hpp"
#include "logicpp/core/component.hpp"

#if __has_include("logicpp/verilog/verilog_component.hpp")
#include "logicpp/verilog/verilog_component.hpp"
#endif

#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

namespace logicpp::gui {

static void ensure_components_registered() {
    static bool registered = false;
    if (!registered) {
        core::register_all_components(core::ComponentRegistry::instance());
#if __has_include("logicpp/verilog/verilog_component.hpp")
        verilog::register_verilog_component(core::ComponentRegistry::instance());
#endif
        registered = true;
    }
}

SerializationResult CircuitSerializer::saveToFile(const SchematicScene& scene, const QString& file_path) {
    QJsonObject root;
    auto res = saveToJson(scene, root);
    if (!res.success) return res;

    QFile file(file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return SerializationResult{
            .success = false,
            .error_message = "Failed to open file for writing: " + file_path.toStdString()
        };
    }

    QJsonDocument doc(root);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return SerializationResult{.success = true, .error_message = ""};
}

SerializationResult CircuitSerializer::saveToJson(const SchematicScene& scene, QJsonObject& out_root) {
    out_root["schema_version"] = "1.0";
    out_root["circuit_name"] = "logicpp_circuit";

    QJsonObject propsObj;
    propsObj["default_bus_width"] = 1;
    out_root["properties"] = propsObj;

    // Components array
    QJsonArray compsArr;
    for (auto* comp : scene.components()) {
        QJsonObject compObj;
        compObj["id"] = static_cast<int>(comp->componentId());
        compObj["type"] = comp->typeName();
        compObj["name"] = comp->instanceName();

        QJsonObject posObj;
        posObj["x"] = static_cast<int>(std::round(comp->pos().x()));
        posObj["y"] = static_cast<int>(std::round(comp->pos().y()));
        compObj["position"] = posObj;
        compObj["rotation"] = comp->rotationAngle();

        QJsonObject compProps;
        for (const auto& [k, v] : comp->properties()) {
            compProps[QString::fromStdString(k)] = QString::fromStdString(v);
        }
        compObj["properties"] = compProps;
        compsArr.append(compObj);
    }
    out_root["components"] = compsArr;

    // Wires array
    QJsonArray wiresArr;
    for (auto* wire : scene.wires()) {
        QJsonObject wireObj;
        wireObj["net_id"] = static_cast<int>(wire->netId());
        wireObj["net_name"] = wire->netName();
        wireObj["bit_width"] = static_cast<int>(wire->bitWidth());

        QJsonArray segsArr;
        for (const auto& s : wire->segments()) {
            QJsonObject sObj;
            sObj["x1"] = static_cast<int>(std::round(s.start.x()));
            sObj["y1"] = static_cast<int>(std::round(s.start.y()));
            sObj["x2"] = static_cast<int>(std::round(s.end.x()));
            sObj["y2"] = static_cast<int>(std::round(s.end.y()));
            segsArr.append(sObj);
        }
        wireObj["segments"] = segsArr;

        // Junctions
        QJsonArray juncArr;
        for (auto* dot : scene.solderDots()) {
            if (dot->netId() == wire->netId()) {
                QJsonObject jObj;
                jObj["x"] = static_cast<int>(std::round(dot->position().x()));
                jObj["y"] = static_cast<int>(std::round(dot->position().y()));
                juncArr.append(jObj);
            }
        }
        wireObj["junctions"] = juncArr;

        // Connected pins
        QJsonArray pinsArr;
        const auto* net = scene.netlist().get_net(wire->netId());
        if (net) {
            auto add_pin = [&](core::PinId pid) {
                const auto* p = scene.netlist().get_pin(pid);
                if (p) {
                    QJsonObject pObj;
                    pObj["component_id"] = static_cast<int>(p->component_id);
                    pObj["pin_index"] = static_cast<int>(p->index_in_component);
                    pinsArr.append(pObj);
                }
            };
            for (core::PinId pid : net->driver_pins) {
                add_pin(pid);
            }
            for (core::PinId pid : net->reader_pins) {
                add_pin(pid);
            }
        }
        wireObj["connected_pins"] = pinsArr;
        wiresArr.append(wireObj);
    }
    out_root["wires"] = wiresArr;

    return SerializationResult{.success = true, .error_message = ""};
}

SerializationResult CircuitSerializer::loadFromFile(SchematicScene& scene, const QString& file_path) {
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly)) {
        return SerializationResult{
            .success = false,
            .error_message = "Failed to open file for reading: " + file_path.toStdString()
        };
    }

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    file.close();

    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        return SerializationResult{
            .success = false,
            .error_message = "JSON parse error: " + parseErr.errorString().toStdString()
        };
    }

    return loadFromJson(scene, doc.object());
}

SerializationResult CircuitSerializer::loadFromJson(SchematicScene& scene, const QJsonObject& root) {
    ensure_components_registered();

    QString version = root["schema_version"].toString();
    if (version.isEmpty()) {
        version = "1.0";
    }

    scene.clearAll();

    // 1. Load components
    QJsonArray compsArr = root["components"].toArray();
    for (const auto& val : compsArr) {
        QJsonObject cObj = val.toObject();
        uint32_t id = static_cast<uint32_t>(cObj["id"].toInt());
        QString type_name = cObj["type"].toString();
        QString name = cObj["name"].toString();
        int rot = cObj["rotation"].toInt(0);

        QJsonObject posObj = cObj["position"].toObject();
        qreal x = posObj["x"].toDouble(0);
        qreal y = posObj["y"].toDouble(0);

        core::PropertyMap propMap;
        QJsonObject propsObj = cObj["properties"].toObject();
        for (auto it = propsObj.begin(); it != propsObj.end(); ++it) {
            std::string key = it.key().toStdString();
            if (it.value().isBool()) {
                propMap[key] = it.value().toBool();
            } else if (it.value().isDouble()) {
                propMap[key] = static_cast<uint64_t>(it.value().toInteger());
            } else if (it.value().isString()) {
                propMap[key] = it.value().toString().toStdString();
            }
        }

        // Create core component in netlist
        std::unique_ptr<core::Component> core_comp;
#if __has_include("logicpp/verilog/verilog_component.hpp")
        if (type_name == "VerilogComponent") {
            std::string src = propsObj["source_code"].toString().toStdString();
            core_comp = std::make_unique<verilog::VerilogComponent>(id, scene.netlist(), src);
        } else {
            core_comp = core::ComponentRegistry::instance().create(type_name.toStdString(), id, scene.netlist(), propMap);
        }
#else
        core_comp = core::ComponentRegistry::instance().create(type_name.toStdString(), id, scene.netlist(), propMap);
#endif

        if (core_comp) {
            core_comp->set_instance_name(name.toStdString());
            scene.netlist().add_component(std::move(core_comp));
        }

        // Create GUI ComponentItem
        auto* item = new ComponentItem(id, type_name, name);
        item->setPos(QPointF(x, y));
        item->setRotationAngle(rot);
        for (auto it = propsObj.begin(); it != propsObj.end(); ++it) {
            item->setProperty(it.key().toStdString(), it.value().toVariant().toString().toStdString());
        }

        scene.addComponentItem(item);

#if __has_include("logicpp/verilog/verilog_component.hpp")
        if (type_name == "VerilogComponent") {
            if (auto* vcomp = dynamic_cast<verilog::VerilogComponent*>(scene.netlist().get_component(id))) {
                item->clearPins();
                int in_idx = 0;
                int out_idx = 0;
                for (size_t i = 0; i < vcomp->ports().size(); ++i) {
                    const auto& port = vcomp->ports()[i];
                    if (port.direction == core::PinDirection::Input) {
                        qreal py = -30.0 + in_idx * 20.0;
                        item->addPin(static_cast<uint16_t>(i), QString::fromStdString(port.name), port.direction, QPointF(-60, py), port.bit_width);
                        in_idx++;
                    } else {
                        qreal py = -30.0 + out_idx * 20.0;
                        item->addPin(static_cast<uint16_t>(i), QString::fromStdString(port.name), port.direction, QPointF(60, py), port.bit_width);
                        out_idx++;
                    }
                }
            }
        }
#endif
    }

    // 2. Load wires
    QJsonArray wiresArr = root["wires"].toArray();
    for (const auto& val : wiresArr) {
        QJsonObject wObj = val.toObject();
        QString net_name = wObj["net_name"].toString();
        uint8_t bit_width = static_cast<uint8_t>(wObj["bit_width"].toInt(1));

        // Create net in core netlist
        core::NetId target_net_id = scene.netlist().create_net(net_name.toStdString(), bit_width);

        auto* wireItem = new WireItem(target_net_id, net_name, bit_width);

        // Segments
        QJsonArray segsArr = wObj["segments"].toArray();
        for (const auto& sVal : segsArr) {
            QJsonObject sObj = sVal.toObject();
            QPointF p1(sObj["x1"].toDouble(), sObj["y1"].toDouble());
            QPointF p2(sObj["x2"].toDouble(), sObj["y2"].toDouble());
            wireItem->addSegment(p1, p2);
        }

        // Split segments at junction coordinates
        QJsonArray juncArr = wObj["junctions"].toArray();
        for (const auto& jVal : juncArr) {
            QJsonObject jObj = jVal.toObject();
            QPointF jPos(jObj["x"].toDouble(), jObj["y"].toDouble());
            wireItem->splitSegmentAt(jPos);
        }

        scene.addWireItem(wireItem);
        scene.setNextNetId(std::max(scene.nextNetId(), static_cast<uint32_t>(target_net_id + 1)));

        // Connected pins
        QJsonArray pinsArr = wObj["connected_pins"].toArray();
        for (const auto& pVal : pinsArr) {
            QJsonObject pObj = pVal.toObject();
            uint32_t comp_id = static_cast<uint32_t>(pObj["component_id"].toInt());
            uint16_t pin_idx = static_cast<uint16_t>(pObj["pin_index"].toInt());

            auto* comp = scene.netlist().get_component(comp_id);
            if (comp && pin_idx < comp->pin_count() && target_net_id != core::InvalidNetId) {
                core::PinId pid = comp->pin_id(pin_idx);
                scene.netlist().connect_pin_to_net(pid, target_net_id);
            }
        }
    }

    // 3. Elaborate and reset netlist
    scene.netlist().elaborate();
    if (scene.engine()) {
        scene.engine()->elaborate();
        scene.engine()->reset();
    }

    // 4. Update solder dots
    scene.updateSolderDots();

    return SerializationResult{.success = true, .error_message = ""};
}

} // namespace logicpp::gui
