#include "report_generator.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <algorithm>

namespace logicpp::verifier {

static std::string escapeHtml(const std::string& str) {
    std::ostringstream ss;
    for (char c : str) {
        switch (c) {
            case '&': ss << "&amp;"; break;
            case '<': ss << "&lt;"; break;
            case '>': ss << "&gt;"; break;
            case '"': ss << "&quot;"; break;
            case '\'': ss << "&#39;"; break;
            default: ss << c; break;
        }
    }
    return ss.str();
}

std::string ReportGenerator::toMarkdown(const ScenarioReport& report) {
    std::ostringstream ss;
    ss << "# Visual Verification Report: " << report.scenario_name << "\n\n";
    ss << "- **Overall Status**: " << (report.passed ? "✅ **PASS**" : "❌ **FAIL**") << "\n";
    if (!report.description.empty()) {
        ss << "- **Description**: " << report.description << "\n";
    }
    if (!report.timestamp_iso.empty()) {
        ss << "- **Timestamp**: " << report.timestamp_iso << "\n";
    }
    ss << "- **Total Steps**: " << report.total_steps
       << " (Passed: " << report.passed_steps
       << ", Failed: " << report.failed_steps << ")\n";
    ss << std::fixed << std::setprecision(2);
    ss << "- **Total Duration**: " << report.total_duration_ms << " ms\n\n";

    ss << "## Summary Table\n\n";
    ss << "| Step | Action | Description | Status | Screenshot |\n";
    ss << "| :--- | :--- | :--- | :--- | :--- |\n";

    for (const auto& step : report.steps) {
        std::string status_badge = step.passed ? "PASS" : "FAIL";
        std::string shot = step.screenshot_path.empty() ? "-" : ("`" + step.screenshot_path + "`");
        std::string desc = step.description.empty() ? "-" : step.description;
        // Replace pipe characters in description to avoid breaking markdown tables
        std::replace(desc.begin(), desc.end(), '|', '/');

        ss << "| " << step.step_number
           << " | " << step.action
           << " | " << desc
           << " | " << status_badge
           << " | " << shot << " |\n";
    }
    ss << "\n";

    ss << "## Step Details\n\n";
    for (const auto& step : report.steps) {
        ss << "### Step " << step.step_number << ": " << step.action << "\n\n";
        ss << "- **Status**: " << (step.passed ? "✅ PASS" : "❌ FAIL") << "\n";
        if (!step.description.empty()) {
            ss << "- **Description**: " << step.description << "\n";
        }
        ss << "- **Duration**: " << step.duration_ms << " ms\n";
        if (!step.error_message.empty()) {
            ss << "- **Error**: `" << step.error_message << "`\n";
        }

        if (!step.assertions.empty()) {
            ss << "\n#### Assertions\n\n";
            ss << "| Target | Expected | Actual | Status | Details |\n";
            ss << "| :--- | :--- | :--- | :--- | :--- |\n";
            for (const auto& as : step.assertions) {
                ss << "| " << as.target
                   << " | " << as.expected
                   << " | " << as.actual
                   << " | " << (as.passed ? "PASS" : "FAIL")
                   << " | " << (as.message.empty() ? "-" : as.message) << " |\n";
            }
            ss << "\n";
        }

        if (!step.screenshot_path.empty()) {
            ss << "\n#### Captured Screenshot\n\n";
            ss << "![" << step.action << "](" << step.screenshot_path << ")\n\n";
        }
        ss << "---\n\n";
    }

    return ss.str();
}

std::string ReportGenerator::toHtml(const ScenarioReport& report) {
    std::ostringstream ss;
    ss << "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n";
    ss << "<meta charset=\"UTF-8\">\n";
    ss << "<title>Report: " << escapeHtml(report.scenario_name) << "</title>\n";
    ss << "<style>\n";
    ss << "  body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif; background-color: #181a1f; color: #abb2bf; margin: 0; padding: 24px; line-height: 1.5; }\n";
    ss << "  h1, h2, h3, h4 { color: #e5e5e5; }\n";
    ss << "  .badge { display: inline-block; padding: 4px 10px; border-radius: 4px; font-weight: bold; font-size: 0.9em; }\n";
    ss << "  .pass { background-color: #2e7d32; color: #ffffff; }\n";
    ss << "  .fail { background-color: #c62828; color: #ffffff; }\n";
    ss << "  .card { background-color: #21252b; border: 1px solid #2c313a; border-radius: 8px; padding: 20px; margin-bottom: 20px; }\n";
    ss << "  table { width: 100%; border-collapse: collapse; margin-top: 12px; margin-bottom: 12px; }\n";
    ss << "  th, td { border: 1px solid #3e4451; padding: 10px 12px; text-align: left; }\n";
    ss << "  th { background-color: #282c34; color: #61afef; }\n";
    ss << "  tr:nth-child(even) { background-color: #1e2227; }\n";
    ss << "  .screenshot-img { max-width: 100%; height: auto; border: 1px solid #3e4451; border-radius: 4px; margin-top: 10px; }\n";
    ss << "  code { background-color: #282c34; color: #e5c07b; padding: 2px 6px; border-radius: 3px; font-family: 'Consolas', monospace; }\n";
    ss << "</style>\n</head>\n<body>\n";

    ss << "<div class=\"card\">\n";
    ss << "  <h1>" << escapeHtml(report.scenario_name) << "</h1>\n";
    ss << "  <p><span class=\"badge " << (report.passed ? "pass" : "fail") << "\">"
       << (report.passed ? "PASS" : "FAIL") << "</span></p>\n";
    if (!report.description.empty()) {
        ss << "  <p><strong>Description:</strong> " << escapeHtml(report.description) << "</p>\n";
    }
    if (!report.timestamp_iso.empty()) {
        ss << "  <p><strong>Timestamp:</strong> " << escapeHtml(report.timestamp_iso) << "</p>\n";
    }
    ss << std::fixed << std::setprecision(2);
    ss << "  <p><strong>Total Duration:</strong> " << report.total_duration_ms << " ms | "
       << "<strong>Steps:</strong> " << report.total_steps << " (Passed: " << report.passed_steps
       << ", Failed: " << report.failed_steps << ")</p>\n";
    ss << "</div>\n";

    ss << "<div class=\"card\">\n";
    ss << "  <h2>Step Summary</h2>\n";
    ss << "  <table>\n";
    ss << "    <tr><th>Step</th><th>Action</th><th>Description</th><th>Status</th><th>Screenshot</th></tr>\n";
    for (const auto& step : report.steps) {
        ss << "    <tr>";
        ss << "<td>" << step.step_number << "</td>";
        ss << "<td><code>" << escapeHtml(step.action) << "</code></td>";
        ss << "<td>" << escapeHtml(step.description.empty() ? "-" : step.description) << "</td>";
        ss << "<td><span class=\"badge " << (step.passed ? "pass" : "fail") << "\">"
           << (step.passed ? "PASS" : "FAIL") << "</span></td>";
        ss << "<td>" << (step.screenshot_path.empty() ? "-" : ("<code>" + escapeHtml(step.screenshot_path) + "</code>")) << "</td>";
        ss << "</tr>\n";
    }
    ss << "  </table>\n";
    ss << "</div>\n";

    ss << "<h2>Step Details</h2>\n";
    for (const auto& step : report.steps) {
        ss << "<div class=\"card\">\n";
        ss << "  <h3>Step " << step.step_number << ": " << escapeHtml(step.action) << " "
           << "<span class=\"badge " << (step.passed ? "pass" : "fail") << "\">"
           << (step.passed ? "PASS" : "FAIL") << "</span></h3>\n";

        if (!step.description.empty()) {
            ss << "  <p><strong>Description:</strong> " << escapeHtml(step.description) << "</p>\n";
        }
        ss << "  <p><strong>Duration:</strong> " << step.duration_ms << " ms</p>\n";
        if (!step.error_message.empty()) {
            ss << "  <p style=\"color: #e06c75;\"><strong>Error:</strong> " << escapeHtml(step.error_message) << "</p>\n";
        }

        if (!step.assertions.empty()) {
            ss << "  <h4>Assertions</h4>\n";
            ss << "  <table>\n";
            ss << "    <tr><th>Target</th><th>Expected</th><th>Actual</th><th>Status</th><th>Details</th></tr>\n";
            for (const auto& as : step.assertions) {
                ss << "    <tr>";
                ss << "<td><code>" << escapeHtml(as.target) << "</code></td>";
                ss << "<td><code>" << escapeHtml(as.expected) << "</code></td>";
                ss << "<td><code>" << escapeHtml(as.actual) << "</code></td>";
                ss << "<td><span class=\"badge " << (as.passed ? "pass" : "fail") << "\">"
                   << (as.passed ? "PASS" : "FAIL") << "</span></td>";
                ss << "<td>" << escapeHtml(as.message.empty() ? "-" : as.message) << "</td>";
                ss << "</tr>\n";
            }
            ss << "  </table>\n";
        }

        if (!step.screenshot_path.empty()) {
            ss << "  <h4>Screenshot</h4>\n";
            ss << "  <img class=\"screenshot-img\" src=\"" << escapeHtml(step.screenshot_path) << "\" alt=\"" << escapeHtml(step.action) << "\">\n";
        }
        ss << "</div>\n";
    }

    ss << "</body>\n</html>\n";
    return ss.str();
}

bool ReportGenerator::generateMarkdown(
    const ScenarioReport& report,
    const std::string& output_path,
    std::string* error_msg
) {
    try {
        std::filesystem::path p(output_path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream out(output_path);
        if (!out.is_open()) {
            if (error_msg) *error_msg = "Could not open file for writing: " + output_path;
            return false;
        }
        out << toMarkdown(report);
        out.close();
        return true;
    } catch (const std::exception& e) {
        if (error_msg) *error_msg = std::string("Exception generating Markdown: ") + e.what();
        return false;
    }
}

bool ReportGenerator::generateHtml(
    const ScenarioReport& report,
    const std::string& output_path,
    std::string* error_msg
) {
    try {
        std::filesystem::path p(output_path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream out(output_path);
        if (!out.is_open()) {
            if (error_msg) *error_msg = "Could not open file for writing: " + output_path;
            return false;
        }
        out << toHtml(report);
        out.close();
        return true;
    } catch (const std::exception& e) {
        if (error_msg) *error_msg = std::string("Exception generating HTML: ") + e.what();
        return false;
    }
}

bool ReportGenerator::generateReport(
    const ScenarioReport& report,
    const std::string& output_path,
    std::string* error_msg
) {
    std::string lower = output_path;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.ends_with(".html") || lower.ends_with(".htm")) {
        return generateHtml(report, output_path, error_msg);
    }
    return generateMarkdown(report, output_path, error_msg);
}

} // namespace logicpp::verifier
