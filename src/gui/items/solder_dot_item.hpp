#pragma once

#include <QGraphicsItem>
#include <QColor>
#include <QPointF>
#include "logicpp/core/types.hpp"

namespace logicpp::gui {

enum GuiItemType {
    WireItemType = QGraphicsItem::UserType + 1,
    SolderDotItemType = QGraphicsItem::UserType + 2,
    ComponentItemType = QGraphicsItem::UserType + 3,
    PinTerminalItemType = QGraphicsItem::UserType + 4
};

class SolderDotItem : public QGraphicsItem {
public:
    explicit SolderDotItem(const QPointF& pos, uint32_t net_id = 0, QGraphicsItem* parent = nullptr);
    ~SolderDotItem() override = default;

    enum { Type = SolderDotItemType };
    [[nodiscard]] int type() const override { return Type; }

    [[nodiscard]] QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    [[nodiscard]] QPointF position() const noexcept { return pos(); }
    void setPosition(const QPointF& p) { setPos(p); }

    [[nodiscard]] uint32_t netId() const noexcept { return net_id_; }
    void setNetId(uint32_t id) noexcept { net_id_ = id; }

    void updateState(const core::LogicVector& val);
    void updateState(const std::string& val_str);
    void setColor(const QColor& color);
    [[nodiscard]] QColor color() const noexcept { return color_; }

    static constexpr qreal DotRadius = 3.5; // 7.0 px diameter

private:
    uint32_t net_id_{0};
    QColor color_{"#006400"}; // Default state 0 dark green
};

} // namespace logicpp::gui
