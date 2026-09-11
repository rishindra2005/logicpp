#pragma once

#include <QDockWidget>
#include <QWidget>
#include <QScrollBar>
#include <QString>
#include <QPointer>
#include <vector>
#include <unordered_map>
#include "logicpp/core/types.hpp"

namespace logicpp::adapter {
class SimulationController;
}

namespace logicpp::gui {

struct SignalTransition {
    uint64_t sim_time{0};
    core::LogicVector value;
};

struct WaveformChannel {
    uint32_t net_id{0};
    QString name;
    uint8_t bit_width{1};
    std::vector<SignalTransition> transitions;
};

class WaveformArea;

class WaveformView : public QDockWidget {
    Q_OBJECT

public:
    explicit WaveformView(adapter::SimulationController* controller = nullptr, QWidget* parent = nullptr);
    ~WaveformView() override;

    void setSimulationController(adapter::SimulationController* controller);

    void addChannel(uint32_t net_id, const QString& name, uint8_t bit_width = 1);
    void removeChannel(uint32_t net_id);
    void clearAll();
    bool exportVcd(const QString& file_path);

    [[nodiscard]] const std::vector<WaveformChannel>& channels() const noexcept { return channels_; }
    [[nodiscard]] uint64_t maxTime() const noexcept { return current_time_; }
    [[nodiscard]] double timeScale() const noexcept { return pixels_per_tick_; }

public slots:
    void onNetStateChanged(logicpp::core::NetId net_id, const logicpp::core::LogicVector& val);
    void onNetStatesBatchChanged(const std::vector<std::pair<uint32_t, core::LogicVector>>& batch);
    void onTimeAdvanced(logicpp::core::SimTime new_time);

    void zoomIn();
    void zoomOut();
    void resetZoom();

private:
    QPointer<adapter::SimulationController> controller_{nullptr};
    std::vector<WaveformChannel> channels_;
    std::unordered_map<uint32_t, size_t> net_to_channel_index_;
    uint64_t current_time_{0};
    double pixels_per_tick_{4.0};

    WaveformArea* waveform_area_{nullptr};
};

class WaveformArea : public QWidget {
    Q_OBJECT

public:
    explicit WaveformArea(WaveformView* parent);
    ~WaveformArea() override = default;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    WaveformView* view_{nullptr};
};

} // namespace logicpp::gui
