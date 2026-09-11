#include "logicpp/gui/panels/verilog_editor_dock.hpp"
#include "logicpp/gui/panels/verilog_syntax_highlighter.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/items/component_item.hpp"

#if __has_include("logicpp/verilog/verilog_component.hpp")
#include "logicpp/verilog/verilog_component.hpp"
#define HAS_VERILOG_COMP 1
#else
#define HAS_VERILOG_COMP 0
#endif

#include <QVBoxLayout>
#include <QHBoxLayout>

namespace logicpp::gui {

VerilogEditorDock::VerilogEditorDock(SchematicScene* scene, QWidget* parent)
    : QDockWidget("Verilog HDL Editor", parent), scene_(scene) {
    setObjectName("VerilogEditorDock");
    setAllowedAreas(Qt::BottomDockWidgetArea | Qt::RightDockWidgetArea);

    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(6, 6, 6, 6);

    auto* topBar = new QHBoxLayout();
    module_label_ = new QLabel("<b>Module: None</b>", container);
    compile_button_ = new QPushButton("Compile & Reconcile", container);
    compile_button_->setEnabled(false);

    connect(compile_button_, &QPushButton::clicked, this, &VerilogEditorDock::compileAndReconcile);

    topBar->addWidget(module_label_);
    topBar->addStretch();
    topBar->addWidget(compile_button_);
    layout->addLayout(topBar);

    editor_ = new QPlainTextEdit(container);
    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setPointSize(10);
    editor_->setFont(monoFont);
    highlighter_ = new VerilogSyntaxHighlighter(editor_->document());
    layout->addWidget(editor_);

    status_banner_ = new QLabel("Ready", container);
    status_banner_->setStyleSheet("background-color: #333333; color: white; padding: 4px; border-radius: 2px;");
    layout->addWidget(status_banner_);

    setWidget(container);
}

void VerilogEditorDock::setScene(SchematicScene* scene) {
    scene_ = scene;
}

void VerilogEditorDock::setTargetComponent(ComponentItem* comp_item) {
    target_item_ = comp_item;
    if (!target_item_) {
        module_label_->setText("<b>Module: None</b>");
        editor_->clear();
        compile_button_->setEnabled(false);
        status_banner_->setText("No component selected");
        status_banner_->setStyleSheet("background-color: #333333; color: white; padding: 4px; border-radius: 2px;");
        return;
    }

    compile_button_->setEnabled(true);
    module_label_->setText(QString("<b>Module: %1</b>").arg(target_item_->instanceName()));

    QString src = target_item_->getProperty("source_code");
    if (src.isEmpty()) {
        src = QString("module %1 (\n"
                      "    input wire clk,\n"
                      "    input wire rst,\n"
                      "    output reg [3:0] q\n"
                      ");\n\n"
                      "always @(posedge clk or posedge rst) begin\n"
                      "    if (rst)\n"
                      "        q <= 4'b0000;\n"
                      "    else\n"
                      "        q <= q + 1;\n"
                      "end\n\n"
                      "endmodule\n").arg(target_item_->instanceName());
    }
    editor_->setPlainText(src);
}

void VerilogEditorDock::compileAndReconcile() {
    if (!target_item_ || !scene_) return;

    QString code = editor_->toPlainText();
    target_item_->setProperty("source_code", code.toStdString());

#if HAS_VERILOG_COMP
    auto* comp = scene_->netlist().get_component(target_item_->componentId());
    auto* verilog_comp = dynamic_cast<verilog::VerilogComponent*>(comp);
    if (!verilog_comp) {
        status_banner_->setText("Component is not a VerilogComponent");
        status_banner_->setStyleSheet("background-color: #A31515; color: white; padding: 4px; border-radius: 2px;");
        emit compilationFinished(false, "Component is not a VerilogComponent");
        return;
    }

    auto res = verilog_comp->set_source(scene_->netlist(), code.toStdString());
    if (res) {
        scene_->netlist().elaborate();

        // Reconcile GUI pins
        target_item_->clearPins();
        qreal in_y = -20.0;
        qreal out_y = -20.0;

        for (const auto& port : verilog_comp->ports()) {
            if (port.direction == core::PinDirection::Input) {
                target_item_->addPin(port.pin_id, QString::fromStdString(port.name),
                                    port.direction, QPointF(-50, in_y), port.bit_width);
                in_y += 20.0;
            } else {
                target_item_->addPin(port.pin_id, QString::fromStdString(port.name),
                                    port.direction, QPointF(50, out_y), port.bit_width);
                out_y += 20.0;
            }
        }

        scene_->updateSolderDots();
        status_banner_->setText(QString("Compiled successfully: %1 ports reconciled").arg(verilog_comp->ports().size()));
        status_banner_->setStyleSheet("background-color: #2E7D32; color: white; padding: 4px; border-radius: 2px;");
        emit compilationFinished(true, "");
    } else {
        QString err = QString::fromStdString(res.error());
        status_banner_->setText("Compilation Error: " + err);
        status_banner_->setStyleSheet("background-color: #C62828; color: white; padding: 4px; border-radius: 2px;");
        emit compilationFinished(false, err);
    }
#else
    status_banner_->setText("Verilog subsystem disabled");
    emit compilationFinished(false, "Verilog subsystem disabled");
#endif
}

} // namespace logicpp::gui
