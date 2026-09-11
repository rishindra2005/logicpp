#include "logicpp/gui/tools/select_tool.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include <QGraphicsView>
#include <QPen>

namespace logicpp::gui {

namespace {
class RubberBandItem : public QGraphicsRectItem {
public:
    explicit RubberBandItem(QGraphicsRectItem** owner_ptr)
        : owner_ptr_(owner_ptr) {}
    ~RubberBandItem() override {
        if (owner_ptr_) {
            *owner_ptr_ = nullptr;
        }
    }
private:
    QGraphicsRectItem** owner_ptr_{nullptr};
};
} // namespace

SelectTool::SelectTool(SchematicScene* scene)
    : scene_(scene) {}

SelectTool::~SelectTool() {
    if (rubber_band_item_) {
        if (scene_) {
            scene_->removeItem(rubber_band_item_);
        }
        delete rubber_band_item_;
        rubber_band_item_ = nullptr;
    }
}

void SelectTool::activate() {
    if (scene_ && !scene_->views().empty()) {
        scene_->views().front()->setCursor(Qt::ArrowCursor);
    }
}

void SelectTool::deactivate() {
    if (rubber_band_item_) {
        if (scene_) {
            scene_->removeItem(rubber_band_item_);
        }
        delete rubber_band_item_;
        rubber_band_item_ = nullptr;
    }
    is_box_selecting_ = false;
}

void SelectTool::mousePress(QGraphicsSceneMouseEvent* event) {
    if (!scene_) return;

    if (event->button() == Qt::LeftButton) {
        auto items = scene_->items(event->scenePos());
        if (items.empty()) {
            // Clicked on empty space: clear selection and start box select
            if (!(event->modifiers() & Qt::ShiftModifier)) {
                scene_->clearSelection();
            }
            is_box_selecting_ = true;
            drag_start_scene_pos_ = event->scenePos();
            if (!rubber_band_item_) {
                rubber_band_item_ = new RubberBandItem(&rubber_band_item_);
                rubber_band_item_->setPen(QPen(QColor(0, 150, 255), 1.0, Qt::DashLine));
                rubber_band_item_->setBrush(QBrush(QColor(0, 150, 255, 30)));
                rubber_band_item_->setZValue(100.0);
                scene_->addItem(rubber_band_item_);
            }
            rubber_band_item_->setRect(QRectF(drag_start_scene_pos_, drag_start_scene_pos_));
            rubber_band_item_->show();
            event->accept();
        }
    }
}

void SelectTool::mouseMove(QGraphicsSceneMouseEvent* event) {
    if (is_box_selecting_ && rubber_band_item_) {
        QRectF rect = QRectF(drag_start_scene_pos_, event->scenePos()).normalized();
        rubber_band_item_->setRect(rect);
        event->accept();
    }
}

void SelectTool::mouseRelease(QGraphicsSceneMouseEvent* event) {
    if (is_box_selecting_ && rubber_band_item_) {
        QRectF rect = rubber_band_item_->rect().normalized();
        auto items = scene_->items(rect);
        for (auto* item : items) {
            if (item != rubber_band_item_ && item->type() != SolderDotItemType) {
                item->setSelected(true);
            }
        }
        if (scene_) {
            scene_->removeItem(rubber_band_item_);
        }
        delete rubber_band_item_;
        rubber_band_item_ = nullptr;
        is_box_selecting_ = false;
        event->accept();
    }
}

void SelectTool::mouseDoubleClick(QGraphicsSceneMouseEvent*) {}

void SelectTool::keyPress(QKeyEvent* event) {
    if (!scene_) return;

    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        auto selected = scene_->selectedItems();
        for (auto* it : selected) {
            if (it->type() == ComponentItemType) {
                scene_->removeComponentItem(static_cast<ComponentItem*>(it));
                delete it;
            } else if (it->type() == WireItemType) {
                scene_->removeWireItem(static_cast<WireItem*>(it));
                delete it;
            }
        }
        scene_->updateSolderDots();
        event->accept();
    } else if (event->key() == Qt::Key_R) {
        // Rotate selected components
        auto selected = scene_->selectedItems();
        for (auto* it : selected) {
            if (it->type() == ComponentItemType) {
                auto* comp = static_cast<ComponentItem*>(it);
                comp->setRotationAngle(comp->rotationAngle() + 90);
            }
        }
        scene_->updateSolderDots();
        event->accept();
    }
}

} // namespace logicpp::gui
