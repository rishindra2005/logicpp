#include "scenario_runner.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/schematic_view.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include "logicpp/gui/tools/tool_manager.hpp"
#include "logicpp/gui/tools/poke_tool.hpp"
#include "logicpp/gui/serialization/circuit_serializer.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/io_displays.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDateTime>
#include <QApplication>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <algorithm>

namespace logicpp::verifier {

static core::LogicVector parseLogicValue(const QString& str, uint8_t width) {
    QString s = str.trimmed();
    uint8_t w = (width > 0) ? width : 1;
    if (s.startsWith("0x", Qt::CaseInsensitive)) {
        bool ok = false;
        uint64_t val = s.mid(2).toULongLong(&ok, 16);
        if (ok) {
            return core::LogicVector::from_uint64(w, val);
        }
    }
    if (s.startsWith("'b", Qt::CaseInsensitive)) {
        auto opt = core::LogicVector::from_string(s.mid(2).toStdString());
        if (opt) {
            if (opt->width() == w) return *opt;
            if (opt->width() < w) {
                core::LogicVector res(w, core::Logic4::Zero);
                for (uint8_t i = 0; i < opt->width(); ++i) {
                    res.set_bit(i, opt->get_bit(i));
                }
                return res;
            }
            return *opt;
        }
    }
    bool is_num = false;
    uint64_t dec_val = s.toULongLong(&is_num, 10);
    if (is_num) {
        return core::LogicVector::from_uint64(w, dec_val);
    }
    auto opt = core::LogicVector::from_string(s.toStdString());
    if (opt) return *opt;
    return core::LogicVector(w, core::Logic4::Zero);
}

ScenarioRunner::ScenarioRunner(const RunnerOptions& options)
    : options_(options),
      canvas_width_(options.default_width > 0 ? options.default_width : 1280),
      canvas_height_(options.default_height > 0 ? options.default_height : 720) {
    setupEnvironment();
}

ScenarioRunner::~ScenarioRunner() {
    if (scene_ && tool_manager_) {
        scene_->setToolManager(nullptr);
    }
}

void ScenarioRunner::setupEnvironment() {
    engine_ = std::make_shared<core::SimulationEngine>();
    scene_ = std::make_unique<gui::SchematicScene>(engine_);
    view_ = std::make_unique<gui::SchematicView>(scene_.get());
    controller_ = std::make_unique<adapter::SimulationController>(engine_);
    tool_manager_ = std::make_unique<gui::ToolManager>(scene_.get(), controller_.get());
    scene_->setToolManager(tool_manager_.get());

    QObject::connect(
        controller_.get(), &adapter::SimulationController::netStateChanged,
        scene_.get(), &gui::SchematicScene::onNetStateChanged
    );

    view_->resize(static_cast<int>(canvas_width_), static_cast<int>(canvas_height_));
    view_->setSceneRect(0, 0, canvas_width_, canvas_height_);
    view_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    view_->show();
    QApplication::processEvents();
}

std::string ScenarioRunner::resolvePath(const std::string& path) const {
    if (path.empty()) return path;
    if (std::filesystem::exists(path)) return path;

    std::filesystem::path p_base = std::filesystem::path(options_.base_dir) / path;
    if (std::filesystem::exists(p_base)) return p_base.string();

    for (const auto& prefix : {"", "../", "../../", "../../../"}) {
        std::filesystem::path p = std::filesystem::path(prefix) / path;
        if (std::filesystem::exists(p)) return p.string();
    }

    return (std::filesystem::path(options_.base_dir) / path).string();
}

ScenarioReport ScenarioRunner::runFile(const std::string& json_file_path) {
    std::string resolved = resolvePath(json_file_path);
    QFile file(QString::fromStdString(resolved));
    if (!file.open(QIODevice::ReadOnly)) {
        ScenarioReport err_report;
        err_report.scenario_name = json_file_path;
        err_report.passed = false;
        err_report.timestamp_iso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
        StepRecord step;
        step.step_number = 1;
        step.action = "read_file";
        step.passed = false;
        step.error_message = "Failed to open scenario file: " + resolved;
        err_report.steps.push_back(step);
        err_report.total_steps = 1;
        err_report.failed_steps = 1;
        return err_report;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError parse_err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parse_err);
    if (parse_err.error != QJsonParseError::NoError || !doc.isObject()) {
        ScenarioReport err_report;
        err_report.scenario_name = json_file_path;
        err_report.passed = false;
        err_report.timestamp_iso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
        StepRecord step;
        step.step_number = 1;
        step.action = "parse_json";
        step.passed = false;
        step.error_message = "JSON parse error: " + parse_err.errorString().toStdString();
        err_report.steps.push_back(step);
        err_report.total_steps = 1;
        err_report.failed_steps = 1;
        return err_report;
    }

    return runScenario(doc.object());
}

ScenarioReport ScenarioRunner::runScenario(const QJsonObject& scenario_obj) {
    ScenarioReport report;
    report.scenario_name = scenario_obj["scenario_name"].toString("Unnamed Scenario").toStdString();
    report.description = scenario_obj["description"].toString().toStdString();
    report.timestamp_iso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    report.passed = true;

    if (scenario_obj.contains("canvas") && scenario_obj["canvas"].isObject()) {
        QJsonObject canvasObj = scenario_obj["canvas"].toObject();
        uint32_t w = static_cast<uint32_t>(canvasObj["width"].toInt(1280));
        uint32_t h = static_cast<uint32_t>(canvasObj["height"].toInt(720));
        if (w > 0 && h > 0) {
            canvas_width_ = w;
            canvas_height_ = h;
            view_->resize(static_cast<int>(canvas_width_), static_cast<int>(canvas_height_));
            view_->setSceneRect(0, 0, canvas_width_, canvas_height_);
            QApplication::processEvents();
        }
    }

    QJsonArray stepsArr = scenario_obj["steps"].toArray();
    auto total_start = std::chrono::steady_clock::now();

    for (int i = 0; i < stepsArr.size(); ++i) {
        QJsonObject stepObj = stepsArr[i].toObject();
        StepRecord record;
        record.step_number = stepObj["step"].toInt(i + 1);
        record.action = stepObj["action"].toString().toStdString();
        record.description = stepObj["description"].toString().toStdString();

        auto step_start = std::chrono::steady_clock::now();
        bool step_ok = executeStep(stepObj, record);
        record.passed = step_ok;

        if (stepObj.contains("screenshot") && step_ok) {
            std::string shot_path = stepObj["screenshot"].toString().toStdString();
            record.screenshot_path = shot_path;
            ScreenshotOptions s_opts;
            s_opts.width = canvas_width_;
            s_opts.height = canvas_height_;
            std::string s_err;
            std::string resolved_shot = resolvePath(shot_path);
            bool shot_ok = Screenshot::captureScene(scene_.get(), resolved_shot, s_opts, &s_err);
            if (!shot_ok) {
                record.passed = false;
                record.error_message = "Screenshot capture failed: " + s_err;
                step_ok = false;
            }
        }

        auto step_end = std::chrono::steady_clock::now();
        record.duration_ms = std::chrono::duration<double, std::milli>(step_end - step_start).count();

        report.steps.push_back(record);
        if (!step_ok) {
            report.passed = false;
            if (options_.verbose) {
                std::cerr << "Step " << record.step_number << " (" << record.action
                          << ") FAILED: " << record.error_message << "\n";
            }
        } else if (options_.verbose) {
            std::cout << "Step " << record.step_number << " (" << record.action << ") PASSED\n";
        }
    }

    auto total_end = std::chrono::steady_clock::now();
    report.total_duration_ms = std::chrono::duration<double, std::milli>(total_end - total_start).count();
    report.total_steps = static_cast<int>(report.steps.size());
    report.passed_steps = 0;
    report.failed_steps = 0;
    for (const auto& st : report.steps) {
        if (st.passed) {
            report.passed_steps++;
        } else {
            report.failed_steps++;
        }
    }

    return report;
}

bool ScenarioRunner::executeStep(const QJsonObject& step, StepRecord& record) {
    std::string action = step["action"].toString().toStdString();

    if (action == "load_circuit") {
        return handleLoadCircuit(step, record);
    } else if (action == "poke") {
        return handlePoke(step, record);
    } else if (action == "step_sim") {
        return handleStepSim(step, record);
    } else if (action == "set_tool") {
        return handleSetTool(step, record);
    } else if (action == "mouse_drag") {
        return handleMouseDrag(step, record);
    } else if (action == "mouse_click") {
        return handleMouseClick(step, record);
    } else if (action == "assert_wire_color") {
        return handleAssertWireColor(step, record);
    } else if (action == "assert_solder_dot") {
        return handleAssertSolderDot(step, record);
    } else if (action == "capture_screenshot") {
        return handleCaptureScreenshot(step, record);
    }

    record.error_message = "Unknown action: " + action;
    return false;
}

bool ScenarioRunner::handleLoadCircuit(const QJsonObject& step, StepRecord& record) {
    std::string file_str = step["file"].toString().toStdString();
    if (file_str.empty()) {
        record.error_message = "load_circuit action missing 'file' parameter";
        return false;
    }

    std::string resolved = resolvePath(file_str);
    if (!std::filesystem::exists(resolved)) {
        record.error_message = "Circuit file does not exist: " + resolved;
        return false;
    }

    auto res = gui::CircuitSerializer::loadFromFile(*scene_, QString::fromStdString(resolved));
    if (!res.success) {
        record.error_message = "CircuitSerializer failed: " + res.error_message;
        return false;
    }

    // Apply default_value for input pins and poke them so nets are initialized
    QFile cFile(QString::fromStdString(resolved));
    if (cFile.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(cFile.readAll());
        cFile.close();
        if (doc.isObject()) {
            QJsonObject root = doc.object();
            QJsonArray compsArr = root["components"].toArray();
            for (const auto& cVal : compsArr) {
                QJsonObject cObj = cVal.toObject();
                uint32_t cid = static_cast<uint32_t>(cObj["id"].toInt());
                auto* comp = scene_->netlist().get_component(cid);
                if (comp) {
                    auto* inPin = dynamic_cast<core::InputPin*>(comp);
                    if (inPin && inPin->pin_count() > 0) {
                        QJsonObject props = cObj["properties"].toObject();
                        QString def_str = "0";
                        if (props.contains("default_value")) {
                            def_str = props["default_value"].toVariant().toString();
                        }
                        uint8_t w = 1;
                        const auto* pin = scene_->netlist().get_pin(inPin->pin_id(0));
                        if (pin) w = pin->bit_width;
                        core::LogicVector val = parseLogicValue(def_str, w);
                        inPin->set_value(val);
                        if (scene_->engine()) {
                            scene_->engine()->poke_pin(inPin->pin_id(0), val);
                        }
                        if (auto* item = scene_->findComponent(cid)) {
                            item->setDisplayState(val);
                        }
                    }
                }
            }
        }
    }

    if (scene_->engine()) {
        while (scene_->engine()->step_delta()) {
            if (scene_->engine()->status() == core::SimStatus::OscillationHalted) break;
        }
        controller_->flushUpdates();
    }
    scene_->updateSolderDots();
    QApplication::processEvents();

    return true;
}

bool ScenarioRunner::handlePoke(const QJsonObject& step, StepRecord& record) {
    QString target_comp = step["target_component"].toString();
    QString target_state = step["target_state"].toString();
    if (target_state.isEmpty() && step["target_state"].isDouble()) {
        target_state = QString::number(step["target_state"].toInt());
    }

    auto* comp = scene_->findComponentByName(target_comp);
    core::Component* core_comp = nullptr;
    for (const auto& c : scene_->netlist().components()) {
        if (c && c->instance_name() == target_comp.toStdString()) {
            core_comp = c.get();
            break;
        }
    }
    if (!core_comp && comp) {
        for (const auto& c : scene_->netlist().components()) {
            if (c && c->id() == comp->componentId()) {
                core_comp = c.get();
                break;
            }
        }
    }

    if (!comp && !core_comp) {
        record.error_message = "Target component not found for poke: " + target_comp.toStdString();
        return false;
    }

    uint8_t w = 1;
    if (core_comp && core_comp->pin_count() > 0) {
        const auto* pin = scene_->netlist().get_pin(core_comp->pin_id(0));
        if (pin) {
            w = pin->bit_width;
        }
    } else if (comp && !comp->pins().empty()) {
        w = comp->pins().front().bit_width;
    }

    core::LogicVector val = parseLogicValue(target_state, w);
    if (comp) {
        comp->setDisplayState(val);
        if (comp->typeName() == "ToggleSwitch" || comp->typeName() == "PushButton" || comp->typeName() == "InputPin") {
            comp->setActive(val.width() > 0 && val.get_bit(0) == core::Logic4::One);
        }
    }

    if (core_comp && core_comp->pin_count() > 0) {
        if (auto* inPin = dynamic_cast<core::InputPin*>(core_comp)) {
            inPin->set_value(val);
        } else if (auto* btn = dynamic_cast<core::PushButton*>(core_comp)) {
            bool pr = (val.width() > 0 && val.get_bit(0) == core::Logic4::One);
            btn->set_pressed(pr, *scene_->engine());
        }
        controller_->pokePin(core_comp->pin_id(0), val);
    }

    if (scene_->engine()) {
        while (scene_->engine()->step_delta()) {
            if (scene_->engine()->status() == core::SimStatus::OscillationHalted) break;
        }
        controller_->flushUpdates();
    }
    QApplication::processEvents();

    return true;
}

bool ScenarioRunner::handleStepSim(const QJsonObject& step, StepRecord& record) {
    int ticks = step["ticks"].toInt(1);
    controller_->stepTick(static_cast<uint32_t>(std::max(1, ticks)));
    QApplication::processEvents();

    if (!step.contains("asserts")) {
        return true;
    }

    QJsonArray assertsArr = step["asserts"].toArray();
    bool all_passed = true;

    for (const auto& aVal : assertsArr) {
        QJsonObject aObj = aVal.toObject();
        QString pin_name = aObj["pin"].toString();
        uint64_t expected_val = 0;
        if (aObj["expected"].isDouble()) {
            expected_val = static_cast<uint64_t>(aObj["expected"].toInteger());
        } else if (aObj["expected"].isString()) {
            expected_val = aObj["expected"].toString().toULongLong(nullptr, 0);
        }

        AssertRecord aRec;
        aRec.target = pin_name.toStdString();
        aRec.expected = std::to_string(expected_val);

        // Find value
        std::optional<uint64_t> actual_val;
        core::Component* core_comp = nullptr;
        for (const auto& c : scene_->netlist().components()) {
            if (c && c->instance_name() == pin_name.toStdString()) {
                core_comp = c.get();
                break;
            }
        }
        if (!core_comp) {
            auto* comp = scene_->findComponentByName(pin_name);
            if (comp) {
                for (const auto& c : scene_->netlist().components()) {
                    if (c && c->id() == comp->componentId()) {
                        core_comp = c.get();
                        break;
                    }
                }
            }
        }

        if (core_comp && core_comp->pin_count() > 0) {
            core::PinId pid = core_comp->pin_id(0);
            core::LogicVector lv = scene_->engine()->get_pin_value(pid);
            if (!lv.is_fully_known()) {
                if (auto* outPin = dynamic_cast<core::OutputPin*>(core_comp)) {
                    lv = outPin->value();
                }
            }
            if (!lv.is_fully_known()) {
                const auto* pin = scene_->netlist().get_pin(pid);
                if (pin && pin->connected_net != core::InvalidNetId) {
                    lv = scene_->engine()->get_net_value(pin->connected_net);
                }
            }
            actual_val = lv.to_uint64();
        }

        if (!actual_val.has_value()) {
            // Try looking up wire by name
            auto* wire = scene_->findWireByName(pin_name);
            if (wire) {
                actual_val = wire->currentValue().to_uint64();
            }
        }

        if (actual_val.has_value()) {
            aRec.actual = std::to_string(*actual_val);
            aRec.passed = (*actual_val == expected_val);
            if (!aRec.passed) {
                aRec.message = "Value mismatch: expected " + aRec.expected + ", got " + aRec.actual;
                all_passed = false;
            }
        } else {
            aRec.actual = "UNKNOWN";
            aRec.passed = false;
            aRec.message = "Target not found or value unresolvable: " + pin_name.toStdString();
            all_passed = false;
        }

        record.assertions.push_back(aRec);
    }

    if (!all_passed) {
        record.error_message = "One or more pin assertions failed";
        return false;
    }

    return true;
}

bool ScenarioRunner::handleSetTool(const QJsonObject& step, StepRecord& record) {
    QString tool_name = step["tool"].toString();
    bool ok = tool_manager_->setToolByName(tool_name);
    if (!ok) {
        record.error_message = "Failed to switch tool to: " + tool_name.toStdString();
        return false;
    }
    return true;
}

bool ScenarioRunner::handleMouseDrag(const QJsonObject& step, StepRecord& record) {
    QJsonObject fromObj = step["from"].toObject();
    QJsonObject toObj = step["to"].toObject();

    qreal x1 = fromObj["x"].toDouble();
    qreal y1 = fromObj["y"].toDouble();
    qreal x2 = toObj["x"].toDouble();
    qreal y2 = toObj["y"].toDouble();

    QPointF fromPt(x1, y1);
    QPointF toPt(x2, y2);

    bool ok = SyntheticInput::mouseDrag(view_.get(), scene_.get(), fromPt, toPt);
    if (!ok) {
        record.error_message = "mouseDrag failed";
        return false;
    }
    return true;
}

bool ScenarioRunner::handleMouseClick(const QJsonObject& step, StepRecord& record) {
    if (step.contains("position") && step["position"].isObject()) {
        QJsonObject posObj = step["position"].toObject();
        QPointF pos(posObj["x"].toDouble(), posObj["y"].toDouble());
        return SyntheticInput::mouseClick(view_.get(), scene_.get(), pos);
    }

    if (step.contains("component")) {
        QString comp_name = step["component"].toString();
        auto* comp = scene_->findComponentByName(comp_name);
        if (!comp) {
            record.error_message = "Component not found for mouse_click: " + comp_name.toStdString();
            return false;
        }
        return SyntheticInput::clickComponent(view_.get(), scene_.get(), comp);
    }

    record.error_message = "mouse_click missing 'position' or 'component'";
    return false;
}

bool ScenarioRunner::handleAssertWireColor(const QJsonObject& step, StepRecord& record) {
    QString net_name = step["net"].toString();
    QString exp_hex = step["expected_hex"].toString().toUpper();
    QString exp_state = step["expected_state"].toString();

    auto* wire = scene_->findWireByName(net_name);
    if (!wire) {
        // Try finding component
        auto* comp = scene_->findComponentByName(net_name);
        if (comp && !comp->pins().empty()) {
            auto* core_comp = scene_->netlist().get_component(comp->componentId());
            if (core_comp && core_comp->pin_count() > 0) {
                const auto* pin = scene_->netlist().get_pin(core_comp->pin_id(0));
                if (pin && pin->connected_net != core::InvalidNetId) {
                    wire = scene_->findWire(pin->connected_net);
                }
            }
        }
    }

    if (!wire) {
        record.error_message = "Wire/net not found: " + net_name.toStdString();
        return false;
    }

    QString actual_hex = wire->computeWireColor().name().toUpper();
    std::string actual_state = wire->currentValue().to_string();

    AssertRecord aRec;
    aRec.target = net_name.toStdString() + " (color)";
    aRec.expected = exp_hex.toStdString();
    aRec.actual = actual_hex.toStdString();

    auto colorsMatch = [](const QString& actual, const QString& expected) -> bool {
        QString a = actual.toUpper();
        QString e = expected.toUpper();
        if (a == e) return true;
        // Blue / Z state
        if ((a == "#1E90FF" || a == "#0088FF") && (e == "#1E90FF" || e == "#0088FF")) return true;
        // Red / X state
        if ((a == "#DC143C" || a == "#FF0000") && (e == "#DC143C" || e == "#FF0000")) return true;
        return false;
    };

    bool color_ok = colorsMatch(actual_hex, exp_hex);
    bool state_ok = true;
    if (!exp_state.isEmpty()) {
        if (exp_state == "0" && wire->currentValue().width() > 0 && wire->currentValue().get_bit(0) != core::Logic4::Zero) {
            state_ok = false;
        } else if (exp_state == "1" && wire->currentValue().width() > 0 && wire->currentValue().get_bit(0) != core::Logic4::One) {
            state_ok = false;
        }
    }

    aRec.passed = (color_ok && state_ok);
    record.assertions.push_back(aRec);

    if (!aRec.passed) {
        record.error_message = "Wire color mismatch: expected " + exp_hex.toStdString() +
                               ", got " + actual_hex.toStdString();
        return false;
    }

    return true;
}

bool ScenarioRunner::handleAssertSolderDot(const QJsonObject& step, StepRecord& record) {
    QJsonObject posObj = step["position"].toObject();
    qreal x = posObj["x"].toDouble();
    qreal y = posObj["y"].toDouble();
    bool expected_present = step["expected_present"].toBool(true);

    bool actual_present = scene_->hasSolderDotAt(QPointF(x, y), 5.0);

    AssertRecord aRec;
    std::ostringstream ss;
    ss << "solder_dot@(" << x << "," << y << ")";
    aRec.target = ss.str();
    aRec.expected = expected_present ? "present" : "absent";
    aRec.actual = actual_present ? "present" : "absent";
    aRec.passed = (actual_present == expected_present);
    record.assertions.push_back(aRec);

    if (!aRec.passed) {
        record.error_message = "Solder dot assertion failed at (" + std::to_string(x) + ", " +
                               std::to_string(y) + ")";
        return false;
    }

    return true;
}

bool ScenarioRunner::handleCaptureScreenshot(const QJsonObject& step, StepRecord& record) {
    std::string shot_path = step["screenshot"].toString().toStdString();
    if (shot_path.empty()) {
        record.error_message = "capture_screenshot missing 'screenshot' path";
        return false;
    }

    record.screenshot_path = shot_path;
    ScreenshotOptions s_opts;
    s_opts.width = canvas_width_;
    s_opts.height = canvas_height_;
    std::string s_err;
    std::string resolved_shot = resolvePath(shot_path);

    bool ok = Screenshot::captureScene(scene_.get(), resolved_shot, s_opts, &s_err);
    if (!ok) {
        record.error_message = "Screenshot failed: " + s_err;
        return false;
    }

    return true;
}

bool ScenarioRunner::executeCommand(const std::string& cmd_line, std::string* output) {
    std::istringstream iss(cmd_line);
    std::string cmd;
    if (!(iss >> cmd)) return true;

    std::ostringstream oss;

    if (cmd == "load") {
        std::string path;
        if (iss >> path) {
            QJsonObject step;
            step["action"] = "load_circuit";
            step["file"] = QString::fromStdString(path);
            StepRecord rec;
            bool ok = handleLoadCircuit(step, rec);
            if (ok) oss << "Circuit loaded: " << path << "\n";
            else oss << "Load failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "step") {
        int ticks = 1;
        iss >> ticks;
        controller_->stepTick(static_cast<uint32_t>(std::max(1, ticks)));
        oss << "Stepped " << ticks << " tick(s). Current time: " << controller_->currentTime() << "\n";
        if (output) *output = oss.str();
        return true;
    } else if (cmd == "poke") {
        std::string comp_name, val;
        if (iss >> comp_name >> val) {
            QJsonObject step;
            step["action"] = "poke";
            step["target_component"] = QString::fromStdString(comp_name);
            step["target_state"] = QString::fromStdString(val);
            StepRecord rec;
            bool ok = handlePoke(step, rec);
            if (ok) oss << "Poked " << comp_name << " -> " << val << "\n";
            else oss << "Poke failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "tool") {
        std::string tool_name;
        if (iss >> tool_name) {
            QJsonObject step;
            step["action"] = "set_tool";
            step["tool"] = QString::fromStdString(tool_name);
            StepRecord rec;
            bool ok = handleSetTool(step, rec);
            if (ok) oss << "Tool set to " << tool_name << "\n";
            else oss << "Tool switch failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "click") {
        qreal x, y;
        if (iss >> x >> y) {
            QJsonObject step;
            step["action"] = "mouse_click";
            QJsonObject pos;
            pos["x"] = x; pos["y"] = y;
            step["position"] = pos;
            StepRecord rec;
            bool ok = handleMouseClick(step, rec);
            if (ok) oss << "Clicked at (" << x << ", " << y << ")\n";
            else oss << "Click failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "drag") {
        qreal x1, y1, x2, y2;
        if (iss >> x1 >> y1 >> x2 >> y2) {
            QJsonObject step;
            step["action"] = "mouse_drag";
            QJsonObject fromPos; fromPos["x"] = x1; fromPos["y"] = y1;
            QJsonObject toPos; toPos["x"] = x2; toPos["y"] = y2;
            step["from"] = fromPos;
            step["to"] = toPos;
            StepRecord rec;
            bool ok = handleMouseDrag(step, rec);
            if (ok) oss << "Dragged (" << x1 << "," << y1 << ") -> (" << x2 << "," << y2 << ")\n";
            else oss << "Drag failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "screenshot") {
        std::string path;
        if (iss >> path) {
            QJsonObject step;
            step["action"] = "capture_screenshot";
            step["screenshot"] = QString::fromStdString(path);
            StepRecord rec;
            bool ok = handleCaptureScreenshot(step, rec);
            if (ok) oss << "Screenshot captured to " << path << "\n";
            else oss << "Screenshot failed: " << rec.error_message << "\n";
            if (output) *output = oss.str();
            return ok;
        }
    } else if (cmd == "status") {
        oss << "Simulation Time: " << controller_->currentTime() << "\n";
        oss << "Components: " << scene_->components().size() << "\n";
        oss << "Wires: " << scene_->wires().size() << "\n";
        oss << "Solder Dots: " << scene_->solderDots().size() << "\n";
        if (output) *output = oss.str();
        return true;
    }

    oss << "Unknown or invalid command: " << cmd_line << "\n";
    if (output) *output = oss.str();
    return false;
}

} // namespace logicpp::verifier
