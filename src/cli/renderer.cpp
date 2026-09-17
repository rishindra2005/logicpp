#include "renderer.hpp"

#include <QImage>
#include <QPainter>
#include <QColor>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QRectF>
#include <QPointF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>

#include <filesystem>
#include <cmath>

namespace logicpp::cli {

bool SchematicRenderer::render_to_png(
    const std::string& circuit_json_path,
    const std::string& output_png_path,
    const RenderOptions& options,
    std::string& error_message
) {
    // 1. Read JSON schematic
    QFile file(QString::fromStdString(circuit_json_path));
    if (!file.open(QIODevice::ReadOnly)) {
        error_message = "Error: Cannot open circuit file: " + circuit_json_path;
        return false;
    }

    QJsonParseError parse_err;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse_err);
    file.close();

    if (parse_err.error != QJsonParseError::NoError || !doc.isObject()) {
        error_message = "JSON parse error: " + parse_err.errorString().toStdString();
        return false;
    }

    QJsonObject root = doc.object();
    QJsonArray comps_arr = root["components"].toArray();
    QJsonArray wires_arr = root["wires"].toArray();

    // 2. Allocate headless QImage without QApplication
    uint32_t w = (options.width > 0) ? options.width : 1920;
    uint32_t h = (options.height > 0) ? options.height : 1080;

    QImage image(static_cast<int>(w), static_cast<int>(h), QImage::Format_ARGB32);
    image.fill(QColor("#181a1f")); // Dark EDA theme

    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        // 3. Draw 20px dot grid
        QPen grid_pen(QColor("#282c34"));
        grid_pen.setWidth(1);
        painter.setPen(grid_pen);
        for (int x = 20; x < static_cast<int>(w); x += 20) {
            for (int y = 20; y < static_cast<int>(h); y += 20) {
                painter.drawPoint(x, y);
            }
        }

        // 4. Draw wires and segments
        for (const auto& w_val : wires_arr) {
            QJsonObject w_obj = w_val.toObject();
            int bit_width = w_obj["bit_width"].toInt(1);

            qreal pen_width = (bit_width > 1) ? 3.0 : 1.5;
            QPen wire_pen(QColor("#00e676"), pen_width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter.setPen(wire_pen);

            QJsonArray segs_arr = w_obj["segments"].toArray();
            for (const auto& s_val : segs_arr) {
                QJsonObject s_obj = s_val.toObject();
                qreal x1 = s_obj["x1"].toDouble();
                qreal y1 = s_obj["y1"].toDouble();
                qreal x2 = s_obj["x2"].toDouble();
                qreal y2 = s_obj["y2"].toDouble();
                painter.drawLine(QPointF(x1, y1), QPointF(x2, y2));
            }

            // 5. Draw solder junction dots
            QJsonArray juncs_arr = w_obj["junctions"].toArray();
            painter.setBrush(QBrush(QColor("#00e676")));
            painter.setPen(Qt::NoPen);
            for (const auto& j_val : juncs_arr) {
                QJsonObject j_obj = j_val.toObject();
                qreal jx = j_obj["x"].toDouble();
                qreal jy = j_obj["y"].toDouble();
                painter.drawEllipse(QPointF(jx, jy), 3.5, 3.5);
            }
        }

        // 6. Draw components
        for (const auto& c_val : comps_arr) {
            QJsonObject c_obj = c_val.toObject();

            QJsonObject pos_obj = c_obj["position"].toObject();
            qreal cx = pos_obj["x"].toDouble(100);
            qreal cy = pos_obj["y"].toDouble(100);

            QString comp_type = c_obj["type"].toString();
            QString comp_name = c_obj["name"].toString();
            if (comp_name.isEmpty()) comp_name = comp_type;

            qreal comp_w = 70.0;
            qreal comp_h = 50.0;
            if (comp_type == "VerilogComponent") {
                comp_w = 120.0;
                comp_h = 100.0;
            } else if (comp_type == "DotMatrixDisplay") {
                comp_w = 100.0;
                comp_h = 100.0;
            } else if (comp_type == "TtyTerminal") {
                comp_w = 140.0;
                comp_h = 90.0;
            } else if (comp_type == "HexDigitDisplay" || comp_type == "SevenSegmentDisplay") {
                comp_w = 40.0;
                comp_h = 80.0;
            } else if (comp_type == "InputPin" || comp_type == "OutputPin" || comp_type == "Clock") {
                comp_w = 40.0;
                comp_h = 24.0;
            }

            QRectF box_rect(cx - comp_w / 2.0, cy - comp_h / 2.0, comp_w, comp_h);

            // Draw component box
            QPen box_pen(QColor("#61afef"), 1.5);
            QBrush box_brush(QColor("#21252b"));
            painter.setPen(box_pen);
            painter.setBrush(box_brush);
            painter.drawRoundedRect(box_rect, 4.0, 4.0);

            // Draw component internal badge
            QRectF inner_badge(box_rect.x() + 4, box_rect.y() + 4, box_rect.width() - 8, box_rect.height() - 8);
            QPen badge_pen(QColor("#3e4451"), 1.0);
            QBrush badge_brush(QColor("#282c34"));
            painter.setPen(badge_pen);
            painter.setBrush(badge_brush);
            painter.drawRoundedRect(inner_badge, 2.0, 2.0);
            // Draw port terminal stubs
            QPen stub_pen(QColor("#98c379"), 2.0);
            painter.setPen(stub_pen);
            painter.drawLine(QPointF(box_rect.left() - 6, cy), QPointF(box_rect.left(), cy));
            painter.drawLine(QPointF(box_rect.right(), cy), QPointF(box_rect.right() + 6, cy));
        }

        painter.end();
    }

    // 7. Ensure output directory exists and save PNG
    try {
        std::filesystem::path p(output_png_path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    } catch (...) {
        // Fallback
    }

    if (!image.save(QString::fromStdString(output_png_path), "PNG")) {
        error_message = "Error: Failed to write PNG image to: " + output_png_path;
        return false;
    }

    return true;
}

} // namespace logicpp::cli
