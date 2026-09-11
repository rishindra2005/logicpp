#include "logicpp/gui/panels/project_explorer.hpp"

namespace logicpp::gui {

ProjectExplorer::ProjectExplorer(QWidget* parent)
    : QDockWidget("Project Explorer", parent) {
    setObjectName("ProjectExplorerDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    tree_ = new QTreeWidget(this);
    tree_->setHeaderHidden(true);
    setWidget(tree_);

    root_project_ = new QTreeWidgetItem(tree_, QStringList{"Project: Untitled"});
    root_project_->setExpanded(true);

    sheets_category_ = new QTreeWidgetItem(root_project_, QStringList{"Schematic Sheets"});
    sheets_category_->setExpanded(true);

    subcircuits_category_ = new QTreeWidgetItem(root_project_, QStringList{"Subcircuits"});
    subcircuits_category_->setExpanded(true);

    verilog_category_ = new QTreeWidgetItem(root_project_, QStringList{"Verilog Modules"});
    verilog_category_->setExpanded(true);

    connect(tree_, &QTreeWidget::itemDoubleClicked, this, &ProjectExplorer::onItemDoubleClicked);
}

void ProjectExplorer::setProjectName(const QString& name) {
    if (root_project_) {
        root_project_->setText(0, QString("Project: %1").arg(name));
    }
}

void ProjectExplorer::addSheet(const QString& sheet_name, int sheet_id) {
    auto* item = new QTreeWidgetItem(sheets_category_, QStringList{sheet_name});
    item->setData(0, Qt::UserRole, sheet_id);
}

void ProjectExplorer::removeSheet(int sheet_id) {
    for (int i = 0; i < sheets_category_->childCount(); ++i) {
        auto* child = sheets_category_->child(i);
        if (child->data(0, Qt::UserRole).toInt() == sheet_id) {
            delete sheets_category_->takeChild(i);
            break;
        }
    }
}

void ProjectExplorer::renameSheet(int sheet_id, const QString& new_name) {
    for (int i = 0; i < sheets_category_->childCount(); ++i) {
        auto* child = sheets_category_->child(i);
        if (child->data(0, Qt::UserRole).toInt() == sheet_id) {
            child->setText(0, new_name);
            break;
        }
    }
}

void ProjectExplorer::clearSheets() {
    while (sheets_category_->childCount() > 0) {
        delete sheets_category_->takeChild(0);
    }
}

void ProjectExplorer::addVerilogModule(uint32_t comp_id, const QString& module_name) {
    auto* item = new QTreeWidgetItem(verilog_category_, QStringList{module_name});
    item->setData(0, Qt::UserRole, comp_id);
}

void ProjectExplorer::removeVerilogModule(uint32_t comp_id) {
    for (int i = 0; i < verilog_category_->childCount(); ++i) {
        auto* child = verilog_category_->child(i);
        if (child->data(0, Qt::UserRole).toUInt() == comp_id) {
            delete verilog_category_->takeChild(i);
            break;
        }
    }
}

void ProjectExplorer::clearVerilogModules() {
    while (verilog_category_->childCount() > 0) {
        delete verilog_category_->takeChild(0);
    }
}

void ProjectExplorer::onItemDoubleClicked(QTreeWidgetItem* item, int) {
    if (!item) return;
    if (item->parent() == sheets_category_) {
        int id = item->data(0, Qt::UserRole).toInt();
        emit sheetSelected(id);
    } else if (item->parent() == verilog_category_) {
        uint32_t cid = item->data(0, Qt::UserRole).toUInt();
        emit verilogModuleSelected(cid);
    }
}

} // namespace logicpp::gui
