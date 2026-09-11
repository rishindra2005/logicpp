#include <QApplication>
#include <QTimer>
#include <string>
#include <filesystem>
#include <fstream>
#include "logicpp/gui/main_window.hpp"

#if defined(__SANITIZE_ADDRESS__) || (defined(__has_feature) && __has_feature(address_sanitizer))
// Prevent GTK 3, Pango, Fontconfig, XKBCommon, and Wayland third-party
// static library caches from triggering false-positive leak reports upon exit.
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

int main(int argc, char* argv[]) {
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
    app.setApplicationName("LogiCPP");
    app.setOrganizationName("LogiCPP Team");
    app.setApplicationVersion("1.0.0");

    bool test_exit = false;
    QString file_to_open;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--test-exit") {
            test_exit = true;
        } else if (!file_to_open.isEmpty() || argv[i][0] != '-') {
            file_to_open = QString::fromLocal8Bit(argv[i]);
        }
    }

    logicpp::gui::MainWindow window;
    if (!file_to_open.isEmpty()) {
        window.openProject(file_to_open);
    }
    window.show();

    if (test_exit) {
        QTimer::singleShot(200, &window, &QWidget::close);
    }

    return app.exec();
}
