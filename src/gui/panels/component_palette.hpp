#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QString>

namespace logicpp::gui {

class ComponentPalette : public QDockWidget {
    Q_OBJECT

public:
    explicit ComponentPalette(QWidget* parent = nullptr);
    ~ComponentPalette() override = default;

signals:
    void componentPlacementRequested(const QString& type_name);

private slots:
    void onSearchTextChanged(const QString& filter_text);
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);

private:
    QLineEdit* search_box_{nullptr};
    QTreeWidget* tree_{nullptr};

    void populateCategories();
    void addCategoryItem(QTreeWidgetItem* category, const QString& type_name,
                         const QString& display_name);
};

} // namespace logicpp::gui
