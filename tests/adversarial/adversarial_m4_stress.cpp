#include <QApplication>
#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QPainter>
#include <QImage>
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <cmath>
#include <cstdint>
#include <memory>

#include "logicpp/core/types.hpp"
#include "logicpp/core/engine.hpp"
#include "logicpp/gui/canvas/schematic_scene.hpp"
#include "logicpp/gui/canvas/cad_wire_router.hpp"
#include "logicpp/gui/items/component_item.hpp"
#include "logicpp/gui/items/wire_item.hpp"
#include "logicpp/gui/items/solder_dot_item.hpp"

using namespace logicpp;
using namespace logicpp::gui;
using namespace logicpp::core;

static uint64_t total_assertions = 0;
static uint64_t total_failures = 0;

template<typename T>
auto to_printable(const T& v) { return v; }
inline std::string to_printable(const QString& s) { return s.toStdString(); }

#define STRESS_CHECK(cond, msg) do { \
    total_assertions++; \
    if (!(cond)) { \
        total_failures++; \
        std::cerr << "  [FAIL] [" << __FILE__ << ":" << __LINE__ << "]: " << msg << "\n"; \
    } \
} while(0)

#define STRESS_ASSERT_EQ(actual, expected, msg) do { \
    total_assertions++; \
    if ((actual) != (expected)) { \
        total_failures++; \
        std::cerr << "  [FAIL] [" << __FILE__ << ":" << __LINE__ << "]: " << msg \
                  << " (actual='" << to_printable(actual) << "', expected='" << to_printable(expected) << "')\n"; \
    } \
} while(0)

static inline bool is_on_10px_grid(qreal val, qreal eps = 1e-3) {
    qreal r = std::round(val);
    if (std::abs(val - r) > eps) return false;
    int int_val = static_cast<int>(r);
    return (int_val % 10) == 0;
}

static inline bool is_pt_on_10px_grid(const QPointF& pt, qreal eps = 1e-3) {
    return is_on_10px_grid(pt.x(), eps) && is_on_10px_grid(pt.y(), eps);
}

// ============================================================================
// SUITE 1: Orthogonal CAD Wire Routing & Intermediate Corners
// ============================================================================
void stress_test_cad_routing() {
    std::cout << "\n=======================================================\n";
    std::cout << "[SUITE 1] Testing CAD Orthogonal Routing & Corners...\n";
    std::cout << "=======================================================\n";

    SchematicScene scene;
    CadWireRouter router(&scene);

    // Initial state
    STRESS_CHECK(!router.isRouting(), "Router initially not routing");
    STRESS_CHECK(router.waypoints().empty(), "Waypoints initially empty");

    // Start routing at off-grid coordinate: should snap to 10px grid
    router.startRouting(QPointF(103.4, 98.7));
    STRESS_CHECK(router.isRouting(), "Router is routing after startRouting");
    STRESS_ASSERT_EQ(router.waypoints().size(), static_cast<size_t>(1), "Initial waypoint added");
    STRESS_CHECK(is_pt_on_10px_grid(router.waypoints().front()), "Start waypoint snapped to 10px grid");
    STRESS_ASSERT_EQ(router.waypoints().front().x(), 100.0, "Start x snapped to 100");
    STRESS_ASSERT_EQ(router.waypoints().front().y(), 100.0, "Start y snapped to 100");

    // Preview generation in HorizontalFirst mode
    router.setOrientation(RouterOrientation::HorizontalFirst);
    router.updateCursor(QPointF(248.2, 172.9)); // snaps to (250, 170)
    auto preview = router.currentPreview();
    STRESS_ASSERT_EQ(preview.size(), static_cast<size_t>(2), "Preview has 2 orthogonal segments for L-shape");
    if (preview.size() == 2) {
        // HorizontalFirst: corner at (to.x(), from.y()) = (250, 100)
        STRESS_ASSERT_EQ(preview[0].start.x(), 100.0, "Segment 1 start x");
        STRESS_ASSERT_EQ(preview[0].start.y(), 100.0, "Segment 1 start y");
        STRESS_ASSERT_EQ(preview[0].end.x(), 250.0, "Segment 1 end x");
        STRESS_ASSERT_EQ(preview[0].end.y(), 100.0, "Segment 1 end y");
        // Verify Segment 1 is strictly horizontal
        STRESS_ASSERT_EQ(preview[0].start.y(), preview[0].end.y(), "Segment 1 is strictly horizontal");

        // Segment 2: (250, 100) to (250, 170)
        STRESS_ASSERT_EQ(preview[1].start.x(), 250.0, "Segment 2 start x");
        STRESS_ASSERT_EQ(preview[1].start.y(), 100.0, "Segment 2 start y");
        STRESS_ASSERT_EQ(preview[1].end.x(), 250.0, "Segment 2 end x");
        STRESS_ASSERT_EQ(preview[1].end.y(), 170.0, "Segment 2 end y");
        // Verify Segment 2 is strictly vertical
        STRESS_ASSERT_EQ(preview[1].start.x(), preview[1].end.x(), "Segment 2 is strictly vertical");
    }

    // Toggle orientation to VerticalFirst
    router.toggleOrientation();
    STRESS_CHECK(router.orientation() == RouterOrientation::VerticalFirst, "Toggled to VerticalFirst");
    preview = router.currentPreview();
    STRESS_ASSERT_EQ(preview.size(), static_cast<size_t>(2), "VerticalFirst preview has 2 segments");
    if (preview.size() == 2) {
        // VerticalFirst: corner at (from.x(), to.y()) = (100, 170)
        STRESS_ASSERT_EQ(preview[0].start.x(), 100.0, "VertFirst Segment 1 start x");
        STRESS_ASSERT_EQ(preview[0].start.y(), 100.0, "VertFirst Segment 1 start y");
        STRESS_ASSERT_EQ(preview[0].end.x(), 100.0, "VertFirst Segment 1 end x");
        STRESS_ASSERT_EQ(preview[0].end.y(), 170.0, "VertFirst Segment 1 end y");
        STRESS_ASSERT_EQ(preview[0].start.x(), preview[0].end.x(), "Segment 1 is vertical");

        STRESS_ASSERT_EQ(preview[1].start.x(), 100.0, "VertFirst Segment 2 start x");
        STRESS_ASSERT_EQ(preview[1].start.y(), 170.0, "VertFirst Segment 2 start y");
        STRESS_ASSERT_EQ(preview[1].end.x(), 250.0, "VertFirst Segment 2 end x");
        STRESS_ASSERT_EQ(preview[1].end.y(), 170.0, "VertFirst Segment 2 end y");
        STRESS_ASSERT_EQ(preview[1].start.y(), preview[1].end.y(), "Segment 2 is horizontal");
    }

    // Add intermediate waypoints: multi-corner staircase
    router.cancelRouting();
    STRESS_CHECK(!router.isRouting(), "Cancelled routing successfully");

    router.startRouting(QPointF(0, 0));
    router.setOrientation(RouterOrientation::HorizontalFirst);
    // Waypoint 1: (50, 50) -> creates (0,0)->(50,0) and (50,0)->(50,50)
    router.addWaypoint(QPointF(50, 50));
    // Waypoint 2: (100, 100) -> creates (50,50)->(100,50) and (100,50)->(100,100)
    router.addWaypoint(QPointF(100, 100));
    // Waypoint 3: (150, 50) -> creates (100,100)->(150,100) and (150,100)->(150,50)
    router.addWaypoint(QPointF(150, 50));

    // Commit at (200, 0)
    std::vector<GraphicWireSegment> committed_segs;
    QPointF committed_start, committed_end;
    QObject::connect(&router, &CadWireRouter::routeCommitted,
        [&](const std::vector<GraphicWireSegment>& segs, const QPointF& s, const QPointF& e) {
            committed_segs = segs;
            committed_start = s;
            committed_end = e;
        });

    router.commitRoute(QPointF(200, 0));
    STRESS_CHECK(!router.isRouting(), "Routing completed after commit");
    STRESS_ASSERT_EQ(committed_start.x(), 0.0, "Committed start x is 0");
    STRESS_ASSERT_EQ(committed_start.y(), 0.0, "Committed start y is 0");
    STRESS_ASSERT_EQ(committed_end.x(), 200.0, "Committed end x is 200");
    STRESS_ASSERT_EQ(committed_end.y(), 0.0, "Committed end y is 0");

    STRESS_CHECK(!committed_segs.empty(), "Committed segments non-empty");
    for (size_t i = 0; i < committed_segs.size(); ++i) {
        const auto& s = committed_segs[i];
        bool is_h = std::abs(s.start.y() - s.end.y()) < 1e-4;
        bool is_v = std::abs(s.start.x() - s.end.x()) < 1e-4;
        STRESS_CHECK(is_h || is_v, "Segment must be strictly orthogonal (horizontal or vertical)");
        STRESS_CHECK(s.start != s.end, "Segment start must not equal segment end");
        STRESS_CHECK(is_pt_on_10px_grid(s.start), "Segment start on 10px grid");
        STRESS_CHECK(is_pt_on_10px_grid(s.end), "Segment end on 10px grid");
    }

    // Straight collinear route (e.g. (10, 20) to (100, 20))
    router.startRouting(QPointF(10, 20));
    committed_segs.clear();
    router.commitRoute(QPointF(100, 20));
    STRESS_ASSERT_EQ(committed_segs.size(), static_cast<size_t>(1), "Single straight segment for collinear points");
    if (!committed_segs.empty()) {
        STRESS_ASSERT_EQ(committed_segs[0].start.x(), 10.0, "Straight start x");
        STRESS_ASSERT_EQ(committed_segs[0].end.x(), 100.0, "Straight end x");
    }

    // Keyboard controls: Escape cancels, Space toggles
    router.startRouting(QPointF(50, 50));
    STRESS_CHECK(router.isRouting(), "Started for key test");
    router.setOrientation(RouterOrientation::HorizontalFirst);
    router.handleKeyPress(Qt::Key_Space);
    STRESS_CHECK(router.orientation() == RouterOrientation::VerticalFirst, "Space toggled orientation");
    router.handleKeyPress(Qt::Key_Escape);
    STRESS_CHECK(!router.isRouting(), "Escape cancelled routing");
}

// ============================================================================
// SUITE 2: Solder Dot Topological Degree Tests
// ============================================================================
void stress_test_solder_dot_topology() {
    std::cout << "\n=======================================================\n";
    std::cout << "[SUITE 2] Testing Solder Dot Topological Degree Rules...\n";
    std::cout << "=======================================================\n";

    SchematicScene scene;

    // Test 1: Degree 1 (dead end) -> NO dot
    auto* wire1 = new WireItem(1, "net_deg1", 1);
    wire1->addSegment(QPointF(100, 100), QPointF(200, 100));
    scene.addWireItem(wire1);
    scene.updateSolderDots();

    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(100, 100)), "Degree 1 at (100,100): NO solder dot");
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 100)), "Degree 1 at (200,100): NO solder dot");
    STRESS_ASSERT_EQ(scene.solderDots().size(), static_cast<size_t>(0), "Total solder dots is 0 for single segment");

    // Test 2: Degree 2 (90-degree corner) -> NO dot
    // Add 2nd segment from (200, 100) to (200, 200)
    wire1->addSegment(QPointF(200, 100), QPointF(200, 200));
    scene.updateSolderDots();

    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 100)), "Degree 2 at 90-degree corner (200,100): STRICTLY NO solder dot");
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(100, 100)), "Degree 1 at (100,100): NO dot");
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 200)), "Degree 1 at (200,200): NO dot");
    STRESS_ASSERT_EQ(scene.solderDots().size(), static_cast<size_t>(0), "Total solder dots is 0 for 90-degree corner");

    // Test 3: Degree 2 (straight line collinear split) -> NO dot
    auto* wire_collinear = new WireItem(2, "net_collinear", 1);
    wire_collinear->addSegment(QPointF(400, 100), QPointF(500, 100));
    wire_collinear->addSegment(QPointF(500, 100), QPointF(600, 100));
    scene.addWireItem(wire_collinear);
    scene.updateSolderDots();

    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(500, 100)), "Degree 2 at collinear joint (500,100): NO solder dot");

    // Test 4: Degree 2 (1 wire segment meeting 1 component pin) -> NO dot
    auto* in_comp = new ComponentItem(10, "InputPin", "IN_PIN");
    in_comp->setPos(QPointF(80, 300)); // Pin 'out' rel_pos is (20, 0) -> scene pos is (100, 300)
    scene.addComponentItem(in_comp);
    QPointF pin_pos = in_comp->pinScenePos(0);
    STRESS_ASSERT_EQ(pin_pos.x(), 100.0, "InputPin scene pos x is 100");
    STRESS_ASSERT_EQ(pin_pos.y(), 300.0, "InputPin scene pos y is 300");

    auto* wire_pin = new WireItem(3, "net_pin", 1);
    wire_pin->addSegment(QPointF(100, 300), QPointF(200, 300));
    scene.addWireItem(wire_pin);
    scene.updateSolderDots();

    // At (100, 300): 1 pin + 1 segment endpoint = degree 2 -> NO dot!
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(100, 300)), "Degree 2 at component terminal pin (1 pin + 1 seg): NO solder dot");

    // Test 5: Degree 3 (T-junction) -> SOLDER DOT MUST BE PRESENT
    // Add branch segment from corner (200, 100) to (300, 100)
    wire1->addSegment(QPointF(200, 100), QPointF(300, 100));
    scene.updateSolderDots();

    STRESS_CHECK(scene.hasSolderDotAt(QPointF(200, 100)), "Degree 3 at T-junction (200,100): SOLDER DOT MUST BE PRESENT");
    STRESS_ASSERT_EQ(scene.solderDots().size(), static_cast<size_t>(1), "Total solder dots is 1 for T-junction");

    // Test 6: Degree 3 (2 wire segments meeting 1 component pin) -> SOLDER DOT MUST BE PRESENT
    // Add 2nd wire segment at component pin (100, 300)
    wire_pin->addSegment(QPointF(100, 300), QPointF(100, 350));
    scene.updateSolderDots();
    // At (100, 300): 1 pin + 2 segment endpoints = degree 3 -> SOLDER DOT!
    STRESS_CHECK(scene.hasSolderDotAt(QPointF(100, 300)), "Degree 3 at component terminal (1 pin + 2 segs): SOLDER DOT MUST BE PRESENT");

    // Test 7: Degree 4 (cross-junction) -> SOLDER DOT MUST BE PRESENT
    // Add 4th segment to (200, 100) from (200, 0)
    wire1->addSegment(QPointF(200, 0), QPointF(200, 100));
    scene.updateSolderDots();

    STRESS_CHECK(scene.hasSolderDotAt(QPointF(200, 100)), "Degree 4 at cross-junction (200,100): SOLDER DOT MUST BE PRESENT");

    // Test 8: Dynamic Removal / Degree drops back to 2 -> Solder dot removed!
    wire1->setSegments({
        GraphicWireSegment{.start = QPointF(100, 100), .end = QPointF(200, 100)},
        GraphicWireSegment{.start = QPointF(200, 100), .end = QPointF(200, 200)}
    });
    scene.updateSolderDots();
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 100)), "Degree dropped back to 2: solder dot automatically REMOVED");

    // Test 9: Independent Bridge Crossing (two separate nets crossing) -> STRICTLY NO DOT
    scene.clearAll();
    STRESS_ASSERT_EQ(scene.solderDots().size(), static_cast<size_t>(0), "Scene cleared, dots is 0");

    auto* net_h = new WireItem(101, "net_horizontal", 1);
    net_h->addSegment(QPointF(100, 200), QPointF(300, 200)); // horizontal run
    scene.addWireItem(net_h);

    auto* net_v = new WireItem(102, "net_vertical", 1);
    net_v->addSegment(QPointF(200, 100), QPointF(200, 300)); // vertical run crossing at (200, 200)
    scene.addWireItem(net_v);

    scene.updateSolderDots();

    // At the crossing intersection (200, 200):
    // Neither net has an endpoint at (200, 200); it's an un-tapped bridge crossing!
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 200)),
        "Independent bridge crossing at (200,200) between two separate nets: STRICTLY NO solder dot");
    STRESS_ASSERT_EQ(scene.solderDots().size(), static_cast<size_t>(0),
        "Total solder dots must be 0 for independent crossing nets");

    // Test 10: Negative coordinate handling & Degree 5 node
    auto* neg_wire = new WireItem(201, "neg_net", 1);
    neg_wire->addSegment(QPointF(-100, -100), QPointF(0, -100));
    neg_wire->addSegment(QPointF(0, -100), QPointF(100, -100));
    neg_wire->addSegment(QPointF(0, -200), QPointF(0, -100));
    neg_wire->addSegment(QPointF(0, -100), QPointF(0, 0));
    scene.addWireItem(neg_wire);

    // Also add a component with terminal at (0, -100) -> makes it Degree 5 (4 segs + 1 pin)
    auto* neg_comp = new ComponentItem(300, "InputPin", "NEG_IN");
    neg_comp->setPos(QPointF(-20, -100)); // Pin 'out' rel_pos is (20, 0) -> scene pos (0, -100)
    scene.addComponentItem(neg_comp);
    scene.updateSolderDots();

    STRESS_CHECK(scene.hasSolderDotAt(QPointF(0, -100)),
        "Degree 5 node at negative coordinate (0, -100) with 4 segs + 1 pin: SOLDER DOT MUST BE PRESENT");
}

// ============================================================================
// SUITE 3: Wire Segment Splitting on Mid-Segment Taps
// ============================================================================
void stress_test_segment_splitting() {
    std::cout << "\n=======================================================\n";
    std::cout << "[SUITE 3] Testing Wire Segment Splitting & Tapping...\n";
    std::cout << "=======================================================\n";

    WireItem wire(1, "net_split", 1);
    wire.addSegment(QPointF(100, 100), QPointF(400, 100)); // 300px horizontal segment
    STRESS_ASSERT_EQ(wire.segments().size(), static_cast<size_t>(1), "Initial wire segment count is 1");

    // Mid-segment tap at (250, 100)
    bool split1 = wire.splitSegmentAt(QPointF(250, 100));
    STRESS_CHECK(split1, "splitSegmentAt returns true for point lying on segment");
    STRESS_ASSERT_EQ(wire.segments().size(), static_cast<size_t>(2), "Wire segment split into 2 sub-segments");

    // Verify sub-segments
    bool found_left = false;
    bool found_right = false;
    for (const auto& s : wire.segments()) {
        if ((s.start == QPointF(100, 100) && s.end == QPointF(250, 100)) ||
            (s.start == QPointF(250, 100) && s.end == QPointF(100, 100))) {
            found_left = true;
        }
        if ((s.start == QPointF(250, 100) && s.end == QPointF(400, 100)) ||
            (s.start == QPointF(400, 100) && s.end == QPointF(250, 100))) {
            found_right = true;
        }
    }
    STRESS_CHECK(found_left, "Found left sub-segment (100,100)-(250,100)");
    STRESS_CHECK(found_right, "Found right sub-segment (250,100)-(400,100)");

    // Attempt to split at an existing endpoint (250, 100): should return false (no-op)
    bool split_endpoint = wire.splitSegmentAt(QPointF(250, 100));
    STRESS_CHECK(!split_endpoint, "splitSegmentAt returns false when point is already an endpoint");
    STRESS_ASSERT_EQ(wire.segments().size(), static_cast<size_t>(2), "Segment count unchanged");

    // Attempt to split at point not on the wire (250, 200): should return false
    bool split_off = wire.splitSegmentAt(QPointF(250, 200));
    STRESS_CHECK(!split_off, "splitSegmentAt returns false for point off wire");
    STRESS_ASSERT_EQ(wire.segments().size(), static_cast<size_t>(2), "Segment count unchanged");

    // Second mid-segment tap on the left subsegment at (180, 100)
    bool split2 = wire.splitSegmentAt(QPointF(180, 100));
    STRESS_CHECK(split2, "Second mid-segment split succeeded");
    STRESS_ASSERT_EQ(wire.segments().size(), static_cast<size_t>(3), "Segment count is now 3");

    // Integration test with SchematicScene::addWireRoute tapping
    SchematicScene scene;
    auto* trunk_wire = new WireItem(10, "trunk", 1);
    trunk_wire->addSegment(QPointF(50, 150), QPointF(350, 150));
    scene.addWireItem(trunk_wire);

    // Add branch route starting AT (200, 150) dropping to (200, 250)
    std::vector<GraphicWireSegment> branch = {
        GraphicWireSegment{.start = QPointF(200, 150), .end = QPointF(200, 250)}
    };
    scene.addWireRoute(branch, QPointF(200, 150), QPointF(200, 250));

    // Trunk wire must have been split at (200, 150)
    // Solder dot must appear at tap junction (200, 150)
    STRESS_CHECK(scene.hasSolderDotAt(QPointF(200, 150)), "Solder dot created at branch tap (200,150)");
    // No solder dot at dead-end (200, 250)
    STRESS_CHECK(!scene.hasSolderDotAt(QPointF(200, 250)), "No solder dot at branch dead end (200,250)");
}

// ============================================================================
// SUITE 4: Live 4-State Wire Colors, U-State, and Multi-Bit Bus Thickness
// ============================================================================
void stress_test_wire_colors_and_buses() {
    std::cout << "\n=======================================================\n";
    std::cout << "[SUITE 4] Testing Live Wire Colors (0,1,Z,X,U) & Bus Thickness...\n";
    std::cout << "=======================================================\n";

    WireItem wire1(1, "net_1", 1);

    // Requirement: Multi-bit bus thickness: 1-bit uses 1px, multi-bit uses 3px
    STRESS_ASSERT_EQ(wire1.bitWidth(), 1, "1-bit wire bitWidth is 1");
    STRESS_ASSERT_EQ(wire1.penWidth(), 1.0, "1-bit wire penWidth is 1.0px");

    WireItem bus2(2, "bus_2", 2);
    STRESS_ASSERT_EQ(bus2.penWidth(), 3.0, "2-bit bus penWidth is 3.0px");

    WireItem bus8(3, "bus_8", 8);
    STRESS_ASSERT_EQ(bus8.penWidth(), 3.0, "8-bit bus penWidth is 3.0px");

    WireItem bus16(4, "bus_16", 16);
    STRESS_ASSERT_EQ(bus16.penWidth(), 3.0, "16-bit bus penWidth is 3.0px");

    WireItem bus32(5, "bus_32", 32);
    STRESS_ASSERT_EQ(bus32.penWidth(), 3.0, "32-bit bus penWidth is 3.0px");

    WireItem bus64(6, "bus_64", 64);
    STRESS_ASSERT_EQ(bus64.penWidth(), 3.0, "64-bit bus penWidth is 3.0px");

    // Live 4-State wire color transitions:
    // 0: Dark Green #006400
    wire1.updateState("0");
    STRESS_ASSERT_EQ(wire1.computeWireColor().name().toUpper(), QString("#006400"),
                     "State 0 color matches Dark Green #006400");

    // 1: Bright Green #00FF00
    wire1.updateState("1");
    STRESS_ASSERT_EQ(wire1.computeWireColor().name().toUpper(), QString("#00FF00"),
                     "State 1 color matches Bright Green #00FF00");

    // Z: Blue #1E90FF
    wire1.updateState("Z");
    STRESS_ASSERT_EQ(wire1.computeWireColor().name().toUpper(), QString("#1E90FF"),
                     "State Z color matches Blue #1E90FF");

    // X: Red #DC143C
    wire1.updateState("X");
    STRESS_ASSERT_EQ(wire1.computeWireColor().name().toUpper(), QString("#DC143C"),
                     "State X color matches Crimson Red #DC143C");

    // EMPIRICAL TEST: U (Amber #FF8C00)
    // Dispatch specifically specifies:
    // "Live wire color transitions: toggle nets between 0, 1, Z, X, U and verify exact hex color values (#006400, #00FF00, #1E90FF, #DC143C, #FF8C00)"
    std::cout << "  [*] Testing State U (Amber #FF8C00) transition...\n";
    wire1.updateState("U");
    QString actual_u_color = wire1.computeWireColor().name().toUpper();
    std::cout << "      Actual color for state U: " << actual_u_color.toStdString() << " (Expected #FF8C00)\n";
    STRESS_ASSERT_EQ(actual_u_color, QString("#FF8C00"),
                     "State U (Amber) must match #FF8C00 per specification");

    // Multi-bit bus value colors
    bus8.updateState(LogicVector(8, Logic4::Zero));
    STRESS_ASSERT_EQ(bus8.computeWireColor().name().toUpper(), QString("#006400"), "8-bit all-zeros is #006400");

    bus8.updateState(LogicVector(8, Logic4::One));
    STRESS_ASSERT_EQ(bus8.computeWireColor().name().toUpper(), QString("#00FF00"), "8-bit all-ones is #00FF00");

    bus8.updateState(LogicVector(8, Logic4::Z));
    STRESS_ASSERT_EQ(bus8.computeWireColor().name().toUpper(), QString("#1E90FF"), "8-bit all-Z is #1E90FF");

    LogicVector bus_x(8, Logic4::Zero);
    bus_x.set_bit(4, Logic4::X);
    bus8.updateState(bus_x);
    STRESS_ASSERT_EQ(bus8.computeWireColor().name().toUpper(), QString("#DC143C"), "8-bit with X is #DC143C");

    // Dynamic bus width transitions: 1 -> 16 -> 1
    WireItem dynamic_wire(7, "dyn_wire", 1);
    STRESS_ASSERT_EQ(dynamic_wire.penWidth(), 1.0, "Initial 1-bit pen width 1.0px");
    dynamic_wire.setBitWidth(16);
    STRESS_ASSERT_EQ(dynamic_wire.penWidth(), 3.0, "Updated to 16-bit: pen width becomes 3.0px");
    dynamic_wire.setBitWidth(1);
    STRESS_ASSERT_EQ(dynamic_wire.penWidth(), 1.0, "Reverted to 1-bit: pen width returns to 1.0px");

    // Solder dot color synchronization with wire net state
    SchematicScene scene_sync;
    auto* sync_wire = new WireItem(99, "sync_net", 1);
    sync_wire->addSegment(QPointF(100, 100), QPointF(200, 100));
    sync_wire->addSegment(QPointF(200, 100), QPointF(300, 100));
    sync_wire->addSegment(QPointF(200, 100), QPointF(200, 200));
    scene_sync.addWireItem(sync_wire);
    scene_sync.updateSolderDots();
    STRESS_CHECK(scene_sync.hasSolderDotAt(QPointF(200, 100)), "Solder dot present at T-junction (200,100)");

    // Initial state 0 -> Solder dot dark green #006400
    sync_wire->updateState("0");
    scene_sync.updateSolderDots();
    auto dots = scene_sync.solderDots();
    STRESS_ASSERT_EQ(dots.size(), static_cast<size_t>(1), "1 solder dot in scene");

    auto get_dot_color = [](SolderDotItem* dot) -> QColor {
        QImage img(20, 20, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.translate(10, 10);
        dot->paint(&p, nullptr, nullptr);
        p.end();
        return img.pixelColor(10, 10);
    };

    if (!dots.empty()) {
        STRESS_ASSERT_EQ(get_dot_color(dots[0]).name().toUpper(), QString("#006400"),
                         "Solder dot rendered color synchronized to Dark Green #006400");
    }

    // Toggle net state to 1 via scene slot -> Solder dot bright green #00FF00
    scene_sync.onNetStateChanged(99, LogicVector(1, Logic4::One));
    if (!dots.empty()) {
        STRESS_ASSERT_EQ(get_dot_color(dots[0]).name().toUpper(), QString("#00FF00"),
                         "Solder dot rendered color dynamically updated to Bright Green #00FF00 via onNetStateChanged");
    }

    // Toggle net state to X via scene slot -> Solder dot crimson red #DC143C
    scene_sync.onNetStateChanged(99, LogicVector(1, Logic4::X));
    if (!dots.empty()) {
        STRESS_ASSERT_EQ(get_dot_color(dots[0]).name().toUpper(), QString("#DC143C"),
                         "Solder dot rendered color dynamically updated to Crimson Red #DC143C on X");
    }
}

// ============================================================================
// SUITE 5: 10px Grid Snapping for All 39 Components Across 4 Orientations
// ============================================================================
void stress_test_39_components_grid_snapping() {
    std::cout << "\n=======================================================\n";
    std::cout << "[SUITE 5] Testing 10px Grid Snapping Across All Components (0, 90, 180, 270 deg)...\n";
    std::cout << "=======================================================\n";

    // Exhaustive component catalog spanning all 39 components across R2/M2:
    const std::vector<QString> component_types = {
        // Wiring Primitives (11)
        "InputPin", "OutputPin", "TriStatePin", "BusSplitter", "BusMerger",
        "Tunnel", "Probe", "ClockGenerator", "Constant", "PullResistor", "BitExtender",
        "VCC", "GND",
        // Logic Gates & Configurable Plexers (14)
        "AndGate", "OrGate", "NotGate", "NandGate", "NorGate", "XorGate", "XnorGate",
        "BufferGate", "TriStateBuffer", "Multiplexer", "Demultiplexer", "BinaryDecoder",
        "PriorityEncoder", "BitSelector",
        // Arithmetic (7)
        "Adder", "Subtractor", "Multiplier", "Divider", "Negator", "Comparator", "Shifter",
        // Sequential & Memory (7)
        "DFlipFlop", "TFlipFlop", "JKFlipFlop", "SRFlipFlop", "Register",
        "ShiftRegister", "BinaryCounter", "RAM", "ROM",
        // I/O & Displays (8)
        "PushButton", "ToggleSwitch", "DipSwitch", "Led", "SevenSegmentDisplay",
        "HexDigitDisplay", "DotMatrixDisplay", "TtyTerminal",
        // Microarchitecture Pack (4)
        "RegisterFile", "Alu", "MemoryBusController", "ProgramCounterSequencer",
        // HDL Block
        "VerilogComponent"
    };

    std::cout << "  [*] Evaluating " << component_types.size() << " component types...\n";

    const std::vector<int> test_angles = {0, 90, 180, 270};
    uint32_t comp_id = 1;
    uint32_t verified_components = 0;
    uint32_t total_pins_tested = 0;

    for (const auto& type_name : component_types) {
        ComponentItem comp(comp_id++, type_name, QString("TEST_%1").arg(type_name));
        comp.setPos(QPointF(200, 200)); // Strict 10px scene position

        const auto& pins = comp.pins();
        STRESS_CHECK(!pins.empty(), QString("Component %1 must define at least 1 pin terminal").arg(type_name).toStdString());

        for (const auto& pin : pins) {
            total_pins_tested++;
            // Check relative position is strictly on 10px grid
            bool rel_ok = is_pt_on_10px_grid(pin.rel_pos);
            STRESS_CHECK(rel_ok, QString("Component %1 pin %2 rel_pos (%3,%4) must be on 10px grid")
                .arg(type_name).arg(pin.pin_index).arg(pin.rel_pos.x()).arg(pin.rel_pos.y()).toStdString());
        }

        // Test rotations 0, 90, 180, 270
        for (int angle : test_angles) {
            comp.setRotationAngle(angle);
            STRESS_ASSERT_EQ(comp.rotationAngle(), angle, QString("Component %1 rotation set to %2").arg(type_name).arg(angle).toStdString());

            for (const auto& pin : comp.pins()) {
                QPointF sp = comp.pinScenePos(pin.pin_index);
                bool scene_ok = is_pt_on_10px_grid(sp);
                STRESS_CHECK(scene_ok, QString("Component %1 pin %2 at %3 deg scene pos (%4,%5) must land on 10px grid")
                    .arg(type_name).arg(pin.pin_index).arg(angle).arg(sp.x()).arg(sp.y()).toStdString());
            }
        }
        verified_components++;
    }

    // Interactive scene movement snapping test
    SchematicScene move_scene;
    auto* move_comp = new ComponentItem(999, "AndGate", "MOVE_AND");
    move_scene.addComponentItem(move_comp);
    // Setting pos via itemChange on scene
    move_comp->setPos(QPointF(153.4, 147.8));
    STRESS_CHECK(is_pt_on_10px_grid(move_comp->pos()), "Component moved on scene snapped to 10px grid");
    STRESS_ASSERT_EQ(move_comp->pos().x(), 150.0, "Snapped x is 150.0");
    STRESS_ASSERT_EQ(move_comp->pos().y(), 150.0, "Snapped y is 150.0");

    std::cout << "  [+] Verified " << verified_components << " components with " << total_pins_tested << " pins across 4 orientations.\n";
}

int main(int argc, char* argv[]) {
    // Force offscreen platform for headless execution
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_PLATFORMTHEME", "generic");

    QApplication app(argc, argv);

    std::cout << "========================================================\n";
    std::cout << " LogiCPP M4 Adversarial Challenger Stress Harness\n";
    std::cout << " EMPIRICAL VERIFICATION: Canvas, CAD Routing, Solder Dots, Colors\n";
    std::cout << "========================================================\n";

    stress_test_cad_routing();
    stress_test_solder_dot_topology();
    stress_test_segment_splitting();
    stress_test_wire_colors_and_buses();
    stress_test_39_components_grid_snapping();

    std::cout << "\n========================================================\n";
    std::cout << " Stress Harness Execution Summary:\n";
    std::cout << " Total Assertions Checked: " << total_assertions << "\n";
    std::cout << " Total Failures Encountered: " << total_failures << "\n";
    std::cout << "========================================================\n";

    if (total_failures > 0) {
        std::cerr << ">>> RESULT: FAIL (" << total_failures << " failures detected)\n";
        return 1;
    } else {
        std::cout << ">>> RESULT: PASS (All assertions satisfied)\n";
        return 0;
    }
}
