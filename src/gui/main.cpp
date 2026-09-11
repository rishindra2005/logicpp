#include <QApplication>
#include "logicpp/gui/main_window.hpp"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("LogiCPP");
    app.setOrganizationName("LogiCPP Team");
    app.setApplicationVersion("1.0.0");

    logicpp::gui::MainWindow window;
    if (argc > 1) {
        window.openProject(QString::fromLocal8Bit(argv[1]));
    }
    window.show();

    return app.exec();
}
