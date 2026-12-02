// Unit tests for BreakDetection (main/LloydLR10KTensile/BreakDetection.h): ending a test when the specimen breaks.
//
//   g++ -std=c++17 -O1 -g -I main/LloydLR10KTensile tests/break_detection_test.cpp -o break_detection_test
//   ./break_detection_test
//
// Run automatically by .github/workflows/tests.yml.

#include "BreakDetection.h"

#include <cstdio>
#include <cstdlib>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++g_failures; } } while (0)

using namespace BreakDetection;

// Feeds a load curve at 60 frames per second; returns the first event that is not None (or None).
struct Run
{
    Detector d;
    Settings s;
    long long t = 0;
    double x = 0.0;
    int breaks = 0, slips = 0;
    Event lastBreak;

    void Step(double load, int frames = 1)
    {
        for (int i = 0; i < frames; ++i)
        {
            t += 16;
            x += 0.01;
            const Event e = d.Update(x, load, t, s);
            if (e.type == Event::Type::Break) { ++breaks; lastBreak = e; }
            if (e.type == Event::Type::Slip) ++slips;
        }
    }
    void Ramp(double from, double to, int frames)
    {
        for (int i = 1; i <= frames; ++i)
            Step(from + (to - from) * i / frames);
    }
};

static void test_clean_break()
{
    Run r;
    r.Ramp(0, 2000, 300);
    const double xBefore = r.x;
    r.Step(3.0, 120); // Broken: the load is gone
    CHECK(r.breaks == 1);
    CHECK(r.slips == 0);
    CHECK(r.lastBreak.breakPoint.y == 2000.0);       // The top of the drop, not a point after it
    CHECK(r.lastBreak.breakPoint.x == xBefore);
}

static void test_break_waits_for_confirm_time()
{
    Run r;
    r.Ramp(0, 1000, 200);
    r.Step(2.0, 40); // 640 ms: not yet (confirm 1000 ms)
    CHECK(r.breaks == 0);
    r.Step(2.0, 30);
    CHECK(r.breaks == 1);
}

static void test_slipping_grip_is_not_a_break()
{
    // The grips slip: the load falls 45 % in a moment, then rises again as they catch
    Run r;
    r.Ramp(0, 1500, 300);
    r.Step(825.0, 3);
    r.Ramp(825, 1450, 40); // Catches again within ~0.6 s
    CHECK(r.breaks == 0);
    CHECK(r.slips == 1);
    r.Ramp(1450, 1800, 100); // The test goes on
    r.Step(4.0, 90);         // ... and breaks
    CHECK(r.breaks == 1);
    CHECK(r.lastBreak.breakPoint.y == 1800.0);
}

static void test_old_check_would_stop_on_a_25_percent_frame_drop()
{
    // A 30 % drop from one frame to the next that recovers: the old check ended the test here
    Run r;
    r.Ramp(0, 1000, 200);
    r.Step(700.0, 2);
    r.Ramp(700, 1000, 20);
    CHECK(r.breaks == 0);
}

static void test_gradual_necking_is_not_a_break()
{
    // A ductile specimen: the load falls slowly from the maximum (necking) before it breaks
    Run r;
    r.Ramp(0, 1000, 300);
    r.Ramp(1000, 650, 600); // 10 s of necking, 35 % below the maximum
    CHECK(r.breaks == 0);
    r.Step(1.0, 90);        // Fracture
    CHECK(r.breaks == 1);
    CHECK(r.lastBreak.breakPoint.y > 640.0);
}

static void test_small_remaining_load_after_necking()
{
    // A very ductile specimen: little load is left when it breaks (less than the drop share): the load
    // falling below the start level (15 N) still ends the test
    Run r;
    r.Ramp(0, 200, 200);
    r.Ramp(200, 60, 600);
    r.Step(2.0, 90);
    CHECK(r.breaks == 1);
}

static void test_not_armed_below_start_level()
{
    Run r;
    r.Ramp(0, 12, 100); // Never above 15 N
    r.Step(0.0, 200);
    CHECK(r.breaks == 0);
    CHECK(!r.d.Armed());
}

static void test_manual_mode()
{
    Run r;
    r.s.mode = Mode::Manual;
    r.s.manualFraction = 0.30;
    r.Ramp(0, 1000, 200);
    r.Ramp(1000, 400, 300); // Above 30 % of the maximum: nothing
    CHECK(r.breaks == 0);
    r.Step(250.0, 70);      // Below 300 N for > 1 s
    CHECK(r.breaks == 1);
}

static void test_more_sensitive_and_less_sensitive()
{
    // A 25 % sudden drop that stays: a break with drop 20 %, not with drop 40 %
    for (double drop : { 0.20, 0.40 })
    {
        Run r;
        r.s.dropFraction = drop;
        r.Ramp(0, 1000, 200);
        r.Step(750.0, 120);
        CHECK(r.breaks == (drop < 0.25 ? 1 : 0));
    }
    // A shorter confirm time ends sooner
    Run quick;
    quick.s.confirmMs = 200;
    quick.Ramp(0, 1000, 200);
    quick.Step(0.0, 15);
    CHECK(quick.breaks == 1);
}

static void test_only_one_break_and_reset()
{
    Run r;
    r.Ramp(0, 1000, 200);
    r.Step(0.0, 200);
    r.Ramp(0, 1000, 200);
    r.Step(0.0, 200);
    CHECK(r.breaks == 1);

    // A new test: the maximum of the old test is forgotten (it used to be kept, so a new test ended at once)
    r.d.Reset();
    r.breaks = 0;
    r.Ramp(0, 100, 100);
    CHECK(r.d.MaxLoad() == 100.0);
    CHECK(r.breaks == 0);
}

int main()
{
    test_clean_break();
    test_break_waits_for_confirm_time();
    test_slipping_grip_is_not_a_break();
    test_old_check_would_stop_on_a_25_percent_frame_drop();
    test_gradual_necking_is_not_a_break();
    test_small_remaining_load_after_necking();
    test_not_armed_below_start_level();
    test_manual_mode();
    test_more_sensitive_and_less_sensitive();
    test_only_one_break_and_reset();

    if (g_failures == 0)
        std::printf("break_detection_test: all tests passed\n");
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
