#pragma once

#include <QPainter>
#include <QRectF>
#include <QString>
#include "logicpp/core/types.hpp"

namespace logicpp::gui {

class SymbolRenderer {
public:
    static void drawGate(QPainter* painter, const QString& type_name,
                         const QRectF& bounds, bool inverted_out = false);

    static void drawPlexer(QPainter* painter, const QString& type_name,
                          const QRectF& bounds, const QString& label = "");

    static void drawArithmetic(QPainter* painter, const QString& type_name,
                               const QRectF& bounds, const QString& label = "");

    static void drawSequential(QPainter* painter, const QString& type_name,
                               const QRectF& bounds, const QString& label = "");

    static void drawMemory(QPainter* painter, const QString& type_name,
                           const QRectF& bounds, const QString& label = "");

    static void drawMicroarch(QPainter* painter, const QString& type_name,
                              const QRectF& bounds, const QString& label = "");

    static void drawDisplay(QPainter* painter, const QString& type_name,
                            const QRectF& bounds, const core::LogicVector& state,
                            bool active = false, const QString& text = "",
                            uint8_t seg_mask = 0);

    static void drawDotMatrix(QPainter* painter, const QRectF& bounds,
                              const uint64_t* row_masks, uint8_t rows = 8, uint8_t cols = 8);

    static void drawWiring(QPainter* painter, const QString& type_name,
                           const QRectF& bounds, const QString& label = "",
                           const core::LogicVector& state = {});

    static void drawVerilog(QPainter* painter, const QString& module_name,
                            const QRectF& bounds, bool compiled = true, bool has_error = false);

    static void drawTerminalPin(QPainter* painter, const QPointF& pos,
                                bool is_hovered = false, bool is_inverted = false,
                                bool is_connected = false);
};

} // namespace logicpp::gui
