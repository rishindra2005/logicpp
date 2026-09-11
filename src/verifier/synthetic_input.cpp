#include "synthetic_input.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include <QTest>
#include <QApplication>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>

namespace logicpp::verifier {

bool SyntheticInput::mouseClick(
    gui::SchematicView* view,
    gui::SchematicScene* scene,
    const QPointF& scene_pos,
    Qt::MouseButton button
) {
    if (view && view->viewport()) {
        view->show();
        QPoint pt = view->mapFromScene(scene_pos);
        QTest::mouseClick(view->viewport(), button, Qt::NoModifier, pt);
        QApplication::processEvents();
    }

    if (scene && scene->toolManager()) {
        QGraphicsSceneMouseEvent pressEv(QEvent::GraphicsSceneMousePress);
        pressEv.setScenePos(scene_pos);
        pressEv.setButton(button);
        pressEv.setButtons(button);
        scene->toolManager()->handleMousePress(&pressEv);

        QGraphicsSceneMouseEvent relEv(QEvent::GraphicsSceneMouseRelease);
        relEv.setScenePos(scene_pos);
        relEv.setButton(button);
        relEv.setButtons(Qt::NoButton);
        scene->toolManager()->handleMouseRelease(&relEv);
        QApplication::processEvents();
    }

    return true;
}

bool SyntheticInput::clickComponent(
    gui::SchematicView* view,
    gui::SchematicScene* scene,
    gui::ComponentItem* component,
    int pin_index
) {
    if (!component) return false;

    QPointF pos;
    if (pin_index >= 0) {
        pos = component->pinScenePos(static_cast<uint16_t>(pin_index));
    } else {
        pos = component->sceneBoundingRect().center();
    }

    return mouseClick(view, scene, pos, Qt::LeftButton);
}

bool SyntheticInput::mouseDrag(
    gui::SchematicView* view,
    gui::SchematicScene* scene,
    const QPointF& from_pos,
    const QPointF& to_pos,
    Qt::MouseButton button
) {
    if (view && view->viewport()) {
        view->show();
        QPoint ptFrom = view->mapFromScene(from_pos);
        QPoint ptTo = view->mapFromScene(to_pos);

        QTest::mousePress(view->viewport(), button, Qt::NoModifier, ptFrom);
        QApplication::processEvents();

        QTest::mouseMove(view->viewport(), ptTo);
        QApplication::processEvents();

        QTest::mouseRelease(view->viewport(), button, Qt::NoModifier, ptTo);
        QApplication::processEvents();
    }

    if (scene && scene->toolManager()) {
        QGraphicsSceneMouseEvent pressEv(QEvent::GraphicsSceneMousePress);
        pressEv.setScenePos(from_pos);
        pressEv.setButton(button);
        pressEv.setButtons(button);
        scene->toolManager()->handleMousePress(&pressEv);

        QGraphicsSceneMouseEvent moveEv(QEvent::GraphicsSceneMouseMove);
        moveEv.setScenePos(to_pos);
        moveEv.setButtons(button);
        scene->toolManager()->handleMouseMove(&moveEv);

        QGraphicsSceneMouseEvent relEv(QEvent::GraphicsSceneMouseRelease);
        relEv.setScenePos(to_pos);
        relEv.setButton(button);
        relEv.setButtons(Qt::NoButton);
        scene->toolManager()->handleMouseRelease(&relEv);
        QApplication::processEvents();
    }

    if (scene && scene->router() && scene->router()->isRouting()) {
        scene->router()->commitRoute(to_pos);
        QApplication::processEvents();
    }

    return true;
}

bool SyntheticInput::mouseMove(
    gui::SchematicView* view,
    gui::SchematicScene* scene,
    const QPointF& scene_pos
) {
    if (view && view->viewport()) {
        QPoint pt = view->mapFromScene(scene_pos);
        QTest::mouseMove(view->viewport(), pt);
        QApplication::processEvents();
    }

    if (scene && scene->toolManager()) {
        QGraphicsSceneMouseEvent moveEv(QEvent::GraphicsSceneMouseMove);
        moveEv.setScenePos(scene_pos);
        scene->toolManager()->handleMouseMove(&moveEv);
        QApplication::processEvents();
    }

    return true;
}

bool SyntheticInput::keyPress(
    gui::SchematicView* view,
    gui::SchematicScene* scene,
    int key,
    Qt::KeyboardModifiers modifiers
) {
    if (view && view->viewport()) {
        QTest::keyClick(view->viewport(), static_cast<Qt::Key>(key), modifiers);
        QApplication::processEvents();
    }

    if (scene && scene->toolManager()) {
        QKeyEvent keyEv(QEvent::KeyPress, key, modifiers);
        scene->toolManager()->handleKeyPress(&keyEv);
        QApplication::processEvents();
    }

    return true;
}

} // namespace logicpp::verifier
