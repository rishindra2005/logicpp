#pragma once

#include <QObject>
#include <QThread>
#include <QTimer>
#include <QString>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <atomic>

#include "logicpp/core/types.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/listener.hpp"
#include "logicpp/core/netlist.hpp"

namespace logicpp::adapter {

class SimulationWorker;

class SimulationController : public QObject, public logicpp::core::ISimulationListener {
    Q_OBJECT

public:
    explicit SimulationController(std::shared_ptr<logicpp::core::SimulationEngine> engine,
                                  QObject* parent = nullptr);
    explicit SimulationController(logicpp::core::EngineConfig config = {},
                                  QObject* parent = nullptr);
    ~SimulationController() override;

    SimulationController(const SimulationController&) = delete;
    SimulationController& operator=(const SimulationController&) = delete;

    [[nodiscard]] std::shared_ptr<logicpp::core::SimulationEngine> engine() const noexcept;
    [[nodiscard]] logicpp::core::SimStatus status() const noexcept;
    [[nodiscard]] logicpp::core::SimTime currentTime() const noexcept;
    [[nodiscard]] logicpp::core::DeltaCycle currentDelta() const noexcept;
    [[nodiscard]] double frequency() const noexcept;
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] bool isPaused() const noexcept;

    // ISimulationListener interface implementation (called from engine thread)
    void on_net_state_changed(logicpp::core::NetId net_id, const logicpp::core::LogicVector& new_value) override;
    void on_time_advanced(logicpp::core::SimTime new_time, logicpp::core::DeltaCycle delta) override;
    void on_delta_cycle_finished(logicpp::core::DeltaCycle delta) override;
    void on_step_finished(logicpp::core::SimTime current_time) override;
    void on_simulation_status_changed(logicpp::core::SimStatus status) override;
    void on_oscillation_detected(logicpp::core::NetId net_id, uint32_t toggle_count) override;
    void on_error(std::string_view message) override;

public slots:
    void start();
    void pause();
    void stop();
    void reset();
    void stepTick(uint32_t count = 1);
    void stepDelta();
    void setFrequency(double hz);
    void pokePin(uint32_t pin_id, const logicpp::core::LogicVector& value);
    void pokeNet(uint32_t net_id, const logicpp::core::LogicVector& value);
    void recompileVerilogBlock(uint32_t component_id, const QString& source);
    void flushUpdates();

signals:
    // Required DISPATCH signals:
    void netStateChanged(logicpp::core::NetId net, const logicpp::core::LogicVector& val);
    void timeAdvanced(logicpp::core::SimTime time);
    void deltaCycleFinished(logicpp::core::DeltaCycle delta);
    void stepFinished(logicpp::core::SimTime currentTime);
    void oscillationDetected(logicpp::core::NetId net, uint32_t toggleCount);
    void errorOccurred(const QString& msg);

    // Specification extensions & batching:
    void netStatesBatchChanged(const std::vector<std::pair<uint32_t, logicpp::core::LogicVector>>& batch);
    void timeAdvancedWithDelta(logicpp::core::SimTime time, logicpp::core::DeltaCycle delta);
    void statusChanged(logicpp::core::SimStatus status);
    void simulationError(const QString& message);

private slots:
    void onGuiRefreshTimer();
    void onWorkerStatusChanged(logicpp::core::SimStatus status);

private:
    void initialize();
    void startRefreshTimer();
    void stopRefreshTimer();

    std::shared_ptr<logicpp::core::SimulationEngine> engine_;
    QThread* worker_thread_{nullptr};
    SimulationWorker* worker_{nullptr};
    QTimer* gui_refresh_timer_{nullptr};

    mutable std::mutex engine_mutex_;
    mutable std::mutex dirty_mutex_;
    std::unordered_map<uint32_t, logicpp::core::LogicVector> dirty_nets_;

    double frequency_hz_{100.0};
    std::atomic<bool> is_running_{false};
    logicpp::core::SimTime last_emitted_time_{0};
    logicpp::core::DeltaCycle last_emitted_delta_{0};
};

} // namespace logicpp::adapter

namespace logicpp {
    using SimulationController = adapter::SimulationController;
}
