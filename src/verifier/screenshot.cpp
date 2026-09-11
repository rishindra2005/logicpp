#include "screenshot.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include <QPainter>
#include <QColor>
#include <filesystem>

namespace logicpp::verifier {

QImage Screenshot::renderSceneToImage(
    gui::SchematicScene* scene,
    const ScreenshotOptions& options
) {
    if (!scene) {
        return QImage();
    }

    uint32_t w = (options.width > 0) ? options.width : 1280;
    uint32_t h = (options.height > 0) ? options.height : 720;

    QImage image(static_cast<int>(w), static_cast<int>(h), QImage::Format_ARGB32_Premultiplied);
    QColor bgColor = options.dark_mode ? QColor(30, 30, 30) : QColor(250, 250, 250);
    image.fill(bgColor);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    QRectF targetRect(0.0, 0.0, static_cast<qreal>(w), static_cast<qreal>(h));
    QRectF sourceRect = options.scene_rect.isEmpty()
                            ? QRectF(0.0, 0.0, static_cast<qreal>(w), static_cast<qreal>(h))
                            : options.scene_rect;

    scene->render(&painter, targetRect, sourceRect);
    painter.end();

    return image;
}

bool Screenshot::captureScene(
    gui::SchematicScene* scene,
    const std::string& file_path,
    const ScreenshotOptions& options,
    std::string* error_msg
) {
    if (!scene) {
        if (error_msg) *error_msg = "Cannot capture null SchematicScene";
        return false;
    }

    QImage image = renderSceneToImage(scene, options);
    if (image.isNull()) {
        if (error_msg) *error_msg = "Failed to rasterize SchematicScene to QImage";
        return false;
    }

    try {
        std::filesystem::path p(file_path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    } catch (const std::exception& e) {
        if (error_msg) *error_msg = std::string("Filesystem error creating directory: ") + e.what();
        return false;
    }

    bool ok = image.save(QString::fromStdString(file_path), "PNG");
    if (!ok) {
        if (error_msg) *error_msg = "Failed to save QImage as PNG to: " + file_path;
        return false;
    }

    return true;
}

bool Screenshot::captureView(
    gui::SchematicView* view,
    const std::string& file_path,
    std::string* error_msg
) {
    if (!view) {
        if (error_msg) *error_msg = "Cannot capture null SchematicView";
        return false;
    }

    QImage image = view->grab().toImage();
    if (image.isNull()) {
        if (error_msg) *error_msg = "Failed to grab SchematicView to QImage";
        return false;
    }

    try {
        std::filesystem::path p(file_path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
    } catch (const std::exception& e) {
        if (error_msg) *error_msg = std::string("Filesystem error creating directory: ") + e.what();
        return false;
    }

    bool ok = image.save(QString::fromStdString(file_path), "PNG");
    if (!ok) {
        if (error_msg) *error_msg = "Failed to save SchematicView grab to: " + file_path;
        return false;
    }

    return true;
}

} // namespace logicpp::verifier
