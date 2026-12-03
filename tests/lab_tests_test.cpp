// Regression tests on real tests from the lab (tests/data/*.lr10k), read the way the app saves them.
//
//   g++ -std=c++17 -O1 -g -fsanitize=address,undefined -I . -I main/LloydLR10KTensile tests/lab_tests_test.cpp -o lab_tests_test
//   ./lab_tests_test            (from the repository root: the files are read from tests/data)
//
// Run automatically by .github/workflows/tests.yml.
//
// aluminium-notched-2026-12-02-test1/2.lr10k: notched aluminium specimens (about 3.5 x 3.4 mm at the notch,
// L0 29 mm) pulled at 40 mm/min with the optical extensometer. Only 2-3 of the ~10 samples per second lie on
// the straight elastic part, so:
//   - the automatic E-modulus limits used to be missing (no 20 % window had 8 samples);
//   - the E-modulus is far too high (also because the strain of a notched specimen gathers in the notch);
//   - the result that counts is the net-section strength.
//
// docs/extensometer/example-pla-2026-12-03/pla-fdm-test.lr10k: an FDM 3D-printed PLA specimen (10 x 1.6 mm,
// L0 50 mm, 29 mm/min) with the optical extensometer, the example in docs/extensometer-markers.md. The normal
// case: the first search finds the elastic line, the limits saved in the file are the automatic ones on the
// drawn (smoothed) curve, E about 3 GPa, UTS about 51 N/mm^2, and just enough samples for a trusted E-modulus.

#include "AutoPoints.h"
#include "TestCalc.h"
#include "TestData.h"

#include "nlohmann/json.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL line %d: %s\n", __LINE__, #cond); ++g_failures; } } while (0)
#define NEAR(a, b, tol) do { const double a_ = (a), b_ = (b); if (!(std::fabs(a_ - b_) <= (tol))) { \
    std::printf("FAIL line %d: %s = %g, expected %g (+- %g)\n", __LINE__, #a, a_, b_, (double)(tol)); ++g_failures; } } while (0)

struct Vec2 { float x = 0, y = 0; }; // Like ImVec2 (the app's curve)

//! One saved test: the curve, the points placed by hand, the dimensions and the test speed.
struct LabTest
{
    bool ok = false;
    std::vector<Vec2> curve;
    std::vector<TestCalc::Sample> samples;
    std::vector<TestCalc::MarkedPoint> savedPoints;
    TestCalc::Specimen specimen;
    double speedMmPerMin = 0.0;
};

static LabTest Load(const char* path)
{
    LabTest t;
    std::ifstream in(path);
    if (!in)
    {
        std::printf("FAIL: could not open %s (run from the repository root)\n", path);
        ++g_failures;
        return t;
    }
    const nlohmann::json j = nlohmann::json::parse(in);
    // Saved as text with 3 decimals, like the app does (appstructs.cpp)
    for (const auto& row : j["LR10KTensileData"])
    {
        const double x = std::stod(row[0].get<std::string>()), y = std::stod(row[1].get<std::string>());
        t.curve.push_back({ (float)x, (float)y });
        t.samples.push_back({ x, y });
    }
    for (const auto& item : j["plot_dataPoints"])
        t.savedPoints.push_back({ item[1].get<int>(), { std::stod(item[0][0].get<std::string>()), std::stod(item[0][1].get<std::string>()) } });
    t.specimen.crossSection = j["areaOptionPicked"].get<int>();
    t.specimen.thickness = j["thickness"].get<double>();
    t.specimen.width = j["width"].get<double>();
    t.specimen.length = j["length"].get<double>();
    t.specimen.diameter = j["diameter"].get<double>();
    t.speedMmPerMin = j["settings_speedAndPlot"][0].get<double>();
    t.ok = !t.curve.empty();
    return t;
}

static double MaxLoad(const LabTest& t)
{
    double m = 0.0;
    for (const Vec2& p : t.curve) m = std::fmax(m, p.y);
    return m;
}

//! Automatic placement on the raw and on the drawn (smoothed, window 5) curve, as the app does at End Test.
static void CheckPlacement(const LabTest& t, const char* name)
{
    for (int smoothed = 0; smoothed < 2; ++smoothed)
    {
        const std::vector<Vec2> curve = smoothed ? TestData::MovingAverageXY(t.curve, 5) : t.curve;

        // What happened in the lab: the normal search finds nothing on so few samples
        CHECK(!AutoPoints::FindElasticLineWith(curve, AutoPoints::Options{}).ok);

        const AutoPoints::Placement p = AutoPoints::Place(curve, t.specimen.length);
        if (!p.elastic.ok)
        {
            std::printf("FAIL: %s (%s): no elastic line\n", name, smoothed ? "smoothed" : "raw");
            ++g_failures;
            continue;
        }
        // A few samples only: the app warns that the E-modulus is rough
        CHECK(p.elastic.Samples() >= 2 && p.elastic.Samples() < AutoPoints::Options{}.minPoints);
        // The limits are on the rising part, between the slack and the maximum
        const double top = MaxLoad(t);
        CHECK(curve[p.elastic.first].y > 0.05 * top && curve[p.elastic.last].y < 0.9 * top);
        CHECK(p.elastic.first < p.elastic.last && p.elastic.slope > 0.0);
        // Rp0.2 is found, below the maximum load
        CHECK(p.yield.found);
        CHECK(p.yield.y > 0.5 * top && p.yield.y <= top);
    }
}

//! Too fast for a trusted E-modulus: with the limits placed by hand (as saved) and with the automatic ones.
static void CheckSpeedAdvice(const LabTest& t)
{
    const TestCalc::SpeedAdvice saved = TestCalc::AdviseSpeed(t.samples, t.savedPoints, t.speedMmPerMin);
    CHECK(saved.tooFast);
    CHECK(saved.samples < 10);
    CHECK(saved.suggestedSpeed > 0.0 && saved.suggestedSpeed <= 5.0); // From 40 mm/min to a few mm/min
    CHECK(TestCalc::ShowModulusSpeedTip(t.speedMmPerMin));             // The tip at Start Test would have shown

    const AutoPoints::Placement p = AutoPoints::Place(t.curve, t.specimen.length);
    if (p.elastic.ok)
    {
        const std::vector<TestCalc::MarkedPoint> automatic = {
            { TestCalc::ModulusLower, { t.curve[p.elastic.first].x, t.curve[p.elastic.first].y } },
            { TestCalc::ModulusUpper, { t.curve[p.elastic.last].x, t.curve[p.elastic.last].y } } };
        CHECK(TestCalc::AdviseSpeed(t.samples, automatic, t.speedMmPerMin).tooFast);
    }
}

static void test_aluminium_notched_1()
{
    const LabTest t = Load("tests/data/aluminium-notched-2026-12-02-test1.lr10k");
    if (!t.ok) return;
    CHECK(t.curve.size() == 33);
    NEAR(MaxLoad(t), 4706.653, 1e-3);
    CheckPlacement(t, "test 1");
    CheckSpeedAdvice(t);

    // Notched: the net-section strength Fm / A at the notch (3.46 x 3.33 mm)
    const TestCalc::NotchResults n = TestCalc::CalculateNotched(t.specimen, t.samples, 0.0);
    CHECK(n.ok);
    NEAR(n.maxLoad, 4706.653, 1e-3);
    NEAR(n.netSectionStrength, 408.5, 0.1);
}

static void test_aluminium_notched_2()
{
    const LabTest t = Load("tests/data/aluminium-notched-2026-12-02-test2.lr10k");
    if (!t.ok) return;
    CHECK(t.curve.size() == 32);
    NEAR(MaxLoad(t), 5253.208, 1e-3);
    CheckPlacement(t, "test 2");
    CheckSpeedAdvice(t);

    const TestCalc::NotchResults n = TestCalc::CalculateNotched(t.specimen, t.samples, 0.0);
    CHECK(n.ok);
    NEAR(n.netSectionStrength, 420.4, 0.1); // 5253.2 N / (3.5 x 3.57 mm)
}

static void test_pla_fdm()
{
    const LabTest t = Load("docs/extensometer/example-pla-2026-12-03/pla-fdm-test.lr10k");
    if (!t.ok) return;
    CHECK(t.curve.size() == 83);
    NEAR(MaxLoad(t), 814.973, 1e-3);
    NEAR(t.specimen.SafeArea(), 16.0, 1e-5);

    // The normal search finds the elastic line on both curves (no fallback needed)
    for (int smoothed = 0; smoothed < 2; ++smoothed)
    {
        const std::vector<Vec2> curve = smoothed ? TestData::MovingAverageXY(t.curve, 5) : t.curve;
        const AutoPoints::Line line = AutoPoints::FindElasticLineWith(curve, AutoPoints::Options{});
        CHECK(line.ok);
        CHECK(line.Samples() >= AutoPoints::Options{}.minPoints);
    }

    // On the drawn (smoothed) curve: the E-modulus limits are the ones saved in the file, Rp0.2 and Rp0.01 near
    // the saved yield and proportional limit (those were placed on the drawn curve between samples)
    const std::vector<Vec2> drawn = TestData::MovingAverageXY(t.curve, 5);
    const AutoPoints::Placement p = AutoPoints::Place(drawn, t.specimen.length);
    CHECK(p.elastic.ok);
    if (p.elastic.ok)
    {
        NEAR(drawn[p.elastic.first].x, 0.034, 1e-3);
        NEAR(drawn[p.elastic.first].y, 204.864, 1e-2);
        NEAR(drawn[p.elastic.last].x, 0.178, 1e-3);
        NEAR(drawn[p.elastic.last].y, 346.775, 1e-2);
    }
    CHECK(p.yield.found && p.proportionalLimit.found);
    NEAR(p.yield.y / 16.0, 42.53, 0.5);              // Saved yield: 680.5 N
    NEAR(p.proportionalLimit.y / 16.0, 21.67, 0.5);  // Saved proportional limit: 346.8 N

    // The results from the saved points
    const TestCalc::TensileResults r = TestCalc::CalculateTensile(t.specimen, t.samples, t.savedPoints, 0.0);
    CHECK(r.modulusCalculated);
    NEAR(r.modulusFit.slope, 2975.3, 1.0);            // E in N/mm^2: about 3 GPa, as for PLA
    NEAR(r.nominal[TestCalc::UltimateTensileStrength].stress, 50.90, 0.01);
    NEAR(r.nominal[TestCalc::UltimateTensileStrength].strain, 0.0238, 1e-4);
    NEAR(r.nominal[TestCalc::Yield].stress, 42.53, 0.01);
    NEAR(r.nominal[TestCalc::Fracture].strain, 0.0410, 1e-4); // 4.1 % elongation at break

    // 29 mm/min: 10 samples between the limits, just enough (no warning after the test); the tip at Start Test
    // (above 5 mm/min) would have shown
    const TestCalc::SpeedAdvice advice = TestCalc::AdviseSpeed(t.samples, t.savedPoints, t.speedMmPerMin);
    CHECK(!advice.tooFast);
    CHECK(advice.samples == 10);
    CHECK(TestCalc::ShowModulusSpeedTip(t.speedMmPerMin));
}

int main()
{
    test_aluminium_notched_1();
    test_aluminium_notched_2();
    test_pla_fdm();

    if (g_failures == 0)
        std::printf("lab_tests_test: all tests passed\n");
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
