#pragma once

#include <QDockWidget>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QGraphicsItem>

namespace logicpp::gui {

class ComponentItem;
class WireItem;
class SchematicScene;

class PropertyInspector : public QDockWidget {
    Q_OBJECT

public:
    explicit PropertyInspector(SchematicScene* scene = nullptr, QWidget* parent = nullptr);
    ~PropertyInspector() override = default;

    void setScene(SchematicScene* scene);

public slots:
    void setSelectedItem(QGraphicsItem* item);
    void clear();

signals:
    void propertyChanged(QGraphicsItem* item, const QString& key);

private:
    SchematicScene* scene_{nullptr};
    QGraphicsItem* current_item_{nullptr};

    QWidget* container_{nullptr};
    QFormLayout* form_layout_{nullptr};
    QLabel* header_label_{nullptr};

    void buildComponentForm(ComponentItem* comp);
    void buildWireForm(WireItem* wire);
};

} // namespace logicpp::gui
