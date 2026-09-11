#pragma once

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <vector>
#include <cstdint>

namespace logicpp::gui {

class MemoryHexEditorDialog : public QDialog {
    Q_OBJECT

public:
    explicit MemoryHexEditorDialog(QWidget* parent = nullptr);
    ~MemoryHexEditorDialog() override = default;

    void setMemoryData(const std::vector<uint8_t>& data);
    [[nodiscard]] const std::vector<uint8_t>& memoryData() const noexcept { return data_; }

signals:
    void memoryApplied(const std::vector<uint8_t>& data);

private slots:
    void onCellChanged(int row, int col);
    void onApplyClicked();

private:
    std::vector<uint8_t> data_;
    QTableWidget* table_{nullptr};
    QPushButton* btn_apply_{nullptr};
    QPushButton* btn_close_{nullptr};

    void refreshTable();
    bool updating_table_{false};
};

} // namespace logicpp::gui
