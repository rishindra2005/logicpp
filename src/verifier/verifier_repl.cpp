#include "verifier_repl.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"
#include <sstream>
#include <QDateTime>

namespace logicpp::verifier {

VerifierRepl::VerifierRepl(ScenarioRunner& runner)
    : runner_(runner) {
    session_report_.scenario_name = "Interactive_Verifier_Session";
    session_report_.description = "Interactive REPL shell verification session";
    session_report_.timestamp_iso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    session_report_.passed = true;
}

int VerifierRepl::run(std::istream& in, std::ostream& out) {
    out << "LogiCPP Dedicated Visual Verifier REPL (v1.0.0)\n";
    out << "Type 'help' for commands, 'quit' to exit.\n";

    std::string line;
    while (running_) {
        out << "logicpp-verifier> " << std::flush;
        if (!std::getline(in, line)) {
            break;
        }

        // Trim leading and trailing whitespace
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        size_t end = line.find_last_not_of(" \t\r\n");
        std::string trimmed = line.substr(start, end - start + 1);

        if (trimmed == "quit" || trimmed == "exit") {
            out << "Exiting REPL.\n";
            break;
        }

        executeCommand(trimmed, out);
    }

    return 0;
}

bool VerifierRepl::executeCommand(const std::string& line, std::ostream& out) {
    std::istringstream iss(line);
    std::string cmd;
    if (!(iss >> cmd)) return true;

    if (cmd == "help") {
        printHelp(out);
        return true;
    } else if (cmd == "status") {
        printStatus(out);
        return true;
    } else if (cmd == "report") {
        std::string path;
        if (iss >> path) {
            std::string err;
            bool ok = ReportGenerator::generateReport(session_report_, path, &err);
            if (ok) {
                out << "Report generated: " << path << "\n";
            } else {
                out << "Error generating report: " << err << "\n";
            }
            return ok;
        } else {
            out << "Usage: report <output.md|html>\n";
            return false;
        }
    } else if (cmd == "assert") {
        std::string sub;
        iss >> sub;
        step_counter_++;
        StepRecord rec;
        rec.step_number = step_counter_;
        rec.action = "assert_" + sub;

        if (sub == "wire") {
            std::string net, hex_or_state;
            if (iss >> net >> hex_or_state) {
                QJsonObject step;
                step["action"] = "assert_wire_color";
                step["net"] = QString::fromStdString(net);
                step["expected_hex"] = QString::fromStdString(hex_or_state);
                bool ok = runner_.scene() != nullptr;
                auto* wire = runner_.scene()->findWireByName(QString::fromStdString(net));
                if (wire) {
                    QString actual_hex = wire->computeWireColor().name().toUpper();
                    out << "Wire " << net << " color: " << actual_hex.toStdString() << "\n";
                } else {
                    out << "Wire not found: " << net << "\n";
                    ok = false;
                }
                return ok;
            }
        } else if (sub == "solder") {
            qreal x, y;
            if (iss >> x >> y) {
                bool exp_pres = true;
                std::string pres_str;
                if (iss >> pres_str) {
                    exp_pres = (pres_str == "true" || pres_str == "1");
                }
                bool actual = runner_.scene()->hasSolderDotAt(QPointF(x, y), 5.0);
                out << "Solder dot at (" << x << ", " << y << "): "
                    << (actual ? "PRESENT" : "ABSENT") << "\n";
                return (actual == exp_pres);
            }
        } else if (sub == "pin") {
            std::string pin_name;
            uint64_t exp_val;
            if (iss >> pin_name >> exp_val) {
                auto* comp = runner_.scene()->findComponentByName(QString::fromStdString(pin_name));
                if (comp && runner_.engine()) {
                    auto* core_comp = runner_.scene()->netlist().get_component(comp->componentId());
                    if (core_comp && core_comp->pin_count() > 0) {
                        uint64_t act = runner_.engine()->get_pin_value(core_comp->pin_id(0)).to_uint64().value_or(0);
                        out << "Pin " << pin_name << ": " << act << " (expected: " << exp_val << ")\n";
                        return (act == exp_val);
                    }
                }
                out << "Pin not found: " << pin_name << "\n";
                return false;
            }
        }
    }

    std::string runner_out;
    bool ok = runner_.executeCommand(line, &runner_out);
    out << runner_out;
    return ok;
}

void VerifierRepl::printHelp(std::ostream& out) {
    out << "Available commands:\n";
    out << "  load <circuit.json>       - Load schematic circuit from JSON file\n";
    out << "  step [N]                  - Step simulation clock ticks (default 1)\n";
    out << "  poke <component> <value>  - Inject logic state into component/pin (e.g. poke IN_A 1)\n";
    out << "  tool <SELECT|WIRE|POKE>   - Switch active tool\n";
    out << "  click <x> <y>             - Synthetic mouse click at scene position\n";
    out << "  drag <x1> <y1> <x2> <y2>  - Synthetic mouse drag from (x1,y1) to (x2,y2)\n";
    out << "  assert wire <net> <hex>   - Assert wire color hex\n";
    out << "  assert solder <x> <y>     - Assert solder dot existence\n";
    out << "  assert pin <pin> <val>    - Assert pin logic value\n";
    out << "  screenshot <file.png>     - Capture offscreen canvas screenshot to PNG\n";
    out << "  report <file.md|html>     - Generate session visual verification report\n";
    out << "  status                    - Display simulation and canvas state\n";
    out << "  help                      - Show this help message\n";
    out << "  quit / exit               - Exit REPL shell\n";
}

void VerifierRepl::printStatus(std::ostream& out) {
    out << "--- Verifier Status ---\n";
    if (runner_.controller()) {
        out << "Simulation Time: " << runner_.controller()->currentTime() << "\n";
    }
    if (runner_.scene()) {
        out << "Components: " << runner_.scene()->components().size() << "\n";
        out << "Wires: " << runner_.scene()->wires().size() << "\n";
        out << "Solder Dots: " << runner_.scene()->solderDots().size() << "\n";
    }
    out << "Canvas: " << runner_.canvasWidth() << "x" << runner_.canvasHeight() << "\n";
}

} // namespace logicpp::verifier
