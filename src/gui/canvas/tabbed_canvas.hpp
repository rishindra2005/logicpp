#pragma once

#include <QTabWidget>
#include <memory>
#include <vector>

namespace logicpp::core {
class SimulationEngine;
}

namespace logicpp::gui {

class SchematicScene;
class SchematicView;
class ToolManager;

class TabbedCanvas : public QTabWidget {
    Q_OBJECT

public:
    explicit TabbedCanvas(std::shared_ptr<core::SimulationEngine> engine = nullptr,
                         QWidget* parent = nullptr);
    ~TabbedCanvas() override;

    int addSheet(const QString& name = "Main");
    void closeSheet(int index);
    void renameSheet(int index, const QString& name);

    [[nodiscard]] SchematicScene* currentScene() const;
    [[nodiscard]] SchematicView* currentView() const;

    [[nodiscard]] SchematicScene* sceneAt(int index) const;
    [[nodiscard]] SchematicView* viewAt(int index) const;

    void setEngine(std::shared_ptr<core::SimulationEngine> engine);
    void setToolManager(ToolManager* tm);

signals:
    void activeSheetChanged(int index, SchematicScene* scene);

private slots:
    void onCurrentChanged(int index);
    void onTabCloseRequested(int index);

private:
    std::shared_ptr<core::SimulationEngine> engine_;
    ToolManager* tool_manager_{nullptr};
    std::vector<SchematicScene*> scenes_;
    std::vector<SchematicView*> views_;
};

} // namespace logicpp::gui
