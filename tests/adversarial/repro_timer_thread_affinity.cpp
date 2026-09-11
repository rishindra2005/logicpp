#include <QCoreApplication>
#include <iostream>
#include <thread>
#include "logicpp/core/engine.hpp"
#include "logicpp/adapter/simulation_controller.hpp"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    auto engine = std::make_shared<logicpp::core::SimulationEngine>();
    logicpp::adapter::SimulationController controller(engine);

    std::cout << "Calling controller.start() from worker thread...\n";
    std::thread t([&]() {
        controller.start();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        controller.pause();
    });
    t.join();

    std::cout << "Finished.\n";
    return 0;
}
