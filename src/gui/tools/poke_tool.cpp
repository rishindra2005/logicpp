#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/dialogs/memory_hex_editor_dialog.hpp"
#include "logicpp/core/components/memory.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include <QGraphicsView>
#include <QToolTip>
#include <iostream>

namespace logicpp::gui {

static core::LogicVector parse_value_string(const QString& str, uint8_t default_width = 1) {
    QString s = str.trimmed();
    if (s == "1") {
        return core::LogicVector(default_width, core::Logic4::One);
    }
    if (s == "0") {
        return core::LogicVector(default_width, core::Logic4::Zero);
    }
    if (s.startsWith("0x", Qt::CaseInsensitive)) {
        bool ok = false;
        uint64_t val = s.mid(2).toULongLong(&ok, 16);
        if (ok) {
            uint8_t w = std::max<uint8_t>(default_width, static_cast<uint8_t>((s.length() - 2) * 4));
            return core::LogicVector::from_uint64(w, val);
        }
    }
    if (s.startsWith("'b", Qt::CaseInsensitive)) {
        auto opt = core::LogicVector::from_string(s.mid(2).toStdString());
        if (opt) return *opt;
    }
    auto opt = core::LogicVector::from_string(s.toStdString());
    if (opt) return *opt;
    return core::LogicVector(default_width, core::Logic4::Zero);
}

PokeTool::PokeTool(SchematicScene* scene, adapter::SimulationController* controller)
    : scene_(scene), controller_(controller) {}

void PokeTool::activate() {
    if (scene_ && !scene_->views().empty()) {
        scene_->views().front()->setCursor(Qt::PointingHandCursor);
    }
}

void PokeTool::deactivate() {
    if (active_pressed_button_) {
        poke(active_pressed_button_, "0");
        active_pressed_button_ = nullptr;
    }
    if (scene_ && !scene_->views().empty()) {
        scene_->views().front()->setCursor(Qt::ArrowCursor);
    }
}

void PokeTool::mousePress(QGraphicsSceneMouseEvent* event) {
    if (!scene_) return;

    auto items = scene_->items(event->scenePos());
    for (auto* it : items) {
        if (it->type() == ComponentItemType) {
            auto* comp = static_cast<ComponentItem*>(it);
            if (comp->typeName() == "ToggleSwitch" || comp->typeName() == "InputPin") {
                // Invert state
                bool is_high = (comp->displayState().width() > 0 &&
                                comp->displayState().get_bit(0) == core::Logic4::One);
                poke(comp, is_high ? "0" : "1");
                event->accept();
                return;
            } else if (comp->typeName() == "PushButton") {
                poke(comp, "1");
                active_pressed_button_ = comp;
                event->accept();
                return;
            }
        } else if (it->type() == WireItemType) {
            auto* wire = static_cast<WireItem*>(it);
            // Show HUD / Tooltip
            QString info = QString("Net: %1\nWidth: %2 bits\nValue: %3")
                               .arg(wire->netName())
                               .arg(wire->bitWidth())
                               .arg(QString::fromStdString(wire->currentValue().to_string()));
            QToolTip::showText(event->screenPos(), info);
            event->accept();
            return;
        }
    }
}

void PokeTool::mouseMove(QGraphicsSceneMouseEvent* event) {
    if (!scene_) return;

    auto items = scene_->items(event->scenePos());
    for (auto* it : items) {
        if (it->type() == WireItemType) {
            auto* wire = static_cast<WireItem*>(it);
            QString info = QString("Net: %1 | Val: %2")
                               .arg(wire->netName())
                               .arg(QString::fromStdString(wire->currentValue().to_string()));
            QToolTip::showText(event->screenPos(), info);
            return;
        }
    }
}

void PokeTool::mouseRelease(QGraphicsSceneMouseEvent* event) {
    if (active_pressed_button_) {
        poke(active_pressed_button_, "0");
        active_pressed_button_ = nullptr;
        event->accept();
    }
}

void PokeTool::mouseDoubleClick(QGraphicsSceneMouseEvent* event) {
    if (!scene_ || !event) return;

    auto items = scene_->items(event->scenePos());
    for (auto* it : items) {
        if (it->type() == ComponentItemType) {
            auto* comp = static_cast<ComponentItem*>(it);
            if (comp->typeName() == "RAM" || comp->typeName() == "ROM") {
                openMemoryEditor(comp);
                event->accept();
                return;
            }
        }
    }
}

MemoryHexEditorDialog* PokeTool::createMemoryEditor(ComponentItem* comp, QWidget* parent) {
    if (!comp) return nullptr;
    auto* dialog = new MemoryHexEditorDialog(parent);

    // Read initial data from simulation component
    core::Component* core_comp = nullptr;
    if (scene_) {
        core_comp = scene_->netlist().get_component(comp->componentId());
    } else if (controller_ && controller_->engine()) {
        core_comp = controller_->engine()->netlist().get_component(comp->componentId());
    }

    auto* ram = dynamic_cast<core::RAM*>(core_comp);
    auto* rom = dynamic_cast<core::ROM*>(core_comp);

    size_t mem_size = 256;
    std::vector<uint8_t> data;
    if (ram) {
        mem_size = 1ULL << std::min<uint8_t>(ram->address_width(), 16);
        data.resize(mem_size, 0);
        for (size_t i = 0; i < mem_size; ++i) {
            data[i] = static_cast<uint8_t>(ram->read(i).to_uint64().value_or(0));
        }
    } else if (rom) {
        mem_size = 1ULL << std::min<uint8_t>(rom->address_width(), 16);
        data.resize(mem_size, 0);
        for (size_t i = 0; i < mem_size; ++i) {
            data[i] = static_cast<uint8_t>(rom->get_data(i).to_uint64().value_or(0));
        }
    } else {
        data.resize(256, 0);
    }

    dialog->setMemoryData(data);

    QObject::connect(dialog, &MemoryHexEditorDialog::memoryApplied, comp, [comp, ram, rom, mem_size](const std::vector<uint8_t>& applied_data) {
        if (ram) {
            for (size_t i = 0; i < applied_data.size() && i < mem_size; ++i) {
                ram->write(i, core::LogicVector::from_uint64(ram->data_width(), applied_data[i]));
            }
        } else if (rom) {
            for (size_t i = 0; i < applied_data.size() && i < mem_size; ++i) {
                rom->set_data(i, core::LogicVector::from_uint64(rom->data_width(), applied_data[i]));
            }
        }
        emit comp->componentModified(comp);
    });

    return dialog;
}

void PokeTool::openMemoryEditor(ComponentItem* comp, QWidget* parent) {
    if (!parent && scene_ && !scene_->views().empty()) {
        parent = scene_->views().front();
    }
    auto* dialog = createMemoryEditor(comp, parent);
    if (dialog) {
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
    }
}

void PokeTool::keyPress(QKeyEvent*) {}

bool PokeTool::poke(ComponentItem* comp, const QString& value_str) {
    if (!comp) return false;

    uint8_t w = 1;
    if (!comp->pins().empty()) {
        w = comp->pins().front().bit_width;
    }

    core::LogicVector val = parse_value_string(value_str, w);
    comp->setDisplayState(val);

    if (comp->typeName() == "ToggleSwitch" || comp->typeName() == "PushButton" || comp->typeName() == "InputPin") {
        comp->setActive(val.width() > 0 && val.get_bit(0) == core::Logic4::One);
    }

    if (controller_ && controller_->engine()) {
        auto* core_comp = controller_->engine()->netlist().get_component(comp->componentId());
        if (core_comp && core_comp->pin_count() > 0) {
            core::PinId pid = core_comp->pin_id(0);
            controller_->pokePin(pid, val);
        }
    } else if (scene_) {
        auto* core_comp = scene_->netlist().get_component(comp->componentId());
        if (core_comp && core_comp->pin_count() > 0) {
            core::PinId pid = core_comp->pin_id(0);
            if (scene_->engine()) {
                scene_->engine()->poke_pin(pid, val);
            }
        }
    }

    return true;
}

bool PokeTool::poke(const QString& comp_name, const QString& value_str) {
    if (!scene_) return false;
    ComponentItem* comp = scene_->findComponentByName(comp_name);
    if (!comp) return false;
    return poke(comp, value_str);
}

} // namespace logicpp::gui
