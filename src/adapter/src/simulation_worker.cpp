#include "simulation_worker.hpp"
#include <cmath>
#include <algorithm>

namespace logicpp::adapter {

SimulationWorker::SimulationWorker(std::shared_ptr<logicpp::core::SimulationEngine> engine,
                                   std::mutex* engine_mutex,
                                   QObject* parent)
    : QObject(parent),
      engine_(std::move(engine)),
      engine_mutex_(engine_mutex) {}

SimulationWorker::~SimulationWorker() {
    cleanup();
}

void SimulationWorker::cleanup() {
    requestStop();
    if (tick_timer_) {
        tick_timer_->stop();
        delete tick_timer_;
        tick_timer_ = nullptr;
    }
}

void SimulationWorker::requestStop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    running_.store(false, std::memory_order_release);
}

void SimulationWorker::requestPause() noexcept {
    running_.store(false, std::memory_order_release);
}

void SimulationWorker::updateTimerConfig() {
    if (!tick_timer_) {
        tick_timer_ = new QTimer(this);
        tick_timer_->setTimerType(Qt::PreciseTimer);
        connect(tick_timer_, &QTimer::timeout, this, &SimulationWorker::onTickTimer);
    }

    if (frequency_hz_ <= 0.0) {
        tick_timer_->setInterval(0);
        ticks_per_batch_ = 1000;
    } else if (frequency_hz_ <= 1000.0) {
        int interval_ms = std::max(1, static_cast<int>(std::round(1000.0 / frequency_hz_)));
        tick_timer_->setInterval(interval_ms);
        ticks_per_batch_ = 1;
    } else {
        tick_timer_->setInterval(1); // 1 ms
        ticks_per_batch_ = static_cast<uint32_t>(std::ceil(frequency_hz_ / 1000.0));
    }
}

void SimulationWorker::startWorker(double freq_hz) {
    if (stop_requested_.load(std::memory_order_acquire)) return;

    frequency_hz_ = freq_hz;
    updateTimerConfig();
    running_.store(true, std::memory_order_release);
    tick_timer_->start();
    emit workerStatusChanged(logicpp::core::SimStatus::Running);
}

void SimulationWorker::pauseWorker() {
    running_.store(false, std::memory_order_release);
    if (tick_timer_) {
        tick_timer_->stop();
    }
    emit workerStatusChanged(logicpp::core::SimStatus::Paused);
}

void SimulationWorker::setFrequencyWorker(double freq_hz) {
    frequency_hz_ = freq_hz;
    if (running_.load(std::memory_order_acquire)) {
        updateTimerConfig();
        tick_timer_->start();
    }
}

void SimulationWorker::onTickTimer() {
    if (!running_.load(std::memory_order_acquire) || stop_requested_.load(std::memory_order_acquire)) {
        return;
    }

    bool should_halt = false;
    logicpp::core::SimStatus final_status = logicpp::core::SimStatus::Running;

    for (uint32_t i = 0; i < ticks_per_batch_; ) {
        uint32_t chunk = std::min<uint32_t>(10, ticks_per_batch_ - i);
        {
            std::unique_lock<std::mutex> lock(*engine_mutex_);
            for (uint32_t c = 0; c < chunk; ++c) {
                if (!running_.load(std::memory_order_acquire) || stop_requested_.load(std::memory_order_acquire)) {
                    break;
                }

                bool active = engine_->step_tick(1);
                if (!active) {
                    final_status = engine_->status();
                    if (final_status == logicpp::core::SimStatus::OscillationHalted ||
                        final_status == logicpp::core::SimStatus::Error) {
                        should_halt = true;
                        break;
                    }
                }
            }
        }
        i += chunk;
        if (!running_.load(std::memory_order_acquire) || stop_requested_.load(std::memory_order_acquire) || should_halt) {
            break;
        }
    }

    if (should_halt) {
        running_.store(false, std::memory_order_release);
        if (tick_timer_) {
            tick_timer_->stop();
        }
        emit workerStatusChanged(final_status);
    }
}

} // namespace logicpp::adapter
