#include "logicpp/gui/canvas/tabbed_canvas.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"

namespace logicpp::gui {

TabbedCanvas::TabbedCanvas(std::shared_ptr<core::SimulationEngine> engine, QWidget* parent)
    : QTabWidget(parent), engine_(std::move(engine)) {
    setTabsClosable(true);
    setMovable(true);

    connect(this, &QTabWidget::currentChanged, this, &TabbedCanvas::onCurrentChanged);
    connect(this, &QTabWidget::tabCloseRequested, this, &TabbedCanvas::onTabCloseRequested);

    // Default first sheet
    addSheet("Main");
}

TabbedCanvas::~TabbedCanvas() {
    disconnect(this, &QTabWidget::currentChanged, this, &TabbedCanvas::onCurrentChanged);
    disconnect(this, &QTabWidget::tabCloseRequested, this, &TabbedCanvas::onTabCloseRequested);
    for (auto* scene : scenes_) {
        if (scene) {
            scene->disconnect(this);
        }
    }
}

void TabbedCanvas::setEngine(std::shared_ptr<core::SimulationEngine> engine) {
    engine_ = std::move(engine);
    for (auto* scene : scenes_) {
        scene->setEngine(engine_);
    }
}

void TabbedCanvas::setToolManager(ToolManager* tm) {
    tool_manager_ = tm;
    for (auto* scene : scenes_) {
        scene->setToolManager(tm);
    }
}

int TabbedCanvas::addSheet(const QString& name) {
    auto* scene = new SchematicScene(engine_, this);
    if (tool_manager_) {
        scene->setToolManager(tool_manager_);
    }
    auto* view = new SchematicView(scene, this);

    scenes_.push_back(scene);
    views_.push_back(view);

    int idx = addTab(view, name);
    setCurrentIndex(idx);
    return idx;
}

void TabbedCanvas::closeSheet(int index) {
    if (count() <= 1) return; // Always keep at least 1 sheet
    if (index >= 0 && index < static_cast<int>(scenes_.size())) {
        QWidget* w = widget(index);
        removeTab(index);

        scenes_.erase(scenes_.begin() + index);
        views_.erase(views_.begin() + index);

        delete w;
    }
}

void TabbedCanvas::renameSheet(int index, const QString& name) {
    if (index >= 0 && index < count()) {
        setTabText(index, name);
    }
}

SchematicScene* TabbedCanvas::currentScene() const {
    int idx = currentIndex();
    return (idx >= 0 && idx < static_cast<int>(scenes_.size())) ? scenes_[static_cast<size_t>(idx)] : nullptr;
}

SchematicView* TabbedCanvas::currentView() const {
    int idx = currentIndex();
    return (idx >= 0 && idx < static_cast<int>(views_.size())) ? views_[static_cast<size_t>(idx)] : nullptr;
}

SchematicScene* TabbedCanvas::sceneAt(int index) const {
    return (index >= 0 && index < static_cast<int>(scenes_.size())) ? scenes_[static_cast<size_t>(index)] : nullptr;
}

SchematicView* TabbedCanvas::viewAt(int index) const {
    return (index >= 0 && index < static_cast<int>(views_.size())) ? views_[static_cast<size_t>(index)] : nullptr;
}

void TabbedCanvas::onCurrentChanged(int index) {
    emit activeSheetChanged(index, currentScene());
}

void TabbedCanvas::onTabCloseRequested(int index) {
    closeSheet(index);
}

} // namespace logicpp::gui
