#include "logicpp/gui/items/symbol_renderer.hpp"
#include <QPainterPath>
#include <QFont>
#include <cmath>

namespace logicpp::gui {

void SymbolRenderer::drawTerminalPin(QPainter* painter, const QPointF& pos, bool is_hovered, bool is_inverted, bool is_connected) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (is_hovered) {
        // Glowing halo for magnetic snapping
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(QColor(0, 229, 255, 200), 3.0));
        painter->drawEllipse(pos, 7.0, 7.0);
    }

    if (is_inverted) {
        painter->setBrush(QBrush(is_connected ? QColor(0, 229, 255) : Qt::white));
        painter->setPen(QPen(QColor(30, 30, 30), 1.5));
        painter->drawEllipse(pos, 3.5, 3.5);
    } else if (is_connected) {
        // Solid dot indicating connected wire/net
        painter->setBrush(QBrush(QColor(0, 229, 255)));
        painter->setPen(QPen(QColor(0, 160, 200), 1.0));
        painter->drawEllipse(pos, 3.0, 3.0);
    } else {
        // Hollow ring indicating unconnected pin terminal
        painter->setBrush(QBrush(QColor(30, 35, 40)));
        painter->setPen(QPen(QColor(0, 200, 240), 1.5));
        painter->drawEllipse(pos, 3.0, 3.0);
    }

    painter->restore();
}

void SymbolRenderer::drawGate(QPainter* painter, const QString& type_name, const QRectF& bounds, bool inverted_out) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QPen pen(QColor(40, 40, 40), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QBrush brush(QColor(245, 248, 250));
    painter->setPen(pen);
    painter->setBrush(brush);

    qreal l = bounds.left();
    qreal r = bounds.right();
    qreal t = bounds.top();
    qreal b = bounds.bottom();
    qreal mid_y = bounds.center().y();
    qreal mid_x = bounds.center().x();

    QPainterPath path;

    if (type_name == "AndGate" || type_name == "NandGate") {
        // Flat back, horizontal lines, half-circle front
        path.moveTo(l, t);
        path.lineTo(mid_x, t);
        path.arcTo(QRectF(mid_x - (mid_x - l), t, (r - l), b - t), 90, -180);
        path.lineTo(l, b);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type_name == "OrGate" || type_name == "NorGate") {
        // Concave back arc, two curved arcs meeting at (r, mid_y)
        path.moveTo(l, t);
        path.quadTo(l + 10, mid_y, l, b);
        path.quadTo(mid_x, b, r, mid_y);
        path.quadTo(mid_x, t, l, t);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type_name == "XorGate" || type_name == "XnorGate") {
        // Concave back curve 1 (isolated arc behind body)
        QPainterPath backArc;
        backArc.moveTo(l - 6, t);
        backArc.quadTo(l + 4, mid_y, l - 6, b);
        painter->drawPath(backArc);

        // Body: inner arc + curved front
        path.moveTo(l, t);
        path.quadTo(l + 10, mid_y, l, b);
        path.quadTo(mid_x, b, r, mid_y);
        path.quadTo(mid_x, t, l, t);
        path.closeSubpath();
        painter->drawPath(path);
    } else if (type_name == "NotGate" || type_name == "BufferGate" || type_name == "TriStateBuffer") {
        // Triangle pointing right
        qreal tip_x = inverted_out ? (r - 6) : r;
        path.moveTo(l, t);
        path.lineTo(tip_x, mid_y);
        path.lineTo(l, b);
        path.closeSubpath();
        painter->drawPath(path);

        if (type_name == "TriStateBuffer") {
            // Draw enable line entering from bottom
            painter->drawLine(QPointF(mid_x, b), QPointF(mid_x, b - 8));
        }
    } else {
        // Fallback rectangle
        painter->drawRoundedRect(bounds, 4, 4);
    }

    if (inverted_out) {
        painter->setBrush(Qt::white);
        painter->drawEllipse(QPointF(r - 3, mid_y), 3.0, 3.0);
    }

    painter->restore();
}

void SymbolRenderer::drawPlexer(QPainter* painter, const QString& type_name, const QRectF& bounds, const QString& label) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QPen pen(QColor(40, 40, 40), 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(QBrush(QColor(240, 244, 248)));

    qreal l = bounds.left();
    qreal r = bounds.right();
    qreal t = bounds.top();
    qreal b = bounds.bottom();

    if (type_name == "Multiplexer") {
        // Trapezoid narrowing to the right
        QPolygonF poly;
        poly << QPointF(l, t) << QPointF(r, t + 10)
             << QPointF(r, b - 10) << QPointF(l, b);
        painter->drawPolygon(poly);
    } else if (type_name == "Demultiplexer") {
        // Trapezoid widening to the right
        QPolygonF poly;
        poly << QPointF(l, t + 10) << QPointF(r, t)
             << QPointF(r, b) << QPointF(l, b - 10);
        painter->drawPolygon(poly);
    } else {
        // Decoder / Priority Encoder / BitSelector: rectangle
        painter->drawRoundedRect(bounds, 4, 4);
    }

    // Text Label
    painter->setPen(QColor(30, 30, 30));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(9);
    painter->setFont(font);
    painter->drawText(bounds, Qt::AlignCenter, label.isEmpty() ? type_name : label);

    painter->restore();
}

void SymbolRenderer::drawArithmetic(QPainter* painter, const QString& type_name, const QRectF& bounds, const QString& label) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    painter->setPen(QPen(QColor(40, 40, 40), 2.0));
    painter->setBrush(QBrush(QColor(245, 248, 252)));
    painter->drawRoundedRect(bounds, 4, 4);

    QString symbol = label;
    if (symbol.isEmpty()) {
        if (type_name == "Adder") symbol = "+";
        else if (type_name == "Subtractor") symbol = "-";
        else if (type_name == "Multiplier") symbol = "\xC3\x97"; // ×
        else if (type_name == "Divider") symbol = "\xC3\xB7";    // ÷
        else if (type_name == "Negator") symbol = "-A";
        else if (type_name == "Comparator") symbol = "CMP";
        else if (type_name == "Shifter") symbol = "<<";
        else symbol = type_name;
    }

    painter->setPen(QColor(20, 20, 20));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(12);
    painter->setFont(font);
    painter->drawText(bounds, Qt::AlignCenter, symbol);

    painter->restore();
}

void SymbolRenderer::drawSequential(QPainter* painter, const QString& type_name, const QRectF& bounds, const QString& label) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    painter->setPen(QPen(QColor(40, 40, 40), 2.0));
    painter->setBrush(QBrush(QColor(248, 248, 255)));
    painter->drawRoundedRect(bounds, 4, 4);

    // Draw clock chevron > on left side near bottom
    qreal clk_y = bounds.bottom() - 15;
    QPainterPath clkPath;
    clkPath.moveTo(bounds.left(), clk_y - 6);
    clkPath.lineTo(bounds.left() + 8, clk_y);
    clkPath.lineTo(bounds.left(), clk_y + 6);
    painter->drawPath(clkPath);

    painter->setPen(QColor(20, 20, 20));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(9);
    painter->setFont(font);
    painter->drawText(bounds, Qt::AlignCenter, label.isEmpty() ? type_name : label);

    painter->restore();
}

void SymbolRenderer::drawMemory(QPainter* painter, const QString& type_name, const QRectF& bounds, const QString& label) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    painter->setPen(QPen(QColor(30, 40, 60), 2.0));
    painter->setBrush(QBrush(QColor(235, 240, 248)));
    painter->drawRoundedRect(bounds, 4, 4);

    painter->setPen(QColor(20, 30, 50));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(10);
    painter->setFont(font);
    painter->drawText(bounds, Qt::AlignCenter, label.isEmpty() ? type_name : label);

    painter->restore();
}

void SymbolRenderer::drawMicroarch(QPainter* painter, const QString& type_name, const QRectF& bounds, const QString& label) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    painter->setPen(QPen(QColor(40, 40, 40), 2.0));
    painter->setBrush(QBrush(QColor(240, 242, 246)));

    if (type_name == "Alu") {
        // Standard ALU V-notch chevron polygon
        qreal l = bounds.left();
        qreal r = bounds.right();
        qreal t = bounds.top();
        qreal b = bounds.bottom();
        qreal mid_x = bounds.center().x();

        QPolygonF poly;
        poly << QPointF(l, t)
             << QPointF(mid_x - 15, t)
             << QPointF(mid_x, t + 15)
             << QPointF(mid_x + 15, t)
             << QPointF(r, t)
             << QPointF(r - 10, b)
             << QPointF(l + 10, b);
        painter->drawPolygon(poly);

        painter->setPen(QColor(20, 20, 20));
        QFont font = painter->font();
        font.setBold(true);
        font.setPointSize(10);
        painter->setFont(font);
        painter->drawText(QRectF(l, t + 15, r - l, b - t - 15), Qt::AlignCenter, "ALU");
    } else {
        painter->drawRoundedRect(bounds, 4, 4);
        painter->setPen(QColor(20, 20, 20));
        QFont font = painter->font();
        font.setBold(true);
        font.setPointSize(9);
        painter->setFont(font);
        painter->drawText(bounds, Qt::AlignCenter, label.isEmpty() ? type_name : label);
    }

    painter->restore();
}

void SymbolRenderer::drawDisplay(QPainter* painter, const QString& type_name,
                                const QRectF& bounds, const core::LogicVector& state,
                                bool active, const QString& text, uint8_t seg_mask) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (type_name == "Led") {
        // LED circular bezel
        painter->setPen(QPen(QColor(80, 80, 80), 2.0));
        bool on = (state.get_bit(0) == core::Logic4::One) || active;
        QColor ledColor = on ? QColor(0, 255, 0) : QColor(0, 100, 0);

        painter->setBrush(QBrush(ledColor));
        painter->drawEllipse(bounds);

        if (on) {
            // Bright center highlight
            painter->setBrush(QBrush(QColor(200, 255, 200, 180)));
            painter->setPen(Qt::NoPen);
            painter->drawEllipse(bounds.center() - QPointF(2, 2), bounds.width() * 0.25, bounds.height() * 0.25);
        }
    } else if (type_name == "PushButton") {
        painter->setPen(QPen(QColor(60, 60, 60), 2.0));
        painter->setBrush(active ? QBrush(QColor(180, 180, 180)) : QBrush(QColor(230, 230, 230)));
        painter->drawRoundedRect(bounds, 4, 4);

        painter->setBrush(active ? QBrush(QColor(200, 50, 50)) : QBrush(QColor(230, 70, 70)));
        QRectF btnRect = bounds.adjusted(6, 6, -6, -6);
        painter->drawEllipse(btnRect);
    } else if (type_name == "ToggleSwitch") {
        painter->setPen(QPen(QColor(60, 60, 60), 2.0));
        painter->setBrush(QBrush(QColor(220, 220, 220)));
        painter->drawRoundedRect(bounds, 4, 4);

        bool on = (state.get_bit(0) == core::Logic4::One) || active;
        QRectF rocker = bounds.adjusted(4, 4, -4, -4);
        qreal mid_x = rocker.center().x();
        if (on) {
            painter->setBrush(QBrush(QColor(0, 200, 0)));
            painter->drawRoundedRect(QRectF(mid_x, rocker.top(), rocker.width() / 2, rocker.height()), 2, 2);
        } else {
            painter->setBrush(QBrush(QColor(140, 140, 140)));
            painter->drawRoundedRect(QRectF(rocker.left(), rocker.top(), rocker.width() / 2, rocker.height()), 2, 2);
        }
    } else if (type_name == "SevenSegmentDisplay") {
        painter->setPen(QPen(QColor(50, 54, 60), 2.0));
        painter->setBrush(QBrush(QColor(16, 18, 22))); // Dark display face
        painter->drawRoundedRect(bounds, 4, 4);

        // Draw pin labels next to each terminal pin
        QFont labelFont("Arial", 6, QFont::Bold);
        painter->setFont(labelFont);
        painter->setPen(QColor(120, 130, 145));

        static const char* seg_labels[7] = {"a", "b", "c", "d", "e", "f", "g"};
        for (int i = 0; i < 7; ++i) {
            qreal py = bounds.center().y() - 30.0 + i * 10.0;
            painter->drawText(QRectF(bounds.left() + 2, py - 5, 12, 10), Qt::AlignVCenter | Qt::AlignLeft, seg_labels[i]);
        }
        painter->drawText(QRectF(bounds.right() - 14, bounds.bottom() - 15, 12, 10), Qt::AlignVCenter | Qt::AlignRight, "dp");

        // Segment geometries
        qreal cx = bounds.center().x() + 3.0;
        qreal cy = bounds.center().y();
        qreal hw = 9.0;
        qreal hh = 20.0;
        qreal th = 3.2;

        QRectF segRects[7] = {
            QRectF(cx - hw + 1.5, cy - hh, (hw - 1.5) * 2.0, th),               // a: top
            QRectF(cx + hw - th, cy - hh + th + 0.5, th, hh - 1.5 * th - 1.0),  // b: top-right
            QRectF(cx + hw - th, cy + 0.5 * th + 0.5, th, hh - 1.5 * th - 1.0),  // c: bottom-right
            QRectF(cx - hw + 1.5, cy + hh - th, (hw - 1.5) * 2.0, th),          // d: bottom
            QRectF(cx - hw, cy + 0.5 * th + 0.5, th, hh - 1.5 * th - 1.0),      // e: bottom-left
            QRectF(cx - hw, cy - hh + th + 0.5, th, hh - 1.5 * th - 1.0),      // f: top-left
            QRectF(cx - hw + 1.5, cy - 0.5 * th, (hw - 1.5) * 2.0, th)          // g: middle
        };

        QColor onColor(255, 30, 30);
        QColor offColor(42, 15, 15);
        QPen onPen(QColor(255, 120, 120), 0.6);
        QPen offPen(QColor(55, 20, 20), 0.5);

        for (int i = 0; i < 7; ++i) {
            bool on = (seg_mask & (1U << i)) != 0;
            painter->setBrush(on ? onColor : offColor);
            painter->setPen(on ? onPen : offPen);
            painter->drawRoundedRect(segRects[i], 1.2, 1.2);
        }

        // Draw decimal point (DP)
        QPointF dpPos(cx + hw + 4.5, cy + hh - th * 0.5);
        bool dp_on = ((seg_mask & (1U << 7)) != 0) || active;
        if (dp_on) {
            painter->setBrush(QBrush(QColor(255, 30, 30)));
            painter->setPen(QPen(QColor(255, 120, 120), 1.0));
            painter->drawEllipse(dpPos, 2.5, 2.5);
        } else {
            painter->setBrush(QBrush(QColor(42, 15, 15)));
            painter->setPen(QPen(QColor(55, 20, 20), 0.5));
            painter->drawEllipse(dpPos, 2.5, 2.5);
        }
    } else if (type_name == "HexDigitDisplay") {
        painter->setPen(QPen(QColor(50, 54, 60), 2.0));
        painter->setBrush(QBrush(QColor(16, 18, 22)));
        painter->drawRoundedRect(bounds, 4, 4);

        QString dispChar = text;
        if (dispChar.isEmpty() && state.width() > 0) {
            uint64_t val = state.to_uint64_lossy();
            dispChar = QString::number(val, 16).toUpper();
        }

        painter->setPen(QColor(255, 35, 35));
        QFont font("Monospace", 20, QFont::Bold);
        painter->setFont(font);
        painter->drawText(bounds, Qt::AlignCenter, dispChar.isEmpty() ? "0" : dispChar);

        // Draw decimal point (DP)
        QPointF dpPos(bounds.right() - 8, bounds.bottom() - 10);
        if (active) {
            painter->setBrush(QBrush(QColor(255, 30, 30)));
            painter->setPen(QPen(QColor(255, 120, 120), 1.0));
            painter->drawEllipse(dpPos, 3.0, 3.0);
        } else {
            painter->setBrush(QBrush(QColor(42, 15, 15)));
            painter->setPen(QPen(QColor(55, 20, 20), 0.5));
            painter->drawEllipse(dpPos, 3.0, 3.0);
        }
    } else if (type_name == "TtyTerminal") {
        // CRT Outer Casing
        painter->setPen(QPen(QColor(60, 70, 65), 2.0));
        painter->setBrush(QBrush(QColor("#0d1a0d"))); // Dark green/black CRT
        painter->drawRoundedRect(bounds, 5, 5);

        // Screen inner bezel
        painter->setPen(QPen(QColor(30, 45, 35), 1.0));
        QRectF inner_screen = bounds.adjusted(5, 5, -5, -5);
        painter->setBrush(QBrush(QColor("#081208")));
        painter->drawRoundedRect(inner_screen, 3, 3);

        // Header label
        QFont headerFont("Arial", 5, QFont::Bold);
        painter->setFont(headerFont);
        painter->setPen(QColor(60, 120, 80));
        painter->drawText(QRectF(inner_screen.left() + 4, inner_screen.top() + 2, inner_screen.width() - 8, 8),
                          Qt::AlignLeft | Qt::AlignVCenter, "TTY TERMINAL");

        // Pin labels on left/right
        QFont pinFont("Arial", 5, QFont::Normal);
        painter->setFont(pinFont);
        painter->setPen(QColor(80, 140, 100));
        painter->drawText(QRectF(bounds.left() + 2, bounds.center().y() - 25, 20, 10), Qt::AlignVCenter | Qt::AlignLeft, "clk");
        painter->drawText(QRectF(bounds.left() + 2, bounds.center().y() - 5, 20, 10), Qt::AlignVCenter | Qt::AlignLeft, "din");
        painter->drawText(QRectF(bounds.left() + 2, bounds.center().y() + 15, 20, 10), Qt::AlignVCenter | Qt::AlignLeft, "clr");
        painter->drawText(QRectF(bounds.right() - 22, bounds.center().y() - 5, 20, 10), Qt::AlignVCenter | Qt::AlignRight, "rdy");

        // Text display in phosphor green (#22c55e)
        QFont font("Monospace", 6);
        painter->setFont(font);
        painter->setPen(QColor("#22c55e"));
        QRectF text_rect = inner_screen.adjusted(18, 10, -18, -4);
        painter->drawText(text_rect, Qt::AlignLeft | Qt::AlignTop, text.isEmpty() ? "> READY\n_" : text);
    } else {
        painter->setPen(QPen(QColor(50, 50, 50), 2.0));
        painter->setBrush(QBrush(QColor(235, 235, 240)));
        painter->drawRoundedRect(bounds, 4, 4);
        painter->setPen(QColor(20, 20, 20));
        painter->drawText(bounds, Qt::AlignCenter, type_name);
    }

    painter->restore();
}

void SymbolRenderer::drawDotMatrix(QPainter* painter, const QRectF& bounds,
                                  const uint64_t* row_masks, uint8_t rows, uint8_t cols) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // Dark display face
    painter->setPen(QPen(QColor(50, 54, 60), 2.0));
    painter->setBrush(QBrush(QColor(16, 18, 22)));
    painter->drawRoundedRect(bounds, 4, 4);

    // Header label
    QFont font("Arial", 6, QFont::Bold);
    painter->setFont(font);
    painter->setPen(QColor(120, 130, 145));
    painter->drawText(QRectF(bounds.left() + 6, bounds.top() + 2, bounds.width() - 12, 12),
                      Qt::AlignLeft | Qt::AlignVCenter, "DOT MATRIX");

    // Grid layout for 8x8 dots
    qreal margin_x = 12.0;
    qreal margin_top = 16.0;
    qreal margin_bottom = 8.0;
    qreal grid_w = bounds.width() - 2.0 * margin_x;
    qreal grid_h = bounds.height() - margin_top - margin_bottom;
    qreal step_x = grid_w / static_cast<qreal>(cols ? cols : 8);
    qreal step_y = grid_h / static_cast<qreal>(rows ? rows : 8);
    qreal dot_radius = std::min(step_x, step_y) * 0.36;

    QColor onColor(0, 230, 118);       // Bright neon green
    QColor offColor(20, 32, 24);       // Dark matrix unlit dot
    QColor onCenter(200, 255, 225);
    QPen onPen(QColor(0, 255, 130), 0.8);
    QPen offPen(QColor(30, 48, 34), 0.5);

    for (uint8_t r = 0; r < rows; ++r) {
        uint64_t mask = (row_masks && r < rows) ? row_masks[r] : 0;
        qreal cy = bounds.top() + margin_top + (r + 0.5) * step_y;
        for (uint8_t c = 0; c < cols; ++c) {
            qreal cx = bounds.left() + margin_x + (c + 0.5) * step_x;
            bool on = (mask & (1ULL << c)) != 0;

            if (on) {
                painter->setPen(onPen);
                painter->setBrush(QBrush(onColor));
                painter->drawEllipse(QPointF(cx, cy), dot_radius, dot_radius);

                // Small center highlight for bright LED effect
                painter->setPen(Qt::NoPen);
                painter->setBrush(QBrush(onCenter));
                painter->drawEllipse(QPointF(cx - 0.4, cy - 0.4), dot_radius * 0.38, dot_radius * 0.38);
            } else {
                painter->setPen(offPen);
                painter->setBrush(QBrush(offColor));
                painter->drawEllipse(QPointF(cx, cy), dot_radius, dot_radius);
            }
        }
    }

    // Pin labels on left
    painter->setPen(QColor(100, 115, 130));
    painter->setFont(QFont("Arial", 5, QFont::Bold));
    painter->drawText(QRectF(bounds.left() + 2, bounds.center().y() - 25, 20, 10), Qt::AlignLeft, "ROW");
    painter->drawText(QRectF(bounds.left() + 2, bounds.center().y() + 15, 20, 10), Qt::AlignLeft, "COL");

    painter->restore();
}


void SymbolRenderer::drawWiring(QPainter* painter, const QString& type_name,
                                const QRectF& bounds, const QString& label,
                                const core::LogicVector& state) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (type_name == "InputPin" || type_name == "OutputPin") {
        painter->setPen(QPen(QColor(40, 40, 40), 2.0));
        painter->setBrush(QBrush(QColor(250, 250, 250)));
        painter->drawRoundedRect(bounds, 3, 3);

        QString text = label;
        if (text.isEmpty() && state.width() > 0) {
            text = QString::fromStdString(state.to_string());
        }

        painter->setPen(QColor(20, 20, 20));
        QFont font = painter->font();
        font.setBold(true);
        font.setPointSize(8);
        painter->setFont(font);
        painter->drawText(bounds, Qt::AlignCenter, text.isEmpty() ? (type_name == "InputPin" ? "IN" : "OUT") : text);
    } else if (type_name == "ClockGenerator" || type_name == "Clock") {
        painter->setPen(QPen(QColor(40, 40, 40), 2.0));
        painter->setBrush(QBrush(QColor(245, 248, 255)));
        painter->drawRoundedRect(bounds, 3, 3);

        // Square wave glyph
        qreal cy = bounds.center().y();
        qreal h = bounds.height() * 0.3;
        qreal l = bounds.left() + 6;
        qreal w = (bounds.width() - 12) / 4.0;
        QPainterPath wave;
        wave.moveTo(l, cy + h);
        wave.lineTo(l + w, cy + h);
        wave.lineTo(l + w, cy - h);
        wave.lineTo(l + 2 * w, cy - h);
        wave.lineTo(l + 2 * w, cy + h);
        wave.lineTo(l + 3 * w, cy + h);
        wave.lineTo(l + 3 * w, cy - h);
        wave.lineTo(l + 4 * w, cy - h);
        painter->drawPath(wave);
    } else if (type_name == "VCC") {
        painter->setPen(QPen(QColor(40, 40, 40), 2.0));
        painter->drawLine(bounds.center().x(), bounds.bottom(), bounds.center().x(), bounds.top() + 6);
        painter->drawLine(bounds.left() + 4, bounds.top() + 6, bounds.right() - 4, bounds.top() + 6);
    } else if (type_name == "GND") {
        painter->setPen(QPen(QColor(40, 40, 40), 2.0));
        qreal cx = bounds.center().x();
        painter->drawLine(cx, bounds.top(), cx, bounds.top() + 8);
        painter->drawLine(cx - 10, bounds.top() + 8, cx + 10, bounds.top() + 8);
        painter->drawLine(cx - 6, bounds.top() + 12, cx + 6, bounds.top() + 12);
        painter->drawLine(cx - 2, bounds.top() + 16, cx + 2, bounds.top() + 16);
    } else {
        painter->setPen(QPen(QColor(40, 40, 40), 2.0));
        painter->setBrush(QBrush(QColor(245, 245, 245)));
        painter->drawRoundedRect(bounds, 3, 3);
        painter->setPen(QColor(20, 20, 20));
        QFont font = painter->font();
        font.setPointSize(8);
        painter->setFont(font);
        painter->drawText(bounds, Qt::AlignCenter, label.isEmpty() ? type_name : label);
    }

    painter->restore();
}

void SymbolRenderer::drawVerilog(QPainter* painter, const QString& module_name,
                                const QRectF& bounds, bool compiled, bool has_error) {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QColor borderColor = has_error ? QColor(220, 20, 60) : QColor(50, 100, 180);
    painter->setPen(QPen(borderColor, 2.0));
    painter->setBrush(QBrush(QColor(248, 250, 255)));
    painter->drawRoundedRect(bounds, 6, 6);

    // Top Header Banner
    QRectF headerRect(bounds.left(), bounds.top(), bounds.width(), 20);
    painter->setPen(Qt::NoPen);
    painter->setBrush(has_error ? QBrush(QColor(255, 230, 230)) : QBrush(QColor(230, 240, 255)));
    painter->drawRoundedRect(headerRect, 6, 6);
    painter->drawRect(QRectF(bounds.left(), bounds.top() + 14, bounds.width(), 6));

    painter->setPen(QColor(30, 60, 120));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(8);
    painter->setFont(font);
    QString title = QString("HDL: %1").arg(module_name.isEmpty() ? "module" : module_name);
    painter->drawText(headerRect.adjusted(6, 0, -20, 0), Qt::AlignVCenter | Qt::AlignLeft, title);

    // Status Indicator
    QRectF statusRect(bounds.right() - 16, bounds.top() + 4, 12, 12);
    painter->setBrush(has_error ? QBrush(QColor(220, 20, 60)) : (compiled ? QBrush(QColor(0, 200, 0)) : QBrush(QColor(200, 200, 0))));
    painter->setPen(Qt::NoPen);
    painter->drawEllipse(statusRect);

    painter->restore();
}

} // namespace logicpp::gui
