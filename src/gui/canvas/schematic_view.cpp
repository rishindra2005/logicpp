#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include <QScrollBar>
#include <algorithm>

namespace logicpp::gui {

SchematicView::SchematicView(SchematicScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent) {
    setRenderHint(QPainter::Antialiasing, true);
    setRenderHint(QPainter::TextAntialiasing, true);
    setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    setDragMode(QGraphicsView::RubberBandDrag);
}

void SchematicView::setZoomLevel(double zoom) {
    zoom = std::clamp(zoom, 0.1, 5.0);
    double factor = zoom / current_zoom_;
    scale(factor, factor);
    current_zoom_ = zoom;
}

void SchematicView::zoomIn() {
    setZoomLevel(current_zoom_ * 1.15);
}

void SchematicView::zoomOut() {
    setZoomLevel(current_zoom_ / 1.15);
}

void SchematicView::zoomReset() {
    setZoomLevel(1.0);
}

void SchematicView::zoomFit() {
    if (scene()) {
        fitInView(scene()->itemsBoundingRect(), Qt::KeepAspectRatio);
        current_zoom_ = transform().m11();
    }
}

void SchematicView::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->angleDelta().y() > 0) {
            zoomIn();
        } else {
            zoomOut();
        }
        event->accept();
    } else {
        QGraphicsView::wheelEvent(event);
    }
}

void SchematicView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton || (event->button() == Qt::LeftButton && space_pressed_)) {
        is_panning_ = true;
        last_pan_mouse_pos_ = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void SchematicView::mouseMoveEvent(QMouseEvent* event) {
    if (is_panning_) {
        QPoint delta = event->pos() - last_pan_mouse_pos_;
        last_pan_mouse_pos_ = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void SchematicView::mouseReleaseEvent(QMouseEvent* event) {
    if (is_panning_ && (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton)) {
        is_panning_ = false;
        setCursor(space_pressed_ ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void SchematicView::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        space_pressed_ = true;
        setCursor(Qt::OpenHandCursor);
    }
    QGraphicsView::keyPressEvent(event);
}

void SchematicView::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        space_pressed_ = false;
        if (!is_panning_) {
            setCursor(Qt::ArrowCursor);
        }
    }
    QGraphicsView::keyReleaseEvent(event);
}

} // namespace logicpp::gui
