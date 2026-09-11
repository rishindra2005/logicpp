#pragma once

#include <QString>
#include <QJsonObject>
#include <string>

namespace logicpp::gui {

class SchematicScene;

struct SerializationResult {
    bool success{true};
    std::string error_message;
};

class CircuitSerializer {
public:
    static SerializationResult saveToFile(const SchematicScene& scene, const QString& file_path);
    static SerializationResult saveToJson(const SchematicScene& scene, QJsonObject& out_root);

    static SerializationResult loadFromFile(SchematicScene& scene, const QString& file_path);
    static SerializationResult loadFromJson(SchematicScene& scene, const QJsonObject& root);
};

} // namespace logicpp::gui
