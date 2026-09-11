#pragma once

#include <QPointF>
#include <QPoint>
#include <Qt>
#include <string>

namespace logicpp::gui {
class SchematicScene;
class SchematicView;
class ComponentItem;
} // namespace logicpp::gui

namespace logicpp::verifier {

class SyntheticInput {
public:
    // Injects synthetic mouse press followed by release at scene_pos
    static bool mouseClick(
        gui::SchematicView* view,
        gui::SchematicScene* scene,
        const QPointF& scene_pos,
        Qt::MouseButton button = Qt::LeftButton
    );

    // Injects synthetic mouse click on a component center or specific pin
    static bool clickComponent(
        gui::SchematicView* view,
        gui::SchematicScene* scene,
        gui::ComponentItem* component,
        int pin_index = -1
    );

    // Injects mouse press at from_pos, drag motion, and release at to_pos
    static bool mouseDrag(
        gui::SchematicView* view,
        gui::SchematicScene* scene,
        const QPointF& from_pos,
        const QPointF& to_pos,
        Qt::MouseButton button = Qt::LeftButton
    );

    // Injects mouse move
    static bool mouseMove(
        gui::SchematicView* view,
        gui::SchematicScene* scene,
        const QPointF& scene_pos
    );

    // Injects key press and release
    static bool keyPress(
        gui::SchematicView* view,
        gui::SchematicScene* scene,
        int key,
        Qt::KeyboardModifiers modifiers = Qt::NoModifier
    );
};

} // namespace logicpp::verifier
