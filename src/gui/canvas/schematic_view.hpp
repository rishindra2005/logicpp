#pragma once

#include <QGraphicsView>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>

namespace logicpp::gui {

class SchematicScene;

class SchematicView : public QGraphicsView {
    Q_OBJECT

public:
    explicit SchematicView(SchematicScene* scene, QWidget* parent = nullptr);
    ~SchematicView() override = default;

    [[nodiscard]] double zoomLevel() const noexcept { return current_zoom_; }
    void setZoomLevel(double zoom);
    void zoomIn();
    void zoomOut();
    void zoomReset();
    void zoomFit();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    double current_zoom_{1.0};
    bool is_panning_{false};
    bool space_pressed_{false};
    QPoint last_pan_mouse_pos_;
};

} // namespace logicpp::gui
