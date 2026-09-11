#pragma once

#include <QString>
#include <QImage>
#include <QRectF>
#include <cstdint>
#include <string>

namespace logicpp::gui {
class SchematicScene;
class SchematicView;
} // namespace logicpp::gui

namespace logicpp::verifier {

struct ScreenshotOptions {
    uint32_t width{1280};
    uint32_t height{720};
    QRectF scene_rect; // If empty, defaults to (0, 0, width, height)
    bool dark_mode{true};
};

class Screenshot {
public:
    // Captures QGraphicsScene to an offscreen QImage and writes PNG file
    static bool captureScene(
        gui::SchematicScene* scene,
        const std::string& file_path,
        const ScreenshotOptions& options = {},
        std::string* error_msg = nullptr
    );

    // Captures SchematicView viewport to PNG file
    static bool captureView(
        gui::SchematicView* view,
        const std::string& file_path,
        std::string* error_msg = nullptr
    );

    // In-memory rasterization for unit test validation
    static QImage renderSceneToImage(
        gui::SchematicScene* scene,
        const ScreenshotOptions& options = {}
    );
};

} // namespace logicpp::verifier
