#include <QCoreApplication>
#include <QTest>
#include <QSignalSpy>
#include <iostream>
#include <cassert>

#include "logicpp/adapter/simulation_controller.hpp"
#include "logicpp/core/components/gates.hpp"
#include "logicpp/core/components/wiring.hpp"

using namespace logicpp;
using namespace logicpp::core;
using namespace logicpp::adapter;

class TestAdapter : public QObject {
    Q_OBJECT

private slots:
    void testLifecycleAndStep() {
        auto engine = std::make_shared<SimulationEngine>();
        SimulationController controller(engine);

        QCOMPARE(controller.status(), SimStatus::Idle);
        QCOMPARE(controller.currentTime(), static_cast<SimTime>(0));
        QCOMPARE(controller.currentDelta(), static_cast<DeltaCycle>(0));
        QCOMPARE(controller.isRunning(), false);

        QSignalSpy spyTime(&controller, &SimulationController::timeAdvanced);
        QSignalSpy spyStep(&controller, &SimulationController::stepFinished);
        QSignalSpy spyNet(&controller, &SimulationController::netStateChanged);

        controller.stepTick(1);

        QCOMPARE(spyTime.count(), 1);
        QCOMPARE(spyStep.count(), 1);
        QCOMPARE(controller.currentTime(), static_cast<SimTime>(1));

        controller.stepDelta();
        QCOMPARE(controller.currentDelta(), static_cast<DeltaCycle>(1));
    }

    void testCircuitSimulationAndPoking() {
        auto engine = std::make_shared<SimulationEngine>();

        // Build NOT gate circuit: PinA -> NetA -> NotGate -> NetY -> PinY
        NetId netA = engine->create_net("A", 1);
        NetId netY = engine->create_net("Y", 1);

        auto inPinComp = std::make_unique<InputPin>(0, engine->netlist(), 1, LogicVector(1, Logic4::Zero));
        PinId pinA = inPinComp->pin_id(0);
        engine->add_component(std::move(inPinComp));
        engine->connect_pin_to_net(pinA, netA);

        auto notComp = std::make_unique<NotGate>(1, engine->netlist(), 1);
        PinId notIn = notComp->pin_id(0);
        PinId notOut = notComp->pin_id(1);
        engine->add_component(std::move(notComp));
        engine->connect_pin_to_net(notIn, netA);
        engine->connect_pin_to_net(notOut, netY);

        auto outPinComp = std::make_unique<OutputPin>(2, engine->netlist(), 1);
        PinId pinY = outPinComp->pin_id(0);
        engine->add_component(std::move(outPinComp));
        engine->connect_pin_to_net(pinY, netY);

        engine->elaborate();
        engine->reset();

        SimulationController controller(engine);
        QSignalSpy spyNet(&controller, &SimulationController::netStateChanged);

        // Poke PinA = 0
        controller.pokePin(pinA, LogicVector(1, Logic4::Zero));
        controller.stepTick(1);

        // NetY should resolve to 1
        const LogicVector& valY = engine->get_net_value(netY);
        QCOMPARE(valY.to_string(), std::string("1"));

        // Poke PinA = 1
        controller.pokePin(pinA, LogicVector(1, Logic4::One));
        controller.stepTick(1);

        const LogicVector& valY2 = engine->get_net_value(netY);
        QCOMPARE(valY2.to_string(), std::string("0"));
    }

    void testWorkerRunAndPause() {
        auto engine = std::make_shared<SimulationEngine>();
        SimulationController controller(engine);

        QSignalSpy spyStatus(&controller, &SimulationController::statusChanged);
        QSignalSpy spyBatch(&controller, &SimulationController::netStatesBatchChanged);

        controller.setFrequency(500.0); // 500 Hz
        controller.start();

        QCOMPARE(controller.isRunning(), true);
        QTest::qWait(60); // run for 60 ms (~30 ticks)

        controller.pause();
        QCOMPARE(controller.isRunning(), false);
        QCOMPARE(controller.isPaused(), true);
        QVERIFY(controller.currentTime() >= 10);
    }

    void testOscillationBreaker() {
        auto engine = std::make_shared<SimulationEngine>();
        NetId net1 = engine->create_net("clk", 1);
        SimulationController controller(engine);

        QSignalSpy spyOsc(&controller, &SimulationController::oscillationDetected);
        QSignalSpy spyStatus(&controller, &SimulationController::statusChanged);

        engine->trigger_oscillation_breaker(net1, 501);

        QCOMPARE(spyOsc.count(), 1);
        QCOMPARE(controller.status(), SimStatus::OscillationHalted);
    }

    void testReset() {
        auto engine = std::make_shared<SimulationEngine>();
        SimulationController controller(engine);

        controller.stepTick(10);
        QCOMPARE(controller.currentTime(), static_cast<SimTime>(10));

        controller.reset();
        QCOMPARE(controller.currentTime(), static_cast<SimTime>(0));
        QCOMPARE(controller.status(), SimStatus::Idle);
    }

    void testHighFrequencyBatching() {
        auto engine = std::make_shared<SimulationEngine>();
        SimulationController controller(engine);

        QSignalSpy spyBatch(&controller, &SimulationController::netStatesBatchChanged);
        QSignalSpy spyTime(&controller, &SimulationController::timeAdvanced);

        controller.setFrequency(20000.0); // 20 kHz
        controller.start();

        QTest::qWait(50); // 50ms at 20 kHz = ~1000 ticks

        controller.pause();
        QVERIFY(controller.currentTime() >= 100);
        QVERIFY(spyTime.count() >= 1);
    }

    void testErrorSignals() {
        auto engine = std::make_shared<SimulationEngine>();
        SimulationController controller(engine);

        QSignalSpy spyErr(&controller, &SimulationController::errorOccurred);
        QSignalSpy spySimErr(&controller, &SimulationController::simulationError);

        controller.on_error("Test runtime failure");

        QCOMPARE(spyErr.count(), 1);
        QCOMPARE(spySimErr.count(), 1);
        QCOMPARE(spyErr.first().first().toString(), QString("Test runtime failure"));
    }
};

QTEST_MAIN(TestAdapter)
#include "test_adapter.moc"
