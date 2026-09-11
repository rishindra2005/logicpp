#include "logicpp/gui/tools/wire_tool.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include <QGraphicsView>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>

namespace logicpp::gui {

WireTool::WireTool(SchematicScene* scene)
    : scene_(scene) {}

void WireTool::activate() {
    if (scene_ && !scene_->views().empty()) {
        scene_->views().front()->setCursor(Qt::CrossCursor);
    }
}

void WireTool::deactivate() {
    if (scene_ && scene_->router()) {
        scene_->router()->cancelRouting();
    }
    if (scene_ && !scene_->views().empty()) {
        scene_->views().front()->setCursor(Qt::ArrowCursor);
    }
}

void WireTool::mousePress(QGraphicsSceneMouseEvent* event) {
    if (scene_ && scene_->router()) {
        if (scene_->router()->handleMousePress(event->scenePos())) {
            event->accept();
        }
    }
}

void WireTool::mouseMove(QGraphicsSceneMouseEvent* event) {
    if (scene_ && scene_->router()) {
        if (scene_->router()->handleMouseMove(event->scenePos())) {
            event->accept();
        }
    }
}

void WireTool::mouseRelease(QGraphicsSceneMouseEvent* event) {
    if (scene_ && scene_->router()) {
        if (scene_->router()->handleMouseRelease(event->scenePos())) {
            event->accept();
        }
    }
}

void WireTool::mouseDoubleClick(QGraphicsSceneMouseEvent* event) {
    if (scene_ && scene_->router() && scene_->router()->isRouting()) {
        scene_->router()->commitRoute(event->scenePos());
        event->accept();
    }
}

void WireTool::keyPress(QKeyEvent* event) {
    if (scene_ && scene_->router()) {
        if (scene_->router()->handleKeyPress(event->key())) {
            event->accept();
        }
    }
}

} // namespace logicpp::gui
