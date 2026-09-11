#pragma once

#include <string>
#include <cstdint>

namespace logicpp::cli {

struct RenderOptions {
    uint32_t width{1920};
    uint32_t height{1080};
};

class SchematicRenderer {
public:
    static bool render_to_png(
        const std::string& circuit_json_path,
        const std::string& output_png_path,
        const RenderOptions& options,
        std::string& error_message
    );
};

} // namespace logicpp::cli
