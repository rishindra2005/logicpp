#pragma once

#include <QMainWindow>
#include <QLabel>
#include <memory>
#include <QString>

class QGraphicsItem;

#include "logicpp/core/types.hpp"
#include "logicpp/core/listener.hpp"

namespace logicpp::core {
class SimulationEngine;
}

namespace logicpp::adapter {
class SimulationController;
}

namespace logicpp::gui {

class TabbedCanvas;
class SchematicScene;
class ToolManager;
class ProjectExplorer;
class ComponentPalette;
class PropertyInspector;
class WaveformView;
class VerilogEditorDock;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    [[nodiscard]] TabbedCanvas* canvas() const noexcept { return canvas_; }
    [[nodiscard]] adapter::SimulationController* controller() const noexcept { return controller_.get(); }
    [[nodiscard]] ToolManager* toolManager() const noexcept { return tool_manager_; }

    [[nodiscard]] ProjectExplorer* projectExplorer() const noexcept { return project_explorer_; }
    [[nodiscard]] ComponentPalette* componentPalette() const noexcept { return palette_; }
    [[nodiscard]] PropertyInspector* propertyInspector() const noexcept { return inspector_; }
    [[nodiscard]] WaveformView* waveformView() const noexcept { return waveform_view_; }
    [[nodiscard]] VerilogEditorDock* verilogDock() const noexcept { return verilog_dock_; }

public slots:
    void newProject();
    bool openProject(const QString& file_path = "");
    bool saveProject(const QString& file_path = "");
    bool saveProjectAs();

    void setFrequency(double hz);
    void updateWindowTitle();
    void onComponentPlacementRequested(const QString& type_name);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onRunPauseTriggered();
    void onStepTickTriggered();
    void onStepDeltaTriggered();
    void onResetTriggered();
    void onSimulationStatusChanged(core::SimStatus status);
    void onTimeAdvanced(core::SimTime time);
    void onSelectionChanged();
    void onPropertyChanged(QGraphicsItem* item, const QString& key);

private:
    void setupDocks();
    void setupToolbars();
    void setupMenus();
    void setupStatusBar();
    void connectSignals();

    std::shared_ptr<core::SimulationEngine> engine_;
    std::unique_ptr<adapter::SimulationController> controller_;
    TabbedCanvas* canvas_{nullptr};
    ToolManager* tool_manager_{nullptr};

    // Docks
    ProjectExplorer* project_explorer_{nullptr};
    ComponentPalette* palette_{nullptr};
    PropertyInspector* inspector_{nullptr};
    WaveformView* waveform_view_{nullptr};
    VerilogEditorDock* verilog_dock_{nullptr};

    // Toolbar Actions
    QAction* action_run_pause_{nullptr};
    QAction* action_step_tick_{nullptr};
    QAction* action_step_delta_{nullptr};
    QAction* action_reset_{nullptr};

    QAction* action_tool_select_{nullptr};
    QAction* action_tool_wire_{nullptr};
    QAction* action_tool_poke_{nullptr};

    // Status Bar Labels
    QLabel* status_label_{nullptr};
    QLabel* time_label_{nullptr};
    QLabel* tool_label_{nullptr};

    QString current_file_path_;
    bool is_modified_{false};
    uint32_t next_comp_id_{100};
};

} // namespace logicpp::gui
