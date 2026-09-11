#include <QApplication>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include "scenario_runner.hpp"
#include "verifier_repl.hpp"
#include "report_generator.hpp"

#if defined(__SANITIZE_ADDRESS__) || (defined(__has_feature) && __has_feature(address_sanitizer))
extern "C" const char* __asan_default_options() {
    return "detect_leaks=0";
}

extern "C" const char* __lsan_default_suppressions() {
    return "leak:libfontconfig\n"
           "leak:libgtk\n"
           "leak:libpango\n"
           "leak:libqgtk3\n"
           "leak:libxkbcommon\n"
           "leak:libQt6WaylandClient\n"
           "leak:libglib\n"
           "leak:libgobject\n"
           "leak:libffi\n"
           "leak:libwayland\n"
           "leak:FcValueSave\n"
           "leak:FcConfigSetDefaultSubstitute\n";
}
#endif

using namespace logicpp::verifier;

static void printUsage(const char* prog_name) {
    std::cout << "Usage: " << prog_name << " [options]\n\n"
              << "Options:\n"
              << "  --scenario <file.json>       Execute declarative JSON verification scenario\n"
              << "  --report <report.md|html>    Output visual verification report\n"
              << "  --headless                   Run headlessly with offscreen QPA platform\n"
              << "  --all                        Discover and execute all standard verification scenarios\n"
              << "  --repl                       Start interactive verifier shell\n"
              << "  --verbose, -v                Enable verbose per-step output\n"
              << "  --help, -h                   Show this help message\n"
              << "  --version                    Show application version\n";
}

int main(int argc, char* argv[]) {
    bool headless = false;
    bool all_scenarios = false;
    bool start_repl = false;
    bool verbose = false;
    std::string scenario_file;
    std::string report_file;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless") {
            headless = true;
        } else if (arg == "--all") {
            all_scenarios = true;
        } else if (arg == "--repl") {
            start_repl = true;
        } else if (arg == "--verbose" || arg == "-v") {
            verbose = true;
        } else if (arg == "--scenario" && i + 1 < argc) {
            scenario_file = argv[++i];
        } else if (arg == "--report" && i + 1 < argc) {
            report_file = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--version") {
            std::cout << "logicpp-verifier version 1.0.0 (LogiCPP EDA Suite)\n";
            return 0;
        }
    }

    // Must configure offscreen platform BEFORE QApplication constructor
    if (headless || (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }

#ifdef __linux__
    // Guard against common broken GTK3 theme configurations where ~/.config/gtk-3.0/gtk.css
    // imports colors.css but colors.css does not exist.
    if (const char* home = std::getenv("HOME")) {
        std::error_code ec;
        std::filesystem::path gtk_dir = std::filesystem::path(home) / ".config" / "gtk-3.0";
        std::filesystem::path gtk_css = gtk_dir / "gtk.css";
        std::filesystem::path colors_css = gtk_dir / "colors.css";
        if (std::filesystem::exists(gtk_css, ec) && !std::filesystem::exists(colors_css, ec)) {
            std::ofstream out(colors_css);
        }
    }
#endif

    QApplication app(argc, argv);
    app.setApplicationName("logicpp-verifier");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("LogiCPP Team");

    RunnerOptions options;
    options.headless = headless;
    options.verbose = verbose;
    options.report_path = report_file;

    if (start_repl) {
        ScenarioRunner runner(options);
        VerifierRepl repl(runner);
        return repl.run();
    }

    if (all_scenarios) {
        std::vector<std::string> scenario_candidates = {
            "half_adder_poke.json",
            "cad_orthogonal_wiring.json",
            "alu_flag_verification.json",
            "uarch_regfile_step.json"
        };

        bool all_passed = true;
        ScenarioReport combined_report;
        combined_report.scenario_name = "All_Verification_Scenarios";
        combined_report.description = "Batch execution of all standard E2E verification scenarios";
        combined_report.passed = true;

        for (const auto& sc_name : scenario_candidates) {
            std::string sc_path = "tests/e2e/scenarios/" + sc_name;
            if (!std::filesystem::exists(sc_path)) {
                if (std::filesystem::exists("../tests/e2e/scenarios/" + sc_name)) {
                    sc_path = "../tests/e2e/scenarios/" + sc_name;
                } else if (std::filesystem::exists("../../tests/e2e/scenarios/" + sc_name)) {
                    sc_path = "../../tests/e2e/scenarios/" + sc_name;
                }
            }

            std::cout << "--> Running scenario: " << sc_name << "\n";
            ScenarioRunner runner(options);
            ScenarioReport rep = runner.runFile(sc_path);

            if (!rep.passed) {
                all_passed = false;
                combined_report.passed = false;
                std::cerr << "Scenario FAILED: " << sc_name << "\n";
            } else {
                std::cout << "Scenario PASSED: " << sc_name << " (" << rep.total_steps << " steps, "
                          << rep.total_duration_ms << " ms)\n";
            }

            for (auto& st : rep.steps) {
                combined_report.steps.push_back(st);
            }
            combined_report.total_duration_ms += rep.total_duration_ms;
            combined_report.total_steps += rep.total_steps;
            combined_report.passed_steps += rep.passed_steps;
            combined_report.failed_steps += rep.failed_steps;
        }

        if (!report_file.empty()) {
            std::string err;
            ReportGenerator::generateReport(combined_report, report_file, &err);
        }

        return all_passed ? 0 : 1;
    }

    if (!scenario_file.empty()) {
        ScenarioRunner runner(options);
        ScenarioReport report = runner.runFile(scenario_file);

        if (!report_file.empty()) {
            std::string err;
            bool rep_ok = ReportGenerator::generateReport(report, report_file, &err);
            if (!rep_ok) {
                std::cerr << "Warning: Failed to generate report: " << err << "\n";
            }
        }

        if (verbose) {
            std::cout << ReportGenerator::toMarkdown(report) << "\n";
        }

        return report.passed ? 0 : 1;
    }

    printUsage(argv[0]);
    return 1;
}
