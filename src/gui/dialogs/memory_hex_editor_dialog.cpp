#include "logicpp/gui/dialogs/memory_hex_editor_dialog.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <iomanip>
#include <sstream>

namespace logicpp::gui {

MemoryHexEditorDialog::MemoryHexEditorDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Memory Hex Editor");
    resize(650, 400);

    auto* layout = new QVBoxLayout(this);

    table_ = new QTableWidget(this);
    table_->setColumnCount(17); // 16 hex columns + 1 ASCII column
    QStringList headers;
    for (int i = 0; i < 16; ++i) {
        headers << QString("%1").arg(i, 2, 16, QChar('0')).toUpper();
    }
    headers << "ASCII";
    table_->setHorizontalHeaderLabels(headers);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table_);

    auto* btnLayout = new QHBoxLayout();
    btn_apply_ = new QPushButton("Apply", this);
    btn_close_ = new QPushButton("Close", this);

    connect(btn_apply_, &QPushButton::clicked, this, &MemoryHexEditorDialog::onApplyClicked);
    connect(btn_close_, &QPushButton::clicked, this, &QDialog::accept);

    btnLayout->addStretch();
    btnLayout->addWidget(btn_apply_);
    btnLayout->addWidget(btn_close_);
    layout->addLayout(btnLayout);

    connect(table_, &QTableWidget::cellChanged, this, &MemoryHexEditorDialog::onCellChanged);
}

void MemoryHexEditorDialog::setMemoryData(const std::vector<uint8_t>& data) {
    data_ = data;
    refreshTable();
}

void MemoryHexEditorDialog::refreshTable() {
    updating_table_ = true;
    int rows = static_cast<int>((data_.size() + 15) / 16);
    table_->setRowCount(rows);

    for (int r = 0; r < rows; ++r) {
        QString rowHeader = QString("%1:").arg(r * 16, 4, 16, QChar('0')).toUpper();
        table_->setVerticalHeaderItem(r, new QTableWidgetItem(rowHeader));

        QString ascii;
        for (int c = 0; c < 16; ++c) {
            size_t idx = static_cast<size_t>(r * 16 + c);
            if (idx < data_.size()) {
                uint8_t b = data_[idx];
                QString hexVal = QString("%1").arg(b, 2, 16, QChar('0')).toUpper();
                table_->setItem(r, c, new QTableWidgetItem(hexVal));
                ascii.append((b >= 32 && b <= 126) ? QChar(b) : QChar('.'));
            } else {
                table_->setItem(r, c, new QTableWidgetItem("00"));
                ascii.append('.');
            }
        }
        auto* asciiItem = new QTableWidgetItem(ascii);
        asciiItem->setFlags(asciiItem->flags() & ~Qt::ItemIsEditable);
        table_->setItem(r, 16, asciiItem);
    }
    updating_table_ = false;
}

void MemoryHexEditorDialog::onCellChanged(int row, int col) {
    if (updating_table_ || col >= 16) return;

    size_t idx = static_cast<size_t>(row * 16 + col);
    if (idx < data_.size()) {
        auto* item = table_->item(row, col);
        if (item) {
            bool ok = false;
            uint8_t val = static_cast<uint8_t>(item->text().toUInt(&ok, 16));
            if (ok) {
                data_[idx] = val;
            }
        }
    }
}

void MemoryHexEditorDialog::onApplyClicked() {
    emit memoryApplied(data_);
    accept();
}

} // namespace logicpp::gui
