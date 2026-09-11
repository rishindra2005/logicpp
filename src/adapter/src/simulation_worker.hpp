#pragma once

#include <QObject>
#include <QTimer>
#include <memory>
#include <mutex>
#include <atomic>
#include "logicpp/core/engine.hpp"
#include "logicpp/core/types.hpp"

namespace logicpp::adapter {

class SimulationWorker : public QObject {
    Q_OBJECT

public:
    SimulationWorker(std::shared_ptr<logicpp::core::SimulationEngine> engine,
                     std::mutex* engine_mutex,
                     QObject* parent = nullptr);
    ~SimulationWorker() override;

    void requestStop() noexcept;
    void requestPause() noexcept;

public slots:
    void startWorker(double freq_hz);
    void pauseWorker();
    void setFrequencyWorker(double freq_hz);
    void cleanup();

signals:
    void workerStatusChanged(logicpp::core::SimStatus status);

private slots:
    void onTickTimer();

private:
    void updateTimerConfig();

    std::shared_ptr<logicpp::core::SimulationEngine> engine_;
    std::mutex* engine_mutex_{nullptr};
    QTimer* tick_timer_{nullptr};

    std::atomic<bool> running_{false};
    std::atomic<bool> stop_requested_{false};
    double frequency_hz_{100.0};
    uint32_t ticks_per_batch_{1};
};

} // namespace logicpp::adapter
