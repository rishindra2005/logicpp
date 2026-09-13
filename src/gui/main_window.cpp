#include "logicpp/gui/main_window.hpp"
#include "logicpp/gui/canvas/tabbed_canvas.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/panels/project_explorer.hpp"
#include "logicpp/gui/panels/component_palette.hpp"
#include "logicpp/gui/panels/property_inspector.hpp"
#include "logicpp/gui/panels/waveform_view.hpp"
#include "logicpp/gui/panels/verilog_editor_dock.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/core/components/register_components.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/io_displays.hpp"

#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QActionGroup>
#include <QFileDialog>
#include <QMessageBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QCloseEvent>

namespace logicpp::gui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      engine_(std::make_shared<core::SimulationEngine>()),
      controller_(std::make_unique<adapter::SimulationController>(engine_)) {
    core::register_all_components(core::ComponentRegistry::instance());

    setWindowTitle("LogiCPP EDA Suite");
    resize(1280, 800);

    canvas_ = new TabbedCanvas(engine_, this);
    setCentralWidget(canvas_);

    tool_manager_ = new ToolManager(canvas_->currentScene(), controller_.get(), this);
    canvas_->setToolManager(tool_manager_);

    setupDocks();
    setupToolbars();
    setupMenus();
    setupStatusBar();
    connectSignals();

    updateWindowTitle();
}

MainWindow::~MainWindow() {
    // 1. Safely stop the simulation controller and disconnect its signals.
    if (controller_) {
        controller_->disconnect(this);
        controller_->stop();
    }

    // 3. Decouple cross-referencing subsystems so destruction order does not matter
    if (tool_manager_) {
        tool_manager_->setScene(nullptr);
        tool_manager_->setSimulationController(nullptr);
        tool_manager_->disconnect(this);
    }
    if (canvas_) {
        canvas_->disconnect(this);
        for (int i = 0; i < canvas_->count(); ++i) {
            if (auto* sc = canvas_->sceneAt(i)) {
                sc->disconnect(this);
            }
            if (auto* vw = canvas_->viewAt(i)) {
                vw->disconnect(this);
            }
        }
        canvas_->setToolManager(nullptr);
    }
    if (inspector_) {
        inspector_->setScene(nullptr);
        inspector_->disconnect(this);
    }
    if (verilog_dock_) {
        verilog_dock_->setScene(nullptr);
        verilog_dock_->disconnect(this);
    }
    if (waveform_view_) {
        waveform_view_->setSimulationController(nullptr);
    }
    if (palette_) {
        palette_->disconnect(this);
    }
    if (project_explorer_) {
        project_explorer_->disconnect(this);
    }

    // Disconnect tool actions
    if (action_tool_select_) action_tool_select_->disconnect(this);
    if (action_tool_wire_) action_tool_wire_->disconnect(this);
    if (action_tool_poke_) action_tool_poke_->disconnect(this);
    if (action_run_pause_) action_run_pause_->disconnect(this);
    if (action_step_tick_) action_step_tick_->disconnect(this);
    if (action_step_delta_) action_step_delta_->disconnect(this);
    if (action_reset_) action_reset_->disconnect(this);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (controller_) {
        controller_->stop();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::setupDocks() {
    // 1. Project Explorer (Left top)
    project_explorer_ = new ProjectExplorer(this);
    addDockWidget(Qt::LeftDockWidgetArea, project_explorer_);

    // 2. Component Palette (Left bottom)
    palette_ = new ComponentPalette(this);
    addDockWidget(Qt::LeftDockWidgetArea, palette_);

    // 3. Property Inspector (Right)
    inspector_ = new PropertyInspector(canvas_->currentScene(), this);
    addDockWidget(Qt::RightDockWidgetArea, inspector_);

    // 4. Waveform View (Bottom)
    waveform_view_ = new WaveformView(controller_.get(), this);
    addDockWidget(Qt::BottomDockWidgetArea, waveform_view_);

    // 5. Verilog Editor Dock (Bottom tabbed with Waveform View)
    verilog_dock_ = new VerilogEditorDock(canvas_->currentScene(), this);
    addDockWidget(Qt::BottomDockWidgetArea, verilog_dock_);
    tabifyDockWidget(waveform_view_, verilog_dock_);
}

void MainWindow::setupToolbars() {
    // File Toolbar
    auto* fileToolbar = addToolBar("File");
    fileToolbar->setObjectName("FileToolBar");
    fileToolbar->addAction("New", this, &MainWindow::newProject);
    fileToolbar->addAction("Open", this, [this]() { openProject(); });
    fileToolbar->addAction("Save", this, [this]() { saveProject(); });

    // Tool Selector Toolbar
    auto* toolToolbar = addToolBar("Tools");
    toolToolbar->setObjectName("ToolToolBar");

    auto* toolGroup = new QActionGroup(this);
    toolGroup->setExclusive(true);

    action_tool_select_ = toolToolbar->addAction("Select (S)");
    action_tool_select_->setCheckable(true);
    action_tool_select_->setChecked(true);
    toolGroup->addAction(action_tool_select_);
    connect(action_tool_select_, &QAction::triggered, this, [this]() {
        tool_manager_->setTool(ToolMode::Select);
    });

    action_tool_wire_ = toolToolbar->addAction("Wire (W)");
    action_tool_wire_->setCheckable(true);
    toolGroup->addAction(action_tool_wire_);
    connect(action_tool_wire_, &QAction::triggered, this, [this]() {
        tool_manager_->setTool(ToolMode::Wire);
    });

    action_tool_poke_ = toolToolbar->addAction("Poke (P)");
    action_tool_poke_->setCheckable(true);
    toolGroup->addAction(action_tool_poke_);
    connect(action_tool_poke_, &QAction::triggered, this, [this]() {
        tool_manager_->setTool(ToolMode::Poke);
    });

    // Simulation Toolbar
    auto* simToolbar = addToolBar("Simulation");
    simToolbar->setObjectName("SimulationToolBar");

    action_run_pause_ = simToolbar->addAction("Run (F5)", this, &MainWindow::onRunPauseTriggered);
    action_step_tick_ = simToolbar->addAction("Step Tick (F11)", this, &MainWindow::onStepTickTriggered);
    action_step_delta_ = simToolbar->addAction("Step Delta (F10)", this, &MainWindow::onStepDeltaTriggered);
    action_reset_ = simToolbar->addAction("Reset (Shift+F5)", this, &MainWindow::onResetTriggered);

    // Frequency Regulator
    simToolbar->addSeparator();
    simToolbar->addWidget(new QLabel(" Speed: ", this));
    auto* freqSpin = new QDoubleSpinBox(this);
    freqSpin->setRange(1.0, 100000.0);
    freqSpin->setValue(100.0);
    freqSpin->setSuffix(" Hz");
    connect(freqSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::setFrequency);
    simToolbar->addWidget(freqSpin);

    // Zoom Toolbar
    auto* zoomToolbar = addToolBar("Zoom");
    zoomToolbar->setObjectName("ZoomToolBar");
    zoomToolbar->addAction("Zoom In", this, [this]() {
        if (canvas_->currentView()) canvas_->currentView()->zoomIn();
    });
    zoomToolbar->addAction("Zoom Out", this, [this]() {
        if (canvas_->currentView()) canvas_->currentView()->zoomOut();
    });
    zoomToolbar->addAction("1:1", this, [this]() {
        if (canvas_->currentView()) canvas_->currentView()->zoomReset();
    });
    zoomToolbar->addAction("Fit", this, [this]() {
        if (canvas_->currentView()) canvas_->currentView()->zoomFit();
    });
}

void MainWindow::setupMenus() {
    auto* menuBar = this->menuBar();

    // File Menu
    auto* fileMenu = menuBar->addMenu("&File");
    fileMenu->addAction("&New", QKeySequence::New, this, &MainWindow::newProject);
    fileMenu->addAction("&Open...", QKeySequence::Open, this, [this]() { openProject(); });
    fileMenu->addAction("&Save", QKeySequence::Save, this, [this]() { saveProject(); });
    fileMenu->addAction("Save &As...", QKeySequence::SaveAs, this, &MainWindow::saveProjectAs);
    fileMenu->addSeparator();
    fileMenu->addAction("E&xit", QKeySequence::Quit, this, &QWidget::close);

    // Edit Menu
    auto* editMenu = menuBar->addMenu("&Edit");
    editMenu->addAction("Select &All", QKeySequence::SelectAll, this, [this]() {
        if (canvas_->currentScene()) {
            for (auto* item : canvas_->currentScene()->items()) {
                item->setSelected(true);
            }
        }
    });

    // View Menu
    auto* viewMenu = menuBar->addMenu("&View");
    viewMenu->addAction(project_explorer_->toggleViewAction());
    viewMenu->addAction(palette_->toggleViewAction());
    viewMenu->addAction(inspector_->toggleViewAction());
    viewMenu->addAction(waveform_view_->toggleViewAction());
    viewMenu->addAction(verilog_dock_->toggleViewAction());

    // Simulation Menu
    auto* simMenu = menuBar->addMenu("&Simulation");
    simMenu->addAction(action_run_pause_);
    simMenu->addAction(action_step_tick_);
    simMenu->addAction(action_step_delta_);
    simMenu->addAction(action_reset_);

    // Tools Menu
    auto* toolsMenu = menuBar->addMenu("&Tools");
    toolsMenu->addAction(action_tool_select_);
    toolsMenu->addAction(action_tool_wire_);
    toolsMenu->addAction(action_tool_poke_);
}

void MainWindow::setupStatusBar() {
    auto* bar = statusBar();
    status_label_ = new QLabel("Status: Idle", this);
    time_label_ = new QLabel("Time: 0 ticks | Delta: 0", this);
    tool_label_ = new QLabel("Tool: Select", this);

    bar->addWidget(status_label_);
    bar->addWidget(time_label_);
    bar->addPermanentWidget(tool_label_);
}

void MainWindow::connectSignals() {
    connect(controller_.get(), &adapter::SimulationController::statusChanged,
            this, &MainWindow::onSimulationStatusChanged);
    connect(controller_.get(), &adapter::SimulationController::timeAdvancedWithDelta,
            this, [this](core::SimTime t, core::DeltaCycle d) {
        time_label_->setText(QString("Time: %1 ticks | Delta: %2").arg(t).arg(d));
    });

    connect(tool_manager_, &ToolManager::toolChanged, this, [this](ToolMode mode, const QString& name) {
        tool_label_->setText(QString("Tool: %1").arg(name));
        if (mode == ToolMode::Select) action_tool_select_->setChecked(true);
        else if (mode == ToolMode::Wire) action_tool_wire_->setChecked(true);
        else if (mode == ToolMode::Poke) action_tool_poke_->setChecked(true);
    });

    connect(palette_, &ComponentPalette::componentPlacementRequested,
            this, &MainWindow::onComponentPlacementRequested);

    connect(inspector_, &PropertyInspector::propertyChanged,
            this, &MainWindow::onPropertyChanged);

    connect(canvas_, &TabbedCanvas::activeSheetChanged, this, [this](int, SchematicScene* scene) {
        tool_manager_->setScene(scene);
        inspector_->setScene(scene);
        verilog_dock_->setScene(scene);
        if (scene) {
            connect(scene, &QGraphicsScene::selectionChanged, this, &MainWindow::onSelectionChanged);
            connect(controller_.get(), &adapter::SimulationController::netStateChanged,
                    scene, &SchematicScene::onNetStateChanged, Qt::UniqueConnection);
        }
    });

    if (canvas_->currentScene()) {
        connect(canvas_->currentScene(), &QGraphicsScene::selectionChanged,
                this, &MainWindow::onSelectionChanged);
        connect(controller_.get(), &adapter::SimulationController::netStateChanged,
                canvas_->currentScene(), &SchematicScene::onNetStateChanged, Qt::UniqueConnection);
    }
}

void MainWindow::onRunPauseTriggered() {
    if (controller_->isRunning()) {
        controller_->pause();
    } else {
        controller_->start();
    }
}

void MainWindow::onStepTickTriggered() {
    controller_->stepTick(1);
}

void MainWindow::onStepDeltaTriggered() {
    controller_->stepDelta();
}

void MainWindow::onResetTriggered() {
    controller_->reset();
}

void MainWindow::onSimulationStatusChanged(core::SimStatus status) {
    if (status == core::SimStatus::Running) {
        action_run_pause_->setText("Pause (F6)");
        status_label_->setText("Status: Running");
    } else if (status == core::SimStatus::Paused) {
        action_run_pause_->setText("Run (F5)");
        status_label_->setText("Status: Paused");
    } else if (status == core::SimStatus::OscillationHalted) {
        action_run_pause_->setText("Run (F5)");
        status_label_->setText("Status: Oscillation Halted!");
    } else {
        action_run_pause_->setText("Run (F5)");
        status_label_->setText("Status: Idle");
    }
}

void MainWindow::onTimeAdvanced(core::SimTime time) {
    time_label_->setText(QString("Time: %1 ticks").arg(time));
}

void MainWindow::onSelectionChanged() {
    if (!canvas_->currentScene()) return;
    auto selected = canvas_->currentScene()->selectedItems();
    if (selected.isEmpty()) {
        inspector_->setSelectedItem(nullptr);
    } else {
        inspector_->setSelectedItem(selected.first());
        if (selected.first()->type() == ComponentItemType) {
            auto* comp = static_cast<ComponentItem*>(selected.first());
            if (comp->typeName() == "VerilogComponent") {
                verilog_dock_->setTargetComponent(comp);
            }
        }
    }
}

void MainWindow::onComponentPlacementRequested(const QString& type_name) {
    auto* scene = canvas_->currentScene();
    if (!scene) return;

    uint32_t id = next_comp_id_++;
    QString name = QString("%1_%2").arg(type_name).arg(id);

    auto* item = new ComponentItem(id, type_name, name);

    // Create in Netlist with item's default properties
    core::PropertyMap props;
    for (const auto& [k, v] : item->properties()) {
        props[k] = v;
    }
    auto core_comp = core::ComponentRegistry::instance().create(type_name.toStdString(), id, scene->netlist(), props);
    if (core_comp) {
        core_comp->set_instance_name(name.toStdString());
        scene->netlist().add_component(std::move(core_comp));
        scene->netlist().elaborate();
    }

    // Place at center of current view
    if (canvas_->currentView()) {
        QPointF center = canvas_->currentView()->mapToScene(canvas_->currentView()->viewport()->rect().center());
        item->setPos(SchematicScene::snapToGrid(center));
    } else {
        item->setPos(QPointF(100, 100));
    }
    scene->addComponentItem(item);
    scene->clearSelection();
    item->setSelected(true);
}

void MainWindow::onPropertyChanged(QGraphicsItem* item, const QString& key) {
    auto* scene = canvas_->currentScene();
    if (!scene || !item) return;

    if (item->type() == ComponentItemType) {
        auto* comp = static_cast<ComponentItem*>(item);
        auto* core_comp = scene->netlist().get_component(comp->componentId());
        if (!core_comp) return;

        QString val_str = comp->getProperty(key.toStdString());
        std::string s = val_str.toStdString();

        if (s == "true" || s == "false") {
            core_comp->set_property(key.toStdString(), (s == "true"));
        } else {
            bool ok = false;
            uint64_t u_val = 0;
            if (val_str.startsWith("0x", Qt::CaseInsensitive)) {
                u_val = val_str.mid(2).toULongLong(&ok, 16);
            } else if (val_str.startsWith("0b", Qt::CaseInsensitive)) {
                u_val = val_str.mid(2).toULongLong(&ok, 2);
            } else {
                u_val = val_str.toULongLong(&ok, 10);
            }
            if (ok) {
                core_comp->set_property(key.toStdString(), u_val);
            } else {
                core_comp->set_property(key.toStdString(), s);
            }
        }

        // Live simulation sync for interactive components
        if (auto* in_pin = dynamic_cast<core::InputPin*>(core_comp)) {
            if (key == "default_value" || key == "value") {
                bool ok = false;
                uint64_t u_val = 0;
                if (val_str.startsWith("0x", Qt::CaseInsensitive)) {
                    u_val = val_str.mid(2).toULongLong(&ok, 16);
                } else if (val_str.startsWith("0b", Qt::CaseInsensitive)) {
                    u_val = val_str.mid(2).toULongLong(&ok, 2);
                } else {
                    u_val = val_str.toULongLong(&ok, 10);
                }
                uint8_t w = in_pin->width();
                core::LogicVector lv = core::LogicVector::from_uint64(w, ok ? u_val : 0);
                in_pin->set_value(lv);
                if (in_pin->pin_count() > 0) {
                    controller_->pokePin(in_pin->pin_id(0), lv);
                }
            }
        } else if (auto* c_comp = dynamic_cast<core::Constant*>(core_comp)) {
            if (key == "value") {
                bool ok = false;
                uint64_t u_val = 0;
                if (val_str.startsWith("0x", Qt::CaseInsensitive)) {
                    u_val = val_str.mid(2).toULongLong(&ok, 16);
                } else if (val_str.startsWith("0b", Qt::CaseInsensitive)) {
                    u_val = val_str.mid(2).toULongLong(&ok, 2);
                } else {
                    u_val = val_str.toULongLong(&ok, 10);
                }
                if (c_comp->pin_count() > 0) {
                    core::LogicVector lv = core::LogicVector::from_uint64(1, ok ? u_val : 0);
                    controller_->pokePin(c_comp->pin_id(0), lv);
                }
            }
        }

        // Propagate changes and refresh immediately
        if (controller_) {
            controller_->stepDelta();
            controller_->flushUpdates();
        }
        scene->update();
    } else if (item->type() == WireItemType) {
        auto* wire = static_cast<WireItem*>(item);
        if (key == "bit_width") {
            uint32_t nid = wire->netId();
            if (nid < scene->netlist().nets().size()) {
                scene->netlist().nets()[nid].bit_width = wire->bitWidth();
                scene->netlist().elaborate();
                if (engine_) engine_->elaborate();
            }
        } else if (key == "net_name") {
            uint32_t nid = wire->netId();
            if (nid < scene->netlist().nets().size()) {
                scene->netlist().nets()[nid].name = wire->netName().toStdString();
            }
        }
        if (controller_) {
            controller_->flushUpdates();
        }
        scene->update();
    }
}

void MainWindow::setFrequency(double hz) {
    controller_->setFrequency(hz);
}

void MainWindow::updateWindowTitle() {
    QString title = "LogiCPP EDA Suite";
    if (!current_file_path_.isEmpty()) {
        title += QString(" - [%1]").arg(current_file_path_);
    } else {
        title += " - [Untitled]";
    }
    setWindowTitle(title);
}

void MainWindow::newProject() {
    controller_->stop();
    if (canvas_->currentScene()) {
        canvas_->currentScene()->clearAll();
    }
    waveform_view_->clearAll();
    current_file_path_.clear();
    updateWindowTitle();
}

bool MainWindow::openProject(const QString& file_path) {
    QString path = file_path;
    if (path.isEmpty()) {
        path = QFileDialog::getOpenFileName(this, "Open Circuit", "", "LogiCPP Circuit (*.logcpp *.json)");
    }
    if (path.isEmpty()) return false;

    controller_->stop();
    auto res = CircuitSerializer::loadFromFile(*canvas_->currentScene(), path);
    if (!res.success) {
        QMessageBox::critical(this, "Open Failed", QString::fromStdString(res.error_message));
        return false;
    }

    current_file_path_ = path;
    updateWindowTitle();
    project_explorer_->setProjectName(QFileInfo(path).baseName());
    return true;
}

bool MainWindow::saveProject(const QString& file_path) {
    QString path = file_path.isEmpty() ? current_file_path_ : file_path;
    if (path.isEmpty()) {
        return saveProjectAs();
    }

    auto res = CircuitSerializer::saveToFile(*canvas_->currentScene(), path);
    if (!res.success) {
        QMessageBox::critical(this, "Save Failed", QString::fromStdString(res.error_message));
        return false;
    }

    current_file_path_ = path;
    updateWindowTitle();
    return true;
}

bool MainWindow::saveProjectAs() {
    QString path = QFileDialog::getSaveFileName(this, "Save Circuit", "", "LogiCPP Circuit (*.logcpp *.json)");
    if (path.isEmpty()) return false;
    return saveProject(path);
}

} // namespace logicpp::gui
