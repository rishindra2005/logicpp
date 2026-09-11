#pragma once

#include <QGraphicsItem>
#include <QColor>
#include <QPen>
#include <QPainterPath>
#include <vector>
#include <string>
#include <QString>
#include "logicpp/core/types.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"

namespace logicpp::gui {

struct GraphicWireSegment {
    QPointF start;
    QPointF end;

    bool operator==(const GraphicWireSegment& other) const noexcept {
        return (start == other.start && end == other.end) ||
               (start == other.end && end == other.start);
    }
};

class WireItem : public QGraphicsItem {
public:
    explicit WireItem(uint32_t net_id = 0, const QString& net_name = "",
                      uint8_t bit_width = 1, QGraphicsItem* parent = nullptr);
    ~WireItem() override = default;

    enum { Type = WireItemType };
    [[nodiscard]] int type() const override { return Type; }

    [[nodiscard]] QRectF boundingRect() const override;
    [[nodiscard]] QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    [[nodiscard]] uint32_t netId() const noexcept { return net_id_; }
    void setNetId(uint32_t id) noexcept { net_id_ = id; }

    [[nodiscard]] const QString& netName() const noexcept { return net_name_; }
    void setNetName(const QString& name) { net_name_ = name; }

    [[nodiscard]] uint8_t bitWidth() const noexcept { return bit_width_; }
    void setBitWidth(uint8_t width);

    [[nodiscard]] const core::LogicVector& currentValue() const noexcept { return current_value_; }
    void updateState(const core::LogicVector& val);
    void updateState(const std::string& val_str);

    [[nodiscard]] bool isUninitialized() const noexcept { return is_uninitialized_; }
    void setUninitialized(bool u) noexcept { is_uninitialized_ = u; }

    [[nodiscard]] QColor computeWireColor() const noexcept;
    [[nodiscard]] qreal penWidth() const noexcept;

    // Segments API
    [[nodiscard]] const std::vector<GraphicWireSegment>& segments() const noexcept { return segments_; }
    void addSegment(const QPointF& start, const QPointF& end);
    void addSegment(const GraphicWireSegment& seg);
    void setSegments(const std::vector<GraphicWireSegment>& segs);
    void clearSegments();

    [[nodiscard]] bool containsCoordinate(const QPointF& pt, qreal tolerance = 5.0) const;
    [[nodiscard]] int findSegmentIndex(const QPointF& pt, qreal tolerance = 5.0) const;
    bool splitSegmentAt(const QPointF& pt);

private:
    uint32_t net_id_{0};
    QString net_name_;
    uint8_t bit_width_{1};
    core::LogicVector current_value_;
    bool is_uninitialized_{false};
    std::vector<GraphicWireSegment> segments_;
    QColor color_{"#006400"};
};

} // namespace logicpp::gui
