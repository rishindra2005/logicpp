#include "logicpp/gui/items/solder_dot_item.hpp"
#include <QPainter>

namespace logicpp::gui {

SolderDotItem::SolderDotItem(const QPointF& pos, uint32_t net_id, QGraphicsItem* parent)
    : QGraphicsItem(parent), net_id_(net_id) {
    setPos(pos);
    setZValue(10.0); // Render above wires
}

QRectF SolderDotItem::boundingRect() const {
    qreal r = DotRadius + 1.0;
    return QRectF(-r, -r, 2 * r, 2 * r);
}

void SolderDotItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setBrush(QBrush(color_));
    painter->setPen(QPen(color_.darker(150), 1.0));
    painter->drawEllipse(QPointF(0, 0), DotRadius, DotRadius);
    painter->restore();
}

void SolderDotItem::setColor(const QColor& color) {
    if (color_ != color) {
        prepareGeometryChange();
        color_ = color;
        update();
    }
}

void SolderDotItem::updateState(const core::LogicVector& val) {
    if (val.has_unknown()) {
        setColor(QColor("#DC143C")); // Crimson red
    } else if (val.has_hiz()) {
        setColor(QColor("#1E90FF")); // Blue
    } else if (val.is_all_ones()) {
        setColor(QColor("#00FF00")); // Bright green
    } else if (val.is_zero()) {
        setColor(QColor("#006400")); // Dark green
    } else {
        setColor(QColor("#00FF00"));
    }
}

void SolderDotItem::updateState(const std::string& val_str) {
    if (val_str == "U" || val_str == "u") {
        setColor(QColor("#FF8C00")); // Amber
    } else if (val_str == "1") {
        setColor(QColor("#00FF00"));
    } else if (val_str == "0") {
        setColor(QColor("#006400"));
    } else if (val_str == "Z" || val_str == "z") {
        setColor(QColor("#1E90FF"));
    } else if (val_str == "X" || val_str == "x") {
        setColor(QColor("#DC143C"));
    } else {
        auto parsed = core::LogicVector::from_string(val_str);
        if (parsed) {
            updateState(*parsed);
        } else {
            setColor(QColor("#006400"));
        }
    }
}

} // namespace logicpp::gui
