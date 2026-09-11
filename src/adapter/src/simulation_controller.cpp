#include "logicpp/adapter/simulation_controller.hpp"
#include "simulation_worker.hpp"
#include <QMetaObject>

#if __has_include("logicpp/verilog/verilog_component.hpp")
#include "logicpp/verilog/verilog_component.hpp"
#define LOGICPP_HAS_VERILOG 1
#else
#define LOGICPP_HAS_VERILOG 0
#endif

namespace logicpp::adapter {

SimulationController::SimulationController(std::shared_ptr<logicpp::core::SimulationEngine> engine,
                                           QObject* parent)
    : QObject(parent),
      engine_(std::move(engine)) {
    initialize();
}

SimulationController::SimulationController(logicpp::core::EngineConfig config,
                                           QObject* parent)
    : QObject(parent),
      engine_(std::make_shared<logicpp::core::SimulationEngine>(config)) {
    initialize();
}

void SimulationController::initialize() {
    qRegisterMetaType<logicpp::core::LogicVector>("logicpp::core::LogicVector");
    qRegisterMetaType<logicpp::core::LogicVector>("LogicVector");
    qRegisterMetaType<logicpp::core::SimStatus>("logicpp::core::SimStatus");
    qRegisterMetaType<logicpp::core::SimStatus>("SimStatus");
    qRegisterMetaType<logicpp::core::NetId>("logicpp::core::NetId");
    qRegisterMetaType<logicpp::core::PinId>("logicpp::core::PinId");
    qRegisterMetaType<logicpp::core::SimTime>("logicpp::core::SimTime");
    qRegisterMetaType<logicpp::core::DeltaCycle>("logicpp::core::DeltaCycle");
    qRegisterMetaType<std::vector<std::pair<uint32_t, logicpp::core::LogicVector>>>(
        "std::vector<std::pair<uint32_t,logicpp::core::LogicVector>>");

    if (engine_) {
        engine_->add_listener(this);
    }

    gui_refresh_timer_ = new QTimer(this);
    gui_refresh_timer_->setTimerType(Qt::PreciseTimer);
    gui_refresh_timer_->setInterval(16); // ~60 FPS (16.6ms)
    connect(gui_refresh_timer_, &QTimer::timeout, this, &SimulationController::onGuiRefreshTimer);

    worker_thread_ = new QThread(this);
    worker_ = new SimulationWorker(engine_, &engine_mutex_);
    worker_->moveToThread(worker_thread_);

    connect(worker_, &SimulationWorker::workerStatusChanged,
            this, &SimulationController::onWorkerStatusChanged,
            Qt::QueuedConnection);

    worker_thread_->start();
}

void SimulationController::startRefreshTimer() {
    if (!gui_refresh_timer_) return;
    if (QThread::currentThread() == gui_refresh_timer_->thread()) {
        gui_refresh_timer_->start();
    } else {
        QMetaObject::invokeMethod(gui_refresh_timer_, "start", Qt::QueuedConnection);
    }
}

void SimulationController::stopRefreshTimer() {
    if (!gui_refresh_timer_) return;
    if (QThread::currentThread() == gui_refresh_timer_->thread()) {
        gui_refresh_timer_->stop();
    } else {
        QMetaObject::invokeMethod(gui_refresh_timer_, "stop", Qt::QueuedConnection);
    }
}

SimulationController::~SimulationController() {
    pause();
    stopRefreshTimer();

    if (worker_ && worker_thread_ && worker_thread_->isRunning()) {
        QMetaObject::invokeMethod(worker_, "cleanup", Qt::BlockingQueuedConnection);
    } else if (worker_) {
        worker_->requestStop();
    }

    if (worker_thread_) {
        worker_thread_->quit();
        worker_thread_->wait();
        delete worker_;
        worker_ = nullptr;
    }

    if (engine_) {
        engine_->remove_listener(this);
    }
}

std::shared_ptr<logicpp::core::SimulationEngine> SimulationController::engine() const noexcept {
    return engine_;
}

logicpp::core::SimStatus SimulationController::status() const noexcept {
    std::unique_lock<std::mutex> lock(engine_mutex_);
    return engine_ ? engine_->status() : logicpp::core::SimStatus::Idle;
}

logicpp::core::SimTime SimulationController::currentTime() const noexcept {
    std::unique_lock<std::mutex> lock(engine_mutex_);
    return engine_ ? engine_->current_time() : 0;
}

logicpp::core::DeltaCycle SimulationController::currentDelta() const noexcept {
    std::unique_lock<std::mutex> lock(engine_mutex_);
    return engine_ ? engine_->current_delta() : 0;
}

double SimulationController::frequency() const noexcept {
    return frequency_hz_;
}

bool SimulationController::isRunning() const noexcept {
    return is_running_.load(std::memory_order_acquire);
}

bool SimulationController::isPaused() const noexcept {
    return status() == logicpp::core::SimStatus::Paused;
}

void SimulationController::on_net_state_changed(logicpp::core::NetId net_id, const logicpp::core::LogicVector& new_value) {
    std::lock_guard<std::mutex> lock(dirty_mutex_);
    dirty_nets_[net_id] = new_value;
}

void SimulationController::on_time_advanced(logicpp::core::SimTime new_time, logicpp::core::DeltaCycle delta) {
    (void)new_time;
    (void)delta;
}

void SimulationController::on_delta_cycle_finished(logicpp::core::DeltaCycle delta) {
    if (!isRunning()) {
        emit deltaCycleFinished(delta);
    }
}

void SimulationController::on_step_finished(logicpp::core::SimTime current_time) {
    if (!isRunning()) {
        emit stepFinished(current_time);
    }
}

void SimulationController::on_simulation_status_changed(logicpp::core::SimStatus status) {
    emit statusChanged(status);
}

void SimulationController::on_oscillation_detected(logicpp::core::NetId net_id, uint32_t toggle_count) {
    is_running_.store(false, std::memory_order_release);
    emit oscillationDetected(net_id, toggle_count);
    emit statusChanged(logicpp::core::SimStatus::OscillationHalted);
}

void SimulationController::on_error(std::string_view message) {
    QString qmsg = QString::fromUtf8(message.data(), static_cast<qsizetype>(message.size()));
    emit errorOccurred(qmsg);
    emit simulationError(qmsg);
}

void SimulationController::start() {
    if (is_running_.load(std::memory_order_acquire)) return;

    is_running_.store(true, std::memory_order_release);
    startRefreshTimer();

    if (worker_ && worker_thread_ && worker_thread_->isRunning() && QThread::currentThread() != worker_thread_) {
        QMetaObject::invokeMethod(worker_, "startWorker", Qt::BlockingQueuedConnection,
                                  Q_ARG(double, frequency_hz_));
    } else if (worker_) {
        worker_->startWorker(frequency_hz_);
    }
    emit statusChanged(logicpp::core::SimStatus::Running);
}

void SimulationController::pause() {
    is_running_.store(false, std::memory_order_release);
    if (worker_) {
        worker_->requestPause();
        if (worker_thread_ && worker_thread_->isRunning() && QThread::currentThread() != worker_thread_) {
            QMetaObject::invokeMethod(worker_, "pauseWorker", Qt::BlockingQueuedConnection);
        } else {
            worker_->pauseWorker();
        }
    }
    stopRefreshTimer();

    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->pause();
        }
    }

    flushUpdates();
    emit statusChanged(logicpp::core::SimStatus::Paused);
}

void SimulationController::stop() {
    pause();
    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->stop();
        }
    }
    flushUpdates();
    emit statusChanged(logicpp::core::SimStatus::Idle);
}

void SimulationController::reset() {
    if (isRunning()) {
        pause();
    }

    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->reset();
        }
    }

    {
        std::lock_guard<std::mutex> lock(dirty_mutex_);
        dirty_nets_.clear();
        if (engine_) {
            for (const auto& net : engine_->netlist().nets()) {
                dirty_nets_[net.id] = net.current_value;
            }
        }
    }

    flushUpdates();
    emit statusChanged(logicpp::core::SimStatus::Idle);
    emit timeAdvanced(0);
    emit timeAdvancedWithDelta(0, 0);
}

void SimulationController::stepTick(uint32_t count) {
    if (isRunning()) {
        pause();
    }

    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->step_tick(count);
        }
    }

    flushUpdates();
}

void SimulationController::stepDelta() {
    if (isRunning()) {
        pause();
    }

    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->step_delta();
        }
    }

    flushUpdates();
}

void SimulationController::setFrequency(double hz) {
    frequency_hz_ = hz;
    if (isRunning()) {
        QMetaObject::invokeMethod(worker_, "setFrequencyWorker", Qt::QueuedConnection,
                                  Q_ARG(double, frequency_hz_));
    }
}

void SimulationController::pokePin(uint32_t pin_id, const logicpp::core::LogicVector& value) {
    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->poke_pin(pin_id, value);
        }
    }
    if (!isRunning()) {
        flushUpdates();
    }
}

void SimulationController::pokeNet(uint32_t net_id, const logicpp::core::LogicVector& value) {
    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            engine_->poke_net(net_id, value);
        }
    }
    if (!isRunning()) {
        flushUpdates();
    }
}

void SimulationController::recompileVerilogBlock(uint32_t component_id, const QString& source) {
#if LOGICPP_HAS_VERILOG
    std::unique_lock<std::mutex> lock(engine_mutex_);
    if (!engine_) return;

    core::Component* comp = engine_->netlist().get_component(component_id);
    if (!comp) {
        QString err = QString("recompileVerilogBlock: Component ID %1 not found").arg(component_id);
        emit errorOccurred(err);
        emit simulationError(err);
        return;
    }

    auto* verilog_comp = dynamic_cast<logicpp::verilog::VerilogComponent*>(comp);
    if (!verilog_comp) {
        QString err = QString("recompileVerilogBlock: Component ID %1 is not a VerilogComponent").arg(component_id);
        emit errorOccurred(err);
        emit simulationError(err);
        return;
    }

    std::string src_str = source.toStdString();
    auto result = verilog_comp->set_source(engine_->netlist(), src_str);
    if (!result) {
        QString err = QString::fromStdString(result.error());
        emit errorOccurred(err);
        emit simulationError(err);
        return;
    }

    engine_->elaborate();
    if (!isRunning()) {
        flushUpdates();
    }
#else
    Q_UNUSED(component_id);
    Q_UNUSED(source);
    QString err = "Verilog subsystem is not available in this build.";
    emit errorOccurred(err);
    emit simulationError(err);
#endif
}

void SimulationController::onGuiRefreshTimer() {
    flushUpdates();
}

void SimulationController::onWorkerStatusChanged(logicpp::core::SimStatus status) {
    if (status == logicpp::core::SimStatus::OscillationHalted ||
        status == logicpp::core::SimStatus::Error) {
        is_running_.store(false, std::memory_order_release);
        stopRefreshTimer();
    }
    flushUpdates();
    emit statusChanged(status);
}

void SimulationController::flushUpdates() {
    std::vector<std::pair<uint32_t, logicpp::core::LogicVector>> batch;
    {
        std::lock_guard<std::mutex> lock(dirty_mutex_);
        if (!dirty_nets_.empty()) {
            batch.reserve(dirty_nets_.size());
            for (auto& [net, val] : dirty_nets_) {
                batch.emplace_back(net, std::move(val));
            }
            dirty_nets_.clear();
        }
    }

    if (!batch.empty()) {
        emit netStatesBatchChanged(batch);
        for (const auto& [net, val] : batch) {
            emit netStateChanged(net, val);
        }
    }

    logicpp::core::SimTime cur_time{0};
    logicpp::core::DeltaCycle cur_delta{0};
    {
        std::unique_lock<std::mutex> lock(engine_mutex_);
        if (engine_) {
            cur_time = engine_->current_time();
            cur_delta = engine_->current_delta();
        }
    }

    if (cur_time != last_emitted_time_ || cur_delta != last_emitted_delta_) {
        last_emitted_time_ = cur_time;
        last_emitted_delta_ = cur_delta;
        emit timeAdvanced(cur_time);
        emit timeAdvancedWithDelta(cur_time, cur_delta);
    }
}

} // namespace logicpp::adapter
