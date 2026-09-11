#include <QCoreApplication>
#include <QTest>
#include <iostream>
#include "logicpp/core/engine.hpp"
#include "logicpp/core/components/wiring.hpp"
#include "logicpp/core/components/sequential.hpp"
#include "logicpp/adapter/simulation_controller.hpp"

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    auto engine = std::make_shared<logicpp::core::SimulationEngine>();
    auto clk = std::make_unique<logicpp::core::ClockGenerator>(1, engine->netlist(), 1, 1, 100000.0);
    logicpp::core::NetId clk_net = engine->create_net("clk", 1);
    logicpp::core::NetId cnt_net = engine->create_net("cnt", 8);
    engine->connect_pin_to_net(clk->pin_id(0), clk_net);
    engine->add_component(std::move(clk));

    auto cnt = std::make_unique<logicpp::core::BinaryCounter>(2, engine->netlist(), 8);
    engine->connect_pin_to_net(cnt->pin_id(0), clk_net);
    engine->connect_pin_to_net(cnt->pin_id(5), cnt_net);
    engine->add_component(std::move(cnt));

    engine->elaborate();
    engine->reset();

    logicpp::adapter::SimulationController controller(engine);
    controller.setFrequency(100000.0); // 100 kHz

    std::cout << "Starting 100 kHz simulation...\n";
    controller.start();
    QTest::qWait(100); // run for 100ms

    std::cout << "Calling controller.pause()...\n";
    controller.pause();

    // Check immediate postconditions of pause():
    bool paused = controller.isPaused();
    auto status = controller.status();
    logicpp::core::SimTime t1 = controller.currentTime();

    std::cout << "Immediate check: isPaused=" << (paused ? "true" : "false")
              << ", status=" << static_cast<int>(status)
              << ", time=" << t1 << std::endl;

    // Small delay to allow any queued ticks to complete
    QTest::qWait(20);
    logicpp::core::SimTime t2 = controller.currentTime();
    std::cout << "After 20ms: time=" << t2 << std::endl;

    if (!paused || t2 != t1) {
        std::cerr << "REPRO CONFIRMED: Race condition in pause()! Simulation ticked after pause() returned! (t1=" << t1 << ", t2=" << t2 << ", isPaused=" << paused << ")\n";
        return 1;
    }

    std::cout << "Pause was synchronous and clean.\n";
    return 0;
}
