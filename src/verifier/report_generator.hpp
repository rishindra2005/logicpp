#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace logicpp::verifier {

struct AssertRecord {
    std::string target;
    std::string expected;
    std::string actual;
    bool passed{false};
    std::string message;
};

struct StepRecord {
    int step_number{0};
    std::string action;
    std::string description;
    bool passed{true};
    std::string error_message;
    std::string screenshot_path;
    std::vector<AssertRecord> assertions;
    double duration_ms{0.0};
};

struct ScenarioReport {
    std::string scenario_name;
    std::string description;
    std::string timestamp_iso;
    bool passed{true};
    int total_steps{0};
    int passed_steps{0};
    int failed_steps{0};
    double total_duration_ms{0.0};
    std::vector<StepRecord> steps;
};

class ReportGenerator {
public:
    // Automatically selects Markdown (.md) or HTML (.html) based on file extension
    static bool generateReport(
        const ScenarioReport& report,
        const std::string& output_path,
        std::string* error_msg = nullptr
    );

    static bool generateMarkdown(
        const ScenarioReport& report,
        const std::string& output_path,
        std::string* error_msg = nullptr
    );

    static bool generateHtml(
        const ScenarioReport& report,
        const std::string& output_path,
        std::string* error_msg = nullptr
    );

    static std::string toMarkdown(const ScenarioReport& report);
    static std::string toHtml(const ScenarioReport& report);
};

} // namespace logicpp::verifier
