#include "logicpp/gui/panels/property_inspector.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"

namespace logicpp::gui {

PropertyInspector::PropertyInspector(SchematicScene* scene, QWidget* parent)
    : QDockWidget("Property Inspector", parent), scene_(scene) {
    setObjectName("PropertyInspectorDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    container_ = new QWidget(this);
    form_layout_ = new QFormLayout(container_);
    form_layout_->setContentsMargins(8, 8, 8, 8);

    header_label_ = new QLabel("<b>No item selected</b>", container_);
    form_layout_->addRow(header_label_);

    setWidget(container_);
}

void PropertyInspector::setScene(SchematicScene* scene) {
    scene_ = scene;
    clear();
}

void PropertyInspector::clear() {
    current_item_ = nullptr;
    while (form_layout_->count() > 1) {
        auto* item = form_layout_->takeAt(1);
        if (item->widget()) delete item->widget();
        delete item;
    }
    header_label_->setText("<b>No item selected</b>");
}

void PropertyInspector::setSelectedItem(QGraphicsItem* item) {
    clear();
    current_item_ = item;
    if (!item) return;

    if (item->type() == ComponentItemType) {
        buildComponentForm(static_cast<ComponentItem*>(item));
    } else if (item->type() == WireItemType) {
        buildWireForm(static_cast<WireItem*>(item));
    }
}

void PropertyInspector::buildComponentForm(ComponentItem* comp) {
    header_label_->setText(QString("<b>Component: %1</b>").arg(comp->typeName()));

    // Name
    auto* nameEdit = new QLineEdit(comp->instanceName(), container_);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, comp](const QString& text) {
        comp->setInstanceName(text);
        emit propertyChanged(comp, "name");
    });
    form_layout_->addRow("Name:", nameEdit);

    // Position
    auto* posLabel = new QLabel(QString("(%1, %2)").arg(comp->pos().x()).arg(comp->pos().y()), container_);
    form_layout_->addRow("Position:", posLabel);

    // Rotation
    auto* rotCombo = new QComboBox(container_);
    rotCombo->addItems({"0°", "90°", "180°", "270°"});
    rotCombo->setCurrentIndex((comp->rotationAngle() / 90) % 4);
    connect(rotCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, comp](int idx) {
        comp->setRotationAngle(idx * 90);
        emit propertyChanged(comp, "rotation");
    });
    form_layout_->addRow("Rotation:", rotCombo);

    // Dynamic properties
    for (const auto& [k, v] : comp->properties()) {
        auto* propEdit = new QLineEdit(QString::fromStdString(v), container_);
        connect(propEdit, &QLineEdit::textChanged, this, [this, comp, key = k](const QString& text) {
            comp->setProperty(key, text.toStdString());
            emit propertyChanged(comp, QString::fromStdString(key));
        });
        form_layout_->addRow(QString::fromStdString(k) + ":", propEdit);
    }
}

void PropertyInspector::buildWireForm(WireItem* wire) {
    header_label_->setText(QString("<b>Net: %1</b>").arg(wire->netName()));

    // Name
    auto* nameEdit = new QLineEdit(wire->netName(), container_);
    connect(nameEdit, &QLineEdit::textChanged, this, [this, wire](const QString& text) {
        wire->setNetName(text);
        emit propertyChanged(wire, "net_name");
    });
    form_layout_->addRow("Net Name:", nameEdit);

    // Net ID
    auto* idLabel = new QLabel(QString::number(wire->netId()), container_);
    form_layout_->addRow("Net ID:", idLabel);

    // Bit Width
    auto* widthSpin = new QSpinBox(container_);
    widthSpin->setRange(1, 64);
    widthSpin->setValue(wire->bitWidth());
    connect(widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, wire](int w) {
        wire->setBitWidth(static_cast<uint8_t>(w));
        emit propertyChanged(wire, "bit_width");
    });
    form_layout_->addRow("Bit Width:", widthSpin);

    // Segments count
    auto* segsLabel = new QLabel(QString::number(wire->segments().size()), container_);
    form_layout_->addRow("Segments:", segsLabel);
}

} // namespace logicpp::gui
