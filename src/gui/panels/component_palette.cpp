#include "logicpp/gui/panels/component_palette.hpp"
#include <QVBoxLayout>
#include <QWidget>

namespace logicpp::gui {

ComponentPalette::ComponentPalette(QWidget* parent)
    : QDockWidget("Component Palette", parent) {
    setObjectName("ComponentPaletteDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(4, 4, 4, 4);

    search_box_ = new QLineEdit(container);
    search_box_->setPlaceholderText("Search components...");
    search_box_->setClearButtonEnabled(true);
    layout->addWidget(search_box_);

    tree_ = new QTreeWidget(container);
    tree_->setHeaderHidden(true);
    layout->addWidget(tree_);

    setWidget(container);

    populateCategories();

    connect(search_box_, &QLineEdit::textChanged, this, &ComponentPalette::onSearchTextChanged);
    connect(tree_, &QTreeWidget::itemClicked, this, &ComponentPalette::onItemClicked);
    connect(tree_, &QTreeWidget::itemDoubleClicked, this, &ComponentPalette::onItemDoubleClicked);
}

void ComponentPalette::addCategoryItem(QTreeWidgetItem* category, const QString& type_name,
                                      const QString& display_name) {
    auto* item = new QTreeWidgetItem(category, QStringList{display_name});
    item->setData(0, Qt::UserRole, type_name);
}

void ComponentPalette::populateCategories() {
    // 1. Wiring & Primitives
    auto* catWiring = new QTreeWidgetItem(tree_, QStringList{"Wiring & Primitives"});
    addCategoryItem(catWiring, "InputPin", "Input Pin");
    addCategoryItem(catWiring, "OutputPin", "Output Pin");
    addCategoryItem(catWiring, "TriStatePin", "Tri-State Pin");
    addCategoryItem(catWiring, "BusSplitter", "Bus Splitter");
    addCategoryItem(catWiring, "BusMerger", "Bus Merger");
    addCategoryItem(catWiring, "Tunnel", "Tunnel");
    addCategoryItem(catWiring, "Probe", "Probe");
    addCategoryItem(catWiring, "ClockGenerator", "Clock Generator");
    addCategoryItem(catWiring, "Constant", "Constant");
    addCategoryItem(catWiring, "PullResistor", "Pull Resistor");
    addCategoryItem(catWiring, "VCC", "VCC (Power)");
    addCategoryItem(catWiring, "GND", "GND (Ground)");
    addCategoryItem(catWiring, "BitExtender", "Bit Extender");

    // 2. Logic Gates
    auto* catGates = new QTreeWidgetItem(tree_, QStringList{"Logic Gates"});
    addCategoryItem(catGates, "AndGate", "AND Gate");
    addCategoryItem(catGates, "OrGate", "OR Gate");
    addCategoryItem(catGates, "NotGate", "NOT Gate (Inverter)");
    addCategoryItem(catGates, "NandGate", "NAND Gate");
    addCategoryItem(catGates, "NorGate", "NOR Gate");
    addCategoryItem(catGates, "XorGate", "XOR Gate");
    addCategoryItem(catGates, "XnorGate", "XNOR Gate");
    addCategoryItem(catGates, "BufferGate", "Buffer");
    addCategoryItem(catGates, "TriStateBuffer", "Tri-State Buffer");

    // 3. Plexers
    auto* catPlex = new QTreeWidgetItem(tree_, QStringList{"Plexers"});
    addCategoryItem(catPlex, "Multiplexer", "Multiplexer (MUX)");
    addCategoryItem(catPlex, "Demultiplexer", "Demultiplexer (DEMUX)");
    addCategoryItem(catPlex, "BinaryDecoder", "Decoder");
    addCategoryItem(catPlex, "PriorityEncoder", "Priority Encoder");
    addCategoryItem(catPlex, "BitSelector", "Bit Selector");

    // 4. Arithmetic
    auto* catArith = new QTreeWidgetItem(tree_, QStringList{"Arithmetic"});
    addCategoryItem(catArith, "Adder", "Adder");
    addCategoryItem(catArith, "Subtractor", "Subtractor");
    addCategoryItem(catArith, "Multiplier", "Multiplier");
    addCategoryItem(catArith, "Divider", "Divider");
    addCategoryItem(catArith, "Negator", "Negator");
    addCategoryItem(catArith, "Comparator", "Comparator");
    addCategoryItem(catArith, "Shifter", "Shifter");

    // 5. Sequential & Memory
    auto* catSeq = new QTreeWidgetItem(tree_, QStringList{"Sequential & Memory"});
    addCategoryItem(catSeq, "DFlipFlop", "D Flip-Flop");
    addCategoryItem(catSeq, "TFlipFlop", "T Flip-Flop");
    addCategoryItem(catSeq, "JKFlipFlop", "JK Flip-Flop");
    addCategoryItem(catSeq, "SRFlipFlop", "SR Flip-Flop");
    addCategoryItem(catSeq, "Register", "Register");
    addCategoryItem(catSeq, "ShiftRegister", "Shift Register");
    addCategoryItem(catSeq, "BinaryCounter", "Binary Counter");
    addCategoryItem(catSeq, "RAM", "RAM (Random Access Memory)");
    addCategoryItem(catSeq, "ROM", "ROM (Read-Only Memory)");

    // 6. I/O & Displays
    auto* catIO = new QTreeWidgetItem(tree_, QStringList{"I/O & Displays"});
    addCategoryItem(catIO, "PushButton", "Push Button");
    addCategoryItem(catIO, "ToggleSwitch", "Toggle Switch");
    addCategoryItem(catIO, "DipSwitch", "DIP Switch Bank");
    addCategoryItem(catIO, "Led", "LED");
    addCategoryItem(catIO, "SevenSegmentDisplay", "7-Segment Display");
    addCategoryItem(catIO, "HexDigitDisplay", "Hex Digit Display");
    addCategoryItem(catIO, "DotMatrixDisplay", "Dot Matrix Display");
    addCategoryItem(catIO, "TtyTerminal", "TTY Terminal");

    // 7. Microarchitecture Pack
    auto* catMicro = new QTreeWidgetItem(tree_, QStringList{"Microarchitecture"});
    addCategoryItem(catMicro, "RegisterFile", "Register File");
    addCategoryItem(catMicro, "Alu", "ALU (4-Flag Arithmetic Unit)");
    addCategoryItem(catMicro, "MemoryBusController", "Memory Bus Controller");
    addCategoryItem(catMicro, "ProgramCounterSequencer", "PC Sequencer");

    // 8. Verilog HDL
    auto* catVerilog = new QTreeWidgetItem(tree_, QStringList{"Verilog HDL"});
    addCategoryItem(catVerilog, "VerilogComponent", "Verilog Block");

    tree_->expandAll();
}

void ComponentPalette::onSearchTextChanged(const QString& filter_text) {
    QString q = filter_text.trimmed();
    bool empty = q.isEmpty();

    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        auto* cat = tree_->topLevelItem(i);
        bool anyMatch = false;

        for (int j = 0; j < cat->childCount(); ++j) {
            auto* child = cat->child(j);
            bool match = empty || child->text(0).contains(q, Qt::CaseInsensitive) ||
                         child->data(0, Qt::UserRole).toString().contains(q, Qt::CaseInsensitive);
            child->setHidden(!match);
            if (match) anyMatch = true;
        }

        cat->setHidden(!empty && !anyMatch);
        if (!empty && anyMatch) {
            cat->setExpanded(true);
        }
    }
}

void ComponentPalette::onItemClicked(QTreeWidgetItem* item, int) {
    if (!item || item->childCount() > 0) return;
    QString type_name = item->data(0, Qt::UserRole).toString();
    if (!type_name.isEmpty()) {
        emit componentPlacementRequested(type_name);
    }
}

void ComponentPalette::onItemDoubleClicked(QTreeWidgetItem* item, int) {
    if (!item || item->childCount() > 0) return;
    QString type_name = item->data(0, Qt::UserRole).toString();
    if (!type_name.isEmpty()) {
        emit componentPlacementRequested(type_name);
    }
}

} // namespace logicpp::gui
