#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QString>

namespace logicpp::gui {

class ProjectExplorer : public QDockWidget {
    Q_OBJECT

public:
    explicit ProjectExplorer(QWidget* parent = nullptr);
    ~ProjectExplorer() override = default;

    void setProjectName(const QString& name);
    void addSheet(const QString& sheet_name, int sheet_id);
    void removeSheet(int sheet_id);
    void renameSheet(int sheet_id, const QString& new_name);
    void clearSheets();

    void addVerilogModule(uint32_t comp_id, const QString& module_name);
    void removeVerilogModule(uint32_t comp_id);
    void clearVerilogModules();

signals:
    void sheetSelected(int sheet_id);
    void verilogModuleSelected(uint32_t comp_id);

private slots:
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);

private:
    QTreeWidget* tree_{nullptr};
    QTreeWidgetItem* root_project_{nullptr};
    QTreeWidgetItem* sheets_category_{nullptr};
    QTreeWidgetItem* subcircuits_category_{nullptr};
    QTreeWidgetItem* verilog_category_{nullptr};
};

} // namespace logicpp::gui
