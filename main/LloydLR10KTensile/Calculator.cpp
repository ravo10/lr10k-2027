/**

    @file      Calculator.cpp
    @brief     Calculator window and material property calculations (stress, strain, E-modulus, bending).
    @details   Split out of common.cpp (code moved unchanged). Declarations are in common.h.
    @author    Rasmus Ullestad Relling
    @date      3.09.2023
    @copyright (c) Rasmus Ullestad Relling, 2023. All right reserved.

**/

#include "common.h"
#include "MaterialCalc.h"
#include "TestCalc.h"
#include "TestData.h"
#include "AutoPoints.h"

#include "LR10KController.h"

// -----------------------------------------------------------------------------
// --------------------------------- Calculator --------------------------------
// -----------------------------------------------------------------------------

/**
    @brief  Sigma_e or Sigma_n | F/A_0.
    @param  f   - 
    @param  a_0 - 
    @retval     - 
**/
double LR10KAppGlobals::CalcSigma_e(double f, double a_0)
{
    // Never below zero: the tension/compression setting already gives the test direction a positive sign
    return MaterialCalc::NonNegative(MaterialCalc::EngineeringStress(f, a_0));
}
/**
    @brief  Epsilon_e or Epsilon_n | Delta_L / L_0.
    @param  delta_L - 
    @param  l_0     - 
    @retval         - 
**/
double LR10KAppGlobals::CalcEpsilon_e(double delta_L, double l_0)
{
    // Never below zero (see CalcSigma_e). True strain/stress follow: ln(1 + 0) = 0.
    return MaterialCalc::NonNegative(MaterialCalc::EngineeringStrain(delta_L, l_0));
}
/**
    @brief  Sigma_t | Sigma_e * ( 1 + Epsilon_e ).
    @param  sigma_e   - 
    @param  epsilon_e - 
    @retval           - 
**/
double LR10KAppGlobals::CalcSigma_t(double epsilon_e, double sigma_e)
{
    return MaterialCalc::TrueStress(sigma_e, epsilon_e);
}
/**
    @brief  Epsilon_t | ln * ( 1 + Epsilon_e ).
    @param  epsilon_e - 
    @retval           - 
**/
double LR10KAppGlobals::CalcEpsilon_t(double epsilon_e)
{
    return MaterialCalc::TrueStrain(epsilon_e);
}
// -----------------------------------------------------------------------------
// --------------------------------- Convertion --------------------------------
// -----------------------------------------------------------------------------

int FindClosestRawDataIndex(const ImVector<ImVec2>& rawData, double target_x)
{
    return TestData::ClosestIndexByX(rawData, target_x);
}

ImVector<ImVec2> SmoothTensileData(const ImVector<ImVec2>& raw_data, int window_size)
{
    // Moving average of the load and the extension (TestData.h): the extension too, so the optical extensometer's
    // curve is smoothed as well (only the load was). The raw data stays as measured.
    return TestData::MovingAverageXY(raw_data, window_size);
}

void SnapCrucialPointsToSmoothedCurve(std::vector<std::tuple<ImPlotPoint, int>>& plot_dataPoints, ImVector<ImVec2>& smoothed_data)
{
    TestData::SnapToCurve(plot_dataPoints, smoothed_data);
}

ImPlotPoint LR10KAppGlobals::NominalStressStrainGetter(int idx, void* user_data) {
    // Cast the void* back to our struct
    StressStrainContext* ctx = (StressStrainContext*)user_data;

    // Grab the raw load/extension point at this specific index
    double extension = ctx->RawData[idx].x;
    double load = ctx->RawData[idx].y;

    // Calculate real-time stress and strain
    double strain = LR10KAppGlobals::CalcEpsilon_e(extension, ctx->Length0);
    double stress = LR10KAppGlobals::CalcSigma_e(load, ctx->Area0);

    // Return the calculated point to ImPlot
    return ImPlotPoint(strain, stress);
}

ImPlotPoint LR10KAppGlobals::TrueStressStrainGetter(int idx, void* user_data) {
    // Cast the void* back to our struct
    StressStrainContext* ctx = (StressStrainContext*)user_data;

    // Grab the raw load/extension point at this specific index
    double extension = ctx->RawData[idx].x;
    double load = ctx->RawData[idx].y;

    // Calculate real-time stress and strain
    double strain = LR10KAppGlobals::CalcEpsilon_e(extension, ctx->Length0);
    double stress = LR10KAppGlobals::CalcSigma_e(load, ctx->Area0);

    // Calculate the true stress
    ImVec2 stressStrainTrue;
    stressStrainTrue.x = LR10KAppGlobals::CalcEpsilon_t(strain);
    stressStrainTrue.y = LR10KAppGlobals::CalcSigma_t(strain, stress);

    // Return the calculated point to ImPlot
    return ImPlotPoint(stressStrainTrue.x, stressStrainTrue.y);
}


void AppCalculator::AdaptTabDataForLoadError(TabControl::TabTestDataClass* tabData)
{
    // -------------------------------------------------------------------------
    // ----------- Convert load to new load that includes load error -----------
    // -------------------------------------------------------------------------

    const double currentLoadErrorGUI    = (double)LR10KAppGlobals::testing_speedAndPlotActual[2];
    const double oldLoadErrorValue      = (double)tabData->oldLoadErrorValue; // The load error the data is corrected for now

    if (currentLoadErrorGUI == oldLoadErrorValue)
        return; // Nothing to change

    // Undo the old correction and apply the new one: (1 + new/100) / (1 + old/100).
    // (The old "1 + (new - old)/100" drifted with every adjustment.) Tested in tests/material_calc_test.cpp.
    const double loadScalar = MaterialCalc::LoadErrorRescaleFactor(oldLoadErrorValue, currentLoadErrorGUI);
    if (loadScalar <= 0.0)
    {
        // -100 % or less would multiply every load by 0 (or flip the sign): impossible to undo
        DockingApps::console.AddLog("[error] A load error of %.1f %% is not possible; the test data was not changed.", currentLoadErrorGUI);
        return;
    }

    // "Normal" plot data, and the smoothed curve (drawn, and the points snap to it: it kept the old loads before)
    for (int i = 0; i < tabData->LR10KTensileData.Data.Size; i++)
        tabData->LR10KTensileData.Data[i].y = (float)(tabData->LR10KTensileData.Data[i].y * loadScalar);
    for (int i = 0; i < tabData->LR10KTensileData.SmoothedData.Size; i++)
        tabData->LR10KTensileData.SmoothedData[i].y = (float)(tabData->LR10KTensileData.SmoothedData[i].y * loadScalar);

    // Plot points
    for (int i = 0; i < (int)tabData->plot_dataPoints.size(); i++)
    {
        ImPlotPoint points = std::get<ImPlotPoint>(tabData->plot_dataPoints[i]);
        points.y *= loadScalar;

        const int index = std::get<int>(tabData->plot_dataPoints[i]);

        // Save
        tabData->plot_dataPoints[i] = std::make_tuple(points, index);
    }

    // Save new load error
    tabData->oldLoadErrorValue = currentLoadErrorGUI;
    tabData->settings_speedAndPlot[2] = (float)currentLoadErrorGUI;

    DockingApps::console.AddLog("Updated the finished test from %.1f %% to %.1f %% load error (loads x %.5f).", oldLoadErrorValue, currentLoadErrorGUI, loadScalar);

    // Stress points and E-modulus depend on the loads, and the tab has to be saved again
    tabData->NeedsRecalculation.markAsUnsaved = true;
    tabData->NeedsRecalculation.recalculate = true;
}

// -----------------------------------------------------------------------------
// The test's own data for TestCalc.h (the calculations never read the calculator's global inputs)
// -----------------------------------------------------------------------------

static TestCalc::Specimen SpecimenOf(const TabControl::TabTestDataClass* tabData)
{
    TestCalc::Specimen specimen;
    specimen.crossSection = tabData->areaOptionPicked;
    specimen.thickness = tabData->thickness;
    specimen.width = tabData->width;
    specimen.length = tabData->length;
    specimen.diameter = tabData->diameter;
    return specimen;
}

static std::vector<TestCalc::Sample> SamplesOf(const TabControl::TabTestDataClass* tabData)
{
    std::vector<TestCalc::Sample> samples;
    samples.reserve(tabData->LR10KTensileData.Data.Size);
    for (int i = 0; i < tabData->LR10KTensileData.Data.Size; i++)
        samples.push_back({ (double)tabData->LR10KTensileData.Data[i].x, (double)tabData->LR10KTensileData.Data[i].y });
    return samples;
}

static std::vector<TestCalc::MarkedPoint> MarkedPointsOf(const TabControl::TabTestDataClass* tabData)
{
    std::vector<TestCalc::MarkedPoint> points;
    points.reserve(tabData->plot_dataPoints.size());
    for (const auto& point_tuple : tabData->plot_dataPoints)
    {
        const ImPlotPoint& p = std::get<0>(point_tuple);
        points.push_back({ std::get<1>(point_tuple), { p.x, p.y } });
    }
    return points;
}

bool AppCalculator::ApplyToeCompensation(TabControl::TabTestDataClass* tabData, bool log)
{
    if (tabData == nullptr)
        return false;

    const TestCalc::ToeResult toe = TestCalc::ToeCompensation(SamplesOf(tabData), MarkedPointsOf(tabData));
    if (!toe.ok)
    {
        if (log)
            DockingApps::console.AddLog("[warning] Toe compensation needs the two E-modulus limits on the rising, straight part of the curve.");
        return false;
    }

    const float offset = (float)toe.zeroOffset;
    if (std::fabs(offset - tabData->LR10OffsetZeroPointExtensionAxis) > 1e-6f)
    {
        tabData->LR10OffsetZeroPointExtensionAxis = offset;
        defaultValuesGUI::offsetZeroPointExtensionAxis = offset; // The GUI copy of the shown test's value
        tabData->NeedsRecalculation.markAsUnsaved = true;
        tabData->NeedsRecalculation.recalculate = true;
    }
    if (log)
        DockingApps::console.AddLog("Toe compensation: the strain now starts at %.3f %s, where the elastic line reaches zero load.",
            offset, LR10KAppGlobals::GetUnitOption<const char*>(0));
    return true;
}

void AppCalculator::DrawStrainStart(TabControl::TabTestDataClass* tabData, bool compact)
{
    if (tabData == nullptr)
        return;
    ImGui::PushID(compact ? "StrainStartMain" : "StrainStartCalculator");

    const char* unit = LR10KAppGlobals::GetUnitOption<const char*>(0);
    const double fractureExtension = tabData->GetFracturePoint(tabData).x;
    const bool canEdit = fractureExtension > 0 || mainGUIGlobals::useDemoMode;
    const double maxOffset = mainGUIGlobals::useDemoMode && fractureExtension <= 0 ? (double)defaultValuesGUI::extensionAxis : fractureExtension;

    ImGui::BeginDisabled(!canEdit);

    ImGui::AlignTextToFramePadding();
    ImGui::Text("Strain start:");
    ImGui::SameLine();
    float offset = tabData->LR10OffsetZeroPointExtensionAxis;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * (compact ? 7.0f : 8.0f));
    if (ImGui::InputFloat("##Strain start", &offset, 0.01f, 0.1f, "%.3f", ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CharsScientific))
    {
        if (offset < 0.0f) offset = 0.0f;
        if (offset > (float)maxOffset) offset = (float)maxOffset;
        tabData->LR10OffsetZeroPointExtensionAxis = offset;
        defaultValuesGUI::offsetZeroPointExtensionAxis = offset;
        tabData->toeCompensationFollows = false; // Typed by hand: no longer follows the E-modulus limits
        tabData->NeedsRecalculation.markAsUnsaved = true;
        tabData->NeedsRecalculation.recalculate = true;
    }
    ImGui::SetItemTooltip("The extension where the strain starts (0 = the zero point). Only the calculated strains\n"
                          "and the Excel report use it; the measured data is not changed.%s",
                          canEdit ? "" : "\nNeeds a fracture point (a finished test).");
    ImGui::SameLine();
    ImGui::Text("%s", unit);
    if (!compact && LR10KAppGlobals::showStressStrain)
    {
        const double l0 = tabData->length > 0.0 ? tabData->length : 1.0;
        ImGui::SameLine();
        ImGui::TextDisabled("(%.2f %% strain)", tabData->LR10OffsetZeroPointExtensionAxis / l0 * 100.0);
    }

    // Toe compensation (on its own line in the calculator, which is narrow)
    const bool hasLimits = TestData::HasId(tabData->plot_dataPoints, 5) && TestData::HasId(tabData->plot_dataPoints, 6);
    if (compact)
        ImGui::SameLine();
    ImGui::BeginDisabled(!hasLimits);
    if (ImGui::Button("Toe compensation"))
    {
        if (ApplyToeCompensation(tabData, true))
            PlaySoundEffect("buttonClick0");
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Sets the start of the strain axis where the straight elastic line\n"
                          "(between the E-modulus limits) reaches zero load: removes the slack\n"
                          "and the slipping grips at the start of the curve (ISO 527-1, ASTM D638).\n"
                          "Corrects the strains, not the E-modulus (the slope).%s",
                          hasLimits ? "" : "\n\nNeeds both E-modulus limits on the curve.");

    ImGui::SameLine();
    if (ImGui::Checkbox(compact ? "Follow" : "Follow the E-modulus limits", &tabData->toeCompensationFollows) && tabData->toeCompensationFollows)
        ApplyToeCompensation(tabData, true);
    ImGui::SetItemTooltip("Calculate the toe compensation again when the E-modulus limits are moved.");

    if (tabData->LR10OffsetZeroPointExtensionAxis > 0.0f)
    {
        ImGui::SameLine();
        if (ImGui::SmallButton("Reset"))
        {
            tabData->LR10OffsetZeroPointExtensionAxis = 0.0f;
            defaultValuesGUI::offsetZeroPointExtensionAxis = 0.0f;
            tabData->toeCompensationFollows = false;
            tabData->NeedsRecalculation.markAsUnsaved = true;
            tabData->NeedsRecalculation.recalculate = true;
        }
        ImGui::SetItemTooltip("Start the strain at the zero point again (0 %s).", unit);
    }

    ImGui::EndDisabled();
    ImGui::PopID();
}

void AppCalculator::CalculateStressPoints(TabControl::TabTestDataClass* tabData, bool playSound)
{
    // Stress/strain at the crucial points and the E-modulus, from this test's own dimensions and data.
    // (Used to read the global calculator inputs, so a loaded or older test was calculated with whatever
    // dimensions were typed in last, while the graph and the Excel export used the test's own.)
    const TestCalc::Specimen specimen = SpecimenOf(tabData);
    const TestCalc::TensileResults results = TestCalc::CalculateTensile(specimen, SamplesOf(tabData), MarkedPointsOf(tabData), tabData->LR10OffsetZeroPointExtensionAxis);

    // Indices match the point IDs: 0=Prop, 1=Yield, 2=UTS, 3=Frac
    double* nom_arrays[TestCalc::TensileResults::kPoints] = { tabData->calcPoint_NominalStressStrain_PropLimit, tabData->calcPoint_NominalStressStrain_yield, tabData->calcPoint_NominalStressStrainUTS, tabData->calcPoint_NominalStressStrain_fracture };
    double* true_arrays[TestCalc::TensileResults::kPoints] = { tabData->calcPoint_TrueStressStrain_PropLimit, tabData->calcPoint_TrueStressStrain_yield, tabData->calcPoint_TrueStressStrainUTS, tabData->calcPoint_TrueStressStrain_fracture };
    const char* point_names[TestCalc::TensileResults::kPoints] = { "Proportional limit", "Yielding", "Ultimate Tensile Strength", "Fracture" };

    for (int i = 0; i < TestCalc::TensileResults::kPoints; i++)
    {
        if (results.found[i])
            DockingApps::console.AddLog("Found a %s point! Calculating...", point_names[i]);
        nom_arrays[i][0] = results.nominal[i].strain;
        nom_arrays[i][1] = results.nominal[i].stress;
        true_arrays[i][0] = results.truePoint[i].strain;
        true_arrays[i][1] = results.truePoint[i].stress;
    }

    tabData->notchResults = tabData->IsNotched() ? TestCalc::CalculateNotched(specimen, SamplesOf(tabData), tabData->smoothStrength) : TestCalc::NotchResults{};
    // The speed only matters for the E-modulus (and the yield on its line); not for a notched specimen
    tabData->speedAdvice = tabData->IsNotched() ? TestCalc::SpeedAdvice{} : TestCalc::AdviseSpeed(SamplesOf(tabData), MarkedPointsOf(tabData), tabData->settings_speedAndPlot[0] /* mm/min */);

    if (results.modulusCalculated && tabData->IsNotched() && !TestData::HasId(tabData->plot_dataPoints, 5))
        tabData->calcYoungsModulus = 0.0f; // Notched, no limits placed: no E-modulus (not a material value)
    else if (results.modulusCalculated)
    {
        double e_module = 0.0;
        if (results.modulusFit.valid)
        {
            e_module = results.modulusFit.slope; // N/mm^2 (MPa) or psi
            if (LR10KAppGlobals::unitsConvertionIndex == 0)
                e_module /= 1000; // Shown as GPa with SI units
        }
        else
            DockingApps::console.AddLog("[warning] E-Modulus: only %d data point(s) between the limits; move the limits further apart.", results.modulusFit.points);

        tabData->calcYoungsModulus = (float)e_module;
        DockingApps::console.AddLog("Calculated the E-Modulus! Lower limit: %f %% and upper limit: %f %%.\nThis resulted in the E-Modulus to be: %f GPa", results.modulusLowerStrain * 100, results.modulusUpperStrain * 100, tabData->calcYoungsModulus);
    }

    if (playSound)       PlaySoundEffect("buttonClick1");
}

void AppCalculator::CalculateCompressionBendMomentAndUTS(TabControl::TabTestDataClass* tabData, bool playSound)
{
    // 3-point bending from this test's own dimensions (span = gauge length). This used to read the global
    // calculator inputs and overwrite the test's saved dimensions with them.
    const ImPlotPoint UTS = tabData->GetUTS();
    const double unitConv_dist = LR10KAppGlobals::GetUnitOption<double>(8); // Default fit window: 0.5 .. 2.0 mm of travel

    const TestCalc::BendingResults results = TestCalc::CalculateBending3Point(SpecimenOf(tabData), SamplesOf(tabData), MarkedPointsOf(tabData),
        tabData->LR10OffsetZeroPointExtensionAxis, { UTS.x, UTS.y }, 0.5 * unitConv_dist, 2.0 * unitConv_dist);

    tabData->speedAdvice = TestCalc::AdviseSpeed(SamplesOf(tabData), MarkedPointsOf(tabData), tabData->settings_speedAndPlot[0] /* mm/min */);

    tabData->calcData_Compression[0] = results.maxLoad;         // Load             (max y)
    tabData->calcData_Compression[1] = results.maxTravel;       // Travel distance  (max x)
    tabData->calcData_Compression[2] = results.bendingMoment;   // M = F L / 4
    tabData->calcData_Compression[3] = results.flexuralStress;  // sigma_f = 3 F L / (2 w t^2)

    if (results.modulusCalculated)
    {
        if (!results.loadPerTravel.valid)
            DockingApps::console.AddLog("[warning] Flexural modulus: only %d data point(s) between the limits; move the limits further apart.", results.loadPerTravel.points);

        // Shown as GPa with SI units (same as for tension), psi with imperial units
        double flexuralModulus = results.flexuralModulus;
        if (LR10KAppGlobals::unitsConvertionIndex == 0)
            flexuralModulus /= 1000.0;
        tabData->calcYoungsModulus = (float)flexuralModulus;
    }

    if (playSound)
        PlaySoundEffect("buttonClick1");
}

// Sets the different global material properties
void AppCalculator::SetLocalMaterialProperties(TabControl::TabTestDataClass* tabData, int areaOption, double thickness, double width, double length, double diameter)
{
    // Save values locally
    tabData->areaOptionPicked   = areaOption;
    tabData->thickness          = thickness;
    tabData->width              = width;
    tabData->length             = length;
    tabData->diameter           = diameter;

    // Calculate area (circular used to be pi * d / 4, missing the square: wrong stresses in Excel)
    tabData->area = MaterialCalc::CrossSectionArea(areaOption, thickness, width, diameter);
}

// Sets the different global material properties
void AppCalculator::SetGlobalMaterialProperties(TabControl::TabTestDataClass* /*tabData*/, int areaOption, double thickness, double width, double length, double diameter)
{
    // Save values globally
    LR10KAppGlobals::areaOptionPicked = areaOption;
    LR10KAppGlobals::calc_thickness = thickness;
    LR10KAppGlobals::calc_width = width;
    LR10KAppGlobals::calc_length = length;
    LR10KAppGlobals::calc_diameter = diameter;

    DockingApps::mainFileSystem.SaveApplicationSettings();
}

void AppCalculator::DrawSpeedAdvice(TabControl::TabTestDataClass* tabData, bool compact)
{
    if (tabData == nullptr || !tabData->test_finished || !tabData->speedAdvice.tooFast)
        return;
    const TestCalc::SpeedAdvice& advice = tabData->speedAdvice;
    // The test speed is stored in mm/min; shown (and the suggestion rounded) in the current unit
    const char* speedUnit = LR10KAppGlobals::GetUnitOption<const char*>(2);
    const double speed = (double)tabData->settings_speedAndPlot[0] * LR10KAppGlobals::GetUnitOption<double>(8);
    const double suggested = TestCalc::RoundSpeedDown(speed * (advice.samples > 1 ? advice.samples : 1) / 20.0);
    const bool bending = !tabData->tension && tabData->compressionOptionPicked == 1;
    const char* modulus = bending ? "flexural modulus" : "E-modulus";

    char text[512];
    if (compact)
        std::snprintf(text, sizeof(text), "Too fast for a trusted %s: only %d samples between the E-modulus limits. Next time, lower the test speed from %.1f to about %g %s.",
            modulus, advice.samples, speed, suggested, speedUnit);
    else
        std::snprintf(text, sizeof(text), "Test too fast for a trusted %s: only %d samples lie between the E-modulus limits (at least 10 are needed, "
            "about 20 is good). The machine sends about 10 samples per second, so a stiff material passes the straight part "
            "in a fraction of a second, and noise or a lag between the load and the extension decides the result%s. "
            "Next time, lower the test speed from %.1f to about %g %s (at least until past the yield point).",
            modulus, advice.samples, bending ? "" : ", also for the yield point (Rp0.2), which uses its line",
            speed, suggested, speedUnit);

    ImGui::PushStyleColor(ImGuiCol_Text, ThemeApply::Col(CurrentThemePalette().textWarning));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    if (compact)
        ImGui::SetItemTooltip("The E-modulus (and the yield point on its line) rests on too few samples. More in\nCalculator > Stress Calculation > E-Modulus. Moving the E-modulus limits further apart can help a little.");
}

void AppCalculator::DrawStartSpeedTip(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr || !tabData->showStartSpeedTip || !tabData->test_unfinished_test_started || LR10KAppGlobals::hideStartSpeedTip)
        return;

    // The speeds are stored in mm/min; shown in the current unit
    const double toUnit = LR10KAppGlobals::GetUnitOption<double>(8);
    const char* speedUnit = LR10KAppGlobals::GetUnitOption<const char*>(2);
    ImGui::PushID("StartSpeedTip");
    ImGui::PushStyleColor(ImGuiCol_Text, ThemeApply::Col(CurrentThemePalette().textWarning));
    ImGui::TextWrapped("Tip: %.1f %s is fine for the strength (UTS), but fast for a trusted E-modulus. The standards measure "
        "the E-modulus at about %.2g %s (ISO 527-1, ISO 6892-1), at least until past the yield point; stiff metals need it most.",
        (double)LR10KAppGlobals::testing_speedAndPlotActual[0] * toUnit, speedUnit, 1.0 * toUnit, speedUnit); // The speed sent at Start Test
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("The machine sends about 10 samples per second. A stiff material passes the straight (elastic) part\n"
                          "of the curve in a fraction of a second at higher speeds, so the E-modulus rests on a few samples.\n"
                          "When the test ends, a warning shows if it really had too few.");
    if (ImGui::SmallButton("Hide"))
        tabData->showStartSpeedTip = false;
    ImGui::SameLine();
    ImGui::Checkbox("Don't show again this session", &LR10KAppGlobals::hideStartSpeedTip);
    ImGui::PopID();
}

void AppCalculator::DrawNotchedResults(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr)
        return;
    const ImVec4 accent = ThemeApply::Col(CurrentThemePalette().accent);
    const ImColor box = IM_COL32(52, 52, 52, 250);
    const char* stressUnit = LR10KAppGlobals::GetUnitOption<const char*>(7);
    const TestCalc::NotchResults& notch = tabData->notchResults;

    ImGui::SeparatorText("Notched specimen");
    ImGui::PushFont(Extra::fonts.jetbrainsFont);
    ImGui::TextWrapped("The strain gathers in the notch, while the wider parts stretch little, so the E-modulus, "
                       "the yield point (Rp0.2) and the elongation are not material values and are not shown. "
                       "The result is the net-section strength: the maximum load over the area at the notch "
                       "(enter the dimensions at the notch).");
    ImGui::Spacing();

    if (!notch.ok)
    {
        ImGui::TextDisabled("Needs test data and the dimensions at the notch.");
    }
    else
    {
        std::string text = "Maximum load, Fm: %.1f ";
        text.append(LR10KAppGlobals::GetUnitOption<const char*>(1));
        Extra::tools.TextWithBackground(accent, box, text.c_str(), notch.maxLoad);
        text = "Net-section strength, Fm / A: %.2f ";
        text.append(stressUnit);
        Extra::tools.TextWithBackground(accent, box, text.c_str(), notch.netSectionStrength);
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Notch strength ratio (optional)");
    ImGui::TextWrapped("Enter the tensile strength of an un-notched specimen of the same material:");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    if (ImGui::InputDouble("##Un-notched strength", &tabData->smoothStrength, 1.0, 10.0, "%.1f", ImGuiInputTextFlags_CharsScientific))
    {
        if (tabData->smoothStrength < 0.0)
            tabData->smoothStrength = 0.0;
        tabData->NeedsRecalculation.markAsUnsaved = true;
        tabData->NeedsRecalculation.recalculate = true;
    }
    ImGui::SameLine();
    ImGui::Text("%s", stressUnit);
    ImGui::SetItemTooltip("Saved with this test. 0: no ratio.");

    if (notch.ok && notch.strengthRatio > 0.0)
    {
        Extra::tools.TextWithBackground(accent, box, "Notch strength ratio: %.3f", notch.strengthRatio);
        ImGui::TextWrapped(notch.strengthRatio >= 1.0
            ? "Above 1: the notch made it stronger (the material around the notch holds it back), as usual for ductile metals."
            : "Below 1: notch-sensitive; the notch weakens it more than its smaller area explains.");
    }
    ImGui::PopFont();
}

void AppCalculator::AddEmoduleBounds(TabControl::TabTestDataClass* tabData)
{
    // Only if they do not exist yet. Placed at the ends of the straight elastic part (AutoPoints.h); if it cannot
    // be found (very little data), at points 10 and 50 as before.
    if (TestData::HasId(tabData->plot_dataPoints, 5) || TestData::HasId(tabData->plot_dataPoints, 6))
        return;
    if (AutoPlacePoints(tabData, false, false))
        return;

    int lower = 0, upper = 0;
    if (!TestData::DefaultEModulusBounds(tabData->LR10KTensileData.Data.Size, lower, upper))
        return;
    const ImVec2 p1 = tabData->LR10KTensileData.Data[lower];
    const ImVec2 p2 = tabData->LR10KTensileData.Data[upper];
    tabData->plot_dataPoints.push_back({ ImPlotPoint(p1.x, p1.y), 5 }); // ID 5
    tabData->plot_dataPoints.push_back({ ImPlotPoint(p2.x, p2.y), 6 }); // ID 6

    tabData->NeedsRecalculation.markAsUnsaved = true;
    tabData->NeedsRecalculation.recalculate = true;
}

bool AppCalculator::AutoPlacePoints(TabControl::TabTestDataClass* tabData, bool replace, bool includeYield)
{
    if (tabData == nullptr)
        return false;

    // A notched specimen: the strain gathers in the notch, so the E-modulus and an offset yield are not material
    // values. Not placed when a test ends; the buttons still place them if asked for.
    if (tabData->IsNotched() && !replace)
    {
        DockingApps::console.AddLog("Notched specimen: the E-modulus limits and the yield point are not placed. See Calculator > Stress Calculation for the net-section strength.");
        return false;
    }

    // The drawn curve (the points sit on it): the smoothed data when it exists
    const bool useSmoothed = tabData->LR10KTensileData.SmoothedData.Size > 0 && tabData->LR10KTensileData.SmoothedData.Size == tabData->LR10KTensileData.Data.Size;
    const ImVector<ImVec2>& curve = useSmoothed ? tabData->LR10KTensileData.SmoothedData : tabData->LR10KTensileData.Data;

    // The 0.2 % offset needs the gauge length; it does not apply to 3-point bending
    const TestCalc::Specimen specimen = SpecimenOf(tabData);
    const bool knownLength = specimen.length > 0.0 && !TestCalc::IsPlaceholder(specimen);
    const bool bending = !tabData->tension && tabData->compressionOptionPicked == 1;
    const AutoPoints::Placement placement = AutoPoints::Place(curve, knownLength ? specimen.length : 0.0, includeYield && !bending);
    if (!placement.elastic.ok)
    {
        DockingApps::console.AddLog("[warning] Could not find the straight (elastic) part of the curve: too little data (or no rising load). Place the points by hand.");
        return false;
    }

    auto& points = tabData->plot_dataPoints;
    auto place = [&](int id, double x, double y) {
        if (replace)
            TestData::RemoveId(points, id);
        else if (TestData::HasId(points, id))
            return false; // Keep the user's point
        const int index = TestData::ClosestIndexByX(curve, x); // On the drawn curve, like a clicked point
        points.push_back({ index >= 0 ? ImPlotPoint(curve[index].x, curve[index].y) : ImPlotPoint(x, y), id });
        return true;
    };

    int placed = 0;
    placed += place(5, curve[placement.elastic.first].x, curve[placement.elastic.first].y);
    placed += place(6, curve[placement.elastic.last].x, curve[placement.elastic.last].y);
    if (placement.yield.found)
        placed += place(1, placement.yield.x, placement.yield.y);
    if (placement.proportionalLimit.found)
        placed += place(0, placement.proportionalLimit.x, placement.proportionalLimit.y);

    if (placed > 0)
    {
        DockingApps::console.AddLog("Placed %d point(s) automatically: the E-modulus limits on the straight part of the curve (R^2 = %.4f)%s. Check them: Ctrl+click moves a point.",
            placed, placement.elastic.r2,
            placement.yield.found ? ", the yield strength at 0.2 % offset (Rp0.2) and the proportional limit at 0.01 % (Rp0.01)" // (an argument, not part of the format: one % sign)
            : (includeYield && !bending && !knownLength ? "; no yield point: enter the gauge length first" : ""));
        if (placement.elastic.Samples() < AutoPoints::Options{}.minPoints)
            DockingApps::console.AddLog("[warning] Only %d samples on the straight part of the curve (a fast test): the E-modulus and the yield point are rough. A slower test speed gives more.",
                placement.elastic.Samples());
        tabData->NeedsRecalculation.markAsUnsaved = true;
        tabData->NeedsRecalculation.recalculate = true;
    }
    return placed > 0;
}

void CreateInputDoubleElement(TabControl::TabTestDataClass* tabData, const char *label, double *v, double min_val, double max_val)
{
    if (ImGui::InputDouble(label, v, (double)LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_float(*v), (double)(0.1f), LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_char(*v), ImGuiInputTextFlags_CharsScientific))
    {
        // Clamp the value instantly if the user types something out of bounds
        if (*v < min_val) *v = min_val;
        if (*v > max_val) *v = max_val;

        tabData->NeedsRecalculation.markAsUnsaved = true;
        tabData->NeedsRecalculation.recalculate = true;
    }
    ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
}

// For the global values: the calculations only use the test's own values, so with "Always load from global
// values" on (local inputs disabled) an edited global value is copied into the current test.
void CreateInputFloatElement(TabControl::TabTestDataClass* tabData, const char* label, float* v, float min_val, float max_val)
{
    if (ImGui::InputFloat(label, v, LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_float(*v), (0.1f), LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_char(*v), ImGuiInputTextFlags_CharsScientific))
    {
        // Clamp the value instantly if the user types something out of bounds
        if (*v < min_val) *v = min_val;
        if (*v > max_val) *v = max_val;

        if (LR10KAppGlobals::useGlobalValuesOnNewTests && !tabData->test_unfinished_test_started)
        {
            DockingApps::calculator.SetLocalMaterialProperties(tabData, LR10KAppGlobals::areaOptionPicked, LR10KAppGlobals::calc_thickness, LR10KAppGlobals::calc_width, LR10KAppGlobals::calc_length, LR10KAppGlobals::calc_diameter);
            tabData->NeedsRecalculation.markAsUnsaved = true;
            tabData->NeedsRecalculation.recalculate = true;
        }
    }
    ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
}

// -----------------------------------------------
// Drawing of a tensile specimen (ISO 6892-1) with the dimensions the calculator asks for
// -----------------------------------------------
namespace
{
    //! A dimension line from a to b with an arrow head at both ends.
    void DimensionArrow(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col)
    {
        dl->AddLine(a, b, col, 1.5f);
        const float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        if (len < 1.0f)
            return;
        const ImVec2 d((b.x - a.x) / len, (b.y - a.y) / len); // Along the line
        const ImVec2 n(-d.y, d.x);                            // Across it
        const float head = 7.0f, half = 3.5f;
        dl->AddTriangleFilled(a, ImVec2(a.x + d.x * head + n.x * half, a.y + d.y * head + n.y * half), ImVec2(a.x + d.x * head - n.x * half, a.y + d.y * head - n.y * half), col);
        dl->AddTriangleFilled(b, ImVec2(b.x - d.x * head + n.x * half, b.y - d.y * head + n.y * half), ImVec2(b.x - d.x * head - n.x * half, b.y - d.y * head - n.y * half), col);
    }

    /**
        @brief  Draws a flat (areaOption 0) or round (1) tensile specimen as in ISO 6892-1, with the symbols used in
                the calculator: a0 thickness, b0 width, d0 diameter, L0 gauge length, Lc parallel length, S0 area.
    **/
    void DrawSpecimenDiagram(int areaOption)
    {
        const bool round = areaOption == 1;
        const float width = std::fmin(std::fmax(ImGui::GetContentRegionAvail().x, 320.0f), 520.0f);
        const float s = width * 0.74f / 100.0f;           // Pixels per drawing unit (the specimen is 100 units long)
        const float height = 40.0f * s + ImGui::GetTextLineHeight();
        const ImVec2 o = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const ImU32 colLine = ImGui::GetColorU32(ImGuiCol_Text);
        const ImU32 colFill = ImGui::GetColorU32(ImGuiCol_Text, 0.12f);
        const ImU32 colDim = IM_COL32(240, 140, 30, 255);  // Orange: the dimensions entered below
        const ImU32 colLc = ImGui::GetColorU32(ImGuiCol_TextDisabled);

        // Drawing units -> screen. The specimen's centre line is at y = 0, x from 0 to 100.
        const float cy = o.y + 22.0f * s;
        auto P = [&](float x, float y) { return ImVec2(o.x + x * s, cy + y * s); };

        // Half the width along the specimen: grips 12, parallel length 7, rounded shoulders in between
        const float grip = 12.0f, par = 7.0f;
        auto halfWidth = [&](float x) {
            const float t = x < 50.0f ? (x - 20.0f) / 10.0f : (80.0f - x) / 10.0f; // 0 at the grip, 1 at the parallel length
            if (t <= 0.0f) return grip;
            if (t >= 1.0f) return par;
            return par + (grip - par) * (0.5f + 0.5f * std::cos(3.14159265f * t));
        };

        // The outline (top view)
        const int n = 100;
        ImVector<ImVec2> outline;
        for (int i = 0; i <= n; ++i) { const float x = 100.0f * i / n; outline.push_back(P(x, -halfWidth(x))); }
        for (int i = n; i >= 0; --i) { const float x = 100.0f * i / n; outline.push_back(P(x, halfWidth(x))); }
        dl->AddConcavePolyFilled(outline.Data, outline.Size, colFill);
        dl->AddPolyline(outline.Data, outline.Size, colLine, ImDrawFlags_Closed, 1.5f);
        if (round)
            dl->AddLine(P(0, 0), P(100, 0), colLc, 1.0f); // Centre line of the round bar

        // Gauge marks and L0 (below)
        const float g1 = 35.0f, g2 = 65.0f;
        dl->AddLine(P(g1, -par - 1.5f), P(g1, par + 9.0f), colDim, 1.5f);
        dl->AddLine(P(g2, -par - 1.5f), P(g2, par + 9.0f), colDim, 1.5f);
        DimensionArrow(dl, P(g1, par + 7.0f), P(g2, par + 7.0f), colDim);
        dl->AddText(ImVec2(P(50, 0).x - ImGui::CalcTextSize("L0").x * 0.5f, P(0, par + 8.0f).y), colDim, "L0");

        // Lc, the parallel length (above, grey: for information)
        dl->AddLine(P(30, -par), P(30, -grip - 6.0f), colLc, 1.0f);
        dl->AddLine(P(70, -par), P(70, -grip - 6.0f), colLc, 1.0f);
        DimensionArrow(dl, P(30, -grip - 4.0f), P(70, -grip - 4.0f), colLc);
        dl->AddText(ImVec2(P(50, 0).x - ImGui::CalcTextSize("Lc").x * 0.5f, P(0, -grip - 4.0f).y - ImGui::GetTextLineHeight()), colLc, "Lc");

        // b0 / d0 across the parallel length
        const char* across = round ? "d0" : "b0";
        DimensionArrow(dl, P(50, -par), P(50, par), colDim);
        dl->AddText(ImVec2(P(51.5f, 0).x, P(0, 0).y - ImGui::GetTextLineHeight() * 0.5f), colDim, across);

        // The cross-section (S0) to the right, at the same scale
        const float sx = 116.0f;
        if (round)
        {
            dl->AddCircleFilled(P(sx, 0), par * s, colFill);
            dl->AddCircle(P(sx, 0), par * s, colLine, 0, 1.5f);
            DimensionArrow(dl, P(sx - par, 0), P(sx + par, 0), colDim);
            dl->AddText(ImVec2(P(sx, 0).x - ImGui::CalcTextSize("d0").x * 0.5f, P(0, -1.0f).y - ImGui::GetTextLineHeight()), colDim, "d0");
        }
        else
        {
            const float a = 2.0f; // Half the thickness
            dl->AddRectFilled(P(sx - a, -par), P(sx + a, par), colFill);
            dl->AddRect(P(sx - a, -par), P(sx + a, par), colLine, 0.0f, 0, 1.5f);
            DimensionArrow(dl, P(sx + a + 3.0f, -par), P(sx + a + 3.0f, par), colDim);
            dl->AddText(ImVec2(P(sx + a + 4.5f, 0).x, P(0, 0).y - ImGui::GetTextLineHeight() * 0.5f), colDim, "b0");
            dl->AddLine(P(sx - a, par), P(sx - a, par + 6.0f), colDim, 1.0f);
            dl->AddLine(P(sx + a, par), P(sx + a, par + 6.0f), colDim, 1.0f);
            DimensionArrow(dl, P(sx - a - 6.0f, par + 5.0f), P(sx - a, par + 5.0f), colDim); // Arrows from outside: the thickness is small
            DimensionArrow(dl, P(sx + a, par + 5.0f), P(sx + a + 6.0f, par + 5.0f), colDim);
            dl->AddText(ImVec2(P(sx, 0).x - ImGui::CalcTextSize("a0").x * 0.5f, P(0, par + 7.5f).y), colDim, "a0");
        }
        dl->AddText(ImVec2(P(sx, 0).x - ImGui::CalcTextSize("S0").x * 0.5f, P(0, -grip - 4.0f).y - ImGui::GetTextLineHeight()), colLine, "S0");

        ImGui::Dummy(ImVec2(width, height));
        if (round)
            ImGui::TextWrapped("d0: diameter of the parallel length. L0: gauge length, between the gauge marks "
                               "(where the extension is measured). Lc: parallel length. Area S0 = pi * d0^2 / 4.");
        else
            ImGui::TextWrapped("a0: thickness and b0: width of the parallel length. L0: gauge length, between the gauge "
                               "marks (where the extension is measured). Lc: parallel length. Area S0 = a0 * b0.");
    }

    //! The (?) after the gauge length: what L0 does with and without the optical extensometer.
    void GaugeLengthHelp()
    {
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        // Also when the inputs are disabled (global values in use, or a test started)
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled) && ImGui::BeginTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32.0f);
            ImGui::TextUnformatted(
                "L0 is used for the strain in every test: strain = extension / L0 (and so for the E-modulus and the "
                "true stress). The stress and the maximum force do not depend on L0.\n\n"
                "With the optical extensometer: L0 is the distance between the two markers. The camera measures the "
                "strain itself, so a wrong L0 does not change the strain or the E-modulus, only the extension shown in mm. "
                "Place both markers inside the parallel length Lc, a little away from the shoulders (ISO 6892-1: "
                "Lc at least L0 + b0/2 for flat specimens).\n\n"
                "Without the extensometer (crosshead travel): L0 matters most, because the strain is the crosshead "
                "travel / L0. Enter the parallel length Lc (the part with the same cross-section): almost all the "
                "stretching happens there. The strain and E-modulus are still approximate: the shoulders, grip slip "
                "and the machine's own stretch are counted as well.");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }

    //! The width of the input fields in the calculator (the default was the whole window width).
    float CalculatorInputWidth() { return ImGui::GetFontSize() * 8.0f; }

    /**
        @brief  Starts a column of at most maxWidth, centred in the tab. Always call EndCentredColumn() after it.
                A child that grows with its contents, so the window still scrolls as before.
    **/
    void BeginCentredColumn(const char* id, float maxWidth)
    {
        const float avail = ImGui::GetContentRegionAvail().x;
        const float width = std::fmin(maxWidth, avail);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::fmax(0.0f, (avail - width) * 0.5f));
        ImGui::BeginChild(id, ImVec2(width, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_NavFlattened);
        ImGui::PushItemWidth(CalculatorInputWidth());
    }

    void EndCentredColumn()
    {
        ImGui::PopItemWidth();
        ImGui::EndChild();
    }
}

void AppCalculator::Draw(TabControl::TabTestDataClass* tabData, bool* showCalculator, ImGuiWindowFlags extern_windowFlags)
{
    if (tabData == nullptr) return;

    ImGuiWindowFlags window_flags = 0;
    window_flags |= extern_windowFlags;

    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    // Wide enough for the global and local values side by side (scales with the text size)
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 41.0f, 900.0f), ImGuiCond_Once);

    ImGui::Begin("Calculator", showCalculator, window_flags);

    ImGui::Spacing();

    // ------------------------------------------------------------------
    // TABS
    // ------------------------------------------------------------------
    ImGuiTabBarFlags tab_bar_flags = ImGuiTabBarFlags_Reorderable;
    tab_bar_flags |= ImGuiTabBarFlags_TabListPopupButton;
    
    if (ImGui::BeginTabBar("CalculatorTabs", tab_bar_flags))
    {
        double fracturePointExtension = tabData->GetFracturePoint(tabData).x;

        // --------------------
        // MATERIAL PROP.
        // --------------------
        /*float static check_Thickness = -1.0f;
        float static check_Width = -1.0f;
        float static check_Length = -1.0f;
        float static check_Diameter = -1.0f;
        int static   check_areaOption = LR10KAppGlobals::areaOptionPicked;
        float static check_offsetZeroPoint = defaultValuesGUI::offsetZeroPointExtensionAxis;*/

        // Warning if any values have changed but no calculated again
        // The theme's colours (they were fixed colours for dark themes: white or yellow text was unreadable on light ones)
        const ThemePalette::Palette& themePalette = CurrentThemePalette();
        const ImVec4 colorNormal = ImGui::GetStyle().Colors[ImGuiCol_Text];
        const ImVec4 colorNormal2 = ThemeApply::Col(themePalette.accent); // The bar beside the E-modulus (TextWithBackground)
        const ImVec4 colorWarning = ThemeApply::Col(themePalette.textWarning);

        // Used for local (green) or global colors (orange): separators, and a tint behind the button text
        const ImVec4 greenColor = ThemeApply::Col(themePalette.textSuccess);
        const ImVec4 orangeColor = ThemeApply::Col(themePalette.textWarning);

        // The colours of the engineering and true stress lines in the graph
        const ImVec4 IMPLOT_RED = ThemeApply::Col(themePalette.series[0]);
        const ImVec4 IMPLOT_BLUE = ThemeApply::Col(themePalette.series[1]);

        ImVec4 colorText = colorNormal;
        ImVec4 colorText_nom = IMPLOT_RED;//ImPlot::GetColormapColor(1);//orangeColor;//colorNormal3;
        ImVec4 colorText_true = IMPLOT_BLUE;//ImPlot::GetColormapColor(0);
        ImVec4 colorText2 = colorNormal2;

        // -------------------------------------------------------------------------
        // -------------------------- Material properties --------------------------
        // -------------------------------------------------------------------------
        if (ImGui::BeginTabItem("Material Properties"))
        {
            BeginCentredColumn("##Centred Material Properties", ImGui::GetFontSize() * 38.0f);

            // --------------------------------
            // --- Buttons
            // --------------------------------
            ImGui::SeparatorText("Configuration");

            // If the user wants to insert parameters from loaded file
            // Load materials
            if (ImGui::BeginChild("##Load material properties Button", ImVec2(ImGui::GetFontSize() * 13.0f, 0.0f), ImGuiChildFlags_AutoResizeY))
            {
                ImGui::Text("Load global material\nproperties into local\nvalues.");

                if (ImGui::Button("Set local values"))
                {
                    // Update the local material properties from the global values
                    DockingApps::calculator.SetLocalMaterialProperties(tabData, LR10KAppGlobals::areaOptionPicked, LR10KAppGlobals::calc_thickness, LR10KAppGlobals::calc_width, LR10KAppGlobals::calc_length, LR10KAppGlobals::calc_diameter);
                    tabData->NeedsRecalculation.markAsUnsaved = true;
                    tabData->NeedsRecalculation.recalculate = true;
                }
                ImGui::SetItemTooltip("Load global material properties into\nthe local values (this test).");
            }
            ImGui::EndChild();

            // Set material properties
            ImGui::SameLine();
            if (ImGui::BeginChild("##Set material properties Button", ImVec2(ImGui::GetFontSize() * 12.0f, 0.0f), ImGuiChildFlags_AutoResizeY))
            {
                ImGui::Text("Set global material\nproperties from local\nvalues.");

                if (ImGui::Button("Set global values"))
                {
                    // Update the global material properties from the local values
                    DockingApps::calculator.SetGlobalMaterialProperties(tabData, LR10KAppGlobals::areaOptionPicked, tabData->thickness, tabData->width, tabData->length, tabData->diameter);
                }
                ImGui::SetItemTooltip("Insert and save global material\nproperties from the local values (this test).");
            }
            ImGui::EndChild();

            // Checkbox
            ImGui::SameLine();
            if (ImGui::BeginChild("##Load from global values Checkbox", ImVec2(ImGui::GetFontSize() * 9.5f, 0.0f), ImGuiChildFlags_AutoResizeY))
            {
                ImGui::Text("Always load from\nglobal values");

                if (ImGui::Checkbox("##Load from global values", &LR10KAppGlobals::useGlobalValuesOnNewTests))
                {
                    DockingApps::mainFileSystem.SaveApplicationSettings();
                }
                ImGui::SetItemTooltip("If you want new tests to automatically\nload from global values.");
            }
            ImGui::EndChild();

            // --------------------------------
            // --- Input
            // --------------------------------

            // Cross sectional area
            ImGui::SeparatorText("Cross-sectional area selection");
            ImGui::PushFont(Extra::fonts.jetbrainsFont);
            if (ImGui::RadioButton("Rectangular", &LR10KAppGlobals::areaOptionPicked, 0))
            {
                // Must be the same for local and global...
                if (tabData->areaOptionPicked != LR10KAppGlobals::areaOptionPicked)
                {
                    tabData->areaOptionPicked = LR10KAppGlobals::areaOptionPicked;
                    tabData->area = MaterialCalc::CrossSectionArea(tabData->areaOptionPicked, tabData->thickness, tabData->width, tabData->diameter);
                    tabData->MarkTabAsUnsaved();
                    tabData->NeedsRecalculation.recalculate = true;
                }
                DockingApps::mainFileSystem.SaveApplicationSettings();
            }
            ImGui::SameLine();
            if (ImGui::RadioButton("Circular", &LR10KAppGlobals::areaOptionPicked, 1))
            {
                // Must be the same for local and global...
                if (tabData->areaOptionPicked != LR10KAppGlobals::areaOptionPicked)
                {
                    tabData->areaOptionPicked = LR10KAppGlobals::areaOptionPicked;
                    tabData->area = MaterialCalc::CrossSectionArea(tabData->areaOptionPicked, tabData->thickness, tabData->width, tabData->diameter);
                    tabData->MarkTabAsUnsaved();
                    tabData->NeedsRecalculation.recalculate = true;
                }
                DockingApps::mainFileSystem.SaveApplicationSettings();
            }

            // Notched specimen (tension only): the dimensions are then the ones at the notch
            ImGui::BeginDisabled(!tabData->tension);
            if (ImGui::Checkbox("Notched specimen", &tabData->notched))
            {
                LR10KAppGlobals::notchedSpecimen = tabData->notched; // New tests follow
                DockingApps::mainFileSystem.SaveApplicationSettings();
                tabData->NeedsRecalculation.markAsUnsaved = true;
                tabData->NeedsRecalculation.recalculate = true;
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("For a specimen with a notch: enter the thickness and width (or diameter) at the notch.\n"
                                  "The result is the net-section strength (maximum load / area at the notch). The E-modulus,\n"
                                  "the yield point and the elongation are not shown: the strain gathers in the notch, so they\n"
                                  "are not material values. Tension tests only. New tests follow the last choice.");

            if (!std::isnan(tabData->area) && tabData->area > -1)
            {
                std::string str = "(local area calculated: %.2f ";
                str.append(LR10KAppGlobals::GetUnitOption<const char*>(0));
                str.append("^2)");
                ImGui::Text(str.c_str(), tabData->area);
            }

            // What the dimensions are on the specimen (ISO 6892-1)
            if (ImGui::CollapsingHeader("Specimen dimensions (ISO 6892-1)", ImGuiTreeNodeFlags_DefaultOpen))
                DrawSpecimenDiagram(LR10KAppGlobals::areaOptionPicked);

            // Global values (left) and local values, for this test (right), side by side
            ImGui::Spacing();

            ImGui::BeginDisabled(tabData->test_unfinished_test_started);

            if (ImGui::BeginTable("##Material values", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV))
            {
                // Global values
                ImGui::TableNextColumn();
                ImGui::PushStyleColor(ImGuiCol_Separator, orangeColor);
                ImGui::SeparatorText("Global Values");
                ImGui::PopStyleColor();

                if (LR10KAppGlobals::areaOptionPicked == 0)
                {
                    ImGui::Text("Gauge Thickness a0 (σ_n, σ_t):");
                    CreateInputFloatElement(tabData, "##Global thickness", &LR10KAppGlobals::calc_thickness, 0.01f, 300.0f);

                    ImGui::Text("Gauge Width b0 (σ_n, σ_t):");
                    CreateInputFloatElement(tabData, "##Global width", &LR10KAppGlobals::calc_width, 0.01f, 800.0f);
                }
                else if (LR10KAppGlobals::areaOptionPicked == 1)
                {
                    ImGui::Text("Gauge Diameter d0 (σ_n, σ_t):");
                    CreateInputFloatElement(tabData, "##Global Diameter", &LR10KAppGlobals::calc_diameter, 0.01f, 500.0f);
                }

                ImGui::Text("Gauge Length L0 (ε_n, σ_t, ε_t):");
                CreateInputFloatElement(tabData, "##Global Gauge length", &LR10KAppGlobals::calc_length, 0.01f, 1000.0f);
                GaugeLengthHelp(); // After the unit, so the label stays short and the columns narrow

                // Local values (this test's start values)
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(LR10KAppGlobals::useGlobalValuesOnNewTests);
                ImGui::PushStyleColor(ImGuiCol_Separator, greenColor);
                ImGui::SeparatorText("Local Values (this test)");
                ImGui::PopStyleColor();

                if (tabData->areaOptionPicked == 0)
                {
                    ImGui::Text("Gauge Thickness a0 (σ_n, σ_t):");
                    CreateInputDoubleElement(tabData, "##Gauge thickness", &tabData->thickness, 0.01, 300);

                    ImGui::Text("Gauge Width b0 (σ_n, σ_t):");
                    CreateInputDoubleElement(tabData, "##Gauge width", &tabData->width, 0.01, 500);
                }
                else if (tabData->areaOptionPicked == 1)
                {
                    ImGui::Text("Gauge Diameter d0 (σ_n, σ_t):");
                    CreateInputDoubleElement(tabData, "##Diameter", &tabData->diameter, 0.01, 800);
                }

                ImGui::Text("Gauge Length L0 (ε_n, σ_t, ε_t):");
                CreateInputDoubleElement(tabData, "##Gauge length", &tabData->length, 0.01, 1000);
                GaugeLengthHelp();
                ImGui::EndDisabled();

                ImGui::EndTable();
            }
            ImGui::PopFont();

            ImGui::EndDisabled();

            EndCentredColumn();
            ImGui::EndTabItem();
        }
        // --------------------
        // Stress (N/MM^2 | MPa | Sigma)
        // --------------------
        if (ImGui::BeginTabItem("Stress Calculation"))
        {
            BeginCentredColumn("##Centred Stress Calculation", ImGui::GetFontSize() * 38.0f);

            ImGuiStyle& style = ImGui::GetStyle();
            static float scaling_header = 1.5f;
            static float scaling = 1.3f;

            // Output the calculations
            std::string str = "Stress (";
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(3));
            str.append(" | ");
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(7));
            str.append(" | σ)");
            ImGui::SeparatorText(str.c_str());

            ImGui::Spacing();
            ImGui::PushFont(NULL, style.FontSizeBase* scaling_header);
            ImGui::Text("Different calculated stress underneath");
            ImGui::PopFont();

            Extra::tools.DrawLegendChip(IMPLOT_RED);
            ImGui::Text("Engineering Stress");
            Extra::tools.DrawLegendChip(IMPLOT_BLUE);
            ImGui::Text("True Stress");

            ImGui::Spacing();

            ImGui::BulletText("Calculations will be saved in the Excel Books,\nalongside with the graph.");

            ImGui::Spacing();

            // If it is tensile or compression
            bool condition1 = tabData->tension || (!tabData->tension && 0 == tabData->compressionOptionPicked); // Normal tension or compression
            bool condition2 = !tabData->tension && 1 == tabData->compressionOptionPicked; // 3-point compression

            static std::string str1 = "";
            static std::string str2 = "";
            static std::string str3 = "";

            if (tabData->IsNotched())
                DockingApps::calculator.DrawNotchedResults(tabData);
            else if (ImGui::BeginTabBar("StressCalulationTabs", tab_bar_flags))
            {
                // ---------------------------- Tension
                if (condition1 && ImGui::BeginTabItem("Proportional Limit"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase* scaling);
                    ImGui::Text("Proportional Limit");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Engineering stress (nominal stress)");
                    str1 = "Stress, σ_nom/σ_e: %0.3f ";
                    str1.append(LR10KAppGlobals::GetUnitOption<const char*>(7));
                    Extra::tools.TextWithWhiteBackground(colorText_nom, str1.c_str(), tabData->calcPoint_NominalStressStrain_PropLimit[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_nom, "Strain, ε_nom/ε_e %%: %0.2f %%", tabData->calcPoint_NominalStressStrain_PropLimit[0] * 100);
                    ImGui::SeparatorText("True stress");
                    str3 = "Stress, σ_t: %0.3f ";
                    str3.append(LR10KAppGlobals::GetUnitOption<const char*>(7));
                    Extra::tools.TextWithWhiteBackground(colorText_true, str3.c_str(), tabData->calcPoint_TrueStressStrain_PropLimit[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_true, "Strain, ε_t %%: %0.2f %%", tabData->calcPoint_TrueStressStrain_PropLimit[0] * 100);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }
                if (condition1 && ImGui::BeginTabItem("Yielding"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Yielding Strength (lower)");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Engineering stress (nominal stress)");
                    Extra::tools.TextWithWhiteBackground(colorText_nom, str1.c_str(), tabData->calcPoint_NominalStressStrain_yield[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_nom, "Strain, ε_nom/ε_e %%: %0.2f %%", tabData->calcPoint_NominalStressStrain_yield[0] * 100);
                    ImGui::SeparatorText("True stress");
                    Extra::tools.TextWithWhiteBackground(colorText_true, str3.c_str(), tabData->calcPoint_TrueStressStrain_yield[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_true, "Strain, ε_t %%: %0.2f %%", tabData->calcPoint_TrueStressStrain_yield[0] * 100);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }
                if (condition1 && ImGui::BeginTabItem("UTS"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Ultimate Tensile Strength (UTS)");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Engineering stress (nominal stress)");
                    Extra::tools.TextWithWhiteBackground(colorText_nom, str1.c_str(), tabData->calcPoint_NominalStressStrainUTS[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_nom, "Strain, ε_nom/ε_e %%: %0.2f %%", tabData->calcPoint_NominalStressStrainUTS[0] * 100);
                    ImGui::SeparatorText("True stress");
                    Extra::tools.TextWithWhiteBackground(colorText_true, str3.c_str(), tabData->calcPoint_TrueStressStrainUTS[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_true, "Strain, ε_t %%: %0.2f %%", tabData->calcPoint_TrueStressStrainUTS[0] * 100);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }
                if (condition1 && ImGui::BeginTabItem("Fracture"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Fracture");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Engineering stress (nominal stress)");
                    Extra::tools.TextWithWhiteBackground(colorText_nom, str1.c_str(), tabData->calcPoint_NominalStressStrain_fracture[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_nom, "Strain, ε_nom/ε_e %%: %0.2f %%", tabData->calcPoint_NominalStressStrain_fracture[0] * 100);
                    ImGui::SeparatorText("True stress");
                    Extra::tools.TextWithWhiteBackground(colorText_true, str3.c_str(), tabData->calcPoint_TrueStressStrain_fracture[1]);
                    Extra::tools.TextWithWhiteBackground(colorText_true, "Strain, ε_t %%: %0.2f %%", tabData->calcPoint_TrueStressStrain_fracture[0] * 100);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }

                // ------------------------------ Compression

                if (condition2 && ImGui::BeginTabItem("Flexural Strength"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase* scaling);
                    ImGui::Text("Flexural Strength (3-point bending)");
                    ImGui::Separator();
                    ImGui::PopFont();

                    // σ_f = 3 F L / (2 w t²) at the maximum load (was labelled "Ultimate Tensile Strength")
                    ImGui::SeparatorText("Maximum stress at the outer fibre");
                    str = "Flexural strength: %0.2f ";
                    str.append(LR10KAppGlobals::GetUnitOption<const char*>(7));
                    Extra::tools.TextWithWhiteBackground(colorText_nom, str.c_str(), tabData->calcData_Compression[3]);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }
                if (condition2 && ImGui::BeginTabItem("Max. Bending Moment"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Maximum Bending Moment");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Bending Moment");
                    str = "Max. Moment (Force*Arm): %0.2f ";
                    str.append(LR10KAppGlobals::GetUnitOption<const char*>(1)).append("*").append(LR10KAppGlobals::GetUnitOption<const char*>(0)); // N*mm or lbf*in (was "Nmm"/"lbfin")
                    ImGui::TextColored(colorText, str.c_str(), tabData->calcData_Compression[2]);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }
                if (condition2 && ImGui::BeginTabItem("Max. Load & Travel"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Maximum Load & Travel");
                    ImGui::Separator();
                    ImGui::PopFont();

                    ImGui::SeparatorText("Bending Load");
                    std::string str = "Max. Load: %0.2f ";
                    str.append(LR10KAppGlobals::GetUnitOption<const char*>(1));
                    ImGui::TextColored(colorText, str.c_str(), tabData->calcData_Compression[0]);

                    ImGui::SeparatorText("Bending Travel");
                    str = "Max. Travel: %0.2f ";
                    str.append(LR10KAppGlobals::GetUnitOption<const char*>(0));
                    ImGui::TextColored(colorText, str.c_str(), tabData->calcData_Compression[1]);

                    ImGui::PopFont();
                    ImGui::EndTabItem();
                }

                // ----------------- Tension or Compression

                if (ImGui::BeginTabItem("E-Modulus"))
                {
                    ImGui::PushFont(Extra::fonts.jetbrainsFont);
                    ImGui::PushFont(NULL, style.FontSizeBase * scaling);
                    ImGui::Text("Young's Modulus (E-Modulus)");
                    ImGui::PopFont();

                    if (ImGui::Button("Add custom E-Modulus Bounds"))
                        DockingApps::calculator.AddEmoduleBounds(tabData);
                    ImGui::Separator();

                    ImGui::SeparatorText("Based on engineering stress (nominal stress)");

                    // 1. Default percentages (already represented as % for the UI)
                    double lowerEPerc = 0.05;
                    double upperEPerc = 0.25;
                    bool foundLowerE = false;
                    bool foundUpperE = false;

                    // 1. Set the limits so the user can't accidentally cross the values
                    double min_strain = 0.0;
                    double max_strain = 100.0; // Or whatever your max reasonable strain is
                    float drag_speed = 0.005f; // Makes it adjust slowly for fine-tuning

                    // ---------

                    // 2. Use a const reference to avoid copying the entire vector!
                    const auto& pointData = tabData->plot_dataPoints;

                    // Safely get L_0 for calculating actual strain from the raw extension
                    double L_0 = tabData->length > 0 ? tabData->length : 1.0;

                    for (size_t i = 0; i < pointData.size(); i++)
                    {
                        // Use std::get<0> and <1> for safe tuple extraction
                        ImPlotPoint point = std::get<0>(pointData[i]);
                        int id = std::get<1>(pointData[i]);

                        // Lower E
                        if (id == 5)
                        {
                            foundLowerE = true;
                            // Strain Percentage = (Extension / Original Length) * 100
                            lowerEPerc = (point.x / L_0) * 100.0;
                        }
                        // Upper E
                        else if (id == 6)
                        {
                            foundUpperE = true;
                            upperEPerc = (point.x / L_0) * 100.0;
                        }
                    }

                    static size_t firstTabIDCheck = tabData->tabId;
                    size_t secondTabIDCheck = tabData->tabId;
                    static double dragSliderLowerEPerc = foundLowerE ? lowerEPerc : 0.05; // In %
                    static double dragSliderUpperEPerc = foundUpperE ? upperEPerc : 0.25; // In %

                    // If user switches tab, adjust the slider
                    if (firstTabIDCheck != secondTabIDCheck)
                    {
                        dragSliderLowerEPerc = foundLowerE ? lowerEPerc : 0.05;
                        dragSliderUpperEPerc = foundUpperE ? upperEPerc : 0.25;

                        firstTabIDCheck = tabData->tabId;
                    }
                    // If no custom point is set, reset the slider to default
                    if (!foundLowerE)
                    {
                        dragSliderLowerEPerc = 0.05;

                        // Make sure upper E must be a higher value than lower E
                        if (dragSliderUpperEPerc < dragSliderLowerEPerc) dragSliderUpperEPerc = dragSliderLowerEPerc;
                    }
                    if (!foundUpperE)
                    {
                        dragSliderUpperEPerc = 0.25;

                        // Make sure lower E must be a lower value than lower E
                        if (dragSliderLowerEPerc > dragSliderUpperEPerc) dragSliderLowerEPerc = dragSliderUpperEPerc;
                    }

                    // ---------------------------------------------------------------

                    ImGui::SeparatorText("E-Modulus Calculation Range");

                    // Give the user a nice visual hint if they are using custom bounds vs standard
                    if (!foundLowerE || !foundUpperE)
                    {
                        ImGui::TextDisabled("according to ASTM D638 / ISO 527 defaults.");
                    }
                    else
                    {
                        ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textSuccess), "using your custom dragged boundaries.");

                        // Add the reset button exactly here!
                        ImGui::SameLine();
                        if (ImGui::Button("Reset to Default boundaries"))
                        {
                            // 1. Calculate the exact physical extension for 0.05% and 0.25% strain
                            double target_lower_ext = 0.0005 * L_0;
                            double target_upper_ext = 0.0025 * L_0;

                            // 2. Loop through the points and modify them directly (notice the '&' so we change the real data)
                            for (auto& pt_tuple : tabData->plot_dataPoints)
                            {
                                ImPlotPoint& pt = std::get<0>(pt_tuple);
                                int id = std::get<1>(pt_tuple);

                                if (id == 5 || id == 6)
                                {
                                    // Pick the target extension based on which point this is
                                    double target_x = (id == 5) ? target_lower_ext : target_upper_ext;

                                    // Snap it perfectly to the closest real data point on the graph line!
                                    int snap_idx = FindClosestRawDataIndex(tabData->LR10KTensileData.Data, target_x);
                                    if (snap_idx != -1)
                                    {
                                        pt.x = tabData->LR10KTensileData.Data[snap_idx].x;
                                        pt.y = tabData->LR10KTensileData.Data[snap_idx].y;

                                        // Reset slider
                                        if (id == 5) dragSliderLowerEPerc = (pt.x / L_0) * 100.0;
                                        if (id == 6) dragSliderUpperEPerc = (pt.x / L_0) * 100.0;
                                    }
                                }
                            }

                            // 3. Trigger the app to recalculate the Young's Modulus instantly
                            tabData->NeedsRecalculation.markAsUnsaved = true;
                            tabData->NeedsRecalculation.recalculate = true;

                            // (Optional) Play your standard UI click sound!
                            PlaySoundEffect("buttonClick0");
                        }
                        if (std::round(lowerEPerc * 100.0) / 100 == 0.05 && std::round(upperEPerc * 100.0) / 100 == 0.25)
                        {
                            ImGui::TextDisabled("According to ASTM D638 / ISO 527 defaults.");
                        }
                    }

                    // ---------------------------------------------------------------

                    // 2. Interactive Drag inputs
                    // Notice how the 'max' for the Lower input is the Upper input, 
                    // and the 'min' for the Upper input is the Lower input. This prevents them from crossing!
                    ImGui::BeginDisabled(!foundLowerE);
                    if (ImGui::DragScalar("Start Strain (%)", ImGuiDataType_Double, &dragSliderLowerEPerc, drag_speed, &min_strain, &dragSliderUpperEPerc, "%.3f %%"))
                    {
                        // 1. Convert the % Strain back to raw Extension (X value)
                        double target_x = (dragSliderLowerEPerc / 100.0) * L_0;

                        // 2. Snap to the closest real data point
                        int snap_idx = FindClosestRawDataIndex(tabData->LR10KTensileData.Data, target_x);
                        if (snap_idx != -1)
                        {
                            // 3. Find the plot point with ID == 5 and update it
                            for (auto& pointTuple : tabData->plot_dataPoints)
                            {
                                if (std::get<1>(pointTuple) == 5) // ID 5 = Lower E
                                {
                                    std::get<0>(pointTuple).x = tabData->LR10KTensileData.Data[snap_idx].x;
                                    std::get<0>(pointTuple).y = tabData->LR10KTensileData.Data[snap_idx].y;
                                    break; // Stop searching once found
                                }
                            }
                        }
                    }
                    ImGui::EndDisabled();

                    ImGui::BeginDisabled(!foundUpperE);
                    if (ImGui::DragScalar("End Strain (%)", ImGuiDataType_Double, &dragSliderUpperEPerc, drag_speed, &dragSliderLowerEPerc, &max_strain, "%.3f %%"))
                    {
                        // 1. Convert the % Strain back to raw Extension (X value)
                        double target_x = (dragSliderUpperEPerc / 100.0) * L_0;

                        // 2. Snap to the closest real data point
                        int snap_idx = FindClosestRawDataIndex(tabData->LR10KTensileData.Data, target_x);
                        if (snap_idx != -1)
                        {
                            // 3. Find the plot point with ID == 6 and update it
                            for (auto& pointTuple : tabData->plot_dataPoints)
                            {
                                if (std::get<1>(pointTuple) == 6) // ID 6 = Upper E
                                {
                                    std::get<0>(pointTuple).x = tabData->LR10KTensileData.Data[snap_idx].x;
                                    std::get<0>(pointTuple).y = tabData->LR10KTensileData.Data[snap_idx].y;
                                    break; // Stop searching once found
                                }
                            }
                        }
                    }
                    ImGui::EndDisabled();

                    // 3. Draw the dynamic text using ImGui's native formatting!
                    ImGui::Text("Strain range set to %.2f %% - %.2f %%,", dragSliderLowerEPerc, dragSliderUpperEPerc);

                    // ---------------------------------------------------------------

                    ImGui::Spacing();
                    std::string str2 = "Young's modulus, E-Modulus: %0.3f ";

                    if (LR10KAppGlobals::unitsConvertionIndex == 0)
                        str2.append("GPa");
                    else
                        str2.append(LR10KAppGlobals::GetUnitOption<const char*>(7));
                    Extra::tools.TextWithBackground(colorText2, IM_COL32(52, 52, 52, 250), str2.c_str(), (double)tabData->calcYoungsModulus);
                    DockingApps::calculator.DrawSpeedAdvice(tabData, false); // Too fast for a trusted E-modulus
                    ImGui::Spacing();

                    ImGui::PopFont();
                    ImGui::EndTabItem();

                }

                ImGui::EndTabBar(); // Only when BeginTabBar returned true
            }

            EndCentredColumn();
            ImGui::EndTabItem();
        }
        // --------------------
        // FILTER
        // --------------------
        if (ImGui::BeginTabItem("Filters"))
        {
            BeginCentredColumn("##Centred Filters", ImGui::GetFontSize() * 38.0f);

            ImGui::SeparatorText("Start of the strain axis (without extensometer)");

            ImGui::PushFont(Extra::fonts.jetbrainsFont);
            ImGui::TextWrapped("At the start of a test the specimen settles in the grips (worn grips slip), so the curve starts "
                               "with a flat \"toe\" and every strain includes that slack. Moving the start of the strain axis "
                               "removes it from the calculated strains and the Excel report; the measured data is not changed.");
            ImGui::TextWrapped("Toe compensation (ISO 527-1, ASTM D638) places it where the straight elastic line between the "
                               "E-modulus limits reaches zero load. It corrects the strains (at yield, UTS, fracture), not the "
                               "E-modulus: that is the slope, and the crosshead also measures the grips and the machine "
                               "stretching. For the E-modulus, use the optical extensometer.");
            ImGui::Spacing();
            DockingApps::calculator.DrawStrainStart(tabData, false);
            ImGui::PopFont();

            EndCentredColumn();
            ImGui::EndTabItem();
        }
        // --------------------
        // EXTRA TOOLS
        // --------------------
        if (ImGui::BeginTabItem("Extra Tools"))
        {
            BeginCentredColumn("##Centred Extra Tools", ImGui::GetFontSize() * 38.0f);

            ImGui::SeparatorText("Calculate a percentage of the materials start length");

            ImGui::PushFont(Extra::fonts.jetbrainsFont);
            // Calculate percentage of length of material to millimeter
            ImGui::Text("Percentage of the Gauge Length:");
            static float percentageOfLength = 0.00f;
            if (ImGui::InputFloat("##Percentage of length1", &percentageOfLength, (0.1f), (0.5f), "%.2f", ImGuiInputTextFlags_CharsScientific))
            {
                if (percentageOfLength < 0.0f)
                    percentageOfLength = 0.0f;
                else if (percentageOfLength > 100.0f)
                    percentageOfLength = 100.0f;
            }
            ImGui::SameLine(); ImGui::Text("%%");
            float percentageOfLengthOutput = LR10KAppGlobals::calc_length * (percentageOfLength / 100);
            ImGui::InputFloat("##Percentage of length2", &percentageOfLengthOutput, 0.0f, 0.0f, LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_char(percentageOfLengthOutput), ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_ReadOnly); ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
            ImGui::SetItemTooltip("(Read only)");

            ImGui::Spacing();
            ImGui::PopFont();

            EndCentredColumn();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar(); // Only when BeginTabBar returned true (it was called after the if, e.g. with the window collapsed)
    }

    ImGui::Spacing();
    ImGui::End();
}

// -----------------------------------------------------------------------------
// ----------------- For calculating a propotional limit point -----------------
// -----------------------------------------------------------------------------

/**
    @brief  Function to calculate the mean of a vector of values
    @param  data   - 
    @param  member - 
    @retval        - 
**/
double calculateMean(const std::vector<DataPoint>& data, double(DataPoint::* member)) {
    double sum = 0.0;
    for (const DataPoint& point : data) {
        sum += point.*member;
    }
    return sum / data.size();
}
