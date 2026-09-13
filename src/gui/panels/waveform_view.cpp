#include "logicpp/gui/panels/waveform_view.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include <QPainter>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QFile>
#include <QTextStream>
#include <algorithm>

namespace logicpp::gui {

WaveformView::WaveformView(adapter::SimulationController* controller, QWidget* parent)
    : QDockWidget("Timing Waveform Scope", parent) {
    setObjectName("WaveformViewDock");
    setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);

    auto* container = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // Toolbar
    auto* toolLayout = new QHBoxLayout();
    auto* btnZoomIn = new QPushButton("+", container);
    btnZoomIn->setFixedWidth(30);
    auto* btnZoomOut = new QPushButton("-", container);
    btnZoomOut->setFixedWidth(30);
    auto* btnReset = new QPushButton("1:1", container);
    btnReset->setFixedWidth(40);
    auto* btnClear = new QPushButton("Clear", container);

    connect(btnZoomIn, &QPushButton::clicked, this, &WaveformView::zoomIn);
    connect(btnZoomOut, &QPushButton::clicked, this, &WaveformView::zoomOut);
    connect(btnReset, &QPushButton::clicked, this, &WaveformView::resetZoom);
    connect(btnClear, &QPushButton::clicked, this, &WaveformView::clearAll);

    toolLayout->addWidget(btnZoomIn);
    toolLayout->addWidget(btnZoomOut);
    toolLayout->addWidget(btnReset);
    toolLayout->addWidget(btnClear);
    toolLayout->addStretch();
    mainLayout->addLayout(toolLayout);

    // Scrollable Waveform Area
    auto* scroll = new QScrollArea(container);
    scroll->setWidgetResizable(true);
    waveform_area_ = new WaveformArea(this);
    scroll->setWidget(waveform_area_);
    mainLayout->addWidget(scroll);

    setWidget(container);
    setSimulationController(controller);
}

WaveformView::~WaveformView() {
    if (controller_) {
        controller_->disconnect(this);
        controller_ = nullptr;
    }
}

void WaveformView::setSimulationController(adapter::SimulationController* controller) {
    if (controller_ && controller_ != controller) {
        controller_->disconnect(this);
    }
    controller_ = controller;
    if (controller_) {
        connect(controller_.data(), &adapter::SimulationController::netStateChanged,
                this, &WaveformView::onNetStateChanged);
        connect(controller_.data(), &adapter::SimulationController::netStatesBatchChanged,
                this, &WaveformView::onNetStatesBatchChanged);
        connect(controller_.data(), &adapter::SimulationController::timeAdvanced,
                this, &WaveformView::onTimeAdvanced);
    }
}

void WaveformView::addChannel(uint32_t net_id, const QString& name, uint8_t bit_width) {
    if (net_to_channel_index_.contains(net_id)) return;

    size_t idx = channels_.size();
    channels_.push_back(WaveformChannel{
        .net_id = net_id,
        .name = name.isEmpty() ? QString("Net_%1").arg(net_id) : name,
        .bit_width = bit_width,
        .transitions = {}
    });
    net_to_channel_index_[net_id] = idx;
    waveform_area_->update();
}

void WaveformView::removeChannel(uint32_t net_id) {
    auto it = net_to_channel_index_.find(net_id);
    if (it != net_to_channel_index_.end()) {
        channels_.erase(channels_.begin() + it->second);
        net_to_channel_index_.clear();
        for (size_t i = 0; i < channels_.size(); ++i) {
            net_to_channel_index_[channels_[i].net_id] = i;
        }
        waveform_area_->update();
    }
}

void WaveformView::clearAll() {
    for (auto& ch : channels_) {
        ch.transitions.clear();
    }
    current_time_ = 0;
    waveform_area_->update();
}

void WaveformView::onNetStateChanged(logicpp::core::NetId net_id, const logicpp::core::LogicVector& val) {
    auto it = net_to_channel_index_.find(net_id);
    if (it == net_to_channel_index_.end()) {
        addChannel(net_id, QString("Net_%1").arg(net_id), val.width());
        it = net_to_channel_index_.find(net_id);
    }

    auto& ch = channels_[it->second];
    ch.transitions.push_back(SignalTransition{
        .sim_time = current_time_,
        .value = val
    });
    waveform_area_->update();
}

void WaveformView::onNetStatesBatchChanged(const std::vector<std::pair<uint32_t, core::LogicVector>>& batch) {
    for (const auto& [net, val] : batch) {
        onNetStateChanged(net, val);
    }
}

void WaveformView::onTimeAdvanced(logicpp::core::SimTime new_time) {
    current_time_ = new_time;
    waveform_area_->update();
}

void WaveformView::zoomIn() {
    pixels_per_tick_ = std::min(pixels_per_tick_ * 1.5, 50.0);
    waveform_area_->update();
}

void WaveformView::zoomOut() {
    pixels_per_tick_ = std::max(pixels_per_tick_ / 1.5, 0.5);
    waveform_area_->update();
}

void WaveformView::resetZoom() {
    pixels_per_tick_ = 4.0;
    waveform_area_->update();
}

bool WaveformView::exportVcd(const QString& file_path) {
    QFile file(file_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }

    QTextStream out(&file);
    out << "$date\n   2026-09-10\n$end\n";
    out << "$version\n   LogiCPP EDA Suite 1.0\n$end\n";
    out << "$timescale 1ns $end\n";
    out << "$scope module top $end\n";

    for (size_t i = 0; i < channels_.size(); ++i) {
        const auto& ch = channels_[i];
        QString id_str = QString("v%1").arg(i);
        out << QString("$var wire %1 %2 %3 $end\n").arg(ch.bit_width).arg(id_str).arg(ch.name);
    }
    out << "$upscope $end\n";
    out << "$enddefinitions $end\n";
    out << "$dumpvars\n";

    for (size_t i = 0; i < channels_.size(); ++i) {
        const auto& ch = channels_[i];
        QString id_str = QString("v%1").arg(i);
        if (ch.bit_width == 1) {
            out << "0" << id_str << "\n";
        } else {
            out << "b0 " << id_str << "\n";
        }
    }
    out << "$end\n";

    // Dump transitions grouped by time
    std::map<uint64_t, std::vector<std::pair<QString, QString>>> time_map;
    for (size_t i = 0; i < channels_.size(); ++i) {
        const auto& ch = channels_[i];
        QString id_str = QString("v%1").arg(i);
        for (const auto& tr : ch.transitions) {
            QString val_str = QString::fromStdString(tr.value.to_string());
            time_map[tr.sim_time].emplace_back(id_str, val_str);
        }
    }

    for (const auto& [t, list] : time_map) {
        out << "#" << t << "\n";
        for (const auto& [id_str, val_str] : list) {
            if (val_str.length() == 1) {
                out << val_str << id_str << "\n";
            } else {
                out << "b" << val_str << " " << id_str << "\n";
            }
        }
    }

    file.close();
    return true;
}

// WaveformArea Implementation
WaveformArea::WaveformArea(WaveformView* parent)
    : QWidget(parent), view_(parent) {
    setMinimumHeight(200);
}

void WaveformArea::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(25, 25, 25));

    if (!view_) return;

    const auto& channels = view_->channels();
    if (channels.empty()) {
        painter.setPen(QColor(150, 150, 150));
        painter.drawText(rect(), Qt::AlignCenter, "No active channels traced");
        return;
    }

    int header_width = 120;
    int row_height = 32;
    int total_h = static_cast<int>(channels.size()) * row_height + 30;
    int total_w = std::max(width(), static_cast<int>(header_width + view_->maxTime() * view_->timeScale() + 50));
    setMinimumSize(total_w, total_h);

    // Draw grid & time ruler
    painter.setPen(QPen(QColor(50, 50, 50), 1.0));
    qreal step = 10.0 * view_->timeScale();
    for (qreal x = header_width; x < total_w; x += step) {
        painter.drawLine(QLineF(x, 0, x, total_h));
    }

    // Draw channels
    for (size_t i = 0; i < channels.size(); ++i) {
        const auto& ch = channels[i];
        int y = static_cast<int>(i) * row_height + 20;

        // Label on left
        painter.setPen(QColor(220, 220, 220));
        painter.drawText(QRect(6, y, header_width - 12, row_height), Qt::AlignVCenter | Qt::AlignLeft, ch.name);

        // Waveform trace
        qreal low_y = y + row_height - 6;
        qreal high_y = y + 6;

        if (ch.bit_width == 1) {
            qreal cur_x = header_width;
            core::Logic4 cur_logic = ch.transitions.empty()
                ? core::Logic4::Zero
                : (ch.transitions[0].value.width() > 0 ? ch.transitions[0].value.get_bit(0) : core::Logic4::Zero);

            auto logic_to_y = [high_y, low_y](core::Logic4 v) -> qreal {
                if (v == core::Logic4::One) return high_y;
                if (v == core::Logic4::Zero) return low_y;
                return (high_y + low_y) / 2.0;
            };

            auto logic_to_color = [](core::Logic4 v) -> QColor {
                if (v == core::Logic4::One) return QColor("#00FF00"); // Bright Green
                if (v == core::Logic4::Zero) return QColor("#009900"); // Dark Green
                if (v == core::Logic4::Z) return QColor("#1E90FF");    // Dodger Blue (High-Z)
                return QColor("#FF3333");                             // Red (Unknown/Conflict)
            };

            qreal cur_y = logic_to_y(cur_logic);

            for (const auto& tr : ch.transitions) {
                qreal next_x = header_width + tr.sim_time * view_->timeScale();
                core::Logic4 next_logic = (tr.value.width() > 0) ? tr.value.get_bit(0) : core::Logic4::Zero;
                qreal next_y = logic_to_y(next_logic);

                if (next_x > cur_x) {
                    QPen p(logic_to_color(cur_logic), 2.0);
                    if (cur_logic == core::Logic4::Z) p.setStyle(Qt::DashLine);
                    painter.setPen(p);
                    painter.drawLine(QLineF(cur_x, cur_y, next_x, cur_y));

                    if (next_y != cur_y) {
                        painter.setPen(QPen(QColor(160, 160, 160), 1.0));
                        painter.drawLine(QLineF(next_x, cur_y, next_x, next_y));
                    }
                }

                cur_x = next_x;
                cur_y = next_y;
                cur_logic = next_logic;
            }

            qreal end_x = std::max(static_cast<qreal>(header_width + view_->maxTime() * view_->timeScale()), cur_x + 80.0);
            if (end_x > cur_x) {
                QPen p(logic_to_color(cur_logic), 2.0);
                if (cur_logic == core::Logic4::Z) p.setStyle(Qt::DashLine);
                painter.setPen(p);
                painter.drawLine(QLineF(cur_x, cur_y, end_x, cur_y));
            }
        } else {
            // Bus trace: hexagonal envelopes with value
            painter.setPen(QPen(QColor(0, 200, 255), 1.5));
            painter.setBrush(QBrush(QColor(0, 100, 150, 40)));

            qreal cur_x = header_width;
            core::LogicVector cur_val = ch.transitions.empty()
                ? core::LogicVector(ch.bit_width, core::Logic4::Zero)
                : ch.transitions[0].value;

            for (const auto& tr : ch.transitions) {
                qreal next_x = header_width + tr.sim_time * view_->timeScale();
                if (next_x > cur_x) {
                    painter.drawRect(QRectF(cur_x, high_y, next_x - cur_x, low_y - high_y));
                    if (next_x - cur_x > 15) {
                        painter.setPen(QColor(220, 240, 255));
                        painter.drawText(QRectF(cur_x, high_y, next_x - cur_x, low_y - high_y),
                                         Qt::AlignCenter, QString("0x%1").arg(cur_val.to_uint64_lossy(), 0, 16).toUpper());
                        painter.setPen(QPen(QColor(0, 200, 255), 1.5));
                    }
                }
                cur_x = next_x;
                cur_val = tr.value;
            }

            qreal end_x = std::max(static_cast<qreal>(header_width + view_->maxTime() * view_->timeScale()), cur_x + 80.0);
            if (end_x > cur_x) {
                painter.drawRect(QRectF(cur_x, high_y, end_x - cur_x, low_y - high_y));
                if (end_x - cur_x > 15) {
                    painter.setPen(QColor(220, 240, 255));
                    painter.drawText(QRectF(cur_x, high_y, end_x - cur_x, low_y - high_y),
                                     Qt::AlignCenter, QString("0x%1").arg(cur_val.to_uint64_lossy(), 0, 16).toUpper());
                }
            }
        }
    }
}

} // namespace logicpp::gui
