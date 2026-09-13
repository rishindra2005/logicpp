#pragma once

#include <QGraphicsObject>
#include <QString>
#include <QPointF>
#include <vector>
#include <unordered_map>
#include "logicpp/core/types.hpp"
#include "logicpp/core/netlist.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"

namespace logicpp::core {
class Component;
}

namespace logicpp::gui {

struct PinTerminal {
    uint16_t pin_index{0};
    QString name;
    core::PinDirection direction{core::PinDirection::Input};
    QPointF rel_pos; // Relative to item origin, strictly 10px-aligned
    uint8_t bit_width{1};
    bool is_inverted{false};
};

class ComponentItem : public QGraphicsObject {
    Q_OBJECT

public:
    ComponentItem(uint32_t id, const QString& type_name, const QString& name = "",
                  QGraphicsItem* parent = nullptr);
    ~ComponentItem() override = default;

    enum { Type = ComponentItemType };
    [[nodiscard]] int type() const override { return Type; }

    [[nodiscard]] uint32_t componentId() const noexcept { return component_id_; }
    void setComponentId(uint32_t id) noexcept { component_id_ = id; }

    [[nodiscard]] const QString& typeName() const noexcept { return type_name_; }
    [[nodiscard]] const QString& instanceName() const noexcept { return instance_name_; }
    void setInstanceName(const QString& name);

    [[nodiscard]] int rotationAngle() const noexcept { return rotation_deg_; }
    void setRotationAngle(int degrees); // Snaps to 0, 90, 180, 270

    // Properties
    [[nodiscard]] const std::unordered_map<std::string, std::string>& properties() const noexcept {
        return properties_;
    }
    void setProperty(const std::string& key, const std::string& val);
    [[nodiscard]] QString getProperty(const std::string& key, const QString& default_val = "") const;

    // Pin Terminals
    [[nodiscard]] const std::vector<PinTerminal>& pins() const noexcept { return pins_; }
    void addPin(uint16_t pin_idx, const QString& name, core::PinDirection dir,
                const QPointF& rel_pos, uint8_t bit_width = 1, bool inverted = false);
    void clearPins();
    void setPinRelPos(uint16_t pin_idx, const QPointF& rel_pos);

    [[nodiscard]] QPointF pinScenePos(uint16_t pin_idx) const;
    [[nodiscard]] QPointF pinRelPos(uint16_t pin_idx) const;
    [[nodiscard]] int findPinAtScenePos(const QPointF& scene_pos, qreal tolerance = 6.0) const;

    // Simulation / Visual State
    void setDisplayState(const core::LogicVector& state);
    [[nodiscard]] const core::LogicVector& displayState() const noexcept { return display_state_; }

    void setActive(bool active);
    [[nodiscard]] bool isActive() const noexcept { return is_active_; }
    void toggleActive();

    void setHoveredPin(int pin_idx);
    [[nodiscard]] int hoveredPin() const noexcept { return hovered_pin_; }

    // QGraphicsItem Interface
    [[nodiscard]] QRectF boundingRect() const override;
    [[nodiscard]] QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    void updateDefaultPins();
    void initializeDefaultProperties();

signals:
    void componentMoved(ComponentItem* item);
    void componentMovedWithDelta(ComponentItem* item, const QPointF& delta);
    void componentModified(ComponentItem* item);

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    uint32_t component_id_{0};
    QString type_name_;
    QString instance_name_;
    int rotation_deg_{0};
    std::unordered_map<std::string, std::string> properties_;
    std::vector<PinTerminal> pins_;
    core::LogicVector display_state_;
    bool is_active_{false};
    QRectF body_rect_{-20, -20, 40, 40};
    int hovered_pin_{-1};
    QPointF last_pos_{0, 0};

    void setupGeometry();
    QPointF rotatePoint(const QPointF& pt) const;
};

} // namespace logicpp::gui
