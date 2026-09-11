#pragma once

#include <QDockWidget>
#include <QPlainTextEdit>
#include <QLabel>
#include <QPushButton>

namespace logicpp::gui {

class SchematicScene;
class ComponentItem;
class VerilogSyntaxHighlighter;

class VerilogEditorDock : public QDockWidget {
    Q_OBJECT

public:
    explicit VerilogEditorDock(SchematicScene* scene = nullptr, QWidget* parent = nullptr);
    ~VerilogEditorDock() override = default;

    void setScene(SchematicScene* scene);
    void setTargetComponent(ComponentItem* comp_item);

public slots:
    void compileAndReconcile();

signals:
    void compilationFinished(bool success, const QString& error_message);

private:
    SchematicScene* scene_{nullptr};
    ComponentItem* target_item_{nullptr};

    QPlainTextEdit* editor_{nullptr};
    VerilogSyntaxHighlighter* highlighter_{nullptr};
    QLabel* module_label_{nullptr};
    QLabel* status_banner_{nullptr};
    QPushButton* compile_button_{nullptr};
};

} // namespace logicpp::gui
