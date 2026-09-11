#include <QApplication>
#include <QGraphicsSceneMouseEvent>
#include <iostream>
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/select_tool.hpp"

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);

    logicpp::gui::SchematicScene scene;
    logicpp::gui::ToolManager toolMgr(&scene, nullptr);
    scene.setToolManager(&toolMgr);

    // 1. SelectTool is active by default
    // 2. Perform mouse press on canvas -> creates rubber_band_item_ and adds to scene
    QGraphicsSceneMouseEvent pressEv(QEvent::GraphicsSceneMousePress);
    pressEv.setScenePos(QPointF(50, 50));
    pressEv.setButton(Qt::LeftButton);
    pressEv.setButtons(Qt::LeftButton);
    toolMgr.handleMousePress(&pressEv);

    // 3. Scene is cleared (e.g. File->New, File->Open, CircuitSerializer::loadFromFile)
    // QGraphicsScene::clear() destroys rubber_band_item_
    scene.clearAll();

    // 4. Tool is switched -> SelectTool::deactivate() accesses deleted rubber_band_item_
    std::cout << "Calling toolMgr.setTool(ToolMode::Wire) after scene.clearAll()...\n";
    toolMgr.setTool(logicpp::gui::ToolMode::Wire);

    std::cout << "Repro completed successfully (no crash).\n";
    return 0;
}
