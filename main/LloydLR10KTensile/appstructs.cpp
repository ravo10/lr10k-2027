/**

    @file      appstructs.cpp
    @brief     Contains logic for different systems including: "Extra Widget", Data Management, Main and Widgets.
    @details   ~
    @author    Rasmus Ullestad Relling
    @date      3.09.2023
    @copyright (c) Rasmus Ullestad Relling, 2023. All right reserved.

**/

#include "appstructs.h"

#include "LR10KController.h"
#include "MaterialCalc.h"
#include "ExtensometerFilter.h"
#include "MarkerColourPick.h"  // The marker colour from a click on the camera image
#include "ExtensometerTracking.h"
#include "ExtensometerCentroid.h"
#include "CameraResolution.h"
#include "DefaultLayout.h"   // The default window layout (DockBuilder)
#include "CrashHandler.h"
AppWindowStates g_WindowStates; //!< Create the variable in memory.
AppExtensiometer g_Extensiometer; //!< Create the variable in memory.

// -----------------------------------------------------------------------------
// ------------------------------- Extra Widgets -------------------------------
// -----------------------------------------------------------------------------

/**
    @struct Extra_Widgets
    @brief  Contains functionallity for widgets - like pre-made GUI elements and "NiceText" output handling.
**/
struct Extra_Widgets {
    /**
        @brief Creates a vertical slider with optional increment buttons. (on by default)
        @param tabData            -
        @param settingIndex       -
        @param pushID             -
        @param label              -
        @param sizeWidth          -
        @param r_color            -
        @param tooltipText1       -
        @param tooltipText2       -
        @param acceptChanges      -
        @param includeIncrementer -
    **/
    void widgetCreate_VerticalSlider(TabControl::TabTestDataClass* tabData, const int settingIndex, const char* pushID, const char* label, float sizeWidth, float r_color, const char* tooltipText1, const char* tooltipText2, bool acceptChanges = true, bool includeIncrementer = true)
    {
        if (tabData == nullptr) return;

        ImGui::PushID(pushID);

        // Unit conversion
        const double unitConv_dist = LR10KAppGlobals::GetUnitOption<double>(8);

        // 1. Get exact boundaries for BOTH GUI and Actual
        float guiMin = LR10KAppGlobals::testing_speedAndPlotMinValuesGUI[settingIndex];
        float guiMax = LR10KAppGlobals::testing_speedAndPlotMaxValuesGUI[settingIndex];

        float actualMin = LR10KAppGlobals::testing_speedAndPlotMinValuesActual[settingIndex] * unitConv_dist;
        float actualMax = LR10KAppGlobals::testing_speedAndPlotMaxValuesActual[settingIndex] * unitConv_dist;

        // 2. Setup Limits based on Index
        float sliderMin, sliderMax;
        const char* formatStr;
        float stepSize = 1.0f; // 1 unit (e.g., 1 mm/min or 1%)

        if (settingIndex == 2)
        {
            // Index 2 requested to be -100% to 100%
            sliderMin = -100.0f;
            sliderMax = 100.0f;
            formatStr = "%.0f %%";
        }
        else
        {
            // Indices 0 and 1 use real units natively
            sliderMin = actualMin;
            sliderMax = actualMax;
            formatStr = "%.0f"; // Draw without decimals
        }

        float sizeHeight = 270.0f;
        float sizeChildWidth = sizeWidth;
        float sizeChildHeight = sizeHeight + (includeIncrementer ? 90.0f : 0.0f);

        bool unSavedChanges = false;

        // Styling
        // The theme's colours (r_color, a fixed hue per slider, is no longer used: unreadable on light themes)
        (void)r_color;
        const ThemePalette::Palette& sliderPalette = CurrentThemePalette();
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ThemeApply::Col(sliderPalette.button));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ThemeApply::Col(sliderPalette.headerHover));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ThemeApply::Col(sliderPalette.frameActive));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, ThemeApply::Col(sliderPalette.accent));
        ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, sizeWidth);

        ImGui::BeginChild("##childAdjuster", ImVec2(sizeChildWidth, sizeChildHeight), false, ImGuiWindowFlags_NoBackground);

        // 3. The Slider Widget - Bound DIRECTLY to the physical Actual value
        ImGui::VSliderFloat(label, ImVec2(sizeWidth, sizeHeight), &LR10KAppGlobals::testing_speedAndPlotActual[settingIndex], sliderMin, sliderMax, formatStr);

        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            unSavedChanges = true;
        }

        bool sliderHoveredOrActive = ImGui::IsItemActive() || ImGui::IsItemHovered();

        // E.g. mm/min
        if (settingIndex == 2)
        {
            ImGui::Text("Error");
        }
        else
        {
            ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(2));
        }


        // 4. The Increment Buttons (Steps exactly by 1)
        if (includeIncrementer)
        {
            ImGui::Spacing();
            float spacing = 3.0f;
            float btnWidth = (sizeWidth / 2.0f) - (spacing / 2.0f);

            ImGui::PushButtonRepeat(true);
            ImGui::PushStyleColor(ImGuiCol_Button, ThemeApply::Col(sliderPalette.button));

            if (ImGui::Button("-", ImVec2(btnWidth, 30)) && LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] > sliderMin)
            {
                LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] -= stepSize;
                if (LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] < sliderMin)
                    LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] = sliderMin;
                unSavedChanges = true;
            }

            ImGui::SameLine(0.0f, spacing);

            if (ImGui::Button("+", ImVec2(btnWidth, 30)) && LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] < sliderMax)
            {
                LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] += stepSize;
                if (LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] > sliderMax)
                    LR10KAppGlobals::testing_speedAndPlotActual[settingIndex] = sliderMax;
                unSavedChanges = true;
            }

            ImGui::PopStyleColor();
            ImGui::PopButtonRepeat();
        }
        ImGui::EndChild();

        float displayValue = LR10KAppGlobals::testing_speedAndPlotActual[settingIndex];

        // 5. BULLETPROOF SYNC: Force the GUI array to precisely match the Actual array
        // This stops background loops from overwriting our slider when we let go!
        if (settingIndex == 2)
        {
            LR10KAppGlobals::testing_speedAndPlotGUI[settingIndex] = displayValue;
        }
        else
        {
            float actualRange = actualMax - actualMin;
            float guiRange = guiMax - guiMin;

            if (actualRange > 0.0001f) {
                float ratio = (displayValue - actualMin) / actualRange;
                LR10KAppGlobals::testing_speedAndPlotGUI[settingIndex] = guiMin + (ratio * guiRange);
            }
        }

        // 6. Draw Tooltip
        if (sliderHoveredOrActive && settingIndex == 2)
        {
            // What the load error does, and which sign to use (MaterialCalc::LoadErrorFactor)
            const double factor = MaterialCalc::LoadErrorFactor(displayValue);
            ImGui::BeginTooltip();
            ImGui::Text("Load error correction: %.2f %%", displayValue);
            ImGui::Text("Every measured load is multiplied by 1 + (%.2f / 100) = %.4f.", displayValue, factor);
            ImGui::Separator();
            ImGui::Text("If the load cell shows MORE than the real load, use a NEGATIVE value.");
            ImGui::Text("If it shows LESS than the real load, use a POSITIVE value.");
            ImGui::Text("Example: the load cell shows 2 %% too much -> set -2 %% (exactly -1.96 %%).");
            ImGui::Text("(Exact value: 100 / (1 + x/100) - 100, for a load cell that is x %% off.)");
            ImGui::Separator();
            ImGui::TextDisabled("Applies to new tests. For a finished test, press \"Update finished test\".");
            ImGui::EndTooltip();
        }
        else if (sliderHoveredOrActive)
        {
            ImGui::SetTooltip("%s%.2f%s", tooltipText1, displayValue, tooltipText2);
        }

        // 7. Save Data
        if (unSavedChanges && acceptChanges)
        {
            tabData->settings_speedAndPlot[settingIndex] = LR10KAppGlobals::testing_speedAndPlotActual[settingIndex];
            DockingApps::mainFileSystem.SaveApplicationSettings();
        }

        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);
        ImGui::PopID();

        ImGui::SameLine();
    }

    /**
        @brief  A button in the theme's colours (they were fixed colours per button, unreadable on light themes).
        @param  labelText - The label.
        @param  size      - The size.
        @param  role      - Normal; Primary for the main action of a panel (Start Test); Danger for one that stops
                            something (Stop, End Test), red in every theme.
        @retval           - True when pressed.
    **/
    bool widgetCreate_ButtonType1(const char* labelText, const ImVec2 size, ThemeApply::ButtonRole role = ThemeApply::ButtonRole::Normal)
    {
        const int pushed = ThemeApply::PushButtonColors(CurrentThemePalette(), role);
        const bool pressed = ImGui::Button(labelText, size);
        ImGui::PopStyleColor(pushed);
        return pressed;
    }
};

/**
    @namespace Extra
    @brief     Contains functionallity for widgets - like pre-made GUI elements and "NiceText" output handling.
**/
namespace Extra {
    Extra_Widgets   widgets; //!< This is a global variable for the extra widgets.
}

static void HelpMarker(const char* desc)
{
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

// -----------------------------------------------------------------------------
// ------------------------------ Data Management ------------------------------
// -----------------------------------------------------------------------------

void AppMainFileSystem::FileBrowsersInitialization()
{
    // Set browser properties

    // Default folder to save LR 10K tests in
    fileBrowserSaveAsLR10KTest.SetTitle("Enter name to SAVE test data as a LR 10K Control Software compatible file (.LR10K) (JSON format)");
    fileBrowserSaveAsLR10KTest.SetWindowSize(1000, 500);
    fileBrowserSaveAsLR10KTest.SetTypeFilters({ ".lr10k" });


    // Default folder to save LR 10K tests in
    fileBrowserPreSaveLR10KTest.SetTitle("Pick a Pre-Save location to store all of the LR 10K data (.lr10k & Excel book)");
    fileBrowserPreSaveLR10KTest.SetWindowSize(1000, 500);


    // Default folder to save .xlsx files in
    fileBrowserSaveXlsx.SetTitle("Enter name to SAVE test data as an Excel compatible file (.XLSX)");
    fileBrowserSaveXlsx.SetWindowSize(1000, 500);
    fileBrowserSaveXlsx.SetTypeFilters({ ".xlsx" });


    // Open a .lr10k files to load
    fileBrowserOpenLR10KTest.SetTitle("Pick a LR 10K Control Software file to LOAD from (.LR10K) (JSON format)");
    fileBrowserOpenLR10KTest.SetWindowSize(1000, 500);
    fileBrowserOpenLR10KTest.SetTypeFilters({ ".lr10k" });

    // Default folder to save .avi file in
    fileBrowserSaveVideoRecordingExt.SetTitle("Pick a Pre-Save location to save video recorded material tests in, if activated.");
    fileBrowserSaveVideoRecordingExt.SetWindowSize(1000, 500);
}

json AppMainFileSystem::CreateJSONDataFromCurrentTab(TabControl::TabTestDataClass* tabData)
{
    // Create empty structure
    json tabDataJson;

    // ----------------------------------------------- ----------------------------------------------- -----------------------------------------------
    // Save data related to plot and crucial points in JSON format for easy access/manipulation, and keep everything else default                   //
    // ----------------------------------------------- ----------------------------------------------- -----------------------------------------------

    // Settings for speed and plot load error
    tabDataJson["settings_speedAndPlot"] = tabData->settings_speedAndPlot;
    // The load error the saved data is actually corrected for (can differ from the slider in settings_speedAndPlot[2]
    // if the slider was moved after the test without pressing "Update finished test")
    tabDataJson["appliedLoadError"] = tabData->oldLoadErrorValue;

    // Plot data. (snprintf instead of two std::ostringstream per point: the same text, many times faster. This runs
    // on the GUI thread for every autosave, every 5 s during a test, and a long test made the GUI stutter.)
    {
        json& points = tabDataJson["LR10KTensileData"];
        points = json::array();
        points.get_ref<json::array_t&>().reserve((size_t)tabData->LR10KTensileData.Data.Size);
        char x[32], y[32];
        for (int i = 0; i < tabData->LR10KTensileData.Data.Size; i++)
        {
            const ImVec2 data = tabData->LR10KTensileData.Data[i];
            snprintf(x, sizeof(x), "%.3f", (double)data.x);
            snprintf(y, sizeof(y), "%.3f", (double)data.y);
            points.push_back(json::array({ x, y }));
        }
    }

    // Sampling Rate (for plot)
    tabDataJson["LR10KTensileData_SamplingRate"] = tabData->LR10KTensileData.SamplingRate;

    // Smoothed data
    tabDataJson["LR10KTensileData_SmoothedDataWindowIndex"] = tabData->LR10KTensileData.SmoothedDataWindowIndex;
    
    // Crucial points
    for (int i = 0; i < (int)tabData->plot_dataPoints.size(); i++)
    {
        std::ostringstream ss2_x;
        std::ostringstream ss2_y;

        ImPlotPoint data = std::get<ImPlotPoint>(tabData->plot_dataPoints[i]);
        int propIndex = std::get<int>(tabData->plot_dataPoints[i]);

        // Data point
        ss2_x << std::fixed << std::setprecision(3) << data.x;
        ss2_y << std::fixed << std::setprecision(3) << data.y;
        std::string points[2] = { ss2_x.str(), ss2_y.str() };
        
        tabDataJson["plot_dataPoints"].push_back({ points, propIndex });
    }

    // Other information about the test
    tabDataJson["thickness"]    = tabData->thickness;
    tabDataJson["width"]        = tabData->width;
    tabDataJson["length"]       = tabData->length;
    tabDataJson["diameter"]     = tabData->diameter;
    tabDataJson["area"]         = tabData->area;
    tabDataJson["areaOptionPicked"] = tabData->areaOptionPicked;               // The test's own (was the global value)
    tabDataJson["compressionOptionPicked"] = tabData->compressionOptionPicked;

    tabDataJson["offsetZeroPointExtensionAxis"] = tabData->LR10OffsetZeroPointExtensionAxis; // The test's own, in the saved (SI) units
    tabDataJson["notchedSpecimen"] = tabData->notched;
    tabDataJson["smoothTensileStrength"] = tabData->smoothStrength; // Saved (SI) units: N/mm^2

    tabDataJson["description"] = tabData->description;

    tabDataJson["test_unfinished_test_started"] = tabData->test_unfinished_test_started;
    tabDataJson["test_running_test"] = tabData->test_running_test;
    tabDataJson["test_finished"] = tabData->test_finished;

    tabDataJson["date"] = tabData->date;
    tabDataJson["tension"] = LR10KAppGlobals::tensionTesting;
    tabDataJson["unitsConvertionIndex"] = LR10KAppGlobals::unitsConvertionIndex;

    // std::cout << tabDataJson.dump(4) << std::endl;

    return tabDataJson;
}

TabControl::TabTestDataClass* AppMainFileSystem::CreateTabTestDataFromJSON(json tabDataJson)
{
    // ----------------------------------------------- -----------------------------------------------
    // Load data related to plot and crucial points in, and keep everything else default            //
    // ----------------------------------------------- -----------------------------------------------

    // Create new tab data container and fill in
    TabControl::TabTestDataClass* tabData = new TabControl::TabTestDataClass;

    // Settings for speed and plot load error
    tabData->settings_speedAndPlot[0] = tabDataJson["settings_speedAndPlot"][0];
    tabData->settings_speedAndPlot[1] = tabDataJson["settings_speedAndPlot"][1];
    tabData->settings_speedAndPlot[2] = tabDataJson["settings_speedAndPlot"][2];
    tabData->oldLoadErrorValue        = tabData->settings_speedAndPlot[2];
    if (tabDataJson.contains("appliedLoadError"))
        tabData->oldLoadErrorValue = tabDataJson["appliedLoadError"]; // Files saved before this was added: assume the slider value was applied

    // Plot data
    for (int i = 0; i < (int)tabDataJson["LR10KTensileData"].size(); i++)
    {
        json::array_t data = tabDataJson["LR10KTensileData"][i];

        float pointX = std::stof((std::string)data[0]);
        float pointY = std::stof((std::string)data[1]);

        // This is also prevented when plotting original points... This can make the graph invalid (not show)
        if (pointX >= 0.0f && pointY >= 0.0f)
            tabData->LR10KTensileData.AddPoint(pointX, pointY);
    }

    // -----------------------------
    // SMOOTH OUT GRAPH LATER
    // -----------------------------
    // Smoothed data
    std::string_view windowIndex = "LR10KTensileData_SmoothedDataWindowIndex";
    if (tabDataJson.contains(std::string{ windowIndex }))
        tabData->LR10KTensileData.SmoothedDataWindowIndex = tabDataJson["LR10KTensileData_SmoothedDataWindowIndex"];
    else
        tabData->LR10KTensileData.SmoothedDataWindowIndex = 5;

    // 1. Pass by reference to the smoother
    // 2. The smoother returns a NEW vector (the copy) which is now 'clean'
    ImVector<ImVec2> clean_data = SmoothTensileData(tabData->LR10KTensileData.Data, tabData->LR10KTensileData.SmoothedDataWindowIndex);
    tabData->LR10KTensileData.SmoothedData = clean_data;

    // Sampling Rate (for plot)
	std::string_view samplingRate = "LR10KTensileData_SamplingRate";
	if (tabDataJson.contains(std::string{ samplingRate }))
		tabData->LR10KTensileData.SamplingRate = tabDataJson["LR10KTensileData_SamplingRate"];
	else
		tabData->LR10KTensileData.SamplingRate = 0.0;
    
    // Crucial points
    for (int i = 0; i < (int)tabDataJson["plot_dataPoints"].size(); i++)
    {
        json::array_t data = tabDataJson["plot_dataPoints"][i];

        // Data point
        ImPlotPoint point;
        point.x = std::stof((std::string)data[0][0]);
        point.y = std::stof((std::string)data[0][1]);

        // Data point index
        int dataPointIndex = data[1];

        // The other boolean will be calculated automatically on insert
        tabData->plot_dataPoints.push_back({ point, dataPointIndex });
    }

    // Snap the dots so they perfectly hug the new curve!
    SnapCrucialPointsToSmoothedCurve(tabData->plot_dataPoints, tabData->LR10KTensileData.SmoothedData);

    // Other information about the test
    tabData->test_unfinished_test_started = tabDataJson["test_unfinished_test_started"];
    tabData->test_running_test = tabDataJson["test_running_test"];
    tabData->test_finished = tabDataJson["test_finished"];

    tabData->thickness = tabDataJson["thickness"];
    tabData->width = tabDataJson["width"];
    tabData->length = tabDataJson["length"];
    tabData->diameter = tabDataJson["diameter"];
    tabData->area = tabDataJson["area"];

    // From version 1.0.1 and up
    std::string_view offsetZeroPointExtensionAxis = "offsetZeroPointExtensionAxis";
    if (tabDataJson.contains(std::string{ offsetZeroPointExtensionAxis }))
        tabData->LR10OffsetZeroPointExtensionAxis = tabDataJson["offsetZeroPointExtensionAxis"];

    // Notched specimens (newer files); older files are not notched
    tabData->notched = tabDataJson.contains("notchedSpecimen") && tabDataJson["notchedSpecimen"].is_boolean() && tabDataJson["notchedSpecimen"].get<bool>();
    tabData->smoothStrength = tabDataJson.contains("smoothTensileStrength") && tabDataJson["smoothTensileStrength"].is_number() ? tabDataJson["smoothTensileStrength"].get<double>() : 0.0;

    std::string_view description = "description";
    if (tabDataJson.contains(std::string{ description }))
        tabData->description = tabDataJson["description"];
    else
        tabData->description = "";

    std::string_view areaOptionPicked = "areaOptionPicked";
    std::string_view compressionOptionPicked = "compressionOptionPicked";

    if (tabDataJson.contains(std::string{ areaOptionPicked }))
        tabData->areaOptionPicked = tabDataJson["areaOptionPicked"];

    if (tabDataJson.contains(std::string{ compressionOptionPicked }))
        tabData->compressionOptionPicked = tabDataJson["compressionOptionPicked"];

    // Recalculate the area from the dimensions: files saved before this fix contain a wrong area for
    // circular specimens (pi * d / 4 instead of pi * d^2 / 4).
    {
        const double area = MaterialCalc::CrossSectionArea(tabData->areaOptionPicked, tabData->thickness, tabData->width, tabData->diameter);
        if (area > 0.0)
            tabData->area = area;
    }

    // Tests started before the dimensions were stored at test start may still have the 0.01 placeholders
    if (tabData->length <= 0.0101)
        DockingApps::console.AddLog("[warning] This test has no real gauge length saved (%.2f). Enter the specimen dimensions in the Calculator and press \"Set local values\", then save.", tabData->length);

    tabData->date = tabDataJson["date"];
    tabData->tension = tabDataJson["tension"];
    tabData->unitsConvertionIndex = tabDataJson["unitsConvertionIndex"];

    // -------------------------------------------------------------------------
    // ---------------------- Update some global variables ---------------------
    // -------------------------------------------------------------------------

    LR10KAppGlobals::calc_thickness = tabData->thickness;
    LR10KAppGlobals::calc_width = tabData->width;
    LR10KAppGlobals::calc_length = tabData->length;
    LR10KAppGlobals::calc_diameter = tabData->diameter;

    defaultValuesGUI::offsetZeroPointExtensionAxis = tabData->LR10OffsetZeroPointExtensionAxis;

    // These checks can be added to every setting later... Is needed for compression option, since that got added later
    if (tabDataJson.contains(std::string{ areaOptionPicked }))
        LR10KAppGlobals::areaOptionPicked = tabData->areaOptionPicked;
    LR10KAppGlobals::notchedSpecimen = tabData->notched; // Like the cross-section: the next tests follow the loaded one

    if (tabDataJson.contains(std::string{ compressionOptionPicked }))
        LR10KAppGlobals::compressionOptionPicked = tabData->compressionOptionPicked;

    LR10KAppGlobals::tensionTesting = tabData->tension;

    // Update the GUI for current tab
    LR10KAppGlobals::testing_speedAndPlotActual[0] = tabData->settings_speedAndPlot[0];
    LR10KAppGlobals::testing_speedAndPlotActual[1] = tabData->settings_speedAndPlot[1];
    LR10KAppGlobals::testing_speedAndPlotActual[2] = tabData->settings_speedAndPlot[2];

    LR10KAppGlobals::testing_speedAndPlotGUI[0] = (LR10KAppGlobals::testing_speedAndPlotActual[0] / LR10KAppGlobals::testing_speedAndPlotMaxValuesActual[0]) * 100;
    LR10KAppGlobals::testing_speedAndPlotGUI[1] = (LR10KAppGlobals::testing_speedAndPlotActual[1] / LR10KAppGlobals::testing_speedAndPlotMaxValuesActual[1]) * 100;

    tabData->fileFinishedLoading = true;

    tabData->NeedsRecalculation.markAsUnsaved = false;
    tabData->NeedsRecalculation.recalculate = true;

    return tabData;
}

bool AppMainFileSystem::SaveJSONDataToFile(TabControl::TabTestDataClass* tabData, json tabDataJson, const char* filename)
{
    if (tabData == nullptr) return false;

    std::string name = filename;
    std::string extension = ".lr10k";

    // Figure out if file extension ending is needed
    std::size_t extensionFound = name.find(extension);
    if (extensionFound == std::string::npos)
        name.append(extension.c_str()); // Extension not found, , so add

    // std::cout << name << std::endl;
    // std::cout << name.c_str() << std::endl;

    // Open stream
    std::ofstream outFile(name.c_str(), std::ios::out);

    if (outFile && outFile.is_open())
    {
        // Write prettified JSON to a file
        outFile << std::setw(4) << tabDataJson << std::endl;

        // Clean up
        outFile.close();

        // Change the current "opened" filename to the new file name
        tabData->loadedFromFileName = name;

        // Mark the tab
        tabData->MarkTabAsSaved();

        PlaySoundEffect("saveFileSuccess");

        return true;
    }

    // Clean up
    outFile.close();

    return false;
}

std::filesystem::path AppMainFileSystem::CreateFilepathForTabWNoFileExtension(TabControl::TabTestDataClass* tabData, std::string folderpath)
{
    // Use std::filesystem directly
    std::filesystem::path filepath(tabData->current_temp_preSaveLocation);
    if (!folderpath.empty()) filepath.assign(folderpath);

    // Safely extract the deepest folder name, ignoring trailing slashes
    std::string baseName;
    if (filepath.has_filename()) {
        // Path does NOT end in a slash (e.g., "C:/Tests/Batch1")
        baseName = filepath.filename().string();
    }
    else {
        // Path DOES end in a slash (e.g., "C:/Tests/Batch1/")
        // Step back to the parent path to grab the actual folder name
        baseName = filepath.parent_path().filename().string();
    }

    // Safe-guard in case the path was completely empty or was a root drive (like "C:/")
    if (baseName.empty() || baseName == "/" || baseName == "\\") {
        baseName = "Unnamed_Test";
    }

    // Build the actual filename
    std::string filename = baseName + "_Tab" + std::to_string(tabData->tabId) + "__";

    // Time formatting
    auto now = std::chrono::system_clock::now();
    std::time_t currentTime = std::chrono::system_clock::to_time_t(now);

    // (Optional but safer: use thread-safe time functions if on Windows)
    struct tm timeinfo;
#if defined(_WIN32) || defined(_WIN64)
    // Use localtime_s for Windows system time (includes DST and Timezone offset)
    localtime_s(&timeinfo, &currentTime);
#else
    // Use localtime_r for POSIX/Linux
    localtime_r(&currentTime, &timeinfo);
#endif

    char buffer[20];
    std::strftime(buffer, sizeof(buffer), "%b-%d-%Y", &timeinfo);
    filename += buffer;
    filename += "(Time_";
    std::strftime(buffer, sizeof(buffer), "%H", &timeinfo);
    filename += buffer;
    filename += ".";
    std::strftime(buffer, sizeof(buffer), "%M", &timeinfo);
    filename += buffer;
    filename += ".";
    std::strftime(buffer, sizeof(buffer), "%S", &timeinfo);
    filename += buffer;
    filename += ")";

    // 4. Use the filesystem /= operator to safely join the path and filename
    // This automatically adds the correct slashes (\ or /) for you
    filepath /= filename;

    return filepath;
}

TabControl::TabTestDataClass* AppMainFileSystem::LoadJSONDataFromFileForANewTab(const char* filename)
{
    // Read from JSON file
    std::ifstream inFile(filename, std::ios::in);

    if (inFile && inFile.is_open())
    {
        // A damaged file (or one that is not a test) throws: report it instead of crashing
        try
        {
            json tabDataJson = json::parse(inFile);
            inFile.close();
            return CreateTabTestDataFromJSON(tabDataJson);
        }
        catch (const std::exception& e)
        {
            DockingApps::console.AddLog("[error] \"%s\" is not a readable test file: %s", filename, e.what());
        }
    }

    return nullptr;
}

// -----------------------------------------------------------------------------
// ------------------------------------ Main -----------------------------------
// -----------------------------------------------------------------------------

void AppMain::Draw(TabControl::TabTestDataClass* tabData, bool* enableSound, bool* show_demo_window)
{
    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(600, 750), ImGuiCond_FirstUseEver);

    //// Flags wont apply when docked...
    //ImGuiWindowFlags window_flags = 0;
    //window_flags |= ImGuiWindowFlags_NoTitleBar;
    //window_flags |= ImGuiWindowFlags_NoDecoration;
    //window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus;
    //window_flags |= ImGuiWindowFlags_NoMove;

    auto saveLogic = [tabData]() {
        // --- NEW: Guard Clause to cancel saving ---
        // If no storage location is set, log a warning and exit immediately.
        if (tabData->current_temp_preSaveLocation.empty())
        {
            DockingApps::console.AddLog("[warning] Save cancelled: No storage location has been set.");
            return; // This completely stops the saveLogic right here!
        }

        // Save data from the current test GUI to a text file
        if (!tabData->test_unfinished_test_started || (tabData->test_unfinished_test_started && tabData->test_finished))
        {
            std::filesystem::path filepath = DockingApps::mainFileSystem.CreateFilepathForTabWNoFileExtension(tabData);

            // Make an independent copy for saving to a file
            TabControl::TabTestDataClass tabDataForSave = *tabData;
            tabData->ConvertUnitsToNewUnit(&tabDataForSave, 0, false, false, false);

            // Create JSON data and save it
            json jsonData = DockingApps::mainFileSystem.CreateJSONDataFromCurrentTab(&tabDataForSave);
            bool save1 = DockingApps::mainFileSystem.SaveJSONDataToFile(tabData, jsonData, filepath.string().c_str());

            // Create Excel Book and save it
            bool save2 = DockingApps::mainExcel.SavePlotDataAsAnXlsxFile(*tabData, filepath.string().c_str());

            // Log results
            if (save1 && save2)
                DockingApps::console.AddLog("Successfully saved plot data & excel book from current tab!");
            else
                DockingApps::console.AddLog("[error] Could not save plot data & excel book from current tab...");
        }
        };

    // Excel export: any test with data that is not running (a finished test, or one opened from a .lr10k file).
    // (Used to need a UTS or yield point, but only in the menu: Ctrl+Alt+E and Ctrl+S exported anyway. The
    // report now shows "-" for points that are not placed. The menu item was also greyed out for an opened
    // test without unsaved changes, so an opened .lr10k file could not be exported to Excel.)
    const bool canExportExcel = tabData != nullptr
        && tabData->LR10KTensileData.Data.Size > 0
        && (tabData->test_finished || !tabData->test_unfinished_test_started);

    // Load application data with shortcut
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O))
    {
        // Load data from JOSN file and insert them into the global variables for the active 
        fileBrowserOpenLR10KTest.Open();
    }

    // Save as application data with shortcut
    if (ImGui::GetIO().KeyCtrl && ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_S) && tabData != nullptr)
    {
        // Save data from the current test GUI to a text file (if a test is not started or test has started and is finished)
        if (!tabData->test_unfinished_test_started || (tabData->test_unfinished_test_started && tabData->test_finished))
            fileBrowserSaveAsLR10KTest.Open();
    }

    // Save as excel data with shortcut
    if (ImGui::GetIO().KeyCtrl && ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_E) && canExportExcel)
    {
        PlaySoundEffect("buttonClick0");
        fileBrowserSaveXlsx.Open();
    }

    // Save application data with shortcut
    // Save with Ctrl+S (a finished test, or one that was not started). (A "calculate stresses before saving" pop up
    // used to be here; its condition was never set, so it could not appear. The results are recalculated automatically.)
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S) && tabData != nullptr)
    {
        if (!tabData->test_unfinished_test_started || (tabData->test_unfinished_test_started && tabData->test_finished))
            saveLogic();
    }

    // -------------------------------------------------------------------

    // 1. Force this window to always render on the Main Viewport (The main OS window)
    ImGui::SetNextWindowViewport(ImGui::GetMainViewport()->ID);

    // 2. Setup flags to make it static (Locked in place)
    ImGuiWindowFlags tabulate_flags =   ImGuiWindowFlags_NoDocking |
                                        ImGuiWindowFlags_NoTitleBar |
                                        ImGuiWindowFlags_NoCollapse |
                                        ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoBringToFrontOnFocus |
                                        ImGuiWindowFlags_NoNavFocus;

    // 3. (Optional) Force the position/size if it's a header bar
    // This snaps it to the top of the main window
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, viewport->WorkSize.y));


    // Wait to draw until tabData is made
    if (tabData != nullptr && ImGui::Begin("Tabulate", nullptr, tabulate_flags))
    {
        if (LR10KAppGlobals::showHotkeyTips)
        {
            // F7 = start/continue, F8 = end, F9 = pause in every state (see PlotWindowDraw)
            std::string strHotkeys = "F1 (STOP) F2 (UP) F3 (DOWN) F4 (hold: FAST) F5 (RETURN TO ZERO) F6 (SET ZERO) F7 (START TEST)";
            if (tabData->test_unfinished_test_started)
            {
                // If test is not paused
                if (tabData->test_running_test)
                    strHotkeys = "F8 (END TEST) F9 (PAUSE)";
                else
                    strHotkeys = "F7 (CONTINUE) F8 (END TEST)";
            }

            // Float left
            //ImVec2 strHotkeysSize = ImGui::CalcTextSize("Tabulate");

            // Float left
            //ImGui::SameLine(strHotkeysSize.x);
            ImGui::SameLine();
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), strHotkeys.c_str());
        }
        if (mainGUIGlobals::useDemoMode)
        {
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textWarning), "(Warning: DEMO MODE ACTIVATED - You can not record valid data for tests in demo mode)");
        }

        // Add a menu bar
        if (ImGui::BeginMainMenuBar()) {
            // Documentation/help
            ImGui::PushID("##Menu Buttons");
            const int helpColors = ThemeApply::PushButtonColors(CurrentThemePalette(), ThemeApply::ButtonRole::Primary);
            if (ImGui::Button("Help"))
            {
                // Open a documentation/help window
                g_WindowStates.show_docs = !g_WindowStates.show_docs;
            }
            ImGui::PopStyleColor(helpColors);
            ImGui::PopID();

            ImGui::Separator();

            // Add File menu
            if (ImGui::BeginMenu("File"))
            {
                ImGui::SeparatorText("Data Management");

                // Load data from a text file to the current active tab test GUI.
                if (ImGui::MenuItem("Open (.lr10k)", "Ctrl+O"))
                {
                    // Load data from JOSN file and insert them into the global variables for the active tab
                    fileBrowserOpenLR10KTest.Open();
                }
                ImGui::Separator();

                // Save a current pre-defined place.
                ImGui::BeginDisabled(tabData->test_unfinished_test_started);

                std::string menuItemNamePreSave = "(... for test: ";
                if (tabData->current_temp_preSaveLocation == "")
                {
                    char name[16];
                    snprintf(name, IM_ARRAYSIZE(name), "%04d", (int)tabData->tabId);
                    menuItemNamePreSave.append(name);
                    menuItemNamePreSave.append(")");
                }
                else
                {
                    menuItemNamePreSave = "(OK; specified)";
                }

                // Specify pre-save location GUI to a folder
                if (ImGui::MenuItem("Specify Storage Folder", menuItemNamePreSave.c_str()))
                {
                    fileBrowserPreSaveLR10KTest.Open();
                    PlaySoundEffect("buttonClick0");
                }

                ImGui::EndDisabled();

                ImGui::BeginDisabled(!tabData->unsavedThingsInTab || tabData->current_temp_preSaveLocation == "");
                if (ImGui::MenuItem("Save (.lr10k and .xlsx)", "Ctrl+S"))
                    saveLogic();
                ImGui::EndDisabled();

                ImGui::Separator();

                // Save As: any test with data that is not running, also without unsaved changes (a copy under a new name)
                ImGui::BeginDisabled(tabData->LR10KTensileData.Data.Size == 0 || (tabData->test_unfinished_test_started && !tabData->test_finished));
                if (ImGui::MenuItem("Save File As...", "Ctrl+Alt+S"))
                {
                    // Save data from the current test GUI to a text file (if a test is not started or test has started and is finished)
                    if (!tabData->test_unfinished_test_started || (tabData->test_unfinished_test_started && tabData->test_finished))
                    {
                        fileBrowserSaveAsLR10KTest.Open();
                        PlaySoundEffect("buttonClick0");
                    }
                }

                ImGui::EndDisabled();

                // Save results as a .XLSX file (also without unsaved changes, e.g. a test opened from a file)
                if (ImGui::MenuItem("Save Excel Book As...", "Ctrl+Alt+E", false, canExportExcel))
                {
                    PlaySoundEffect("buttonClick0");
                    fileBrowserSaveXlsx.Open();
                }

                ImGui::Separator();

                // Undo crucial point.
                ImGui::BeginDisabled(tabData->plot_dataPoints.size() < 1);
                ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
                if (ImGui::MenuItem("Undo Point", "Ctrl+Z"))
                    TabControl::CrucialPointsUndoPoint(tabData);
                ImGui::PopItemFlag();
                ImGui::EndDisabled();

                ImGui::SeparatorText("Application Control");

                // Exit the program
                if (ImGui::Selectable("Exit application"))
                {
                    // Exit app
                    mainGUIGlobals::openPopupCloseApp = true;
                }

                // ------------------------
                // View the Application version
                // ------------------------
                ImGui::Separator();

                std::string strV = "Application Version: ";
                strV.append(LR10KAppVersion).append(" (").append(LR10KAppRepository).append(")");

                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textSuccess), strV.c_str());

                ImGui::EndMenu();
            }

            ImGui::Separator();

            if (ImGui::BeginMenu("View"))
            {
                // Toggle the booleans inside the struct
                ImGui::MenuItem("Settings", NULL, &g_WindowStates.show_settings);
                ImGui::MenuItem("Calculator", NULL, &g_WindowStates.show_calculator);
                ImGui::MenuItem("Extensometer", NULL, &g_WindowStates.show_extensiometer);
                ImGui::MenuItem("Console", NULL, &g_WindowStates.show_console);
                ImGui::SeparatorText("Side Panel");
                ImGui::EndMenu();
            }

            ImGui::Separator();

            // Add Configuration menu
            if (ImGui::BeginMenu("PC Config."))
            {
                // ---------------------------
                // Connect to a COM port
                ImGui::SeparatorText("Connect/Disconnect to COM");

                //List all COM ports available
                std::vector<ULONG> allComPorts = LR10KCOMSystem::FindAllCOMPorts();

                // List all ports
                ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
                if (!allComPorts.empty())
                {
                    for (ULONG comPort : allComPorts)
                    {

                        // COM port name
                        std::string name = "COM";
                        name.append(std::to_string(comPort));

                        if (ImGui::MenuItem(name.c_str(), nullptr, (LR10KAppGlobals::MachineStatus().ComPort() == (int)comPort)))
                        {
                            DockingApps::console.AddLog("Trying to set or switch to COM%lu port...", comPort);
                            LR10KCOMSystem::TryConnectingToCOMPort(comPort);
                        }
                    }
                }
                else
                {
                    ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textWarning), "No COM ports found on computer\nCheck if any are disabled!");
                    ImGui::Spacing();

                    // If the user pulls out a USB cable, then this will disconnect automatically
                    if (LR10KAppGlobals::MachineStatus().IsPortOpen() && LR10KCOMSystem::CheckIfCOMIsConnected())
                    {
                        LR10KCOMSystem::TryDisconnectingFromCurrCOMPort();
                        LR10KControlSystem::TryDisconnectFromLR10K();
                    }
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Disconnect COM", nullptr, nullptr, LR10KAppGlobals::MachineStatus().IsPortOpen() && LR10KCOMSystem::CheckIfCOMIsConnected()))
                {
                    LR10KCOMSystem::TryDisconnectingFromCurrCOMPort();
                }

                // Connect to LR 10K
                ImGui::SeparatorText("LLOYD LR 10K Tensile Machine");
                if (ImGui::MenuItem("Connect PC", nullptr, LR10KAppGlobals::MachineStatus().IsMachineConnected(), (LR10KAppGlobals::MachineStatus().IsPortOpen() && !LR10KAppGlobals::MachineStatus().IsMachineConnected() && !LR10KDataDeEncryptionSystem::m_pThreadLR10KIsLoading_isLoading.load() && LR10KCOMSystem::CheckIfCOMIsConnected())))
                {
                    // -------------------------------------------------------------------------
                    // --------------------- Start connecting to the LR 10K --------------------
                    // -------------------------------------------------------------------------

                    // Create a new thread seperate from main thread
                    LR10KDataDeEncryptionSystem::m_pThreadConnectingToLR10K = std::make_unique<std::thread>(LR10KDataDeEncryptionSystem::ConnectingToLR10K);
                    // Let the thread run independently detached from main
                    LR10KDataDeEncryptionSystem::m_pThreadConnectingToLR10K->detach();
                }

                // Close and reopen the last COM port, then connect to the LR 10K again (e.g. after the cable was
                // re-plugged, or the LR 10K stopped answering)
                {
                    std::string reconnectLabel = "Reconnect";
                    if (LR10KAppGlobals::MachineStatus().LastComPort() > -1)
                        reconnectLabel += " (COM" + std::to_string(LR10KAppGlobals::MachineStatus().LastComPort()) + ")";
                    if (ImGui::MenuItem(reconnectLabel.c_str(), nullptr, nullptr, LR10KControlSystem::CanReconnect()))
                        LR10KControlSystem::StartReconnect();
                    ImGui::SetItemTooltip("Disconnect, open the last used COM port again and connect to the LR 10K.");
                }

                if (mainGUIGlobals::showPopUp_ConnectionTimeout)
                {
                    mainGUIGlobals::showPopUp_ConnectionTimeout = false;

                    // Show a message
                    ImGui::OpenPopup(mainGUIGlobals::popUpID_ConnectionTimout);
                }

                // (If connecting fails) Always center this window when appearing (is put here, since it needs to be in the same ID Stack as the button)
                ImVec2 center = ImGui::GetMainViewport()->GetCenter();
                ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

                // PopUp
                if (ImGui::BeginPopupModal(mainGUIGlobals::popUpID_ConnectionTimout, NULL, ImGuiWindowFlags_AlwaysAutoResize))
                {
                    ImGui::Text("Could not connect to LR 10K - Have you pressed \"Remote control\" on unit?");
                    ImGui::NewLine();

                    if (ImGui::Button("Abort", ImVec2(120, 0)))
                        ImGui::CloseCurrentPopup();
                    ImGui::SetItemDefaultFocus();

                    ImGui::EndPopup();
                }

                if (ImGui::MenuItem("Disconnect PC", nullptr, nullptr, LR10KAppGlobals::MachineStatus().IsMachineConnected() && !LR10KDataDeEncryptionSystem::m_pThreadLR10KIsLoading_isLoading.load() && LR10KCOMSystem::CheckIfCOMIsConnected()))
                {
                    LR10KControlSystem::TryDisconnectFromLR10K();
                }

                ImGui::Separator();
                if (ImGui::MenuItem("Send live data to PC (def.)", nullptr, LR10KAppGlobals::MachineStatus().IsLiveData(), LR10KAppGlobals::MachineStatus().IsMachineConnected() && LR10KCOMSystem::CheckIfCOMIsConnected()))
                {
                    if (!LR10KAppGlobals::MachineStatus().IsLiveData())
                        LR10KControlSystem::TellLR10KToSendData();
                    else
                        LR10KControlSystem::TellLR10KToStopSendingData();
                }
                if (ImGui::MenuItem("Get status from LR 10K (log)", nullptr, nullptr, LR10KAppGlobals::MachineStatus().IsMachineConnected() && LR10KCOMSystem::CheckIfCOMIsConnected()))
                {
                    LR10KControlSystem::GetCurrReportFromLR10K();
                }

                // Serial traffic log (for finding connection problems, and for recording sessions to replay in tests)
                ImGui::SeparatorText("Troubleshooting");
                {
                    const bool logging = LR10KDataDeEncryptionSystem::trafficLog.IsActive();
                    if (ImGui::MenuItem("Log serial traffic to file", nullptr, logging))
                    {
                        if (logging)
                            LR10KCOMSystem::StopTrafficLog();
                        else
                            LR10KCOMSystem::StartTrafficLog();
                    }
                    ImGui::SetItemTooltip("Writes every byte sent to and received from the LR 10K, with timestamps,\nto a new file in Documents\\LR10K serial logs. Start it before \"Connect PC\"\nto record the whole connection. Click again to stop.");
                    if (ImGui::MenuItem("Open serial log folder"))
                        LR10KCOMSystem::OpenTrafficLogFolder();
                    if (ImGui::MenuItem("Open crash report folder"))
                        CrashHandler::OpenFolder();
                    ImGui::SetItemTooltip("If the app crashes, a report (.txt) and a memory dump (.dmp) are saved\nin Documents\\LR10K crash reports. Send both to the developer.");
                }
                ImGui::PopItemFlag();

                ImGui::EndMenu();
            }

            ImGui::Separator();

            // Add Options menu
            if (ImGui::BeginMenu("GUI Settings"))
            {
                ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);

                // Show or hide extra panels
                ImGui::SeparatorText("GUI Output");

                // Units convertion
                if (ImGui::BeginMenu("Unit type", !tabData->test_unfinished_test_started))
                {
                    bool opt1 = ImGui::MenuItem("SI", nullptr, LR10KAppGlobals::unitsConvertionIndex == 0);
                    bool opt2 = ImGui::MenuItem("English Engineering", nullptr, LR10KAppGlobals::unitsConvertionIndex == 1);

                    if (opt1)
                        LR10KAppGlobals::unitsConvertionIndex = 0;
                    if (opt2)
                        LR10KAppGlobals::unitsConvertionIndex = 1;

                    // Convert to new unit, and save to tab
                    if (opt1 || opt2)
                    {
                        tabData->ConvertUnitsToNewUnit(tabData, LR10KAppGlobals::unitsConvertionIndex);
                        DockingApps::mainFileSystem.SaveApplicationSettings();

                        PlaySoundEffect("buttonClick0");
                    }

                    ImGui::EndMenu();
                }

                // GUI
                ImGui::SeparatorText("GUI Other");

                if (ImGui::MenuItem("Sound", nullptr, enableSound))
                    DockingApps::mainFileSystem.SaveApplicationSettings();
                if (ImGui::MenuItem("Hotkey Tips", nullptr, &LR10KAppGlobals::showHotkeyTips))
                    DockingApps::mainFileSystem.SaveApplicationSettings();

                if (ImGui::MenuItem("Rounded corners", nullptr, &mainGUIGlobals::roundedCorners))
                    ImGuiCustomThemeLoadCorrectTheme(&DockingApps::mainFileSystem); // Applies it on top of the theme, and saves
                ImGui::SetItemTooltip("Rounded buttons, fields, tabs, menus and panels, with any theme.");

                if (ImGui::BeginMenu("Theme"))
                {
                    AppMainFileSystem* mainFileSystem = &DockingApps::mainFileSystem;

                    // USN, NITO, Light, Dark (ThemePalette.h)
                    for (const ThemePalette::Palette* palette : ThemePalette::kAll)
                        if (ImGui::MenuItem(palette->name, nullptr, mainGUIGlobals::guiTheme == palette->id))
                            ImGuiCustomThemeLoadCorrectTheme(mainFileSystem, palette->id);

                    ImGui::EndMenu();
                }

                if (ImGui::BeginMenu("Text size"))
                {
                    const float sizes[] = { 0.9f, 1.0f, 1.1f, 1.25f, 1.5f };
                    for (float size : sizes)
                    {
                        char label[16];
                        snprintf(label, sizeof(label), "%.0f %%", size * 100.0f);
                        if (ImGui::MenuItem(label, nullptr, std::fabs(mainGUIGlobals::textScale - size) < 0.01f))
                        {
                            mainGUIGlobals::textScale = size;
                            ImGuiCustomThemeLoadCorrectTheme(&DockingApps::mainFileSystem); // Applies it, and saves
                        }
                    }
                    ImGui::EndMenu();
                }
                ImGui::SetItemTooltip("The size of all text (the font stays the same). 100 %% is 18 px on a 100 %% screen.");

                ImGui::Separator();
                if (ImGui::MenuItem("Fullscreen (restart req.)", nullptr, mainGUIGlobals::fullScreen))
                {
                    mainGUIGlobals::fullScreen = !mainGUIGlobals::fullScreen;
                    DockingApps::mainFileSystem.SaveApplicationSettings();
                }
                if (ImGui::MenuItem("High DPI (restart req.)", nullptr, mainGUIGlobals::enableDPIAwareness))
                {
                    mainGUIGlobals::enableDPIAwareness = !mainGUIGlobals::enableDPIAwareness;
                    DockingApps::mainFileSystem.SaveApplicationSettings();
                }

                if (ImGui::BeginMenu("Defaults & Resets"))
                {
                    if (ImGui::Selectable("Reset dialog boxes"))
                    {
                        mainGUIGlobals::ignoreSavingPrompt = false;
                        mainGUIGlobals::ignoreSavingPrompt2 = false;

                        // Save settings
                        bool save = DockingApps::mainFileSystem.SaveApplicationSettings();

                        if (save)
                            DockingApps::console.AddLog("* Successfully reset dialog boxes");
                        else
                            DockingApps::console.AddLog("[error] Could not successfully reset dialog boxes...");
                    }
                    if (ImGui::Selectable("Reset window layout"))
                    {
                        AppLayout::rebuildRequested = true; // Built in the next frame
                        DockingApps::console.AddLog("* The window layout is reset to the default.");
                    }
                    ImGui::SetItemTooltip("Puts the windows back in their default places (the other settings stay).");
                    if (ImGui::Selectable("Default settings & setup"))
                    {
                        // (Reset the docking...) Reset the imgui config file and default values.
                        json defaultSettings = DockingApps::mainFileSystem.ProduceJSONSettingsFromGUISettings(true);

                        // Insert default into GUI
                        DockingApps::mainFileSystem.InsertJSONSettingsToGUISettings(defaultSettings);

                        // Save default settings
                        bool save = DockingApps::mainFileSystem.SaveApplicationSettingsToFile(defaultSettings);

                        if (save)
                            DockingApps::console.AddLog("* Successfully reset to default settings!");
                        else
                            DockingApps::console.AddLog("[error] Could not successfully reset to default settings...");

                        // Reset the window layout (built in the next frame)
                        AppLayout::rebuildRequested = true;
                        DockingApps::console.AddLog("* The window layout is reset to the default.");

                        // Reset theme
                        ImGuiCustomThemeLoadCorrectTheme(&DockingApps::mainFileSystem);
                    }

                    ImGui::EndMenu();
                }

                ImGui::SeparatorText("Demo");

                if (ImGui::BeginMenu("LR 10K Simulation"))
                {
                    if (ImGui::MenuItem("Activate", nullptr, mainGUIGlobals::useDemoMode))
                        mainGUIGlobals::useDemoMode = !mainGUIGlobals::useDemoMode;
                    if (ImGui::MenuItem("Live load", nullptr, mainGUIGlobals::useDemoModeLiveLoad, LR10KAppGlobals::MachineStatus().IsMachineConnected()))
                        mainGUIGlobals::useDemoModeLiveLoad = !mainGUIGlobals::useDemoModeLiveLoad;
                    if (ImGui::MenuItem("Live extension", nullptr, mainGUIGlobals::useDemoModeLiveExtension, LR10KAppGlobals::MachineStatus().IsMachineConnected()))
                        mainGUIGlobals::useDemoModeLiveExtension = !mainGUIGlobals::useDemoModeLiveExtension;

                    ImGui::EndMenu();
                }

                ImGui::PopItemFlag();

                // ImGUI/ImPlot panels
                ImGui::MenuItem("ImGui/ImPlot", nullptr, show_demo_window);

                ImGui::EndMenu();
            }

            // -----------------------------------------------------------------
            // ------------------------ View hotkey menu -----------------------
            // -----------------------------------------------------------------

            // Add spacing/separators for grouping
            ImGui::Separator();

            // ----------------------------------------------
            // View the LR 10K status for sending live data
            // ----------------------------------------------
            std::string strL = "LR 10K Data Feedback: ";

            // Calc text size
            std::string strL2 = strL;
            strL2.append(LR10KAppGlobals::MachineStatus().Get().LiveText());
            ImVec2 stLSize = ImGui::CalcTextSize(strL2.c_str());

            // Float right
            ImGui::SameLine(ImGui::GetWindowWidth() - 20 - stLSize.x);
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), strL.c_str());
            ImGui::SameLine(0, 0);
            ImGui::Text(LR10KAppGlobals::MachineStatus().Get().LiveText());

            // ------------------------
            // View the LR 10K status
            // ------------------------
            std::string strS = "LR 10K Status: ";

            // Sometimes a weird char string appears when going fast up/down. This prevents it (╠╠╠╠╠╠╠╠╠╠╠╠╠╠╠╠lÆÒe¸)
            auto areCharactersValid = [](const std::string& input, char validMin, char validMax) -> bool {
                for (char ch : input) {
                    if (ch < validMin || ch > validMax) {
                        return false; // Character is not in the valid range
                    }
                }
                return true; // All characters are valid
            };

            // (The GUI thread used to wait on a condition variable here every frame)
            const char* m = LR10KAppGlobals::MachineStatus().Status();
            const char* statusText = areCharactersValid(m, ' ', '~') ? m : "...";

            // Calc text size
            std::string strS2 = strS;
            strS2.append(statusText);
            ImVec2 strSSize = ImGui::CalcTextSize(strS2.c_str());

            // Float right
            ImGui::SameLine(ImGui::GetWindowWidth() - 20 - stLSize.x - strSSize.x - 25);
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), strS.c_str());
            ImGui::SameLine(0, 0);
            ImGui::Text(statusText);

            // --------------------------------------
            // View the LR 10K Warning/Error Status
            // --------------------------------------
            std::string strWE = "LR 10K Warning/Error: ";

            // Calc text size
            std::string strWE2 = strWE;
            strWE2.append(LR10KAppGlobals::MachineStatus().WarnError());
            ImVec2 strWESize = ImGui::CalcTextSize(strWE2.c_str());

            // Float right
            ImGui::SameLine(ImGui::GetWindowWidth() - 20 - stLSize.x - strSSize.x - 25 - strWESize.x - 25);
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), strWE.c_str());
            ImGui::SameLine(0, 0);
            ImGui::Text(LR10KAppGlobals::MachineStatus().WarnError());

            // ------------------------
            // View the COM status
            // ------------------------
            std::string strC = "COM Status: ";

            // Calc text size
            std::string strC2 = strC;
            if (LR10KAppGlobals::MachineStatus().ComPort() == -1)
            {
                strC2.append("Not connected");
            }
            else
            {
                strC2.append("COM");
                strC2.append(std::to_string(LR10KAppGlobals::MachineStatus().ComPort()));
            }
            ImVec2 strCSize = ImGui::CalcTextSize(strC2.c_str());

            // Float right
            ImGui::SameLine(ImGui::GetWindowWidth() - 20 - stLSize.x - strSSize.x - 25 - strWESize.x - 25 - strCSize.x - 25);
            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), strC.c_str());
            ImGui::SameLine(0, 0);
            if (LR10KAppGlobals::MachineStatus().ComPort() == -1)
                ImGui::Text("Not connected");
            else
                ImGui::Text("COM%d", LR10KAppGlobals::MachineStatus().ComPort());

            ImGui::EndMainMenuBar();
        }
    }

    if (TabControl::allTabTestData.size() > 0)
    {
        // Menu "Exit application" or the window's X button / Alt+F4 (see WM_CLOSE in main.cpp):
        // asks first if a test is unsaved, otherwise closes right away
        DockingApps::mainFileSystem.PromptUserToCloseTabBeforeSaving("Exit the application?", mainGUIGlobals::openPopupCloseApp, &mainGUIGlobals::done);
        mainGUIGlobals::openPopupCloseApp = false;
        mainGUIGlobals::forcePopupCloseApp = false;
    }
    else if (mainGUIGlobals::openPopupCloseApp)
    {
        // No tests open: nothing to lose (before, "Exit application" did nothing in this case)
        mainGUIGlobals::openPopupCloseApp = false;
        mainGUIGlobals::done = true;
    }

    // Create the tab menu system.
    DockingApps::mainTabSystem.CreateTabMenuSystem(tabData);

    // Create a dockspace within this window
    ImGuiID dockspace_id = ImGui::GetID("Tabulate");
    if (AppLayout::rebuildRequested)
    {
        // First start, "Default settings & setup", or a new default layout (AppLayout::kVersion)
        DefaultLayout::Build(dockspace_id, ImGui::GetContentRegionAvail(), main_scale);
        // The default layout has Settings (with the Calculator as a tab) on the right and the Console at the bottom:
        // show them, otherwise their places stay empty and the graph and side panel fill the window
        g_WindowStates.show_settings = true;
        g_WindowStates.show_console = true;
        AppLayout::rebuildRequested = false;
        DockingApps::mainFileSystem.SaveApplicationSettings(); // Remembers the layout version
    }
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode | ImGuiDockNodeFlags_AutoHideTabBar);

    // Wait to draw until tabData is made
    if (tabData != nullptr) ImGui::End();
}

void AppMain::SaveApplicationSettingsManualCheck(bool* original_pointer, bool* toggler)
{
    // Save settings when a change has occured, so it doesn't save a billion times per second
    if (*toggler != *original_pointer)
    {
        // Change the value of the pointer
        *toggler = *original_pointer;
        DockingApps::mainFileSystem.SaveApplicationSettings();
    }
}

// -----------------------------------------------------------------------------
// ---------------------------------- Widgets ----------------------------------
// -----------------------------------------------------------------------------

//! Text above the camera image (string literals only: written by the camera thread, read by the GUI)
static std::atomic<const char*> live_camera_feed_text{ "Live Camera Feed" };

namespace {
    //! Opens a video file for a recording. Returns false (and logs once) if it cannot be opened.
    bool OpenRecordingWriter(cv::VideoWriter& writer, const std::string& path, double fps, cv::Size size, const char* what)
    {
        if (path.empty())
            return false;
        writer.open(path, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), fps, size, true);
        if (!writer.isOpened())
        {
            DockingApps::console.AddLog("[error] Could not open the %s video file %s (codec mp4v). The test is not recorded.", what, path.c_str());
            return false;
        }
        DockingApps::console.AddLog("Recording the %s video to %s (%.0f frames per second, as the camera gives them)", what, path.c_str(), fps);
        return true;
    }
}

//! The HSV ranges in the settings (read by the camera thread and the GUI)
static MarkerColourPick::HsvRange CurrentMarkerRange()
{
    return MarkerColourPick::HsvRange{ g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max,
        g_Extensiometer.settings.s_min, g_Extensiometer.settings.s_max, g_Extensiometer.settings.v_min, g_Extensiometer.settings.v_max };
}

void ExtensiometerWorkerThread()
{
    // =========================================================
    // 1. SETUP CAMERA & OPTIMIZATIONS
    // =========================================================
    cv::VideoCapture cap(g_Extensiometer.camera_index.load(), cv::CAP_DSHOW); // Try external first cv::CAP_DSHOW is the "leagacy" doesn't support AI
    if (!cap.isOpened())
    {
        g_Extensiometer.camera_index = 0;
        cap.open(g_Extensiometer.camera_index.load(), cv::CAP_DSHOW); // Fallback to internal
    }

    // The same settings for every camera (after a camera switch only the exposure used to be set again)
    auto configureCamera = [](cv::VideoCapture& camera) {
        if (!camera.isOpened())
            return;
        // The resolution chosen in the settings (the driver picks the closest it has). Large frames are searched
        // at a smaller size, so this costs little extra work (CameraResolution.h).
        const CameraResolution::Option wanted = CameraResolution::kOptions[CameraResolution::ClampIndex(g_Extensiometer.resolution_index.load())];
        if (wanted.width > CameraResolution::kCompressedAboveWidth)
            camera.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G')); // Before the size (DirectShow)
        camera.set(cv::CAP_PROP_FRAME_WIDTH, wanted.width);
        camera.set(cv::CAP_PROP_FRAME_HEIGHT, wanted.height);
        g_Extensiometer.actual_width = (int)camera.get(cv::CAP_PROP_FRAME_WIDTH);
        g_Extensiometer.actual_height = (int)camera.get(cv::CAP_PROP_FRAME_HEIGHT);
        if (g_Extensiometer.actual_width != wanted.width || g_Extensiometer.actual_height != wanted.height)
            DockingApps::console.AddLog("[warning] Extensometer: asked the camera for %d x %d, it gives %d x %d.",
                wanted.width, wanted.height, g_Extensiometer.actual_width.load(), g_Extensiometer.actual_height.load());

        camera.set(cv::CAP_PROP_AUTOFOCUS, 0);
        camera.set(cv::CAP_PROP_AUTO_EXPOSURE, (double)g_Extensiometer.settings.CAP_PROP_AUTO_EXPOSURE); // Turn off Auto

        // Automatic white balance off: it shifts the colours when the light changes (a person walking past, the
        // sun), so the markers' hue drifts out of the colour range and they are lost
        if (!camera.set(cv::CAP_PROP_AUTO_WB, 0))
            DockingApps::console.AddLog("[warning] Extensometer: this camera does not let the software turn off its automatic white balance.\n If markers are lost when the light changes, turn it off in the camera's own settings.");
    };
    configureCamera(cap);

    // Local variables for processing
    cv::Mat frame, frame_display, frame_recorded;
    ExtensometerFilter filter; // Distance smoothing in seconds, not per frame (ExtensometerFilter.h)
    NoiseMeter noiseMeter;     // Pixel noise of the raw distance, shown next to the dead-band slider
    double wholePixelShare = 0.0; // Share of frames with a whole-pixel (fallback) marker centre
    ExtensometerTracking::Markers lastMarkers;  // Markers in the last good frame (to follow them past extra blobs)
    ExtensometerTracking::JumpGate jumpGate;    // Ignores single-frame jumps of the distance (bad lighting)
    double lastAcceptedPx = 0.0;                // Distance in the last accepted frame

    // Recording state (this thread only)
    bool recordingOpenTried = false; // Open the files once per recording (a failed open used to be retried and logged every frame)
    // The video keeps real time: each frame is written as often as needed (CameraResolution.h, RecordingClock)
    CameraResolution::RecordingClock recordingClock;
    bool wroteLastFrame = false;
    auto recordingStart = std::chrono::steady_clock::now();

    // Timer for throttling UI uploads, and the time between frames for the filter
    auto lastUploadTime = std::chrono::steady_clock::now();
    auto lastFrameTime = std::chrono::steady_clock::now();
    double measuredFps = 0.0;

    // Markers lost: the test is paused only when they stay lost this long. (A single frame without exactly two
    // markers, e.g. a reflection or a flicker, used to pause the test at once.)
    constexpr double kLostMarkersPauseAfterS = 0.5;
    // Recording during a pause: this long after the test was paused, then no frames until it continues
    constexpr double kRecordAfterPauseS = 3.0;
    bool testWasRunning = false;
    auto pausedSince = std::chrono::steady_clock::now();
    bool markersMissing = false;
    auto markersMissingSince = std::chrono::steady_clock::now();

    // =========================================================
    // 2. PROCESSING LOOP
    // =========================================================
    while (!g_CV_stopFlag)
    {
        // HANDLE HARDWARE SWITCH REQUEST
        if (g_Extensiometer.request_cam_switch)
        {
            cap.release();
            std::this_thread::sleep_for(std::chrono::milliseconds(1000)); // Brief pause for hardware

            cap.open(g_Extensiometer.camera_index.load(), cv::CAP_DSHOW);
            configureCamera(cap);

            g_Extensiometer.request_cam_switch = false;
            g_Extensiometer.initialized = false; // Reset the gauge length for the new view
        }

        if (!cap.isOpened()) {
            g_Extensiometer.is_connected = false; // Update status
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            continue;
        }

        // Blocks until the camera has the next frame (this paces the loop; no extra sleep, which only added lag)
        cap >> frame;
        if (frame.empty()) {
            g_Extensiometer.is_connected = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            continue;
        }

        g_Extensiometer.is_connected = true;
        g_Extensiometer.actual_width = frame.cols; // What the camera really gives (shown in the settings)
        g_Extensiometer.actual_height = frame.rows;
        const auto frameTime = std::chrono::steady_clock::now();

        // The working copy: frames wider than 1280 px are searched, shown and recorded (overlay) at 1280 px, so
        // 4K costs about as much as before; the marker centres are measured in the full frame (CameraResolution.h)
        const double scale = CameraResolution::WorkScale(frame.cols);
        cv::Mat work;
        if (scale > 1.0)
            cv::resize(frame, work, cv::Size(), 1.0 / scale, 1.0 / scale, cv::INTER_AREA);
        else
            work = frame;
        const double dtS = std::chrono::duration<double>(frameTime - lastFrameTime).count();
        lastFrameTime = frameTime;
        if (dtS > 0.0 && dtS < 2.0) // Frames per second as measured here (shows whether a resolution is too slow)
        {
            measuredFps = measuredFps > 0.0 ? 0.9 * measuredFps + 0.1 / dtS : 1.0 / dtS;
            g_Extensiometer.actual_fps = (float)measuredFps;
        }

        // --- Eyedropper: the colour around the clicked point, from the full-resolution frame (no overlay) ---
        if (g_Extensiometer.pick_requested.exchange(false) && !frame.empty())
        {
            const int radius = MarkerColourPick::SampleRadius(frame.cols);
            const int cx = std::clamp((int)std::lround(g_Extensiometer.pick_x.load() * frame.cols), 0, frame.cols - 1);
            const int cy = std::clamp((int)std::lround(g_Extensiometer.pick_y.load() * frame.rows), 0, frame.rows - 1);
            const cv::Rect area = cv::Rect(cx - radius, cy - radius, 2 * radius + 1, 2 * radius + 1) & cv::Rect(0, 0, frame.cols, frame.rows);
            cv::Mat patchHsv;
            cv::cvtColor(frame(area), patchHsv, cv::COLOR_BGR2HSV);
            if (!patchHsv.isContinuous()) patchHsv = patchHsv.clone();
            const MarkerColourPick::Result picked = MarkerColourPick::FromPixels(patchHsv.data, patchHsv.rows * patchHsv.cols);
            g_Extensiometer.pick_h = picked.h;
            g_Extensiometer.pick_s = picked.s;
            g_Extensiometer.pick_v = picked.v;
            g_Extensiometer.pick_ok = picked.ok;
            g_Extensiometer.pick_ready = true;
        }

        // --- 1. RECORDING: open/close the files, raw video ---
        const bool recording = g_Extensiometer.is_recording;
        // While the test is paused, frames are written for a few seconds more (a break that paused the test is
        // in the video), then not until the test continues. (The video used to go on for the whole pause.)
        const bool testRunningNow = g_Extensiometer.test_running;
        if (testWasRunning && !testRunningNow)
            pausedSince = frameTime;
        testWasRunning = testRunningNow;
        const bool writeFrames = recording && (testRunningNow || std::chrono::duration<double>(frameTime - pausedSince).count() < kRecordAfterPauseS);
        int frameCopies = 0; // How many times this frame goes into the videos (set below when recording)
        if (!recording)
        {
            if (g_Extensiometer.video_writer_raw.isOpened()) g_Extensiometer.video_writer_raw.release();
            if (g_Extensiometer.video_writer_overlay.isOpened()) g_Extensiometer.video_writer_overlay.release();
            recordingOpenTried = false;
        }
        else
        {
            if (!recordingOpenTried)
            {
                recordingOpenTried = true;
                std::string rawPath, overlayPath;
                {
                    std::lock_guard<std::mutex> lock(g_Extensiometer.recording_mutex);
                    rawPath = g_Extensiometer.video_save_path_raw;
                    overlayPath = g_Extensiometer.video_save_path;
                }
                // The measured frame rate: the reported one (often 30) can be several times what a webcam
                // really gives, and the video then played that much too fast
                const double fps = CameraResolution::RecordingFps(measuredFps, cap.get(cv::CAP_PROP_FPS));
                recordingClock = CameraResolution::RecordingClock(fps);
                wroteLastFrame = false;
                int rawWidth = 0, rawHeight = 0;
                CameraResolution::RawRecordingSize(frame.cols, frame.rows, rawWidth, rawHeight);
                OpenRecordingWriter(g_Extensiometer.video_writer_raw, rawPath, fps, cv::Size(rawWidth, rawHeight), "raw");
                OpenRecordingWriter(g_Extensiometer.video_writer_overlay, overlayPath, fps, work.size(), "overlay");
                g_Extensiometer.recording_frame_count = 0;
                recordingStart = frameTime;
            }

            if (writeFrames)
                frameCopies = recordingClock.Next(wroteLastFrame ? dtS : 0.0); // A pause is not filled
            wroteLastFrame = writeFrames;

            if (frameCopies > 0 && g_Extensiometer.video_writer_raw.isOpened())
            {
                // The time stamp goes on a copy. It used to be drawn into the frame before the markers were
                // searched: the black box (bottom 25 px, x 5..360) hid a marker low in the image while recording.
                const double elapsed = std::chrono::duration<double>(frameTime - recordingStart).count();
                char telemetry[128];
                const char* rec_blink = (int(elapsed * 2) % 2 == 0) ? "REC" : "   ";
                snprintf(telemetry, sizeof(telemetry), "[%s] T+%.2fs | Frame: %05d | Strain: %.2f%%",
                    rec_blink, elapsed, g_Extensiometer.recording_frame_count, g_Extensiometer.results.strain_percentage.load());

                // At most 1920 px wide: writing 4K video would slow the camera loop down
                int rawWidth = 0, rawHeight = 0;
                CameraResolution::RawRecordingSize(frame.cols, frame.rows, rawWidth, rawHeight);
                if (rawWidth != frame.cols)
                    cv::resize(frame, frame_recorded, cv::Size(rawWidth, rawHeight), 0, 0, cv::INTER_AREA);
                else
                    frame.copyTo(frame_recorded);
                int y_pos = frame_recorded.rows - 10;
                cv::rectangle(frame_recorded, cv::Point(5, y_pos - 15), cv::Point(360, y_pos + 5), cv::Scalar(0, 0, 0), -1);
                cv::putText(frame_recorded, telemetry, cv::Point(10, y_pos),
                    cv::FONT_HERSHEY_SIMPLEX, 0.45, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
                for (int copy = 0; copy < frameCopies; ++copy)
                    g_Extensiometer.video_writer_raw.write(frame_recorded);
            }
            if (writeFrames)
                g_Extensiometer.recording_frame_count++;
        }

        // --- 2. PREPARE DISPLAY FRAME & DIMMING (working size) ---
        work.copyTo(frame_display);

        int margin = 0; // In working pixels
        if (g_Extensiometer.restrictive_area > 0.001f) {
            margin = (int)(work.cols * g_Extensiometer.restrictive_area);
            if (margin >= work.cols / 2) margin = 0; // Safety fallback
        }

        // Draw restrictive visual dimming
        if (margin > 0)
        {
            cv::Mat roiLeft = frame_display(cv::Rect(0, 0, margin, work.rows));
            cv::Mat roiRight = frame_display(cv::Rect(work.cols - margin, 0, margin, work.rows));

            roiLeft.convertTo(roiLeft, -1, 0.5, 0);   // Darken Left by 50%
            roiRight.convertTo(roiRight, -1, 0.5, 0); // Darken Right by 50%

            cv::Scalar lineColor(255, 255, 0); // Cyan
            int thickness = 2;
            int dashLen = 20, gapLen = 15;

            for (int y = 0; y < work.rows; y += (dashLen + gapLen)) {
                cv::line(frame_display, cv::Point(margin, y), cv::Point(margin, std::min(y + dashLen, work.rows)), lineColor, thickness);
                cv::line(frame_display, cv::Point(work.cols - margin, y), cv::Point(work.cols - margin, std::min(y + dashLen, work.rows)), lineColor, thickness);
            }
        }

        // =========================================================
        // 3. IMAGE PROCESSING (TRUE R.O.I. OPTIMIZATION)
        // =========================================================
        cv::Mat full_mask = cv::Mat::zeros(work.size(), CV_8UC1); // Black mask for the UI (working size)
        std::vector<cv::Point2f> centers; // Full-resolution pixels
        int wholePixelCentres = 0;        // Blobs whose sub-pixel centre failed (the whole-pixel fallback was used)

        if (margin < work.cols / 2)
        {
            cv::Rect active_roi(margin, 0, work.cols - (2 * margin), work.rows);

            // Only the part between the restricted sides is searched. (Blurred into its own image: the frame itself
            // is used again below for the centres, and must not be blurred twice.)
            cv::Mat cropped_frame, cropped_hsv, cropped_mask;
            cv::GaussianBlur(work(active_roi), cropped_frame, cv::Size(5, 5), 0);
            cv::cvtColor(cropped_frame, cropped_hsv, cv::COLOR_BGR2HSV);

            // A hue range with h_min > h_max wraps around (reds: e.g. 168..12): then two parts, combined
            {
                const MarkerColourPick::HueParts hue = MarkerColourPick::MaskHueParts(g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max);
                const int sMin = g_Extensiometer.settings.s_min, sMax = g_Extensiometer.settings.s_max;
                const int vMin = g_Extensiometer.settings.v_min, vMax = g_Extensiometer.settings.v_max;
                cv::inRange(cropped_hsv, cv::Scalar(hue.lo[0], sMin, vMin), cv::Scalar(hue.hi[0], sMax, vMax), cropped_mask);
                if (hue.count == 2)
                {
                    cv::Mat second;
                    cv::inRange(cropped_hsv, cv::Scalar(hue.lo[1], sMin, vMin), cv::Scalar(hue.hi[1], sMax, vMax), second);
                    cv::bitwise_or(cropped_mask, second, cropped_mask);
                }
            }

            cv::erode(cropped_mask, cropped_mask, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3)));
            cv::dilate(cropped_mask, cropped_mask, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(8, 8)));

            // Paste the calculated cropped mask back into the full-size mask for the UI
            cropped_mask.copyTo(full_mask(active_roi));

            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(cropped_mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

            // The marker colour for the sub-pixel centres
            ExtensometerCentroid::Options centreOptions;
            centreOptions.hMin = g_Extensiometer.settings.h_min;
            centreOptions.hMax = g_Extensiometer.settings.h_max;
            // White and black markers have no colour: weighted by whiteness / darkness (the White and Black buttons)
            switch (MarkerColourPick::KindOf(CurrentMarkerRange()))
            {
            case MarkerColourPick::MarkerKind::White: centreOptions.target = ExtensometerCentroid::Target::White; break;
            case MarkerColourPick::MarkerKind::Black: centreOptions.target = ExtensometerCentroid::Target::Black; break;
            default: break;
            }

            // Many blobs (a specimen that shattered, or a mask that finds the background): no valid frame anyway
            // (exactly two markers are needed), so the plain centres only: the sub-pixel centre of hundreds of
            // blobs per frame made the camera thread, and the whole app, slow.
            constexpr int kMaxSubPixelBlobs = 12;
            const bool subPixel = std::count_if(contours.begin(), contours.end(),
                [](const std::vector<cv::Point>& c) { return cv::contourArea(c) > 50; }) <= kMaxSubPixelBlobs;

            for (const auto& c : contours) {
                if (cv::contourArea(c) > 50) {
                    // Sub-pixel centre from the colour image, at full resolution (ExtensometerCentroid.h): each pixel
                    // weighted by how much of it is marker, in a small rectangle around the blob. The mask only finds
                    // the blobs: its outline's centre (the old way) is rounded to about whole pixels and moved by the
                    // mask growing (dilate). It is the fallback.
                    const cv::Rect box = cv::boundingRect(c);
                    const int pad = 3; // The rectangle's border must be background
                    const CameraResolution::Rect area = CameraResolution::ToFullResolution(
                        CameraResolution::Rect{ box.x + margin, box.y, box.width, box.height }, scale, pad, frame.cols, frame.rows);
                    if (subPixel && area.width >= 3 && area.height >= 3)
                    {
                        const cv::Rect search(area.x, area.y, area.width, area.height);
                        cv::Mat patch, patchHsv;
                        cv::GaussianBlur(frame(search), patch, cv::Size(5, 5), 0);
                        cv::cvtColor(patch, patchHsv, cv::COLOR_BGR2HSV);

                        // This blob only (not a neighbour in the rectangle): its outline, at full resolution
                        std::vector<cv::Point> outline;
                        outline.reserve(c.size());
                        for (const cv::Point& p : c)
                            outline.push_back(cv::Point((int)std::lround(CameraResolution::WorkToFull(p.x + margin, scale)) - search.x,
                                                        (int)std::lround(CameraResolution::WorkToFull(p.y, scale)) - search.y));
                        cv::Mat blobMask = cv::Mat::zeros(search.size(), CV_8UC1);
                        cv::drawContours(blobMask, std::vector<std::vector<cv::Point>>{ outline }, 0, cv::Scalar(255), cv::FILLED);

                        const ExtensometerCentroid::Centre centre = ExtensometerCentroid::WeightedCentre(
                            patchHsv.data, (int)patchHsv.step, patchHsv.cols, patchHsv.rows,
                            blobMask.data, (int)blobMask.step, ExtensometerCentroid::Rect{ 0, 0, patchHsv.cols, patchHsv.rows }, centreOptions);
                        if (centre.ok)
                        {
                            centers.push_back(cv::Point2f((float)(centre.x + search.x), (float)(centre.y + search.y)));
                            continue;
                        }
                    }
                    cv::Moments m = cv::moments(c);
                    ++wholePixelCentres;
                    if (m.m00 != 0)
                        centers.push_back(cv::Point2f((float)CameraResolution::WorkToFull(m.m10 / m.m00 + margin, scale),
                                                      (float)CameraResolution::WorkToFull(m.m01 / m.m00, scale)));
                }
            }
        }

        // =========================================================
        // 4. PHYSICS & DRAW MARKERS
        // =========================================================
        // The two markers: exactly two blobs, or the two closest to the last positions when there are extra
        // blobs (a reflection used to make the frame count as lost) (ExtensometerTracking.h)
        std::vector<ExtensometerTracking::Point> blobs;
        blobs.reserve(centers.size());
        for (const cv::Point2f& c : centers)
            blobs.push_back({ c.x, c.y });
        const ExtensometerTracking::Markers markers = ExtensometerTracking::PickMarkers(blobs, lastMarkers, CameraResolution::MaxMarkerMovePx(frame.cols));
        g_Extensiometer.blobs_found = (int)centers.size();
        g_Extensiometer.markers_found = markers.found ? 2 : (int)centers.size();

        if (markers.found) {
            live_camera_feed_text = "Live Camera Feed";
            markersMissing = false;
            lastMarkers = markers;

            const cv::Point2f p1((float)markers.upper.x, (float)markers.upper.y);
            const cv::Point2f p2((float)markers.lower.x, (float)markers.lower.y);

            // Distance between the markers, smoothed (time constant in seconds; dead-band against pixel noise).
            // A distance that jumps by more than 2 % of L0 in one frame (e.g. a half-lit marker) is ignored unless
            // it stays for 4 frames (fracture). After lost frames the smoothing catches up gradually.
            const double currentRawDist = cv::norm(p1 - p2);
            filter.SetTimeConstant(g_Extensiometer.smoothing_time_s.load());
            filter.SetDeadband(g_Extensiometer.deadband_px.load());
            noiseMeter.Add(currentRawDist);
            g_Extensiometer.noise_px = noiseMeter.Ready() ? (float)noiseMeter.NoisePx() : 0.0f;
            // Share of frames where a centre fell back to whole pixels (~2 s average): switching between the two
            // methods makes the distance jump by pixels, which shows as a high measured noise
            wholePixelShare += 0.05 * ((wholePixelCentres > 0 ? 1.0 : 0.0) - wholePixelShare);
            g_Extensiometer.whole_pixel_share = (float)wholePixelShare;
            if (!g_Extensiometer.initialized || g_Extensiometer.reset_requested) {
                filter.Reset(currentRawDist);
                jumpGate.Reset();
                lastAcceptedPx = currentRawDist;
                g_Extensiometer.initialized = true;
                g_Extensiometer.reset_requested = false;
            }
            else if (jumpGate.Accept(currentRawDist, lastAcceptedPx, filter.InitialPx())) {
                filter.Update(currentRawDist, dtS);
                lastAcceptedPx = currentRawDist;
            }
            g_Extensiometer.initial_dist_px = filter.InitialPx();

            // The running test's own gauge length (the global value before a test is started), set by the GUI thread
            const double PHYSICAL_L0_MM = g_Extensiometer.gauge_length_mm.load();
            const double strain = filter.Strain();
            g_Extensiometer.results.travel_mm = (float)(strain * PHYSICAL_L0_MM);
            g_Extensiometer.results.strain_percentage = (float)(strain * 100.0);

            // Drawn on the camera view (working size)
            const cv::Point2f d1((float)CameraResolution::FullToWork(p1.x, scale), (float)CameraResolution::FullToWork(p1.y, scale));
            const cv::Point2f d2((float)CameraResolution::FullToWork(p2.x, scale), (float)CameraResolution::FullToWork(p2.y, scale));
            cv::line(frame_display, d1, d2, cv::Scalar(0, 255, 0), 2);
            cv::circle(frame_display, d1, 5, cv::Scalar(0, 0, 255), -1);
            cv::circle(frame_display, d2, 5, cv::Scalar(0, 0, 255), -1);
        }
        else {
            live_camera_feed_text = centers.empty() ? "Live Camera Feed (Searching for markers...)"
                : (centers.size() == 1 ? "Live Camera Feed (Only 1 marker found)"
                                       : "Live Camera Feed (More than 2 markers found: check the colour settings / restrict sides)");
            if (!markersMissing)
            {
                noiseMeter.Reset(); // The next distance is not one frame after the last one
                markersMissing = true;
                markersMissingSince = frameTime;
            }
            const double missingS = std::chrono::duration<double>(frameTime - markersMissingSince).count();
            if (LR10KAppGlobals::opticalSourceAsExtensiometer && g_Extensiometer.test_running && missingS >= kLostMarkersPauseAfterS)
                g_Extensiometer.lostMarkerDetectedlost_tracking = true;
        }

        // --- OVERLAY VIDEO ---
        if (frameCopies > 0 && g_Extensiometer.video_writer_overlay.isOpened())
            for (int copy = 0; copy < frameCopies; ++copy)
                g_Extensiometer.video_writer_overlay.write(frame_display);

        // =========================================================
        // 5. UPLOAD TO GUI (THROTTLED & MUTEX-SAFE)
        // =========================================================
        // Only when the window shows the images, at most ~20 times/s (the conversions used to run for every frame)
        if (g_Extensiometer.window_visible
            && std::chrono::duration_cast<std::chrono::milliseconds>(frameTime - lastUploadTime).count() > 50)
        {
            cv::Mat tempCameraRGBA, tempMaskRGBA;
            cv::cvtColor(frame_display, tempCameraRGBA, cv::COLOR_BGR2RGBA);
            cv::cvtColor(full_mask, tempMaskRGBA, cv::COLOR_GRAY2RGBA);

            // Only lock for the split-second memory copy
            std::lock_guard<std::mutex> lock(g_CV_frameMutex);
            g_sharedCameraFrame = std::move(tempCameraRGBA); // Handed over, no copy (the GUI takes it out)
            g_sharedMaskFrame = std::move(tempMaskRGBA);
            g_hasNewFrame = true;

            lastUploadTime = frameTime;
        }
    }

    if (g_Extensiometer.video_writer_raw.isOpened()) g_Extensiometer.video_writer_raw.release();
    if (g_Extensiometer.video_writer_overlay.isOpened()) g_Extensiometer.video_writer_overlay.release();
    cap.release();
}

//! The eyedropper is on: the next click on the camera image picks the marker colour (GUI thread only)
static bool g_PickingMarkerColour = false;

//! Sets the HSV ranges (the White / Black buttons, the eyedropper)
static void SetMarkerRange(const MarkerColourPick::HsvRange& r)
{
    g_Extensiometer.settings.h_min = r.hMin; g_Extensiometer.settings.h_max = r.hMax;
    g_Extensiometer.settings.s_min = r.sMin; g_Extensiometer.settings.s_max = r.sMax;
    g_Extensiometer.settings.v_min = r.vMin; g_Extensiometer.settings.v_max = r.vMax;
}

void SetExtensiometerTargetColor(float* color, bool reset = false)
{
    if (reset)
    {
        // Reset to the prototype defaults (Neon Green)
        g_Extensiometer.settings.h_min = 25;
        g_Extensiometer.settings.h_max = 85;
        g_Extensiometer.settings.s_min = 60;
        g_Extensiometer.settings.s_max = 255;
        g_Extensiometer.settings.v_min = 50;
        g_Extensiometer.settings.v_max = 255;
    }

    // Need to set it, since the color variable is static. (The hue's middle on the circle: a red range such as
    // 168..12 wraps around, its middle is 0, not 90.)
    float h_avg = (float)MarkerColourPick::HueCentre(g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max);
    float s_avg = (g_Extensiometer.settings.s_min + g_Extensiometer.settings.s_max) / 2.0f;
    float v_avg = (g_Extensiometer.settings.v_min + g_Extensiometer.settings.v_max) / 2.0f;

    float r, g, b;
    ImGui::ColorConvertHSVtoRGB(h_avg / 180.0f, s_avg / 255.0f, v_avg / 255.0f, r, g, b);
    // White and black ranges show as white and black (their middle would be a grey with a random hue)
    switch (MarkerColourPick::KindOf(CurrentMarkerRange()))
    {
    case MarkerColourPick::MarkerKind::White: r = g = b = 1.0f; break;
    case MarkerColourPick::MarkerKind::Black: r = g = b = 0.0f; break;
    default: break;
    }
    color[0] = r; color[1] = g; color[2] = b;

    // Save only when the colour changed. This runs every frame while the settings panel is open, and it used to
    // write the settings file to disk every frame (~60 times per second, on the GUI thread).
    float* saved = LR10KAppGlobals::opticalSourceExtensiometerTargetColor;
    if (saved[0] != color[0] || saved[1] != color[1] || saved[2] != color[2])
    {
        saved[0] = color[0];
        saved[1] = color[1];
        saved[2] = color[2];
        DockingApps::mainFileSystem.SaveApplicationSettings();
    }
}

void AppMainWidgets::ExtensiometerWindowDraw(TabControl::TabTestDataClass* tabData, bool* p_open)
{
    if (tabData == nullptr) return;

    // =========================================================
    // 1. THREAD MANAGEMENT (Background Logic)
    //    Controlled by 'is_active', NOT window visibility
    // =========================================================
    // What the camera thread needs from the test: the gauge length and whether a test runs (on any tab)
    {
        const int testIndex = TabControl::aTestIsStartedOnTabIndexId;
        TabControl::TabTestDataClass* testTab = (testIndex >= 0 && testIndex < (int)TabControl::allTabTestData.size()) ? TabControl::allTabTestData[testIndex] : nullptr;
        const bool testStarted = testTab != nullptr && testTab->test_unfinished_test_started && !testTab->test_finished;
        g_Extensiometer.gauge_length_mm = (float)(testStarted ? testTab->length : LR10KAppGlobals::calc_length);
        g_Extensiometer.test_running = testStarted && testTab->test_running_test;
        g_Extensiometer.window_visible = *p_open;
    }

    if (g_Extensiometer.is_active)
    {
        // Start Thread if not running
        if (g_pThreadCV == nullptr)
        {
            g_CV_stopFlag = false;
            g_pThreadCV = std::make_unique<std::thread>(ExtensiometerWorkerThread);
        }
    }
    else
    {
        // Stop Thread if running
        if (g_pThreadCV != nullptr)
        {
            g_CV_stopFlag = true;
            if (g_pThreadCV->joinable()) g_pThreadCV->join();
            g_pThreadCV = nullptr;
        }
    }

    // =============================================
    // Popups

    // Markers lost while a test runs (set by the camera thread after 0.5 s): pause that test ONCE and ask once.
    // (It used to send "pause" and reopen a non-modal popup every frame the popup was not open: a click anywhere
    // closed it, it opened again at the mouse, the console filled with "Could not pause test", and a held button
    // such as Fast up could miss its release. The flag is taken here, and the camera thread only sets it again
    // while the test runs, so after Continue Test with the markers still lost it pauses and asks once more.)
    {
        static bool askAboutLostMarkers = false;
        const int testIndex = TabControl::aTestIsStartedOnTabIndexId;
        TabControl::TabTestDataClass* testTab = (testIndex >= 0 && testIndex < (int)TabControl::allTabTestData.size()) ? TabControl::allTabTestData[testIndex] : nullptr;
        const bool testStarted = testTab != nullptr && testTab->test_unfinished_test_started && !testTab->test_finished;

        if (g_Extensiometer.lostMarkerDetectedlost_tracking.exchange(false) && testStarted && testTab->test_running_test)
        {
            if (LR10KControlSystem::PauseTest(testTab))
                DockingApps::console.AddLog("[warning] The extensometer lost the two markers: the test is paused.");
            askAboutLostMarkers = true;
        }
        if (askAboutLostMarkers && !ImGui::IsPopupOpen(mainGUIGlobals::popUpID_ExtensiometerLostMarkerUnderTest))
        {
            ImGui::OpenPopup(mainGUIGlobals::popUpID_ExtensiometerLostMarkerUnderTest);
            askAboutLostMarkers = false;
        }

        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(mainGUIGlobals::popUpID_ExtensiometerLostMarkerUnderTest, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("The test is paused: the extensometer lost the two markers.");
            ImGui::Spacing();
            ImGui::BulletText("If the specimen broke (very sudden breaks can make the markers vanish\nbefore the load drops), end the test.");
            ImGui::BulletText("Otherwise open the extensometer view, get both markers tracked again,\nand continue the test (Continue Test, F7).");
            ImGui::Spacing();

            if (ImGui::Button("End test", ImVec2(ImGui::GetFontSize() * 8.0f, 0)) && testStarted)
            {
                LR10KControlSystem::EndTest(testTab);
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemTooltip("Hotkey: F8");
            ImGui::SameLine();
            if (ImGui::Button("Keep paused", ImVec2(ImGui::GetFontSize() * 8.0f, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
                ImGui::CloseCurrentPopup();
            ImGui::SetItemDefaultFocus();

            // Ended or continued some other way (F8 / F7): nothing left to ask
            if (!testStarted || testTab->test_running_test)
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }

    // =============================================

    // =========================================================
    // 2. WINDOW UI (Foreground Logic)
    //    Controlled by '*p_open' (Window Visibility)
    // =========================================================
    if (*p_open)
    {
        // A. Upload Textures (Only needed if we are actually looking at them)
        // Note: We only upload if the camera is active AND we have a new frame.
        if (g_Extensiometer.is_active)
        {
            // Take the images out under the lock, upload them after it. The upload waits for the GPU to finish the
            // copy, and it used to hold the lock all that time, so the camera thread waited for the GUI.
            cv::Mat cameraFrame, maskFrame;
            {
                std::unique_lock<std::mutex> lock(g_CV_frameMutex, std::try_to_lock);
                if (lock.owns_lock() && g_hasNewFrame)
                {
                    cameraFrame = std::move(g_sharedCameraFrame); // The camera thread makes new ones
                    maskFrame = std::move(g_sharedMaskFrame);
                    g_sharedCameraFrame = cv::Mat();
                    g_sharedMaskFrame = cv::Mat();
                    g_hasNewFrame = false;
                }
            }
            if (!cameraFrame.empty()) {
                UpdateTextureFromRawData(g_pd3dDevice, g_pd3dCommandQueue, g_CameraUploadCtx,
                    g_hCpuDescCamera, &g_pResourceCamera,
                    cameraFrame.data, cameraFrame.cols, cameraFrame.rows);
            }
            if (!maskFrame.empty()) {
                UpdateTextureFromRawData(g_pd3dDevice, g_pd3dCommandQueue, g_MaskUploadCtx,
                    g_hCpuDescMask, &g_pResourceMask,
                    maskFrame.data, maskFrame.cols, maskFrame.rows);
            }
        }

        // B. Draw the UI
        ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoCollapse;

        // Set default size/pos only first time
        ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
        {
            // Large enough for the settings column without scrolling (it was 1300 x 715), but never larger than
            // the screen. FirstUseEver: a size the user chose is kept (Once reset it at every start).
            const ImVec2 work = ImGui::GetMainViewport()->WorkSize;
            ImGui::SetNextWindowSize(ImVec2((std::min)(1360.0f, work.x * 0.95f), (std::min)(1000.0f, work.y * 0.92f)), ImGuiCond_FirstUseEver);
        }

        // New ID (was "###Computer Vision Extensiometer"): imgui.ini kept the old 1300 x 715 size, so the larger default
        // above would never be used on a PC that had opened the window before
        if (ImGui::Begin("Computer Vision Extensometer###Computer Vision Extensometer", p_open, window_flags))
        {
            ImGui::BeginDisabled(DockingApps::mainTabSystem.ThisTabIsNotRunningATest());

            // --- MAIN TOGGLE SWITCH ---
            // This is the master switch that allows the camera to run in background
            bool prev_active = g_Extensiometer.is_active;

            ImGui::BeginDisabled(tabData->test_unfinished_test_started);
            if (ImGui::Checkbox("##ActiveSwitch", &g_Extensiometer.is_active))
            {
                if (g_Extensiometer.is_active) LR10KAppGlobals::opticalSourceAsExtensiometer = true;
            }
            ImGui::SameLine();
            ImGui::Text(g_Extensiometer.is_active ? "CAMERA ACTIVE" : "CAMERA OFF");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Keep camera running even if this window is closed.");
            ImGui::EndDisabled();

            ImGui::SameLine(0.0f, 20.0f);
            ImGui::BeginDisabled(!g_Extensiometer.is_active || tabData->test_unfinished_test_started);
            ImGui::Checkbox("Use Optical Ext.", &LR10KAppGlobals::opticalSourceAsExtensiometer);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use the optical extensometer to track extension from the specimen.");
            ImGui::EndDisabled();

            ImGui::SameLine(0.0f, 20.0f);
            if (ImGui::Button("Hide this window"))
                g_WindowStates.show_extensiometer = false;

            ImGui::SameLine(0.0f, 40.0f);

            ImGui::BeginDisabled(
                !LR10KAppGlobals::MachineStatus().IsMachineConnected()
                || tabData->test_finished
                || tabData->test_unfinished_test_started
                || tabData->test_running_test);
            const int zeroColors = ThemeApply::PushButtonColors(CurrentThemePalette(), ThemeApply::ButtonRole::Normal); // Was a fixed colour

            if (ImGui::Button("Set zero point"))
            {
                if (LR10KControlSystem::SetZeroPoint(tabData))
                {
                    PlaySoundEffect("setZeroPoint");
                }
            }
            ImGui::SetItemTooltip("Hotkey: F6\nAlso sets the optical L0, so the extension starts at 0.");
            ImGui::PopStyleColor(zeroColors);
            ImGui::EndDisabled();

            ImGui::SameLine();

            std::string buttonType1Text = "Set Storage Folder";
            if (tabData->current_temp_preSaveLocation != "")
                buttonType1Text = "Start Test";

            ImGui::BeginDisabled(
                tabData->test_finished
                || tabData->test_unfinished_test_started
                || tabData->test_running_test
                || (!LR10KAppGlobals::MachineStatus().IsZeroPointSet() && !mainGUIGlobals::useDemoMode));
            const int folderColors = ThemeApply::PushButtonColors(CurrentThemePalette(), ThemeApply::ButtonRole::Primary); // Was a fixed colour

            if (ImGui::Button(buttonType1Text.c_str()))
            {
                DockingApps::console.ExecCommand(tabData, "start");
            }
            ImGui::SetItemTooltip(tabData->current_temp_preSaveLocation.empty()
                ? "Choose the folder where the test is saved automatically first."
                : "Start the test. Hotkey: F7");
            ImGui::PopStyleColor(folderColors);
            ImGui::EndDisabled();

            // Recording status (Record menu)
            if (g_Extensiometer.is_recording)
                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textError), "REC  Recording this test (also when the markers are not tracked).");
            else if (g_Extensiometer.record_test)
                ImGui::Text("Recording: on. Each test is saved in \"Recordings\" in the storage folder%s",
                    tabData->current_temp_preSaveLocation.empty() ? " (set a storage folder first: File > Specify Storage Folder)." : ".");
            else
                ImGui::TextDisabled("Recording: off (Record > Record tests).");

            ImGui::Separator();

            if (prev_active != g_Extensiometer.is_active) DockingApps::mainFileSystem.SaveApplicationSettings();
            // --------------------------

            // Get the aspect ratio of the actual camera (e.g. 640/480 = 1.33)
                        // You can get this from the shared frame or the upload context
            float aspect = 0.0f;
            if (g_CameraUploadCtx.height > 0)
                aspect = (float)g_CameraUploadCtx.width / (float)g_CameraUploadCtx.height;

            // Default to 4:3 if camera isn't ready yet
            if (aspect == 0.0f) aspect = 4.0f / 3.0f;

            // Menu Bar
            if (ImGui::BeginMenuBar())
            {
                if (ImGui::BeginMenu("Hardware"))
                {
                    // 1. Connection Status Summary
                    if (g_Extensiometer.is_connected) {
                        ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textSuccess), "STATUS: Connected");
                    }
                    else {
                        ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textError), "STATUS: Disconnected");
                    }

                    ImGui::Separator();

                    // 2. Camera Selection
                    for (int i = 0; i < 4; i++)
                    {
                        char label[32];
                        sprintf(label, "Camera %d", i);

                        bool is_selected = (g_Extensiometer.camera_index == i);
                        if (ImGui::MenuItem(label, NULL, is_selected))
                        {
                            if (g_Extensiometer.camera_index != i) {
                                g_Extensiometer.camera_index = i;
                                g_Extensiometer.request_cam_switch = true;
                            }
                        }

                        // Add a small indicator for the active camera
                        if (is_selected && g_Extensiometer.is_active) {
                            const char* cameraText = "Camera 0";
                            ImVec2 textSize = ImGui::CalcTextSize(cameraText);

                            ImGui::SameLine(textSize.x + 20.0f);
                            ImGui::TextDisabled("(Active)");
                        }
                    }

                    ImGui::Separator();

                    // 3. Reconnect Button
                    if (ImGui::MenuItem("Reconnect Current Camera"))
                    {
                        g_Extensiometer.request_cam_switch = true;
                    }

                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("Record")) {
                    // Videos go into "Recordings" inside the test's storage folder (no separate folder to pick)
                    if (ImGui::MenuItem("Record tests", NULL, &g_Extensiometer.record_test))
                        PlaySoundEffect(g_Extensiometer.record_test ? "recordOn" : "recordOff");
                    if (tabData->current_temp_preSaveLocation.empty())
                        ImGui::SetItemTooltip("Records the camera (raw and with markers, .mp4) during each test,\ninto a \"Recordings\" folder inside the storage folder.\nSet the storage folder first: File > Specify Storage Folder.");
                    else
                        ImGui::SetItemTooltip("Records the camera (raw and with markers, .mp4) during each test, into:\n%s",
                            (std::filesystem::path(tabData->current_temp_preSaveLocation) / "Recordings").string().c_str());
                    ImGui::EndMenu();
                }
                if (ImGui::BeginMenu("View")) {
                    ImGui::SeparatorText("CV Mask");
                    ImGui::MenuItem("Mask tabs (binary)", NULL, &g_Extensiometer.show_cvmask);
                    ImGui::MenuItem("Settings", NULL, &g_Extensiometer.show_cvsettings);
                    ImGui::EndMenu();
                }
                ImGui::EndMenuBar();

                // Draws a camera texture as large as fits in the given size, keeping the aspect ratio. While the
                // eyedropper is on ("Pick from image"), a click asks the camera thread for the colour at that point.
                auto drawFitted = [aspect](ImTextureID texture, ImVec2 availSize) {
                    float w = availSize.x;
                    float h = w / aspect;
                    if (h > availSize.y)
                    {
                        h = availSize.y;
                        w = h * aspect;
                    }
                    if (w > 0.0f && h > 0.0f)
                    {
                        ImGui::Image(texture, ImVec2(w, h));
                        if (g_PickingMarkerColour && ImGui::IsItemHovered())
                        {
                            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                            ImGui::SetTooltip("Click the middle of a marker to use its colour.\n(Right-click or Esc: cancel)");
                            const ImVec2 min = ImGui::GetItemRectMin();
                            const ImVec2 mouse = ImGui::GetMousePos();
                            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                            {
                                g_Extensiometer.pick_x = std::clamp((mouse.x - min.x) / w, 0.0f, 1.0f);
                                g_Extensiometer.pick_y = std::clamp((mouse.y - min.y) / h, 0.0f, 1.0f);
                                g_Extensiometer.pick_requested = true;
                                g_PickingMarkerColour = false;
                            }
                        }
                    }
                };
                if (g_PickingMarkerColour && (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
                    g_PickingMarkerColour = false;

                // Left Panel: TRACKING information. (It used to share a 400 px column with the binary mask, which is
                // now a tab next to the camera image.)
                if (g_Extensiometer.is_active && g_pResourceCamera)
                {
                    if (ImGui::BeginChild("Ext.LeftPanel", ImVec2(300, 0), true, ImGuiWindowFlags_MenuBar))
                    {
                        if (ImGui::BeginMenuBar()) { ImGui::Text("Tracking (extension & strain)"); ImGui::EndMenuBar(); }
                        ImGui::PushFont(Extra::fonts.jetbrainsFont);
                        if (g_pResourceCamera != nullptr && g_hGpuDescCamera.ptr != 0) {
                            // Tracking status: green with two markers, red otherwise (the values then stay at the last ones)
                            const int markers = g_Extensiometer.markers_found.load();
                            const bool tracking = markers == 2;
                            const int blobs = g_Extensiometer.blobs_found.load();
                            if (tracking && blobs > 2)
                                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textSuccess), "Tracking: 2 markers (%d other blob%s ignored)", blobs - 2, blobs - 2 == 1 ? "" : "s");
                            else if (tracking)
                                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textSuccess), "Tracking: 2 markers");
                            else
                                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textError), "Tracking lost (%d marker%s found)", markers, markers == 1 ? "" : "s");

                            ImGui::SeparatorText("Current values");
                            const ImVec4 valueColor = tracking ? ThemeApply::Col(CurrentThemePalette().textSuccess) : ThemeApply::Col(CurrentThemePalette().textDim);
                            ImGui::TextColored(valueColor, "Extension: %.3f mm", g_Extensiometer.results.travel_mm.load());
                            ImGui::TextColored(valueColor, "Strain:    %.2f %%", g_Extensiometer.results.strain_percentage.load());

                            // Scale: L0 in pixels and in mm
                            const double l0px = g_Extensiometer.initial_dist_px.load();
                            const double l0mm = g_Extensiometer.gauge_length_mm.load();
                            if (l0px > 0.0 && l0mm > 0.0)
                                ImGui::TextDisabled("L0: %.1f px = %.2f mm\n(%.4f mm per pixel)", l0px, l0mm, l0mm / l0px); // Two lines: it was cut off

                            ImGui::Spacing();
                            ImGui::TextWrapped("Set zero point (or Start Test) also sets L0, so the extension starts at 0. After fracture the values may jump.");
                            if (!tracking || blobs > 2)
                                ImGui::TextWrapped("Tip: even, bright light without reflections; matte markers; lower \"Auto Exposure\" if the image is washed out; use \"Ignore the image sides\" to hide other green objects.");
                        }
                        else {
                            ImGui::Text("Waiting for camera feed...");
                        }
                        ImGui::PopFont();
                    }
                    ImGui::EndChild();
                    ImGui::SameLine();
                }

                if (g_Extensiometer.is_active)
                {
                    // Center Panel: CAMERA view (tabs: camera, mask, both)
                    float rightPanelWidth = g_Extensiometer.show_cvsettings ? 350.0f : 0.0f;
                    float centerWidth = ImGui::GetContentRegionAvail().x - rightPanelWidth - ImGui::GetStyle().ItemSpacing.x;

                    if (ImGui::BeginChild("Ext.CenterPanel", ImVec2(centerWidth, 0), true, ImGuiWindowFlags_MenuBar))
                    {
                        if (ImGui::BeginMenuBar()) { ImGui::TextUnformatted(live_camera_feed_text.load());
                            if (g_Extensiometer.is_recording) { ImGui::SameLine(); ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textError), "  REC"); } ImGui::EndMenuBar(); }

                        ImGui::PushFont(Extra::fonts.jetbrainsFont);

                        if (g_pResourceCamera != nullptr && g_hGpuDescCamera.ptr != 0) {
                            ImGui::Text("Gauge length L0 = distance between the two markers:");
                            ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textError), "Measure it as accurately as possible (e.g. with a caliper)!");
                            ImGui::TextWrapped("The strain comes from the markers alone; extension = strain x L0. "
                                "Check: move e.g. 5 mm and compare with the machine's extension.");
                            ImGui::InputFloat("##Gauge length 2", &LR10KAppGlobals::calc_length, LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_float(LR10KAppGlobals::calc_length), (0.1f), LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_char(LR10KAppGlobals::calc_length), ImGuiInputTextFlags_CharsScientific); ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
                            ImGui::Text("(More material properties in the calculator view.)");
                            ImGui::Spacing();
                            ImGui::PopFont();

                            const bool maskReady = g_pResourceMask != nullptr && g_hGpuDescMask.ptr != 0;
                            if (ImGui::BeginTabBar("ExtCameraViews"))
                            {
                                if (ImGui::BeginTabItem("Camera"))
                                {
                                    drawFitted((ImTextureID)g_hGpuDescCamera.ptr, ImGui::GetContentRegionAvail());
                                    ImGui::EndTabItem();
                                }
                                if (g_Extensiometer.show_cvmask && ImGui::BeginTabItem("Mask (binary)"))
                                {
                                    if (maskReady) drawFitted((ImTextureID)g_hGpuDescMask.ptr, ImGui::GetContentRegionAvail());
                                    else ImGui::Text("Waiting for mask data...");
                                    ImGui::EndTabItem();
                                }
                                if (g_Extensiometer.show_cvmask && ImGui::BeginTabItem("Side by side"))
                                {
                                    // For tuning the colour: the two white dots in the mask should be the markers
                                    ImVec2 avail = ImGui::GetContentRegionAvail();
                                    ImVec2 half(avail.x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f, avail.y);
                                    drawFitted((ImTextureID)g_hGpuDescCamera.ptr, half);
                                    ImGui::SameLine();
                                    if (maskReady) drawFitted((ImTextureID)g_hGpuDescMask.ptr, half);
                                    ImGui::EndTabItem();
                                }
                                ImGui::EndTabBar();
                            }
                            ImGui::PushFont(Extra::fonts.jetbrainsFont);
                        }
                        else {
                            ImGui::Text("Waiting for camera feed...");
                        }
                        ImGui::PopFont();
                    }
                    ImGui::EndChild();
                }

                // Right Panel: SETTINGS
                if (g_Extensiometer.is_active && g_Extensiometer.show_cvsettings)
                {
                    ImGui::SameLine();
                    if (ImGui::BeginChild("Ext.RightPanel", ImVec2(0, 0), true, ImGuiWindowFlags_MenuBar))
                    {
                        if (ImGui::BeginMenuBar()) { ImGui::Text("Settings"); ImGui::EndMenuBar(); }

                        ImGui::PushFont(Extra::fonts.jetbrainsFont);

                        ImGui::SeparatorText("Calibration");
                        ImGui::Text("Detected L0: %.1f px", g_Extensiometer.initial_dist_px.load());

                        ImGui::BeginDisabled(tabData->test_unfinished_test_started);
                        if (ImGui::Button("SET L0 / RESET", ImVec2(-1, 40))) {
                            g_Extensiometer.reset_requested = true;
                        }
                        ImGui::EndDisabled();

                        // Smoothing of the marker distance (ExtensometerFilter.h). Not saved: starts at 0.25 s.
                        {
                            float smoothing = g_Extensiometer.smoothing_time_s.load();
                            ImGui::PushItemWidth(150.0f);
                            if (ImGui::SliderFloat("Smoothing", &smoothing, 0.0f, 2.0f, "%.2f s"))
                                g_Extensiometer.smoothing_time_s = smoothing;
                            ImGui::PopItemWidth();
                            ImGui::SetItemTooltip("How much the extension is smoothed (time constant).\n"
                                "More: a calmer curve, but the extension lags the load by about this time,\n"
                                "which tilts the stress-strain curve and raises the E-modulus.\n"
                                "0.25 s is the default; the old fixed setting was about 1.3 s.");
                        }

                        // Dead-band of the smoothing (ExtensometerFilter.h), with the measured noise. Not saved: starts at 0.05 px.
                        {
                            float deadband = g_Extensiometer.deadband_px.load();
                            ImGui::PushItemWidth(150.0f);
                            if (ImGui::SliderFloat("Dead-band", &deadband, 0.0f, (float)ExtensometerFilter::kMaxDeadbandPx, "%.2f px"))
                                g_Extensiometer.deadband_px = deadband;
                            ImGui::PopItemWidth();
                            ImGui::SetItemTooltip("Changes of the marker distance smaller than this are ignored,\n"
                                "so the extension does not wander while nothing moves.\n"
                                "Smaller: finer strain in the elastic region, but more jitter at rest.\n"
                                "Keep it about 1-2 times the noise shown below. 0.05 px is the default (it was 0.15 px).");
                            const float noise = g_Extensiometer.noise_px.load();
                            const double l0Px = g_Extensiometer.initial_dist_px.load();
                            if (noise > 0.0f)
                                ImGui::TextDisabled("Measured noise: %.3f px\n(%.4f %% strain)", noise, l0Px > 0.0 ? 100.0 * noise / l0Px : 0.0); // Two lines: it was cut off
                            else
                                ImGui::TextDisabled("Measured noise: waiting for 2 markers");
                            const float wholePixel = g_Extensiometer.whole_pixel_share.load();
                            if (noise > 0.0f && wholePixel > 0.02f)
                            {
                                ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textWarning), "Whole-pixel centres in %.0f %% of frames", wholePixel * 100.0f);
                                ImGui::SetItemTooltip("The sub-pixel centre failed for a marker, and the rougher whole-pixel centre was used.\n"
                                    "Switching between the two makes the distance jump. Usual causes: a marker partly hidden\n"
                                    "(by a grip or its shadow), touching the edge of the region of interest, or a colour range\n"
                                    "that also takes in the background next to it.");
                            }
                            ImGui::SetItemTooltip("How much the distance between the markers jumps from frame to frame (1 standard deviation),\n"
                                "measured over the last ~2 s. A steady stretch does not count, shaking and pixel noise do.");
                        }

                        ImGui::SeparatorText("Region of Interest");

                        // Slider from 0% to 47% of the width on each side (cutting 50% would leave 0 pixels)
                        {
                            float percent = g_Extensiometer.restrictive_area * 100.0f;
                            if (ImGui::SliderFloat("##Restrict sides", &percent, 0.0f, 47.0f, "%.0f %% each side"))
                            {
                                g_Extensiometer.restrictive_area = percent / 100.0f;
                                DockingApps::mainFileSystem.SaveApplicationSettings();
                            }
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Part of the image width ignored on the left and right side\n(darkened in the camera view). Use it to hide other green objects.");
                        ImGui::Text("Ignore the image sides");

                        ImGui::Spacing();
                        ImGui::SeparatorText("Camera Properties");

                        // Resolution: higher gives finer strain. Large frames are searched at 1280 px wide and the
                        // markers measured at full resolution, so 4K costs little extra (CameraResolution.h).
                        {
                            const int current = CameraResolution::ClampIndex(g_Extensiometer.resolution_index.load());
                            ImGui::BeginDisabled(tabData->test_unfinished_test_started); // Changing it sets L0 again
                            ImGui::PushItemWidth(190.0f);
                            if (ImGui::BeginCombo("Resolution", CameraResolution::kOptions[current].name))
                            {
                                for (int i = 0; i < CameraResolution::kOptionCount; i++)
                                {
                                    if (ImGui::Selectable(CameraResolution::kOptions[i].name, i == current) && i != current)
                                    {
                                        g_Extensiometer.resolution_index = i;
                                        g_Extensiometer.request_cam_switch = true; // Opens the camera again (and sets L0 again)
                                        DockingApps::mainFileSystem.SaveApplicationSettings();
                                    }
                                    if (i == current)
                                        ImGui::SetItemDefaultFocus();
                                }
                                ImGui::EndCombo();
                            }
                            ImGui::PopItemWidth();
                            ImGui::EndDisabled();
                            ImGui::SetItemTooltip("Higher: more pixels between the markers, so finer strain.\n"
                                "The camera uses the size nearest to this that it has (shown below).\n"
                                "Frames wider than 1280 px are searched at 1280 px and only the markers are measured at\n"
                                "full resolution, so the work stays about the same; the camera view and the overlay\n"
                                "video are 1280 px wide, the raw video at most 1920 px.\n"
                                "Changing it opens the camera again and sets L0 again (not during a test).\n"
                                "Older cameras: choose what they support, e.g. 800 x 600 or 1280 x 720.");

                            if (g_Extensiometer.is_connected && g_Extensiometer.actual_width > 0)
                            {
                                const float fps = g_Extensiometer.actual_fps.load();
                                if (fps > 0.5f)
                                    ImGui::TextDisabled("Camera gives %d x %d, %.0f frames/s", g_Extensiometer.actual_width.load(), g_Extensiometer.actual_height.load(), fps);
                                else
                                    ImGui::TextDisabled("Camera gives %d x %d", g_Extensiometer.actual_width.load(), g_Extensiometer.actual_height.load());
                            }
                        }

                        ImGui::PushItemWidth(150.0f);
                        if (ImGui::SliderFloat("Auto Exposure", &g_Extensiometer.settings.CAP_PROP_AUTO_EXPOSURE, 0.0f, 1.70f, "%.2f"))
                        {
                            g_Extensiometer.request_cam_switch = true;
                            DockingApps::mainFileSystem.SaveApplicationSettings();
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Too high of a value, could reset the exposure.");
                        ImGui::PopItemWidth();

                        ImGui::SeparatorText("Color Segmentation (HSV)");

                        // =========================================================
                        // INTERACTIVE TARGET COLOR PICKER
                        // =========================================================

                        // 1. Calculate current Range Widths (Tolerance)
                        // We preserve these so picking a color doesn't reset your strictness
                        float h_width = (float)MarkerColourPick::HueWidth(g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max); // Wraps for reds
                        float s_width = (float)(g_Extensiometer.settings.s_max - g_Extensiometer.settings.s_min);
                        float v_width = (float)(g_Extensiometer.settings.v_max - g_Extensiometer.settings.v_min);

                        // 2. Calculate current Averages (Centroids)
                        float h_avg = (float)MarkerColourPick::HueCentre(g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max);
                        float s_avg = (g_Extensiometer.settings.s_min + g_Extensiometer.settings.s_max) / 2.0f;
                        float v_avg = (g_Extensiometer.settings.v_min + g_Extensiometer.settings.v_max) / 2.0f;


                        // 3. Convert HSV -> RGB for the Picker
                        float r, g, b;
                        // Note: OpenCV uses H:0-179, S:0-255, V:0-255. ImGui uses 0.0-1.0
                        ImGui::ColorConvertHSVtoRGB(h_avg / 180.0f, s_avg / 255.0f, v_avg / 255.0f, r, g, b);
                        // Load the current saved color from globals (in case it was changed from another tab or something)
                        static float color[3] = { LR10KAppGlobals::opticalSourceExtensiometerTargetColor[0], LR10KAppGlobals::opticalSourceExtensiometerTargetColor[1], LR10KAppGlobals::opticalSourceExtensiometerTargetColor[2] };

                        // 4. Draw the Picker
                        ImGui::Text("Target Color:");
                        ImGui::SameLine(); HelpMarker(
                            "This is the color of which the camera will masks for\n"
                            "Green is the best color for the camera to see\n"
                            "Keep the physical markers perfectly circular!\n"
                            "The camera will try and find two points to measure strain from\n");

                        // If user picks a new color...
                        if (ImGui::ColorEdit3("##TargetColorPicker", color, ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_InputRGB))
                        {
                            // =========================================================

                            // Convert float [0.0f, 1.0f] to integer [0, 255]
                            //int r2 = static_cast<int>(color[0] * 255.0f);
                            //int g2 = static_cast<int>(color[1] * 255.0f);
                            //int b2 = static_cast<int>(color[2] * 255.0f);

                            // Now you can format these integers into a hex string
                            //char hexString[7];
                            //std::sprintf(hexString, "%02X%02X%02X", r2, g2, b2);

                            // =========================================================

                            // 5. Convert New RGB -> HSV
                            float h_new, s_new, v_new;
                            ImGui::ColorConvertRGBtoHSV(color[0], color[1], color[2], h_new, s_new, v_new);

                            // Scale back to OpenCV ranges
                            int h_center = (int)std::lround(h_new * 180.0f) % 180;
                            int s_center = (int)(s_new * 255.0f);
                            int v_center = (int)(v_new * 255.0f);

                            // 6. Apply new center while preserving original Width
                            // We assume half the width goes to the left, half to the right
                            int h_half = (int)(h_width / 2.0f);
                            int s_half = (int)(s_width / 2.0f);
                            int v_half = (int)(v_width / 2.0f);

                            // Update Globals (with safety clamping)
                            // Simple helper lambda for clamping
                            auto clamp = [](int val, int min, int max) { return val < min ? min : (val > max ? max : val); };

                            // Hue wraps around (a red centre gives e.g. 168..12), the others are clamped
                            const MarkerColourPick::HsvRange hueRange = MarkerColourPick::HueRangeAround(h_center, h_half);
                            g_Extensiometer.settings.h_min = hueRange.hMin;
                            g_Extensiometer.settings.h_max = hueRange.hMax;

                            g_Extensiometer.settings.s_min = clamp(s_center - s_half, 0, 255);
                            g_Extensiometer.settings.s_max = clamp(s_center + s_half, 0, 255);

                            g_Extensiometer.settings.v_min = clamp(v_center - v_half, 0, 255);
                            g_Extensiometer.settings.v_max = clamp(v_center + v_half, 0, 255);

                            // Save settings immediately
                            LR10KAppGlobals::opticalSourceExtensiometerTargetColor[0] = color[0];
                            LR10KAppGlobals::opticalSourceExtensiometerTargetColor[1] = color[1];
                            LR10KAppGlobals::opticalSourceExtensiometerTargetColor[2] = color[2];
                            DockingApps::mainFileSystem.SaveApplicationSettings();
                        }
                        
                        // --- NEW: Default Button ---
                        ImGui::SameLine();
                        if (ImGui::Button("Default"))
                        {
                            SetExtensiometerTargetColor(color, true);
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Reset to default Green markers.");

                        // White and black markers: they have no colour to pick from the image (MarkerColourPick.h).
                        // On their own line under the colour box, above "Pick from image".
                        if (ImGui::Button("White"))
                        {
                            SetMarkerRange(MarkerColourPick::WhiteRange());
                            SetExtensiometerTargetColor(color); // Updates the colour box and saves the settings
                            DockingApps::mainFileSystem.SaveApplicationSettings();
                            DockingApps::console.AddLog("Extensometer: white markers (any hue, saturation 0-%d, brightness %d-255).",
                                MarkerColourPick::kWhiteMaxSat, MarkerColourPick::kWhiteMinVal);
                        }
                        ImGui::SetItemTooltip("White markers (they cannot be picked from the image: white has no colour).\n"
                            "Use them on a dark specimen: everything bright and pale is found,\n"
                            "also a white specimen, paper or reflections. Narrow the Region of Interest\n"
                            "and check the \"Mask (binary)\" tab.\n"
                            "Under strong light, lower \"Val Min\" in Advanced if the markers are missed.");
                        ImGui::SameLine();
                        if (ImGui::Button("Black"))
                        {
                            SetMarkerRange(MarkerColourPick::BlackRange());
                            SetExtensiometerTargetColor(color);
                            DockingApps::mainFileSystem.SaveApplicationSettings();
                            DockingApps::console.AddLog("Extensometer: black markers (any hue, brightness 0-%d).", MarkerColourPick::kBlackMaxVal);
                        }
                        ImGui::SetItemTooltip("Black markers (they cannot be picked from the image: black has no colour).\n"
                            "Use them on a light specimen: everything dark is found, also shadows,\n"
                            "gaps and the grips. Narrow the Region of Interest\n"
                            "and check the \"Mask (binary)\" tab.\n"
                            "In dim light, raise \"Val Max\" in Advanced if the markers are missed.");

                        // Eyedropper: click a marker in the camera image (MarkerColourPick.h)
                        {
                            const int pickColors = ThemeApply::PushButtonColors(CurrentThemePalette(),
                                g_PickingMarkerColour ? ThemeApply::ButtonRole::Primary : ThemeApply::ButtonRole::Normal);
                            if (ImGui::Button(g_PickingMarkerColour ? "Click a marker...###PickColour" : "Pick from image###PickColour"))
                                g_PickingMarkerColour = !g_PickingMarkerColour;
                            ImGui::PopStyleColor(pickColors);
                            ImGui::SetItemTooltip("Click this, then click the middle of a marker in the camera image:\n"
                                "the marker's own colour (under this light) is used, with room for shading.\n"
                                "Check the result in the \"Mask (binary)\" or \"Side by side\" tab.");
                        }
                        if (g_Extensiometer.pick_ready.exchange(false))
                        {
                            const int h = g_Extensiometer.pick_h, sat = g_Extensiometer.pick_s, val = g_Extensiometer.pick_v;
                            if (g_Extensiometer.pick_ok)
                            {
                                const MarkerColourPick::Result picked = [&] {
                                    // The ranges from the median colour (the same rule as for the pixels)
                                    const unsigned char one[3] = { (unsigned char)h, (unsigned char)sat, (unsigned char)val };
                                    return MarkerColourPick::FromPixels(one, 1);
                                }();
                                SetMarkerRange(picked.range);
                                SetExtensiometerTargetColor(color); // Updates the colour box and saves the settings
                                DockingApps::mainFileSystem.SaveApplicationSettings();
                                DockingApps::console.AddLog("Extensometer: marker colour picked (H %d, S %d, V %d); hue %d-%d%s, saturation %d-255, brightness %d-255.",
                                    h, sat, val, picked.range.hMin, picked.range.hMax,
                                    MarkerColourPick::HueWraps(picked.range.hMin, picked.range.hMax) ? " (wraps around 179/0: red)" : "",
                                    picked.range.sMin, picked.range.vMin);
                            }
                            else
                            {
                                const MarkerColourPick::MarkerKind looks = MarkerColourPick::LooksLike(sat, val);
                                DockingApps::console.AddLog("[warning] Extensometer: the clicked point is not a marker colour (H %d, S %d, V %d: %s).",
                                    h, sat, val,
                                    looks == MarkerColourPick::MarkerKind::White ? "white. For white markers use the \"White\" button" :
                                    looks == MarkerColourPick::MarkerKind::Black ? "black or very dark. For black markers use the \"Black\" button" :
                                    "grey. Click the middle of a marker");
                            }
                        }
                        // ---------------------------

                        ImGui::Spacing();
                        // =========================================================

                        // The exact HSV ranges, for when the colour picker is not enough (folded: rarely needed)
                        if (ImGui::TreeNode("Advanced: HSV ranges"))
                        {
                            // Saved when a slider is let go (also a wider/narrower range with the same centre colour)
                            bool hsvEdited = false;
                            ImGui::SliderInt("Hue Min", &g_Extensiometer.settings.h_min, 0, 179); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            ImGui::SliderInt("Hue Max", &g_Extensiometer.settings.h_max, 0, 179); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            if (MarkerColourPick::HueWraps(g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max))
                                ImGui::TextDisabled("Hue Min > Hue Max: the range wraps around\n(%d..179 and 0..%d, for red markers).",
                                    g_Extensiometer.settings.h_min, g_Extensiometer.settings.h_max);
                            ImGui::Separator();
                            ImGui::SliderInt("Sat Min", &g_Extensiometer.settings.s_min, 0, 255); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            ImGui::SliderInt("Sat Max", &g_Extensiometer.settings.s_max, 0, 255); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            ImGui::Separator();
                            ImGui::SliderInt("Val Min", &g_Extensiometer.settings.v_min, 0, 255); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            ImGui::SliderInt("Val Max", &g_Extensiometer.settings.v_max, 0, 255); hsvEdited |= ImGui::IsItemDeactivatedAfterEdit();
                            if (hsvEdited)
                                DockingApps::mainFileSystem.SaveApplicationSettings();
                            ImGui::TreePop();
                        }
                        ImGui::SetItemTooltip("Wider ranges find the markers more easily, but also other objects.\nCheck the result in the \"Side by side\" tab.");

                        ImGui::Spacing();

                        SetExtensiometerTargetColor(color);
                        ImGui::PopFont(); // (inside the if: it used to be popped also when the panel was not drawn)
                    }
                    ImGui::EndChild();
                }
            }
            else
            {
                ImGui::Text("Camera is not active. Check the box above to start the camera and see the feed here.");
                ImGui::Spacing();
                ImGui::Text("This extensometer is developed together with Gemini AI,\nusing the OpenCV library for computer vision.");
            }

            ImGui::EndDisabled();
        }
        ImGui::End();
    }
    // ---------------------------------------------------------
    // 3. WINDOW IS CLOSED (Cleanup)
    // ---------------------------------------------------------
    else
    {
        // =========================================================
        // 3. CLEANUP (When Window is Hidden)
        //    Release GPU textures to save VRAM, but keep Thread alive!
        // =========================================================
        
        // We only release the textures because we aren't drawing them. 
        // The worker thread keeps running in background if 'is_active' is true.
        //if (g_pResourceCamera) { g_pResourceCamera->Release(); g_pResourceCamera = nullptr; }
        //if (g_pResourceMask)   { g_pResourceMask->Release();   g_pResourceMask = nullptr; }
        
        // Release the UploadContexts too (optional, but good practice)
        //g_CameraUploadCtx.Release();
        //g_MaskUploadCtx.Release();
    }
}

void AppMainWidgets::SettingsWindowDraw(TabControl::TabTestDataClass* tabData, bool disableMainThings, bool* p_open, ImGuiWindowFlags extern_windowFlags)
{
    if (tabData == nullptr) return;

    ImGuiWindowFlags window_flags = 0;
    window_flags |= extern_windowFlags;

    // E.g. mm and in
    const double unitConv_dist = LR10KAppGlobals::GetUnitOption<double>(8);
    // E.g. N an lbf
    const double unitConv_force = LR10KAppGlobals::GetUnitOption<double>(9);

    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(800, 770), ImGuiCond_Once);

    bool disableTestSettingsAdjustments = ((tabData->test_running_test && tabData->test_unfinished_test_started) || tabData->test_finished);

    ImGui::Begin("Settings", p_open, window_flags);
    ImGui::BeginDisabled(disableMainThings);

    ImGui::Spacing();
    ImGui::BeginDisabled(disableTestSettingsAdjustments || !LR10KAppGlobals::MachineStatus().IsMachineConnected() || LR10KDataDeEncryptionSystem::m_pThreadLR10KIsLoading_isLoading.load());
    ImGui::PushID("##Apply to LR 10K");
    const int applyColors = ThemeApply::PushButtonColors(CurrentThemePalette(), ThemeApply::ButtonRole::Primary); // Was a fixed colour

    if (ImGui::Button("Apply to LR 10K", { 234, 50 }) && !tabData->test_unfinished_test_started)
    {
        // -------------------------------------------------------------------------
        // -------------------------- Send setup to LR 10K -------------------------
        // -------------------------------------------------------------------------

        // Create a new thread seperate from main thread
        LR10KDataDeEncryptionSystem::m_pThreadLR10KIsLoading = std::make_unique<std::thread>(LR10KDataDeEncryptionSystem::SendSetupToLR10K);
        // Let the thread run independently detached from main
        LR10KDataDeEncryptionSystem::m_pThreadLR10KIsLoading->detach();

        PlaySoundEffect("buttonClick1");
        DockingApps::mainFileSystem.SaveApplicationSettings();
    }
    ImGui::SameLine();
    ImGui::SetItemTooltip("Only needed for Jog Speed change; all changes will be applied when a new test is started.");

    ImGui::PopStyleColor(applyColors);
    ImGui::PopID();
    ImGui::EndDisabled();



    // Insert buttons to control if it should either be a tension or compression load
    ImGui::BeginDisabled(disableTestSettingsAdjustments);
    const char* loadType = LR10KAppGlobals::tensionTesting ? "Uses Tension" : "Uses Compression";
    if (ImGui::Button(loadType, { 234, 50 }) && !tabData->test_unfinished_test_started)
    {
        LR10KAppGlobals::tensionTesting = !LR10KAppGlobals::tensionTesting;
        tabData->tension = LR10KAppGlobals::tensionTesting;

        PlaySoundEffect("buttonClick0");

        DockingApps::mainFileSystem.SaveApplicationSettings();
    }
    ImGui::SetItemTooltip("Click to change the load type");

    // Compression testing options
    if (!LR10KAppGlobals::tensionTesting)
    {
        ImGui::Text("Compression type:");
        bool compressionOptionNormal = ImGui::RadioButton(TabControl::compression_options[0], &LR10KAppGlobals::compressionOptionPicked, 0);
        bool compressionOption3Point = ImGui::RadioButton(TabControl::compression_options[1], &LR10KAppGlobals::compressionOptionPicked, 1);
        if (compressionOptionNormal || compressionOption3Point)
        {
            tabData->compressionOptionPicked = LR10KAppGlobals::compressionOptionPicked;
            DockingApps::mainFileSystem.SaveApplicationSettings();
        }
    }

    ImGui::EndDisabled();
    ImGui::Spacing();

    // ------------------------------------------------------------------
    // TABS
    // ------------------------------------------------------------------
    ImGuiTabBarFlags tab_bar_flags = ImGuiTabBarFlags_Reorderable;
    tab_bar_flags |= ImGuiTabBarFlags_TabListPopupButton;

    std::string str = " ";

    if (ImGui::BeginTabBar("LR10KSettingsTabs", tab_bar_flags))
    {
        // --------------------
        // SPEED & LOAD CELL
        // --------------------
        if (ImGui::BeginTabItem("Speed & Load Cell"))
        {
            // Insert vertical sliders for adjusting speed etc
            ImGui::SeparatorText("Speed & Load Cell error");

            ImGui::Separator();
            ImGui::Text("You can step fast by Ctrl+Click.");
            ImGui::Separator();
            ImGui::Spacing();

            // If the user wants to update the graph after a test is finished.
            ImGui::BeginDisabled(!tabData->test_finished);
            if (ImGui::Button("Update finished test"))
            {
                // Adjust for load error
                DockingApps::calculator.AdaptTabDataForLoadError(tabData);
            }
            ImGui::SetItemTooltip("Corrects this finished test's loads for the load error\nchosen on the slider (and recalculates the results).");
            ImGui::EndDisabled();
            if (tabData->test_finished)
            {
                // Show which correction the data actually has, so a moved slider without "Update" is noticed
                const bool pending = tabData->oldLoadErrorValue != LR10KAppGlobals::testing_speedAndPlotActual[2];
                ImGui::SameLine();
                if (pending)
                    ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textWarning), "Applied: %.1f %% (press Update)", tabData->oldLoadErrorValue);
                else
                    ImGui::Text("Applied: %.1f %%", tabData->oldLoadErrorValue);
            }
            ImGui::Spacing();

            ImGui::BeginGroup();
            bool acceptChanges = !tabData->test_unfinished_test_started && !tabData->test_finished;
            bool acceptChanges2 = !tabData->test_unfinished_test_started && !tabData->test_running_test;

            str = " ";
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(2));

            ImGui::PushFont(Extra::fonts.jetbrainsFont);

            // --- Test Speed 1/Crosshead Vertical Slider ---
            ImGui::BeginDisabled(disableTestSettingsAdjustments);
            Extra::widgets.widgetCreate_VerticalSlider(tabData, 0, "crosshead_speed", "##Crosshead Speed", 60, 0.276f /*Green*/, "Crosshead Speed: ", str.c_str(), acceptChanges);
            ImGui::EndDisabled();
            // --- Jog Speed Vertical Slider ---
            ImGui::SameLine();
            ImGui::BeginDisabled(disableTestSettingsAdjustments);
            Extra::widgets.widgetCreate_VerticalSlider(tabData, 1, "jog_speed", "##Jog Speed", 60, 0.447f /*Teal*/, "Jog Speed: ", str.c_str(), acceptChanges); // !disableTestSettingsAdjustments
            ImGui::EndDisabled();
            // --- Load Adjustment Vertical Slider ---
            ImGui::SameLine();
            Extra::widgets.widgetCreate_VerticalSlider(tabData, 2, "load_adjustment", "##Load Adjustment", 60, 0.0f /*Red*/, "Load Error Adjustment: ", " % load error", acceptChanges2);
            ImGui::EndGroup();

            ImGui::Spacing();
            ImGui::PopFont();

            ImGui::EndTabItem();
        }
        // --------------------
        // LIMITS LR 10K
        // --------------------
        if (ImGui::BeginTabItem("Limits inside LR 10K"))
        {
            // The limits that gets sent to the LR 10K
            ImGui::SeparatorText("Limits inside LR 10K");

            ImGui::PushFont(Extra::fonts.jetbrainsFont);

            ImGui::BeginDisabled(disableTestSettingsAdjustments);
            ImGui::Text("Load limit\nfrom zero point:");
            if (ImGui::InputFloat("##LoadLimitInsideLR10K", &LR10KAppGlobals::maximumLoadAllowedInsideLR10K, (10.0f * unitConv_force), (100.0f * unitConv_force), "%.1f"))
            {
                float value = LR10KAppGlobals::maximumLoadAllowedInsideLR10K;

                if (value < 0.0f)
                    value = 0.0f;
                else if (value > 10000.0f * unitConv_force)
                    value = 10000.0f * unitConv_force;
                LR10KAppGlobals::maximumLoadAllowedInsideLR10K = value;

                DockingApps::mainFileSystem.SaveApplicationSettings();
            }
            ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(1));
            ImGui::Text("Extension limit\nfrom zero point:");
            if (ImGui::InputFloat("##ExtensionLimitInsideLR10K", &LR10KAppGlobals::maximumExtensionAllowedInsideLR10K, (0.5f * unitConv_dist), (5.0f * unitConv_dist), LR10KDataDeEncryptionSystem::figureOutHowManyDecimalPlacesToShowAccuracy_char(LR10KAppGlobals::maximumExtensionAllowedInsideLR10K)))
            {
                float value = LR10KAppGlobals::maximumExtensionAllowedInsideLR10K;

                if (value < 0.0f)
                    value = 0.0f;
                else if (value > 1000.0f * unitConv_dist)
                    value = 1000.0f * unitConv_dist;
                LR10KAppGlobals::maximumExtensionAllowedInsideLR10K = value;

                DockingApps::mainFileSystem.SaveApplicationSettings();
            }
            ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
            ImGui::EndDisabled();

            ImGui::Spacing();

            ImGui::SeparatorText("Notes:");

            ImGui::Text("Fulfilled load limit\nwill End Test.\n\nExt. >> above ext. limit\nwill Pause Test.");
            ImGui::Separator();
            ImGui::Text("(Ext. <= 5 => 0.001)\n(< 5 Ext. < 60 => 0.01)\n(60 < Ext. < 600 => 0.1)\n(Ext. > 600 => 0.0)");

            ImGui::Spacing();
            ImGui::PopFont();

            ImGui::EndTabItem();
        }
        // --------------------
        // BREAK DETECTION
        // --------------------
        if (ImGui::BeginTabItem("Break Detection"))
        {
            // BreakDetection.h. (The two buttons used to be swapped: "Manual" ran the automatic check, and the
            // settings were not saved.)
            ImGui::SeparatorText("Break Detection");
            ImGui::BeginDisabled(disableTestSettingsAdjustments);
            ImGui::PushFont(Extra::fonts.jetbrainsFont);

            bool changed = false;
            int mode = LR10KAppGlobals::enable_breakThreshold == 0 ? 0 : 1;
            changed |= ImGui::RadioButton("Automatic", &mode, 1);
            ImGui::SetItemTooltip("Ends the test when the load drops suddenly (by the share below)\n"
                                  "and stays down, or when the load falls below 15 N.\n"
                                  "Detection starts when the load has been above 15 N.");
            ImGui::SameLine();
            changed |= ImGui::RadioButton("Manual", &mode, 0);
            ImGui::SetItemTooltip("Ends the test when the load falls below a share\n"
                                  "of the highest load in the test (e.g. 20 %%).");
            LR10KAppGlobals::enable_breakThreshold = mode;

            ImGui::Spacing();
            if (mode == 1)
            {
                // Automatic: the sudden drop that counts as a break
                float dropPercent = LR10KAppGlobals::breakDropFraction * 100.0f;
                ImGui::Text("A break is a sudden drop of at least:");
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::InputFloat("%##Break drop", &dropPercent, 5.0f, 10.0f, "%.0f"))
                {
                    LR10KAppGlobals::breakDropFraction = std::clamp(dropPercent, 5.0f, 95.0f) / 100.0f;
                    changed = true;
                }
                ImGui::SetItemTooltip("Of the highest load in the test, within half a second.\n\n"
                                      "Higher (e.g. 60 %%) = LESS sensitive: larger drops are needed,\n"
                                      "    use this if slipping grips end the test.\n"
                                      "Lower (e.g. 20 %%) = MORE sensitive: for brittle specimens\n"
                                      "    or specimens that only lose part of the load when they break.\n"
                                      "Default: 40 %%.");
            }
            else
            {
                // Manual: the share of the highest load where the test ends
                float breakThreshold = LR10KAppGlobals::breakThreshold * 100.0f;
                ImGui::Text("End the test when the load is below:");
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::InputFloat("% of the maximum load##Break detection", &breakThreshold, 1.0f, 5.0f, "%.0f"))
                {
                    LR10KAppGlobals::breakThreshold = std::clamp(breakThreshold, 1.0f, 95.0f) / 100.0f;
                    changed = true;
                }
                ImGui::SetItemTooltip("Higher (e.g. 50 %%) = MORE sensitive: ends sooner after the load drops.\n"
                                      "Lower (e.g. 10 %%) = LESS sensitive: only when nearly all load is gone.\n"
                                      "Default: 20 %%.");
            }

            // Both: how long the drop must last (a slipping grip catches again, a broken specimen does not)
            float confirmMs = LR10KAppGlobals::breakConfirmMs;
            ImGui::Text("The drop must last:");
            ImGui::SetNextItemWidth(180.0f);
            if (ImGui::InputFloat("ms##Break confirm", &confirmMs, 100.0f, 500.0f, "%.0f"))
            {
                LR10KAppGlobals::breakConfirmMs = std::clamp(confirmMs, 100.0f, 5000.0f);
                changed = true;
            }
            ImGui::SetItemTooltip("If the load rises again within this time, the grips slipped and\n"
                                  "caught again: the test goes on (a warning is written in the console).\n\n"
                                  "Longer (e.g. 2000 ms) = LESS sensitive: better at ignoring slipping grips\n"
                                  "    (worn claws), the test ends a little later after the break.\n"
                                  "Shorter (e.g. 300 ms) = MORE sensitive: ends right after the break.\n"
                                  "The break point is always placed just before the drop. Default: 1000 ms.");

            if (ImGui::SmallButton("Defaults##Break detection"))
            {
                LR10KAppGlobals::enable_breakThreshold = 1;
                LR10KAppGlobals::breakThreshold = 0.2f;
                LR10KAppGlobals::breakDropFraction = 0.4f;
                LR10KAppGlobals::breakConfirmMs = 1000.0f;
                changed = true;
            }

            if (changed)
                DockingApps::mainFileSystem.SaveApplicationSettings();

            ImGui::EndDisabled();
            ImGui::Spacing();
            ImGui::PopFont();

            ImGui::EndTabItem();
        }

        ImGui::EndDisabled(); // End for "Disable main things"

        // --------------------
        // ZERO P. & SAFTEY
        // --------------------
        if (ImGui::BeginTabItem("Zero Point & Safety###Zero Point & Saftey"))
        {
            ImGui::BeginDisabled(disableTestSettingsAdjustments);

            ImGui::SeparatorText("Zero Point");
            ImGui::Text("Not saved in settings.\nApplies only to software.");
            ImGui::Checkbox("Set new on Start Test", &LR10KAppGlobals::setZeroPointOnStarTest);
            ImGui::SetItemTooltip("Is useful if one has to force down the crosshead\nat start, and it results in a disturbance of the load.");

            ImGui::SeparatorText("Safety");
            ImGui::Text("Not saved in settings.\nApplies only to software.");
            ImGui::Checkbox("Translation load blocker", &LR10KAppGlobals::stopTranslationOfCrossheadSaftey);
            ImGui::SetItemTooltip("Stops the crosshead when the load rises above 50 N\nwhile moving it without a test (e.g. moving down onto\nthe specimen). Moving the other way to relieve the\nload is still possible. On every time the software starts.");

            ImGui::EndDisabled();
            ImGui::Spacing();

            ImGui::EndTabItem();
        }
        // --------------------
        // EXTRA
        // --------------------
        if (ImGui::BeginTabItem("Extra"))
        {
            // Set the distance to when the machine should End Test or Pause
            ImGui::SeparatorText("Travel an absolute distance from current position");
            ImGui::PushFont(Extra::fonts.jetbrainsFont);
            ImGui::BeginDisabled(disableTestSettingsAdjustments);
            str = "0 ";
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(0));
            str.append(" = \"Infinite travle\"");
            ImGui::Text(str.c_str());
            bool travel1 = ImGui::InputFloat("##Travel distance", &TabControl::LR10KTravelDistanceControl, (0.01f), (0.1f), "%.2f", ImGuiInputTextFlags_CharsScientific); ImGui::SameLine(); ImGui::Text(LR10KAppGlobals::GetUnitOption<const char*>(0));
            ImGui::EndDisabled();
            ImGui::PopFont();

            ImGui::BeginDisabled(disableTestSettingsAdjustments || !TabControl::CheckIfDistanceTravelControlActivated());
            ImGui::Text("After distance travelled?");
            bool travel2 = ImGui::RadioButton("End Test", &TabControl::LR10KTravelDistanceActionAfter, 0); ImGui::SameLine();
            bool travel3 = ImGui::RadioButton("Pause Test", &TabControl::LR10KTravelDistanceActionAfter, 1);
            if (travel1 || travel2 || travel3) DockingApps::mainFileSystem.SaveApplicationSettings();
            ImGui::EndDisabled();

            ImGui::Spacing();

            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

void AppMainWidgets::SidePanelContainer(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(398, 836), ImGuiCond_FirstUseEver);

    // 1. Setup the Main Side Window (Locked in place)
    // You likely already have this setup, but ensure these flags are set:
    ImGuiWindowFlags window_flags = 0;
        //window_flags |= ImGuiWindowFlags_NoMove;
        window_flags |= ImGuiWindowFlags_NoResize;
        window_flags |= ImGuiWindowFlags_NoCollapse;
        //window_flags |= ImGuiWindowFlags_NoTitleBar; // Optional: clean look

    ImGui::Begin("Side Panel Container", nullptr, window_flags);
    {
        // Main widgets
        bool disableWidgets1 = tabData->test_unfinished_test_started || DockingApps::mainTabSystem.ThisTabIsNotRunningATest();

        // 2. Start the Tab Bar
        if (ImGui::BeginTabBar("SidePanelTabs", ImGuiTabBarFlags_None))
        {
            // ============================================================
            // TAB 1: CONTROL (Testing, Navigation, Live)
            // ============================================================
            if (ImGui::BeginTabItem("Feedback"))
            {
                // --- Sub-Window 1: Testing ---
                // "ImVec2(0, 200)" means: Fill width (0), Fixed Height (200px)
                // "true" enables the border (makes it look like a window)
                // The two button panels fit their height to the buttons (AutoResizeY), and the gap between the buttons is the
                // panel's padding, so the space is the same all around (it used to be a fixed 240 px height)
                const float panelPad = ImGui::GetStyle().WindowPadding.x;
                if (ImGui::BeginChild("TestingPanel", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_MenuBar))
                {
                    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(panelPad, panelPad));
                    if (ImGui::BeginMenuBar()) { ImGui::Text("Control Panel for testing procedure"); ImGui::EndMenuBar(); }

                    ImGui::BeginDisabled(DockingApps::mainTabSystem.ThisTabIsNotRunningATest());
                        DockingApps::mainWidgets.ControlTestingCycleWindowDraw(tabData);
                    ImGui::EndDisabled();
                    ImGui::PopStyleVar();
                }
                ImGui::EndChild();

                // --- Sub-Window 2: Navigation ---
                if (ImGui::BeginChild("NavigationPanel", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_MenuBar))
                {
                    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(panelPad, panelPad));
                    if (ImGui::BeginMenuBar()) { ImGui::Text("Control Panel for navigating the machine"); ImGui::EndMenuBar(); }

                    ImGui::BeginDisabled(DockingApps::mainTabSystem.ThisTabIsNotRunningATest());
                        DockingApps::mainWidgets.ControlNavigationWindowDraw(tabData);
                    ImGui::EndDisabled();
                    ImGui::PopStyleVar();
                }
                ImGui::EndChild();

                // --- Sub-Window 3: Live Feedback ---
                // "ImVec2(0, 0)" means: Fill remaining width AND remaining height
                if (ImGui::BeginChild("LivePanel", ImVec2(0, 0), true, ImGuiWindowFlags_MenuBar))
                {
                    if (ImGui::BeginMenuBar()) { ImGui::Text("Realtime feedback for current test"); ImGui::EndMenuBar(); }

                    ImGui::BeginDisabled(disableWidgets1);
                        DockingApps::mainWidgets.LiveWindowDraw(tabData);
                    ImGui::EndDisabled();
                }
                ImGui::EndChild();

                ImGui::EndTabItem();
            }

            // ============================================================
            // TAB 2: EXTRA (Crucial Points, Description, Adjustments)
            // ============================================================
            if (ImGui::BeginTabItem("Information & Points"))
            {
                // --- Sub-Window 1: Description ---
                if (ImGui::BeginChild("DescPanel", ImVec2(0, 275), true, ImGuiWindowFlags_MenuBar))
                {
                    if (ImGui::BeginMenuBar()) { ImGui::Text("Description: Important details"); ImGui::EndMenuBar(); }

                    ImGui::BeginDisabled(DockingApps::mainTabSystem.ThisTabIsNotRunningATest());
                        DockingApps::mainWidgets.DescriptionWindowDraw(tabData);
                    ImGui::EndDisabled();
                }
                ImGui::EndChild();

                // --- Sub-Window 2: Crucial Points ---
                // Fill remaining space
                if (ImGui::BeginChild("PointsPanel", ImVec2(0, 0), true, ImGuiWindowFlags_MenuBar))
                {
                    if (ImGui::BeginMenuBar()) { ImGui::Text("Crucial Points"); ImGui::EndMenuBar(); }

                    ImGui::BeginDisabled(DockingApps::mainTabSystem.ThisTabIsNotRunningATest());
                    DockingApps::mainWidgets.CrucialPointsWindowDraw(tabData);
                    ImGui::EndDisabled();
                }
                ImGui::EndChild();

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }
    }

    ImGui::End();
}

// The custom crosshair that helps add points to the plot (made by Gemini)
void customPlotCrosshair(TabControl::TabTestDataClass* /*tabData*/, StressStrainContext /*ctx*/)
{
    // 1. Setup State
    ImGuiStyle& style = ImGui::GetStyle();
    ImDrawList* draw_list = ImPlot::GetPlotDrawList();
    ImPlotPoint mouse_plot = ImPlot::GetPlotMousePos();
    ImVec2 mouse_screen = ImPlot::PlotToPixels(mouse_plot); // Current mouse position in screen pixels

    // Get plot boundaries in screen pixels
    ImVec2 plot_min = ImPlot::GetPlotPos();
    ImVec2 plot_max = ImVec2(plot_min.x + ImPlot::GetPlotSize().x, plot_min.y + ImPlot::GetPlotSize().y);

    // Skip drawing if mouse is outside the plot area
    if (!ImPlot::IsPlotHovered()) return;

    // 2. Visual Settings
    ImGui::SetMouseCursor(ImGuiMouseCursor_None); // Hide OS cursor
    ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_CheckMark); // Or use specific color
    ImU32 labelBgColor = ImGui::GetColorU32(ImGuiCol_PopupBg, 0.85f); // Semi-transparent bg
    ImU32 labelTextColor = ImGui::GetColorU32(ImGuiCol_Text);
    float thickness = 1.0f; // Always 1 pixel thick, regardless of zoom

    // 3. Draw Crosshair Lines (Screen Space)
    ImPlot::PushPlotClipRect();

    // Vertical Line (Load Axis)
    draw_list->AddLine(ImVec2(mouse_screen.x, plot_min.y), ImVec2(mouse_screen.x, plot_max.y), lineColor, thickness);

    // Horizontal Line (Extension Axis)
    draw_list->AddLine(ImVec2(plot_min.x, mouse_screen.y), ImVec2(plot_max.x, mouse_screen.y), lineColor, thickness);

    ImPlot::PopPlotClipRect();

    // 4. Draw Tooltip (The Box with Values)
    // We manually draw a tooltip near the cursor to avoid flickering "standard" tooltips

    char label_buf[128]; // Increased size to 128 to be perfectly safe with dynamic strings

    if (LR10KAppGlobals::showStressStrain)
    {
        // The graph is ALREADY displaying Stress and Strain.
        // Therefore, the mouse's X/Y coordinates are exactly what we need!
        double current_stress = mouse_plot.y;
        double current_strain = mouse_plot.x;

        snprintf(label_buf, sizeof(label_buf),
            "Stress:    %.2f %s\nStrain:    %.3f %%",
            current_stress, LR10KAppGlobals::GetUnitOption<const char*>(3),
            current_strain*100);
    }
    else
    {
        // The graph is displaying Load and Extension.
        // The mouse coordinates are Load (y) and Extension (x).
        snprintf(label_buf, sizeof(label_buf),
            "Load:      %.1f %s\nExtension: %.3f %s",
            mouse_plot.y, LR10KAppGlobals::GetUnitOption<const char*>(1),
            mouse_plot.x, LR10KAppGlobals::GetUnitOption<const char*>(0));
    }

    ImVec2 label_size = ImGui::CalcTextSize(label_buf);
    ImVec2 label_pos = ImVec2(mouse_screen.x + 15, mouse_screen.y + 15); // Offset from cursor
    ImVec2 label_pad = style.FramePadding;

    // Keep tooltip on screen (optional simple clamping)
    if (label_pos.x + label_size.x > plot_max.x) label_pos.x = mouse_screen.x - label_size.x - 15;
    if (label_pos.y + label_size.y > plot_max.y) label_pos.y = mouse_screen.y - label_size.y - 15;

    // Draw Tooltip Box
    draw_list->AddRectFilled(
        label_pos,
        ImVec2(label_pos.x + label_size.x + label_pad.x * 2, label_pos.y + label_size.y + label_pad.y * 2),
        labelBgColor,
        style.WindowRounding
    );

    // Draw Tooltip Border
    draw_list->AddRect(
        label_pos,
        ImVec2(label_pos.x + label_size.x + label_pad.x * 2, label_pos.y + label_size.y + label_pad.y * 2),
        lineColor,
        style.WindowRounding
    );

    // Draw Text
    draw_list->AddText(ImVec2(label_pos.x + label_pad.x, label_pos.y + label_pad.y), labelTextColor, label_buf);
}

// Realtime data for current test
void realtimeDataPlot(TabControl::TabTestDataClass* tabData, bool hideLR10KSettingsView)
{
    if (hideLR10KSettingsView) return;

    ImGuiStyle& style = ImGui::GetStyle();
    ImDrawList* draw_list = ImPlot::GetPlotDrawList();

    // 1. Get the current plot's position and size in screen coordinates
    ImVec2 plot_min = ImPlot::GetPlotPos();
    ImVec2 plot_size = ImPlot::GetPlotSize();
    ImVec2 plot_max = ImVec2(plot_min.x + plot_size.x, plot_min.y + plot_size.y);

    //ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_CheckMark);
    ImU32 lineColor = ImGui::ColorConvertFloat4ToU32(ThemeApply::Col(CurrentThemePalette().accent)); // Was a fixed orange
    ImU32 labelBgColor = ImGui::GetColorU32(ImGuiCol_PopupBg, 0.85f);
    ImU32 labelTextColor = ImGui::GetColorU32(ImGuiCol_Text);

    char label_buf[128]; // Increased size to 128 to be perfectly safe with dynamic strings
    float* testSettings = LR10KAppGlobals::testing_speedAndPlotGUI;

    // 2. Format the text based on the unit conversion index
    if (LR10KAppGlobals::unitsConvertionIndex == 0 || LR10KAppGlobals::unitsConvertionIndex == 1)
    {
        const double unitConv_dist = LR10KAppGlobals::GetUnitOption<double>(8);
        const char* unit_speed = LR10KAppGlobals::GetUnitOption<const char*>(2);

        snprintf(label_buf, sizeof(label_buf),
            "Crosshead Speed: %.2f %s\nJog Speed: %.2f %s\nLoad Error: %.2f %%\nTest Type: %s\nSampling Rate: %.0f Hz",
            (testSettings[0] / 100.0) * LR10KAppGlobals::testing_speedAndPlotMaxValuesActual[0] * unitConv_dist,
            unit_speed,
            (testSettings[1] / 100.0) * LR10KAppGlobals::testing_speedAndPlotMaxValuesActual[1] * unitConv_dist,
            unit_speed,
            testSettings[2],
            LR10KAppGlobals::tensionTesting ? "Tension Testing" : "Compression Testing",
            tabData->LR10KTensileData.SamplingRate
        );
    }
    else
    {
        // Safety fallback just in case the index is uninitialized (-1)
        snprintf(label_buf, sizeof(label_buf), "Unit index unknown!");
    }

    // 3. Calculate text dimensions and padding
    ImVec2 label_size = ImGui::CalcTextSize(label_buf);
    ImVec2 label_pad = style.FramePadding;

    // Calculate total box size (Text + Padding on both sides)
    float box_width = label_size.x + (label_pad.x * 6.0f);
    float box_height = label_size.y + (label_pad.y * 6.0f);

    // 4. Anchor to Upper-Right of the plot
    // We start at the far right edge of the plot (plot_max.x) and subtract the box width and a small margin (15px)
    // We start at the top edge of the plot (plot_min.y) and add a small margin (15px)
    ImVec2 box_top_left = ImVec2(plot_max.x - box_width - 15.0f, plot_min.y + 15.0f); // Changed to bottom right: plot_max.y - box_height - 15.0f
    ImVec2 box_bottom_right = ImVec2(box_top_left.x + box_width, box_top_left.y + box_height);

    // 5. Draw Tooltip Box
    draw_list->AddRectFilled(
        box_top_left,
        box_bottom_right,
        labelBgColor,
        10.0f
    );

    // 6. Draw Tooltip Border
    draw_list->AddRect(
        box_top_left,
        box_bottom_right,
        lineColor,
        10.0f,
        0,
        2.0f
    );

    // 7. Draw Text (offset by the padding inside the box)
    draw_list->AddText(
        ImVec2(box_top_left.x + (label_pad.x * 3.0f), box_top_left.y + (label_pad.y * 3.0f)),
        labelTextColor,
        label_buf
    );
}

// 1. Update the signature to accept tabData
void cuttedOutAreaMarkedDeltaL(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    if (defaultValuesGUI::offsetZeroPointExtensionAxis > 0)
    {
        // 1. Calculate the visual X-offset based on graph mode
        double L_0 = tabData->length > 0 ? tabData->length : 1.0;
        double raw_val = defaultValuesGUI::offsetZeroPointExtensionAxis;

        double visual_offset_x = LR10KAppGlobals::showStressStrain
            ? LR10KAppGlobals::CalcEpsilon_e(raw_val, L_0)
            : raw_val;

        if (LR10KAppGlobals::showStressStrain && tabData->request_graph_autofit) return;

        // 2. Rect & Line Drawing (Pixel Space for safety)
        ImVec2 plot_pos = ImPlot::GetPlotPos();
        ImVec2 plot_size = ImPlot::GetPlotSize();
        float plot_top_y = plot_pos.y;
        float plot_bottom_y = plot_pos.y + plot_size.y;

        float x_start_px = ImPlot::PlotToPixels(ImPlotPoint(0.0, 0.0)).x;
        float x_end_px = ImPlot::PlotToPixels(ImPlotPoint(visual_offset_x, 0.0)).x;

        const ImU32 colorFilledRect = IM_COL32(0, 0, 0, 166);
        const ImU32 colorFilledText = IM_COL32(171, 255, 183, 220);
        const ImU32 colorEndLine = ImGui::ColorConvertFloat4ToU32(ImGui::GetStyle().Colors[ImGuiCol_CheckMark]);

        ImPlot::PushPlotClipRect();
        ImPlot::GetPlotDrawList()->AddRectFilled(ImVec2(x_start_px, plot_top_y), ImVec2(x_end_px, plot_bottom_y), colorFilledRect);
        ImPlot::GetPlotDrawList()->AddLine(ImVec2(x_end_px, plot_top_y), ImVec2(x_end_px, plot_bottom_y), colorEndLine, 1.0f);
        ImPlot::PopPlotClipRect();

        // 3. Dynamic Text Formatting
        char filter_label[64];
        if (LR10KAppGlobals::showStressStrain) {
            // Show as strain %
            sprintf(filter_label, "Filtered: %.2f %%", visual_offset_x);
        }
        else {
            // Show as raw extension (mm)
            sprintf(filter_label, "Filtered: %.2f mm", visual_offset_x);
        }

        // 4. Plot Text with NoFit and Vertical Flags
        ImPlot::PushStyleColor(ImPlotCol_InlayText, ImGui::ColorConvertU32ToFloat4(colorFilledText));

        // Calculate current visual center of Y axis
        double center_y = ImPlot::GetPlotLimits().Y.Min + (ImPlot::GetPlotLimits().Y.Size() / 2.0);

        // Vertical, and not counted when the plot is fitted (ImPlot 1.x: flags go in the item's ImPlotSpec)
        ImPlotSpec textSpec;
        textSpec.Flags = (ImPlotItemFlags)ImPlotTextFlags_Vertical | ImPlotItemFlags_NoFit;
        ImPlot::PlotText(filter_label,
            visual_offset_x / 2.0,
            center_y,
            ImVec2(0, 0),
            textSpec);

        ImPlot::PopStyleColor();
    }
}

/**
    @brief  Break detection while a test runs (BreakDetection.h): ends the test and marks the break point.
    @details Called every frame; only the tab with a running (not paused) test is checked. The highest load is
             kept per test (it was a global shared by all tabs and kept from the previous test).
**/
void CheckForFracture(double current_load, double current_extension, TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr || !tabData->test_running_test || tabData->test_finished || !tabData->test_unfinished_test_started)
        return;
    if (tabData->CheckIfCrucialPointExsists(3)) // A break point is already there
        return;

    // Loads are in the test's unit (N or lbf): the fixed levels are given in newtons
    const double unitConv_force = LR10KAppGlobals::GetUnitOption<double>(9) > 0.0 ? LR10KAppGlobals::GetUnitOption<double>(9) : 1.0;
    BreakDetection::Settings settings;
    settings.mode = LR10KAppGlobals::enable_breakThreshold == 0 ? BreakDetection::Mode::Manual : BreakDetection::Mode::Automatic;
    settings.manualFraction = LR10KAppGlobals::breakThreshold;
    settings.dropFraction = LR10KAppGlobals::breakDropFraction;
    settings.confirmMs = LR10KAppGlobals::breakConfirmMs;
    settings.armLoad = 15.0 * unitConv_force;
    settings.recoverMinLoad = 3.0 * unitConv_force;

    const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const BreakDetection::Event event = tabData->breakDetector.Update(current_extension, current_load, nowMs, settings);
    tabData->testHasGoneAbove15N = tabData->breakDetector.Armed();

    if (event.type == BreakDetection::Event::Type::Slip)
    {
        DockingApps::console.AddLog("[warning] The load fell %.0f %% and rose again: the grips slipped? The test goes on.", event.dropShare * 100.0);
    }
    else if (event.type == BreakDetection::Event::Type::Break)
    {
        DockingApps::console.AddLog("Break detected: the load fell %.0f %% of the maximum and stayed down for %.0f ms.", event.dropShare * 100.0, settings.confirmMs);
        tabData->AssignPoint_BreakPoint(tabData, ImPlotPoint(event.breakPoint.x, event.breakPoint.y));
        LR10KControlSystem::EndTest(tabData);
    }
}

void AppMainWidgets::PlotWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(500, 300), ImGuiCond_FirstUseEver);

    // Create the realtime ImPlot for tracking data
    ImGui::Begin("Graph", nullptr);

    float LR10KExtension    = 0.0f;
    float LR10KLoad         = 0.0f;

    static bool hideLR10KSettingsView = false;

    // Virtual input
    if (mainGUIGlobals::useDemoMode)
    {
        if (!mainGUIGlobals::useDemoModeLiveExtension)
        {
            LR10KExtension = TabControl::LR10KOffsetExtension;
        }
        else
        {
            LR10KExtension = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getExtension();
        }

        // Demo values go straight into this frame's load (they used to be written into the machine's raw-count
        // variable, which mixed newtons and counts when "live load" was used in demo mode)
        if (!mainGUIGlobals::useDemoModeLiveLoad)
        {
            // Mouse pointer data
            ImVec2 mouse = ImGui::GetMousePos();
            LR10KLoad = mouse.y * 3;
        }
        else
        {
            // Real load from LR 10K Tensile Machine
            LR10KLoad = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getLoad();
        }
    }
    else
    {
        // Get data from the LR 10K Tensile Machine (comes from the LR 10K Tensile Machine and calculated elsewhere)
        // Optical extensiometer activated, will return the extension from that
        LR10KExtension = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getExtension();
        LR10KLoad = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getLoad();
    }

    // Check what distance is travelled, and if to do something about it
    TabControl::CheckIfDistanceTraveledToLimit(tabData, LR10KExtension);

    // Adjust load if needed with input from GUI ("Load Error Adjustment" slider, in %)
    // (This compared an array with 0 before, which is always true; multiplying by 1 + 0 changes nothing anyway.)
    if (LR10KAppGlobals::testing_speedAndPlotActual[2] != 0.0f)
        LR10KLoad *= (float)MaterialCalc::LoadErrorFactor(LR10KAppGlobals::testing_speedAndPlotActual[2]);

    // -------------------------------------------------------------------------
    // ------------------ Add data points (if test is running) -----------------
    // -------------------------------------------------------------------------
    if (!isnan(LR10KExtension) && !isnan(LR10KLoad))
        AddNewPointFromLoadAndExtension(tabData, LR10KExtension, LR10KLoad);

    // -------------------------------------------------------------------------
    // ------------------ Check for fracture -----------------------------------
    // -------------------------------------------------------------------------
    CheckForFracture(LR10KLoad, LR10KExtension, tabData);

    // -------------------------------------------------------------------------
    // ------------------- Calculate Nominal and True Strain -------------------
    // -------------------------------------------------------------------------

    // Smoothed data will be available after test is finished, but we can still plot the raw data in real-time as it comes in
    // A reference, not a copy: the whole test was copied every frame (a long test made the GUI slower and slower)
    const ImVector<ImVec2>& stressStrainData = tabData->LR10KTensileData.SmoothedData.Size == tabData->LR10KTensileData.Data.Size
        ? tabData->LR10KTensileData.SmoothedData : tabData->LR10KTensileData.Data;

    // 2. Fetch constants safely (ensure A_0 and L_0 are not 0)
    StressStrainContext ctx;
    ctx.RawData = stressStrainData.Data; // Pointer to your raw array (but smoothed out)
    ctx.Area0 = (tabData->area > 0) ? tabData->area : 1.0;
    ctx.Length0 = (tabData->length > 0) ? tabData->length : 1.0;

    // Draw plot view
    const char* typeOfTest = LR10KAppGlobals::tensionTesting ? "Tension" : "Compression";
    // Amount of load error as a rounded char
    char roundedValueChar[10];
    sprintf_s(roundedValueChar, "%.2f", LR10KAppGlobals::testing_speedAndPlotGUI[2]);

    // Buttons for graph
    ImGui::Spacing();

    // Graph buttons in their own colours (violet / slate blue), apart from the machine buttons
    // (green start, red stop/end, orange up/down, beige zero point, teal pause)
    if (Extra::widgets.widgetCreate_ButtonType1("Toggle Graph Type", { 180, 45 }))
    {
        LR10KAppGlobals::showStressStrain = !LR10KAppGlobals::showStressStrain;
        tabData->request_graph_autofit = true;

        PlaySoundEffect("buttonClick0");
    }
    ImGui::SetItemTooltip(LR10KAppGlobals::showStressStrain
        ? "Showing stress-strain. Click to show load-extension."
        : "Showing load-extension. Click to show stress-strain.");

    ImGui::SameLine();
    if (Extra::widgets.widgetCreate_ButtonType1("Reset Graph View", { 180, 45 }))
        tabData->request_graph_autofit = true;
    ImGui::SetItemTooltip("Fit the axes to all of the data again (after zooming or panning).");

    ImGui::SameLine(0.0f, 20.0f);
    if (ImGui::Button(g_WindowStates.show_calculator ? "Hide Calculator" : "View Calculator"))
        g_WindowStates.show_calculator = !g_WindowStates.show_calculator;

    ImGui::SameLine();
    if (ImGui::Button(g_WindowStates.show_extensiometer ? "Hide Extensometer" : "View Extensometer"))
        g_WindowStates.show_extensiometer = !g_WindowStates.show_extensiometer;

    // --- NEW: Optical Source Checkbox ---
    bool prev_opt_as_ext = LR10KAppGlobals::opticalSourceAsExtensiometer;

    ImGui::SameLine(0.0f, 20.0f);
    ImGui::BeginGroup(); // Group to align vertically with the button
    ImGui::BeginDisabled(!g_Extensiometer.is_active || tabData->test_unfinished_test_started);
    ImGui::Checkbox("Use Optical Ext.", &LR10KAppGlobals::opticalSourceAsExtensiometer);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use the optical extensometer to track extension from the specimen.");
    ImGui::EndDisabled();
    ImGui::EndGroup();

    if (prev_opt_as_ext != LR10KAppGlobals::opticalSourceAsExtensiometer) DockingApps::mainFileSystem.SaveApplicationSettings();

    if (!g_Extensiometer.is_active)
    {
        LR10KAppGlobals::opticalSourceAsExtensiometer = false;

        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Open the extensometer view to activate the camera.");
    }
    else
    {
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Use the camera-based extensometer for Extension (X-Axis) instead of the machine encoder.\nMake sure the extensometer is calibrated!");
    }

    // -------------------------------------

    // Settings, at the right end of this row (opposite "Toggle Graph Type"): shows the Settings window and brings it
    // to the front (also when it is a tab behind the Calculator). On the next row if the window is too narrow.
    {
        static bool focusSettingsNextFrame = false; // A hidden window exists only from the next frame
        if (focusSettingsNextFrame && g_WindowStates.show_settings)
        {
            ImGui::SetWindowFocus(DefaultLayout::kSettings);
            focusSettingsNextFrame = false;
        }
        const ImVec2 settingsSize(140.0f, 45.0f);
        ImGui::SameLine();
        const float free = ImGui::GetContentRegionAvail().x;
        if (free >= settingsSize.x)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + free - settingsSize.x);
        else
            ImGui::NewLine();
        if (Extra::widgets.widgetCreate_ButtonType1("Settings###OpenSettings", settingsSize))
        {
            g_WindowStates.show_settings = true;
            focusSettingsNextFrame = true;
            PlaySoundEffect("buttonClick0");
        }
        ImGui::SetItemTooltip("Show the settings for the LR 10K and the test (speeds, test type, specimen, limits).\nAlso: View > Settings.");
    }

    ImGui::Spacing();
    ImGui::Text("Testing Graph");
    ImGui::SameLine();
    HelpMarker(
        "Graph Controls:\n"
        "\n"
        "View:\n"
        "- Scroll Wheel: Zoom in and out\n"
        "- Left Click + Drag: Pan the view\n"
        "- Double-Click: Auto-fit graph to data\n"
        "\n"
        "Points & Markers:\n"
        "- Ctrl + Left Click: Snap a new marker exactly onto the line\n"
        "- Left Click + Drag Marker: Slide a point along the graph line\n"
        "- Ctrl + Z: Undo a point\n"
    );
    ImGui::SameLine(0.0f, 20.0f);
    ImGui::Checkbox("Hide Settings View", &hideLR10KSettingsView);

    ImGui::SameLine(0.0f, 20.0f);

    // Set the width in pixels
    ImGui::PushItemWidth(150.0f);

    // In your UI panel:
    // Use an odd number for the slider so there is always a true "center" point in the window
    if (ImGui::SliderInt("Smoothing Level of graph (def. 5)", &tabData->LR10KTensileData.SmoothedDataWindowIndex, 1, 51))
    {
        // Then pass it to your function:
        ImVector<ImVec2> clean_point_data = SmoothTensileData(tabData->LR10KTensileData.Data, tabData->LR10KTensileData.SmoothedDataWindowIndex);
        tabData->LR10KTensileData.SmoothedData = clean_point_data;

        // Snap the dots so they perfectly hug the new curve!
        SnapCrucialPointsToSmoothedCurve(tabData->plot_dataPoints, tabData->LR10KTensileData.SmoothedData);

        tabData->MarkTabAsUnsaved();
    }

    ImGui::PopItemWidth();

    // The start of the strain axis and the toe compensation (also in Calculator > Filters), for a finished test
    if (tabData->test_finished)
    {
        const float needed = ImGui::GetFontSize() * 36.0f;
        ImGui::SameLine(0.0f, 20.0f);
        if (ImGui::GetContentRegionAvail().x < needed)
            ImGui::NewLine();
        DockingApps::calculator.DrawStrainStart(tabData, true);
    }

    // Too fast for a trusted E-modulus: a warning with a lower speed when the test ended (asked before it starts:
    // LR10KControlSystem::DrawStartSpeedQuestion)
    DockingApps::calculator.DrawSpeedAdvice(tabData, true);

    ImGui::Spacing();

    ImGui::PushFont(Extra::fonts.jetbrainsFont);

    // Start plot graph
    std::string str;
    str.append("Live ");
    str.append(typeOfTest);
    str.append(" Testing (");
    str.append(roundedValueChar);
    str.append(" % load error)");
    ImGui::SeparatorText(str.c_str());

    // ---------------------------------------------
    // NEW LOGIC
    // ---------------------------------------------
    // Right before ImPlot::BeginPlot("Testing Graph")
    if (tabData->request_graph_autofit)
    {
        ImPlot::SetNextAxesToFit();
        tabData->request_graph_autofit = false; // Reset it so the user can still zoom/pan afterwards
    }

    // Padding for test plot graph
    ImPlot::PushStyleVar(ImPlotStyleVar_FitPadding, ImVec2(0.25f, 0.20f));

    // 3. Draw the line
    if (ImPlot::BeginPlot("##Testing Graph", ImVec2(-1, -1), ImPlotFlags_NoMouseText)) {
        // ------------------------------------------------------------------
        // SETUP
        // ------------------------------------------------------------------
        // Set plot style
        const ThemePalette::Palette& themePalette = CurrentThemePalette(); // The graph's colours follow the theme
        ImPlot::PushColormap(ThemeApply::ColormapName(themePalette).c_str());

        // Show the different axis
        // Start with no flags (which allows full mouse zooming and panning)
        ImPlotAxisFlags x_flags = ImPlotAxisFlags_Foreground;
        ImPlotAxisFlags y_flags = ImPlotAxisFlags_Foreground;

        // Only force the auto-fitting if the machine is actively running a test
        if (!tabData->test_finished)
        {
            x_flags |= ImPlotAxisFlags_AutoFit;
            y_flags |= ImPlotAxisFlags_AutoFit;
        }

        // 1. Setup the axes based on the toggle state
        if (LR10KAppGlobals::showStressStrain) {
            // Setup context with safe denominators
            //ImPlot::SetupAxes("Strain (%)", "Stress (MPa)", flags, flags); // Set to your preferred units
            std::string str = "Stress, σ [";
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(3));
            str.append("]");

            ImPlot::SetupAxes("Strain, ε", str.c_str(), x_flags, y_flags);
        }
        else {
            //ImPlot::SetupAxes("Extension (mm)", "Load (N)");
            std::string str = "Extension [";
            str.append(LR10KAppGlobals::GetUnitOption<const char*>(4));
            str.append("]");
            std::string str1 = "Load [";
            str1.append(LR10KAppGlobals::GetUnitOption<const char*>(5));
            str1.append("]");
            ImPlot::SetupAxes(str.c_str(), str1.c_str(), x_flags, y_flags);
        }
    
        ImPlot::SetupLegend(ImPlotLocation_NorthEast, ImPlotLegendFlags_Outside | ImPlotLegendFlags_Horizontal);

        ImPlot::SetupAxisLimitsConstraints(ImAxis_X1, 0.0, INFINITY);
        ImPlot::SetupAxisLimitsConstraints(ImAxis_Y1, 0.0, INFINITY);

        ImGuiStyle& style = ImGui::GetStyle();
        const ImVec4 lineColor = style.Colors[ImGuiCol_HeaderHovered];
        const ImVec4 crosshairColor = style.Colors[ImGuiCol_CheckMark];

        // ------------------------------------------------------------------
        // ------------------------------------------------------------------
        // ------------------------------------------------------------------

        // Assuming your real-time data is stored in standard arrays/vectors inside tabData
        if (LR10KAppGlobals::showStressStrain) {
            ctx.RawData = stressStrainData.Data; // Again: the smoothing slider above may have replaced the curve's memory
            ImPlotSpec engineeringSpec, trueSpec;
            engineeringSpec.LineColor = ThemeApply::Col(themePalette.series[0]);
            trueSpec.LineColor = ThemeApply::Col(themePalette.series[1]);
            engineeringSpec.LineWeight = trueSpec.LineWeight = 2.0f;
            ImPlot::PlotLineG("Engineering stress", LR10KAppGlobals::NominalStressStrainGetter, &ctx, stressStrainData.Size, engineeringSpec);
            ImPlot::PlotLineG("True stress", LR10KAppGlobals::TrueStressStrainGetter, &ctx, stressStrainData.Size, trueSpec);
        }
        else {
            // Plot standard Load-Extension in real-time
            // ImPlot::PlotLine("Load/Extension", &tabData->LR10KTensileData.Data[0].x, ...);
            if (stressStrainData.Size > 0)
            {
                // Line and fill colour, the shaded area under the curve, and the stride of the x/y pairs
                // (ImPlot 1.x: in the item's ImPlotSpec; before, PushStyleColor(ImPlotCol_Line/Fill) and arguments)
                ImPlotSpec curveSpec;
                curveSpec.LineColor = ThemeApply::Col(themePalette.curve);
                curveSpec.FillColor = ThemeApply::Col(themePalette.curveFill, themePalette.curveFillAlpha);
                curveSpec.LineWeight = 2.0f;
                curveSpec.Flags = ImPlotLineFlags_Shaded;
                curveSpec.Stride = (int)sizeof(ImVec2); // x and y interleaved (ImVec2)

                ImPlot::PlotLine(tabData->tension ? "Tension" : "Compression"
                    , &stressStrainData[0].x
                    , &stressStrainData[0].y
                    , stressStrainData.Size
                    , curveSpec);
            }
        }

        // Have the possibility to add own data points in plot
        if (tabData->test_finished && ImPlot::IsPlotHovered() && ImGui::IsMouseClicked(0) && ImGui::GetIO().KeyCtrl) {

            // Get where the mouse currently is in the plot's visual coordinates
            ImPlotPoint click_pos = ImPlot::GetPlotMousePos();

            // 1. Determine safe denominators for reverse math
            double L_0 = tabData->length > 0 ? tabData->length : 1.0;

            // 2. Convert the visual X-coordinate BACK to raw Extension
            // If we are looking at Strain (%), we multiply by L_0 to get back to raw mm/inches.
            double raw_click_ext = LR10KAppGlobals::showStressStrain ? (click_pos.x * L_0) : click_pos.x;

            // 3. Find the index of the exact closest point in your real dataset
            int snap_idx = FindClosestRawDataIndex(tabData->LR10KTensileData.SmoothedData, raw_click_ext);

            // 4. If we successfully found a point on the line...
            if (snap_idx != -1)
            {
                // Grab the EXACT raw coordinates from your dataset
                double snapped_raw_ext = tabData->LR10KTensileData.SmoothedData[snap_idx].x;
                double snapped_raw_load = tabData->LR10KTensileData.SmoothedData[snap_idx].y;

                // Save the perfectly snapped point (4 = 'Custom' point)
                tabData->plot_dataPoints.push_back({ ImPlotPoint(snapped_raw_ext, snapped_raw_load), 4 });

                PlaySoundEffect("buttonClick0");
                DockingApps::console.AddLog("GUI: Added a crucial point exactly on the graph line.");
                tabData->MarkTabAsUnsaved();
            }
        }

        if (!tabData->plot_dataPoints.empty())
        {
            static const char* labels[] = { "Prop.", "Yield", "UTS", "Frac.", "Custom", "E-Lower", "E-Upper" };

            // Track the globally active dragged point's EXACT raw data
            static int active_drag_index = -1;
            static double active_drag_original_raw_x = 0.0;
            static double active_drag_original_raw_y = 0.0;

            // 1. PRE-SCAN: Find the current X positions of both E-bounds
            double e_lower_x = -1.0;
            double e_upper_x = -1.0;
            bool has_lower = false;
            bool has_upper = false;

            for (const auto& pt_tuple : tabData->plot_dataPoints) {
                if (std::get<1>(pt_tuple) == 5) { e_lower_x = std::get<0>(pt_tuple).x; has_lower = true; }
                if (std::get<1>(pt_tuple) == 6) { e_upper_x = std::get<0>(pt_tuple).x; has_upper = true; }
            }

            // 2. CHECK: Are they crossed or overlapping?
            bool e_bounds_crossed = (has_lower && has_upper && e_lower_x >= e_upper_x);

            // 3. MAIN DRAW LOOP
            for (int i = 0; i < (int)tabData->plot_dataPoints.size(); i++)
            {
                ImPlotPoint& raw_pt = std::get<0>(tabData->plot_dataPoints[i]);
                int pointID = std::get<1>(tabData->plot_dataPoints[i]);

                double draw_x = LR10KAppGlobals::showStressStrain ? LR10KAppGlobals::CalcEpsilon_e(raw_pt.x, ctx.Length0) : raw_pt.x;
                double draw_y = LR10KAppGlobals::showStressStrain ? LR10KAppGlobals::CalcSigma_e(raw_pt.y, ctx.Area0) : raw_pt.y;

                // 4. Determine colors dynamically
                ImVec4 color;
                if (pointID == 5 || pointID == 6)
                {
                    if (e_bounds_crossed) {
                        color = ThemeApply::Col(CurrentThemePalette().pointError); // Error state (red)
                    }
                    else {
                        color = ThemeApply::Col(CurrentThemePalette().pointValid); // Valid state (green)
                    }
                }
                else
                {
                    if (active_drag_index == i)
                    {
                        // Exact comparison: Has the raw data point changed since we clicked it?
                        if (raw_pt.x == active_drag_original_raw_x && raw_pt.y == active_drag_original_raw_y) {
                            color = ThemeApply::Col(CurrentThemePalette().point, 0.85f); // Hasn't moved (Normal Alpha)
                        }
                        else {
                            color = ThemeApply::Col(CurrentThemePalette().point, 0.30f); // Moved to a new snap point! (Low Alpha)
                        }
                    }
                    else
                    {
                        // Not being dragged (white on dark themes, dark on light themes)
                        color = ThemeApply::Col(CurrentThemePalette().point, 0.85f);
                    }
                }

                // Drag Logic
                bool is_dragging = ImPlot::DragPoint(i, &draw_x, &draw_y, color, 5.0f);

                if (is_dragging)
                {
                    // First frame of dragging THIS point: Record its EXACT starting raw position
                    if (active_drag_index != i) {
                        active_drag_index = i;
                        active_drag_original_raw_x = raw_pt.x;
                        active_drag_original_raw_y = raw_pt.y;
                    }

                    double dragged_raw_x = LR10KAppGlobals::showStressStrain ? (draw_x * ctx.Length0) : draw_x;
                    int snap_idx = FindClosestRawDataIndex(tabData->LR10KTensileData.SmoothedData, dragged_raw_x);

                    if (snap_idx != -1)
                    {
                        raw_pt.x = tabData->LR10KTensileData.SmoothedData[snap_idx].x;
                        raw_pt.y = tabData->LR10KTensileData.SmoothedData[snap_idx].y;
                    }
                }
                else
                {
                    // The exact moment we let go of the point
                    if (active_drag_index == i)
                    {
                        // Did it actually move to a new snap index?
                        if (raw_pt.x != active_drag_original_raw_x || raw_pt.y != active_drag_original_raw_y)
                        {
                            tabData->NeedsRecalculation.markAsUnsaved = true;
                            tabData->NeedsRecalculation.recalculate = true;
                        }

                        // Clear the drag tracker
                        active_drag_index = -1;
                    }
                }

                // Draw Annotation
                if (!is_dragging && pointID >= 0 && pointID <= 6)
                {
                    if (pointID == 5)
                        ImPlot::Annotation(draw_x, draw_y, color, ImVec2(10, 15), false, "{%d} [%s]", i, labels[pointID]);
                    else
                        ImPlot::Annotation(draw_x, draw_y, color, ImVec2(10, -15), false, "{%d} [%s]", i, labels[pointID]);
                }
            }
        }

        // Mark where an offset is placed from 0 to right
        cuttedOutAreaMarkedDeltaL(tabData);

        // Real time data
        realtimeDataPlot(tabData, hideLR10KSettingsView);

        // Custom figure/blue line in plot
        if (ImPlot::IsPlotHovered())
            customPlotCrosshair(tabData, ctx);
        else
            ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);

        ImPlot::PopColormap();
        ImPlot::EndPlot();
    }

    ImPlot::PopStyleVar();
    ImGui::PopFont();

    // Remove a crucial point with hotkey
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) // false: one point per key press, also when Z is held
        TabControl::CrucialPointsUndoPoint(tabData);

    ImGui::End();
}

double SafeParseDouble(const std::string& str, double fallback_value)
{
    // 1. Check if the string is completely empty first
    if (str.empty()) {
        return fallback_value;
    }

    try {
        // 2. Try to convert
        // std::stod is smart enough to ignore trailing whitespace, 
        // but it will throw if the start of the string is garbage.
        return std::stod(str);
    }
    catch (const std::invalid_argument&) {
        // The string didn't contain a valid number (e.g., "ERROR" or "-")
        return fallback_value;
    }
    catch (const std::out_of_range&) {
        // The number was astronomically huge
        return fallback_value;
    }
}

void AppMainWidgets::LiveWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    // Loading animation loop
    static float animationCounterNextFrame = 0;
    static std::string loading_runningTest = "/";

    if (tabData->test_running_test)
    {
        if (animationCounterNextFrame > 0.6)
        {
            if (loading_runningTest == "/")
                loading_runningTest = "-";
            else if (loading_runningTest == "-")
                loading_runningTest = "\\";
            else if (loading_runningTest == "\\")
                loading_runningTest = "|";
            else if (loading_runningTest == "|")
                loading_runningTest = "/";

            animationCounterNextFrame = 0;
        }
    }

    std::string statusForTest = "At rest. No test started yet";
    if (tabData->test_finished)
        statusForTest = "Open a fresh tab to start a new test.\nYou can also save the test from\nthe menu (or Ctrl+S)";
    else if (tabData->test_unfinished_test_started)
    {
        if (tabData->test_running_test)
        {
            statusForTest = "Running ";

            animationCounterNextFrame += ImGui::GetIO().DeltaTime;
            statusForTest.append(loading_runningTest.c_str());
        }
        else
            statusForTest = "Paused";
    }

    ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textWarning), "Testing Cycle Status:");
    ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().textInfo), statusForTest.c_str());

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();


    // Warn user
    ImVec4 textColor = mainGUIGlobals::useDemoMode ? ThemeApply::Col(CurrentThemePalette().textWarning) : ImGui::GetStyle().Colors[ImGuiCol_Text];

    if (LR10KAppGlobals::showStressStrain)
    {
        ImGui::PushFont(Extra::fonts.jetbrainsFont);
        // 1. Get the raw numeric values. 
        // (Replace these with your actual raw variables if you have them, e.g., TabControl::LR10KLoad)
        // Static variables remember their value between loop iterations
        static double last_valid_load = 0.0;
        static double last_valid_ext = 0.0;

        // The current load and extension (numbers, not texts parsed back: the texts were also written by another thread)
        double currentLoad = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getLoad();
        double currentExt = LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getExtension();
        if (std::isnan(currentLoad)) currentLoad = last_valid_load;
        if (std::isnan(currentExt)) currentExt = last_valid_ext;

        // Update our memory for the next loop
        last_valid_load = currentLoad;
        last_valid_ext = currentExt;

        // 2. Safe denominators
        double A_0 = tabData->area > 0 ? tabData->area : 1.0;
        double L_0 = tabData->length > 0 ? tabData->length : 1.0;

        // 3. Calculate current Stress & Strain
        double current_stress = LR10KAppGlobals::CalcSigma_e(currentLoad, A_0);
        double current_strain = LR10KAppGlobals::CalcEpsilon_e(currentExt, L_0);

        // 4. Draw Stress
        std::string strY = "Stress:    %.2f "; // Added spacing to align with Strain
        strY.append(LR10KAppGlobals::GetUnitOption<const char*>(3));
        ImGui::TextColored(textColor, strY.c_str(), current_stress);

        // 5. Draw Strain
        std::string strX = "Strain:    %.3f %%";
        ImGui::TextColored(textColor, strX.c_str(), current_strain*100);
        ImGui::PopFont();
    }
    else
    {
        ImGui::PushFont(Extra::fonts.jetbrainsFont);
        // Draw standard Load
        std::string strY = "Load:      %s ";
        strY.append(LR10KAppGlobals::GetUnitOption<const char*>(1));
        ImGui::TextColored(textColor, strY.c_str(), LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getNice_load().c_str());

        // Draw standard Extension
        std::string strX = "Extension: %s ";
        strX.append(LR10KAppGlobals::GetUnitOption<const char*>(0));
        ImGui::TextColored(textColor, strX.c_str(), LR10KDataDeEncryptionSystem::InterpetWrittenRingBufferData_getNice_extension().c_str());
        ImGui::PopFont();
    }
}

void AppMainWidgets::CrucialPointsWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    ImGui::Text("You can undo a point with Ctrl+Z.");
    ImGui::Spacing();

    // Add a automatic UTS point if no one is added yet
    ImGui::BeginDisabled(!tabData->test_finished);

    if (ImGui::Button("Find UTS"))
    {
        tabData->AssignPoint_UltimateTensileStrength(tabData);
    }

    ImGui::SameLine();

    // Add the button to spawn E-Modulus bounds
    if (ImGui::Button("Add custom E-Modulus Bounds"))
        DockingApps::calculator.AddEmoduleBounds(tabData);
    ImGui::SetItemTooltip("Adds the lower and upper E-modulus limits (if there are none yet) at the ends of\nthe straight part of the curve. Move them with Ctrl+click.");

    if (ImGui::Button("Auto-place E-Modulus and Yield"))
        DockingApps::calculator.AutoPlacePoints(tabData, true);
    ImGui::SetItemTooltip("Replaces the E-modulus limits, the yield strength and the proportional limit:\n"
        "- E-modulus limits: the ends of the steepest straight part between 10 %% and 50 %% of the maximum load\n"
        "  (skips the slack at the start);\n"
        "- Yield strength: Rp0.2, where the curve falls below the elastic line moved by 0.2 %% strain;\n"
        "- Proportional limit: the same at 0.01 %% (Rp0.01).\n"
        "The yield points need the gauge length (L0). Done automatically at the end of a test for points\n"
        "that are not placed yet. UTS and fracture are not changed.");

    ImGui::EndDisabled();

    ImGui::Text("More settings under 'Stress Calculation'\ninside the Material Properties view.");

    ImGui::Separator();
    ImGui::Spacing();
    ImGui::SeparatorText("Crucial points added");

    ImGui::PushFont(Extra::fonts.jetbrainsFont);

    // Options for crucial points
    if (!tabData->plot_dataPoints.empty())
    {
        std::vector<std::tuple<ImPlotPoint, int>>* pointData = &tabData->plot_dataPoints;

        for (int i = 0; i < (int)pointData->size(); i++)
        {
            // Push an ID for the whole block so we don't need manual string IDs everywhere
            ImGui::PushID(i);

            ImGui::Text("{%d}", i);

            // 1. Get the raw saved point
            ImPlotPoint raw_pt = std::get<ImPlotPoint>(pointData->at(i));

            // 2. Safely grab the area and length for math
            double A_0 = tabData->area > 0 ? tabData->area : 1.0;
            double L_0 = tabData->length > 0 ? tabData->length : 1.0;

            // 3. Draw text based on which graph is currently toggled
            if (LR10KAppGlobals::showStressStrain)
            {
                double current_stress = LR10KAppGlobals::CalcSigma_e(raw_pt.y, A_0);
                double current_strain = LR10KAppGlobals::CalcEpsilon_e(raw_pt.x, L_0);

                std::string strY = "Stress: %.2f ";
                strY.append(LR10KAppGlobals::GetUnitOption<const char*>(3));
                ImGui::Text(strY.c_str(), current_stress);

                std::string strX = "Strain: %.3f %%";
                ImGui::Text(strX.c_str(), current_strain*100);
            }
            else
            {
                std::string strY = "Load: %.0f ";
                strY.append(LR10KAppGlobals::GetUnitOption<const char*>(1));
                ImGui::Text(strY.c_str(), raw_pt.y);

                std::string strX = "Extension: %.2f ";
                strX.append(LR10KAppGlobals::GetUnitOption<const char*>(0));
                ImGui::Text(strX.c_str(), raw_pt.x);
            }

            // --------------------------------------------------------
            // REMOVE BUTTON LOGIC
            // --------------------------------------------------------
            if (ImGui::Button("Remove"))
            {
                tabData->plot_dataPoints.erase(tabData->plot_dataPoints.begin() + i);

                PlaySoundEffect("buttonClick0");
                DockingApps::console.AddLog("GUI: Removed a crucial point from plot.");

                // Trigger recalculation!
                tabData->NeedsRecalculation.markAsUnsaved = true;
                tabData->NeedsRecalculation.recalculate = true;

                // FIX FOR VECTOR LOOPING BUG
                i--; // Decrement i so we don't skip the next item in the vector!
                ImGui::PopID();
                continue; // Skip the rest of the loop for this deleted item
            }

            ImGui::SameLine();

            // --------------------------------------------------------
            // COMBO SELECTION LOGIC
            // --------------------------------------------------------
            bool comboTension = false;
            bool comboCompression = false;

            if (tabData->tension || (!tabData->tension && 0 == tabData->compressionOptionPicked))
            {
                comboTension = ImGui::Combo("##PointType", &std::get<int>(pointData->at(i)), TabControl::plot_items, IM_ARRAYSIZE(TabControl::plot_items));
            }
            else
            {
                if (ImGui::BeginCombo("##PointType", TabControl::plot_items[std::get<int>(pointData->at(i))]))
                {
                    for (int n = 0; n < IM_ARRAYSIZE(TabControl::plot_items); n++)
                    {
                        const bool is_selected = (std::get<int>(pointData->at(i)) == n);

                        // Disable options for compression that is not supposed to be available
                        ImGui::BeginDisabled(n == 0 || n == 1 || n == 3 || n == 5 || n == 6);
                        if (ImGui::Selectable(TabControl::plot_items[n], is_selected))
                        {
                            std::get<int>(pointData->at(i)) = n;
                            comboCompression = true;
                        }
                        ImGui::EndDisabled();

                        if (is_selected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }

            // If the user changed the point type, trigger a recalculation!
            if (comboTension || comboCompression)
            {
                tabData->NeedsRecalculation.markAsUnsaved = true;
                tabData->NeedsRecalculation.recalculate = true;
                PlaySoundEffect("buttonClick0");
            }

            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::PopID(); // Match the PushID at the top of the loop
        }

        ImGui::Spacing();
    }

    ImGui::PopFont();
}

void AppMainWidgets::DescriptionWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    //ImGui::SeparatorText("Description: Important details");
    ImGui::Spacing();
    ImGui::Text("You can use Ctrl+Enter for newlines;\nmax 5 newlines.");

    // 1. SYNC FROM TAB TO UI (File Load & Tab Switch Fix)
    // Grab the unique ID of the input box we are about to draw
    ImGuiID descID = ImGui::GetID("##description");

    // If the user is NOT actively clicked into/typing in this specific box, 
    // it is safe to load the saved description from the tab into the UI buffer!
    if (ImGui::GetActiveID() != descID)
    {
        // Copy the tab's description into the global buffer safely
        snprintf(TabControl::tempDescription, IM_ARRAYSIZE(TabControl::tempDescription), "%s", tabData->description.c_str());
    }

    // 2. DRAW THE WIDGET
    static ImGuiInputTextFlags flags = ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_NoUndoRedo;

    // InputTextMultiline returns 'true' on the exact frames that the user modifies the text
    bool textChanged = ImGui::InputTextMultiline("##description", TabControl::tempDescription, IM_ARRAYSIZE(TabControl::tempDescription), ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 7), flags);

    // 3. SYNC FROM UI TO TAB
    if (textChanged)
    {
        // Insert into tabData - but limit it to 87*5 chars
        std::string tempStr(TabControl::tempDescription);
        if (tempStr.length() < (static_cast<unsigned long long>(87) * 5))
        {
            tabData->description = tempStr;

            tabData->MarkTabAsUnsaved();
        }
    }
}

void AppMainWidgets::ControlTestingCycleWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    // Size: two columns that fill the panel, with the same gap between the buttons as around them (the panel's
    // padding; SidePanelContainer sets ItemSpacing to it). The sizes used to be fixed (180 x 60 px), so the gap at
    // the right edge and at the bottom depended on the panel's size.
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float avail = ImGui::GetContentRegionAvail().x;
    const float sizeWidth = IM_TRUNC((avail - gap) / 2.0f);
    const float sizeWidthRight = avail - gap - sizeWidth; // The right column takes the odd pixel
    const float sizeHeight = IM_ROUND(ImGui::GetFontSize() * 3.3f);

    ImGui::BeginDisabled(!LR10KAppGlobals::MachineStatus().IsMachineConnected() && !mainGUIGlobals::useDemoMode);

    // When starting a test
    ImGui::BeginDisabled(
        tabData->test_finished
        || tabData->test_unfinished_test_started
        || tabData->test_running_test
        || (!LR10KAppGlobals::MachineStatus().IsZeroPointSet() && !mainGUIGlobals::useDemoMode)
    );
    std::string buttonType1Text = "Set Storage Folder";
    if (tabData->current_temp_preSaveLocation != "")
        buttonType1Text = "Start Test";

    // The dimensions the test will start with (the tab's own, or the global values): see SpecimenForNextTest
    const TestCalc::Specimen nextSpecimen = LR10KControlSystem::SpecimenForNextTest(tabData);
    const bool tinyDimensions = TestCalc::HasDimensions(nextSpecimen)
        && (nextSpecimen.length < 0.1
            || (nextSpecimen.crossSection == MaterialCalc::Circular ? nextSpecimen.diameter < 0.1
                                                                    : (nextSpecimen.thickness < 0.1 || nextSpecimen.width < 0.1)));

    if (Extra::widgets.widgetCreate_ButtonType1(buttonType1Text.c_str(), {sizeWidth, sizeHeight}, ThemeApply::ButtonRole::Primary))
    {
        // (This used to check the tab's own thickness/width, which are 0.01 placeholders on a new tab: the
        // warning showed every time the global dimensions were used, and circular specimens were not checked.)
        if (tabData->current_temp_preSaveLocation != "" && tinyDimensions)
        {
            // Open a warning popup instead of starting the test
            ImGui::OpenPopup("Dimensions Warning");
        }
        else
        {
            // Dimensions look good!
            DockingApps::console.ExecCommand(tabData, "start");
        }

        g_WindowStates.show_extensiometer = false;
    }

    // Why the button cannot be used right now, or what it will do (tooltips also show on disabled buttons)
    {
        const char* startTooltip = nullptr;
        if (!LR10KAppGlobals::MachineStatus().IsMachineConnected() && !mainGUIGlobals::useDemoMode)
            startTooltip = "Connect to the LR 10K first:\nPC Config. > connect a COM port, then \"Connect PC\".";
        else if (tabData->test_finished)
            startTooltip = "This test is finished.\nStart the next test in a new tab (\"+ New Test\").";
        else if (tabData->test_unfinished_test_started || tabData->test_running_test)
            startTooltip = "A test is running in this tab.";
        else if (!LR10KAppGlobals::MachineStatus().IsZeroPointSet() && !mainGUIGlobals::useDemoMode)
            startTooltip = "Set the zero point first (\"Set zero point\").";
        else if (tabData->current_temp_preSaveLocation == "")
            startTooltip = "Choose the folder where this test is saved automatically.\nAfter that, this button starts the test.";
        else if (!TestCalc::HasDimensions(nextSpecimen))
            startTooltip = "Enter the specimen dimensions in the Calculator first.";
        else
            startTooltip = "Start the test with the current settings. Hotkey: F7";
        ImGui::SetItemTooltip("%s", startTooltip);
    }

    // Dimensions Warning Popup
    if (ImGui::BeginPopupModal("Dimensions Warning", NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("A specimen dimension is smaller than 0.1 %s.", LR10KAppGlobals::GetUnitOption<const char*>(0));
        ImGui::Text("This will cause extreme Stress/Strain values.");
        ImGui::Separator();

        if (ImGui::Button("Fix Dimensions", ImVec2(140, 0))) {
            g_WindowStates.show_calculator = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();

        if (ImGui::Button("I know, start anyway", ImVec2(200, 0))) {
            // Dimensions look good!
            DockingApps::console.ExecCommand(tabData, "start");
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    mainGUIGlobals::popUp_DimensionsNotAdded();
    LR10KControlSystem::DrawStartSpeedQuestion();
    ImGui::EndDisabled();

    // When ending a test
    ImGui::SameLine();
    ImGui::BeginDisabled(
        !tabData->test_unfinished_test_started
        || tabData->test_finished);
    if (Extra::widgets.widgetCreate_ButtonType1("End Test", { sizeWidthRight, sizeHeight }, ThemeApply::ButtonRole::Danger))
        DockingApps::console.ExecCommand(tabData, "end");
    ImGui::SetItemTooltip("Hotkey: F8");
    ImGui::EndDisabled();

    // When pausing a test
    ImGui::BeginDisabled(
        !tabData->test_running_test
        || !tabData->test_unfinished_test_started);
    if (Extra::widgets.widgetCreate_ButtonType1("Pause Test", { sizeWidth, sizeHeight }))
        DockingApps::console.ExecCommand(tabData, "pause");
    ImGui::SetItemTooltip("Hotkey: F9");
    ImGui::EndDisabled();

    // When continuing a test
    ImGui::SameLine();
    ImGui::BeginDisabled(
        tabData->test_running_test
        || !tabData->test_unfinished_test_started);
    if (Extra::widgets.widgetCreate_ButtonType1("Continue Test", { sizeWidthRight, sizeHeight }))
        DockingApps::console.ExecCommand(tabData, "continue");
    if (TabControl::CheckIfDistanceTravelControlActivated() && TabControl::LR10KTravelDistanceActionAfter == 1)
        ImGui::SetItemTooltip("Hotkey: F7\nTest will only be able to continue, if the distance travelled is less than the distance set.");
    else
        ImGui::SetItemTooltip("Hotkey: F7");
    ImGui::EndDisabled();

    // When pausing a test

    ImGui::BeginDisabled(!LR10KAppGlobals::MachineStatus().IsMachineConnected() || tabData->test_finished);
    if (Extra::widgets.widgetCreate_ButtonType1("Set zero point", { sizeWidth, sizeHeight }))
    {
        if (LR10KControlSystem::SetZeroPoint(tabData))
        {
            PlaySoundEffect("setZeroPoint");
        }
    }
    ImGui::SetItemTooltip("Hotkey: F6\nZero point will also be set automatically\nwhen applying a setup (or Start Test).");
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::BeginDisabled(mainGUIGlobals::useDemoMode || !LR10KAppGlobals::MachineStatus().IsMachineConnected() || tabData->test_running_test);
    if (Extra::widgets.widgetCreate_ButtonType1("Return to zero point", { sizeWidthRight, sizeHeight }))
        DockingApps::console.ExecCommand(tabData, "rezero");
    ImGui::SetItemTooltip("Move back to the zero point. Hotkey: F5");
    ImGui::EndDisabled();

    ImGui::EndDisabled();
}

void AppMainWidgets::ControlNavigationWindowDraw(TabControl::TabTestDataClass* tabData)
{
    if (tabData == nullptr) return;

    // Size: rows that fill the panel, with the same gap between the buttons as around them (see
    // ControlTestingCycleWindowDraw). First row Stop (a bit wider), Up, Down; second row Fast up, Fast down.
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float avail = ImGui::GetContentRegionAvail().x;
    const float sizeHeight1 = IM_ROUND(ImGui::GetFontSize() * 5.2f);
    const float sizeHeight2 = sizeHeight1;
    const float sizeWidthStop = IM_TRUNC((avail - 2.0f * gap) * 0.36f);
    const float sizeWidth1 = IM_TRUNC((avail - 2.0f * gap - sizeWidthStop) / 2.0f);
    const float sizeWidthDown = avail - 2.0f * gap - sizeWidthStop - sizeWidth1; // Takes the odd pixel
    const float sizeWidth2 = IM_TRUNC((avail - gap) / 2.0f);
    const float sizeWidth2Right = avail - gap - sizeWidth2;

    static bool disableControl[4]{ false, false, false, false };
    auto disableAllControls = []()
        {
            disableControl[0] = false;
            disableControl[1] = false;
            disableControl[2] = false;
            disableControl[3] = false;
        };

    // Check if machine suddenly stopped, becuase of maybe overload of 50 N when jogging down or up
    if (defaultValuesGUI::resetNavigationGUIButtons)
    {
        defaultValuesGUI::resetNavigationGUIButtons = false;
        disableAllControls();
    }

    // -------------------------------------------------------------------------
    // ------------------------------- Key Press -------------------------------
    // -------------------------------------------------------------------------

    static bool GoingUP = false;
    static bool GoingDOWN = false;
    static bool TranslationFastKeyIsPressed = false;

    if (tabData->test_unfinished_test_started)
    {
        // If test is not paused
        if (tabData->test_running_test)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_F8))
                LR10KControlSystem::EndTest(tabData);
            else if (ImGui::IsKeyPressed(ImGuiKey_F9))
                LR10KControlSystem::PauseTest(tabData);
        }
        else
        {
            // Paused: F7 continues, F8 ends (the same keys as for starting/ending). This used to be F1/F2, which
            // are STOP/UP when no test runs: pressing F2 to move up after a pause ended the test.
            if (ImGui::IsKeyPressed(ImGuiKey_F7))
                LR10KControlSystem::ContinueTest(tabData);
            else if (ImGui::IsKeyPressed(ImGuiKey_F8))
                LR10KControlSystem::EndTest(tabData);
        }
    }
    else
    {
        // Pressed (only 1 at the time)
        if (ImGui::IsKeyPressed(ImGuiKey_F1))
        {
            GoingUP = false;
            GoingDOWN = false;
            LR10KControlSystem::Translation_STOP(tabData);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F2))
        {
            GoingUP = true;
            GoingDOWN = false;
            LR10KControlSystem::Translation_UP(tabData);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F3))
        {
            GoingUP = false;
            GoingDOWN = true;
            LR10KControlSystem::Translation_DOWN(tabData);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F4))
        {
            // We only want to execute this one time
            if (!TranslationFastKeyIsPressed)
            {
                TranslationFastKeyIsPressed = true;

                if (GoingUP)
                    LR10KControlSystem::Translation_FASTUP_press(tabData);
                if (GoingDOWN)
                    LR10KControlSystem::Translation_FASTDOWN_press(tabData);
            }
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F5))
        {
            LR10KControlSystem::ReturnToZeroPoint(tabData);
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F6))
        {
            if (LR10KControlSystem::SetZeroPoint(tabData))
                PlaySoundEffect("setZeroPoint");
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_F7))
        {
            // Same rules as the Start Test button (it is greyed out without a zero point; F7 used to start anyway)
            const bool connected = LR10KAppGlobals::MachineStatus().IsMachineConnected() || mainGUIGlobals::useDemoMode;
            const bool zeroPointSet = LR10KAppGlobals::MachineStatus().IsZeroPointSet() || mainGUIGlobals::useDemoMode;
            if (connected && zeroPointSet && !tabData->test_finished)
                LR10KControlSystem::StartTest(tabData);
            else if (connected && !zeroPointSet)
                DockingApps::console.AddLog("[warning] F7: set the zero point first (F6 or \"Set zero point\").");
        }

        // Released (only 1 at the time)
        if (ImGui::IsKeyReleased(ImGuiKey_F4))
        {
            if (GoingUP)
                LR10KControlSystem::Translation_FASTUP_release();
            if (GoingDOWN)
                LR10KControlSystem::Translation_FASTDOWN_release();

            // Reset
            GoingUP = false;
            GoingDOWN = false;
            TranslationFastKeyIsPressed = false;
        }

        if (
            ImGui::IsKeyDown(ImGuiKey_F1)
            || ImGui::IsKeyDown(ImGuiKey_F2)
            || ImGui::IsKeyDown(ImGuiKey_F3)
            || ImGui::IsKeyDown(ImGuiKey_F4)
            || ImGui::IsKeyReleased(ImGuiKey_F4)
            || ImGui::IsKeyDown(ImGuiKey_F5)
            || ImGui::IsKeyDown(ImGuiKey_F6)
            || ImGui::IsKeyDown(ImGuiKey_F7)
            || ImGui::IsKeyDown(ImGuiKey_F8)
            )
            disableAllControls();
    }

    mainGUIGlobals::popUp_DimensionsNotAdded();
    LR10KControlSystem::DrawStartSpeedQuestion();

    // -------------------------------------------------------------------------
    // ------------------------------- Key Press -------------------------------
    // -------------------------------------------------------------------------

    ImGui::BeginDisabled(
        (!mainGUIGlobals::useDemoMode || !mainGUIGlobals::useDemoModeLiveExtension)
        && (!LR10KAppGlobals::MachineStatus().IsMachineConnected()
            || (tabData->test_unfinished_test_started))
    );

    // Stop
    if (Extra::widgets.widgetCreate_ButtonType1("Stop", { sizeWidthStop, sizeHeight1 }, ThemeApply::ButtonRole::Danger))
    {
        DockingApps::console.ExecCommand(tabData, "stop");
        disableAllControls();
    }
    ImGui::SetItemTooltip("Stop the crosshead. Hotkey: F1");

    // Up
    ImGui::SameLine();
    ImGui::BeginDisabled(disableControl[0]);
    if (Extra::widgets.widgetCreate_ButtonType1("Up", { sizeWidth1, sizeHeight1 }))
    {
        DockingApps::console.ExecCommand(tabData, "up");

        disableAllControls();
        disableControl[0] = true;

        GoingUP = true;
        GoingDOWN = false;
    }
    ImGui::SetItemTooltip("Move the crosshead up. Hotkey: F2");
    ImGui::EndDisabled();

    // Down
    ImGui::SameLine();
    ImGui::BeginDisabled(disableControl[1]);
    if (Extra::widgets.widgetCreate_ButtonType1("Down", { sizeWidthDown, sizeHeight1 }))
    {
        DockingApps::console.ExecCommand(tabData, "down");

        disableAllControls();
        disableControl[1] = true;

        GoingUP = false;
        GoingDOWN = true;
    }
    ImGui::SetItemTooltip("Move the crosshead down. Hotkey: F3\n(Stops by itself if the load rises above 50 N; see Zero Point & Safety.)");
    ImGui::EndDisabled();

    // Fast up
    // ImGui::BeginDisabled(disableControl[2]);
    if (Extra::widgets.widgetCreate_ButtonType1("Fast up", { sizeWidth2, sizeHeight2 }))
    {
        DockingApps::console.ExecCommand(tabData, "fup");

        disableAllControls();
        disableControl[2] = true;
    }
    if (ImGui::IsItemActivated())
        LR10KControlSystem::Translation_FASTUP_press(tabData);
    else if (ImGui::IsItemDeactivated())
        LR10KControlSystem::Translation_FASTUP_release();
    ImGui::SetItemTooltip("Hold to move up fast. Hotkey: F2, then hold F4"); // (after the press/release checks: those must look at the button)
    // ImGui::EndDisabled();

    // Fast down
    ImGui::SameLine();
    // ImGui::BeginDisabled(disableControl[3]);
    if (Extra::widgets.widgetCreate_ButtonType1("Fast down", { sizeWidth2Right, sizeHeight2 }))
    {
        DockingApps::console.ExecCommand(tabData, "fdown");

        disableAllControls();
        disableControl[3] = true;
    }
    if (ImGui::IsItemActivated())
        LR10KControlSystem::Translation_FASTDOWN_press(tabData);
    else if (ImGui::IsItemDeactivated())
        LR10KControlSystem::Translation_FASTDOWN_release();
    ImGui::SetItemTooltip("Hold to move down fast. Hotkey: F3, then hold F4"); // (after the press/release checks: those must look at the button)
    // ImGui::EndDisabled();

    ImGui::EndDisabled();
}

void AppMainWidgets::DocumentationWindowDraw(bool* p_open)
{
    ImGui::SetNextWindowPos(ImVec2(200, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1000, 700), ImGuiCond_FirstUseEver); // Was set every frame: the window could not be resized

    if (!ImGui::Begin("Documentation", p_open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse))
    {
        ImGui::End();
        return;
    }

    // A bullet with text that wraps at the window edge (BulletText does not wrap)
    auto Item = [](const char* text) { ImGui::Bullet(); ImGui::TextWrapped("%s", text); };
    // A numbered step: bold-ish number, wrapped text
    auto Step = [](int n, const char* title, const char* text) {
        ImGui::TextColored(ThemeApply::Col(CurrentThemePalette().accent), "%d.", n);
        ImGui::SameLine();
        ImGui::TextWrapped("%s %s", title, text);
    };

    ImGui::TextWrapped("Video training tutorials (\"Setup\" and \"Completing a test\" are mandatory to complete for safety reasons!):");
    // The video buttons use the theme's button colours (each had its own bright colour: unreadable on light themes)
    if (ImGui::Button("GUI", { 200, 35 }))
        Extra::tools.PlayVideo("videos\\lr10k_gui.mp4");
    ImGui::SetItemTooltip("An overview of the windows and functions in the software,\nand of the settings for the software and for the LR 10K.");
    ImGui::SameLine();

    if (ImGui::Button("Setup", { 200, 35 }))
        Extra::tools.PlayVideo("videos\\lr10k_setup.mp4");
    ImGui::SetItemTooltip("How to set up the LR 10K with the software,\nand which settings suit which materials.");
    ImGui::SameLine();

    if (ImGui::Button("Completing a test", { 200, 35 }))
        Extra::tools.PlayVideo("videos\\lr10k_completeatest.mp4");
    ImGui::SetItemTooltip("What to check before \"Start Test\",\nand how to handle the data when the test is finished.");
    ImGui::SameLine();

    if (ImGui::Button("Using an extensometer", { 200, 35 }))
        Extra::tools.PlayVideo("videos\\lr10k_usinganextensiometer.mp4");
    ImGui::SetItemTooltip("How to run a test with the optical (camera) extensometer.");

    ImGui::Spacing();

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Get started: one test, step by step"))
    {
        ImGui::Spacing();
        ImGui::TextDisabled("To practise without the machine: GUI Settings > LR 10K Simulation > Activate.");
        ImGui::Spacing();
        Step(1, "Connect.", "PC Config. > pick the COM port of the LR 10K, then \"Connect PC\". The console says when it is connected; "
            "the machine's state is shown on the right of the menu bar.");
        Step(2, "Set up the test.", "In Settings: tension or compression, crosshead and jog speed, the specimen's dimensions "
            "(thickness and width, or diameter, and the gauge length L0), units and the load limit. Then press \"Apply to LR 10K\".");
        Step(3, "Clamp the specimen.", "Move the crosshead with Up/Down (F2/F3, hold F4 for fast) until the specimen sits in the grips "
            "without load. Press \"Set zero point\" (F6). Choose where results are saved: File > Specify Storage Folder.");
        Step(4, "Optical extensometer (optional).", "Put two round Ø5 mm green (#00FF00) markers 50 mm apart on the specimen (see Extensometer markers in Tips). "
            "View > Extensometer, switch the camera on, press \"Pick from image\" and click the middle of a marker, choose the resolution, "
            "type the measured distance between the markers as L0, and check that Tracking shows 2 markers. "
            "\"Set zero point\" also zeroes the optical extension. Record > Record tests saves a video of each test.");
        Step(5, "Run the test.", "\"Start Test\" (F7). Pause (F9) and continue (F7) if needed; \"End Test\" (F8) after fracture. "
            "The test also ends at the load limit. If \"Start Test\" is greyed out, its tooltip says what is missing.");
        Step(6, "Check the results.", "The UTS, the E-modulus limits and the yield points (Rp0.2, Rp0.01) are placed automatically. "
            "Look at them; drag or add points if needed. Calculate in the Calculator to see the stress-strain graphs.");
        Step(7, "Save.", "Ctrl+S saves the test (.lr10k, can be opened again) and the Excel book (.xlsx). "
            "Add a short description first, so similar tests can be told apart.");
        Step(8, "Finish.", "\"Return to zero point\" (F5) and take the specimen out. \"+ New Test\" opens a tab for the next test.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Hotkeys and mouse"))
    {
        ImGui::Spacing();
        if (ImGui::BeginTable("##Hotkeys", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Key");
            ImGui::TableSetupColumn("No test running");
            ImGui::TableSetupColumn("Test running");
            ImGui::TableSetupColumn("Test paused");
            ImGui::TableHeadersRow();
            const char* rows[][4] = {
                { "F1", "Stop the crosshead", "", "" },
                { "F2 / F3", "Move up / down", "", "" },
                { "F4 (hold)", "Fast, in the direction of F2/F3", "", "" },
                { "F5", "Return to zero point", "", "" },
                { "F6", "Set zero point", "", "" },
                { "F7", "Start test", "", "Continue test" },
                { "F8", "", "End test", "End test" },
                { "F9", "", "Pause test", "" },
            };
            for (const auto& row : rows)
            {
                ImGui::TableNextRow();
                for (int c = 0; c < 4; ++c) { ImGui::TableSetColumnIndex(c); ImGui::TextUnformatted(row[c]); }
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
        Item("Ctrl+S: save (.lr10k and .xlsx). Ctrl+Alt+S: save as. Ctrl+Alt+E: save an Excel book. Ctrl+O: open a test. Ctrl+Z: remove the last crucial point.");
        Item("Graph: scroll wheel zooms, left-drag pans, double-click fits the graph to the data (or \"Reset Graph View\").");
        Item("Crucial points: Ctrl+Left click places a point exactly on the curve; drag a point to slide it along the curve.");
        Item("Ctrl+Click on a slider to type a value. Fields accept scientific notation: 1e3 = 1000.");
        Item("Ctrl+Scroll wheel over a window makes its text larger or smaller (GUI Settings > Text size for all text).");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Safety"))
    {
        ImGui::Spacing();
        Item("Keep hands out of the grips while the crosshead can move, and know where the machine's own stop button is. "
             "F1 (Stop) in the software depends on the PC, the cable and the software working.");
        Item("Translation load blocker (Settings > Zero Point & Safety, on at every start): when you move the crosshead without a test "
             "and the load rises above 50 N, it stops. Moving the other way, to relieve the load, still works.");
        Item("Load limit (Settings > Limits inside LR 10K): a running test is ended when the load reaches it, and movement stops there. "
             "It is never above the 10 kN capacity of the machine.");
        Item("Wear safety glasses for brittle specimens and composites: they can break with flying fragments.");
        Item("This is unofficial software (not made or supported by Lloyd Instruments). Use at your own risk, and check the results.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Tips"))
    {
        ImGui::Spacing();
        ImGui::SeparatorText("Windows and look");
        Item("Move a window by dragging its tab; hold Shift while dragging to dock it. GUI Settings > Defaults & Resets > Reset window layout puts every window back.");
        Item("GUI Settings > Theme: USN, NITO, Light or Dark. Text size: 90 % to 150 %. Rounded corners on or off.");
        Item("View shows or hides the Calculator, Extensometer and Console windows. The Settings button at the top right of the graph opens the Settings.");
        ImGui::SeparatorText("Tests and results");
        Item("Each test has its own tab and its own dimensions. Open .lr10k files from File > Open; they open in a new tab.");
        Item("\"Auto-place E-Modulus and Yield\" (Crucial Points) places the E-modulus limits and the yield points again.");
        Item("Slack at the start of a test: the Calculator can remove it from the extension/strain axis; the Excel book follows.");
        Item("A material without a clear yield region (e.g. PLA, brittle materials): Rp0.2 may not exist; the UTS is then the strength to report.");
        Item("The crosshead extension includes the stretch of the machine and grips, so its E-modulus is lower than the material's. "
             "Use the optical extensometer when the E-modulus matters.");
        Item("Load error (Settings > Speed & Load Cell) corrects a load cell that reads a known percentage wrong; "
             "\"Update finished test\" applies a new value to a finished test.");
        Item("What the graph shows (zoom, smoothing, graph type) is what goes into the Excel book: adjust it before saving.");
        ImGui::SeparatorText("Optical extensometer");
        Item("Markers: two round dots, Ø5 mm, bright green (#00FF00) matt paper, glued flat, 50 mm apart (L0 = 50 mm, or the distance you measure). "
             "The laser-cut sheet (FlexiDESIGNER .fs / .dxf, Ø6 mm circles on printed A4), the laser settings, a 3D-printed placement guide "
             "and 3D-printable specimens are in the \"extensometer-tracking-marker\" release on GitHub; see docs/extensometer-markers.md.");
        Item("Even light without reflections matters most. The Mask (binary) and Side by side tabs show what is found as a marker.");
        Item("Marker colour: \"Pick from image\" (Color Segmentation), then click the middle of a marker in the camera image. Any colour works, also red. "
             "White or black markers cannot be picked (no colour): use the White or Black button.");
        Item("Higher resolution gives finer strain; if the frames per second drop a lot, choose a lower one.");
        Item("Smoothing (default 0.25 s): more is calmer but lags the load. Dead-band (default 0.05 px): keep it about 1-2 times the measured noise shown under it.");
        Item("Measured noise (under Dead-band): how much the marker distance jumps from frame to frame while nothing moves. "
             "Below 0.05 px is good. Higher: move the camera closer so L0 spans more pixels, use more light (less image noise), "
             "or a lower resolution with a higher frame rate. \"Whole-pixel centres in N % of frames\" means a marker is partly hidden "
             "(by a grip or its shadow) or touches the edge of the region of interest.");
        Item("If the markers are lost for half a second during a test, the test is paused and a message asks: \"End test\" "
             "(the specimen broke) or \"Keep paused\" (find the markers again, then Continue Test, F7).");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    // What to choose for a test, and why (the conditions behind the warnings and options)
    if (ImGui::CollapsingHeader("Test conditions: speed, E-modulus, notched specimens"))
    {
        ImGui::Spacing();
        ImGui::SeparatorText("Test speed and a trusted E-modulus");
        Item("The machine sends about 10 samples per second. The E-modulus is the slope between the two E-modulus limits, "
             "so it needs at least 10 samples there (about 20 is good). With fewer, the E-modulus and Rp0.2 (which uses its line) "
             "are not to be trusted; the strength (UTS) is still fine.");
        Item("The stiffer the material, the shorter the straight (elastic) part: about 0.2 % strain for steel, 0.4 % for aluminium, "
             "1.5 % for PLA. Example: aluminium with L0 = 29 mm stretches about 0.12 mm elastically; at 40 mm/min that takes 0.2 s, "
             "only 2 samples. At 1 mm/min it takes 7 s, about 70 samples.");
        Item("The standards measure the E-modulus at about 1 mm/min (ISO 527-1 for plastics, ISO 6892-1 for metals), at least until "
             "past the yield point. The default crosshead speed is 5 mm/min.");
        Item("Above 5 mm/min, Start Test (F7) asks first: start at 5 mm/min, start at the chosen speed (fine when only the strength "
             "matters), or cancel.");
        Item("After a test with too few samples between the limits, a warning above the graph says so and suggests a speed for the next test.");

        ImGui::SeparatorText("Crosshead extension or optical extensometer");
        Item("Without the extensometer, the extension is the crosshead's travel. It includes the stretch of the machine, the grips "
             "and slip in the grips, so the E-modulus comes out too low. Good for the strength (UTS) and a rough curve.");
        Item("For the E-modulus, use the optical extensometer: it measures between two markers on the specimen itself. "
             "Type the measured distance between the markers as L0.");

        ImGui::SeparatorText("Slack at the start (toe region)");
        Item("A curve that starts flat (slack, the specimen settling in the grips) adds strain that is not the material's. "
             "\"Toe compensation\" (above the graph) moves the start of the strain axis to where the straight elastic line reaches "
             "zero load (ISO 527-1, ASTM D638). \"Follow\" keeps it in step when the E-modulus limits are moved.");

        ImGui::SeparatorText("Notched specimens");
        Item("Tick \"Notched specimen\" in the Calculator (tension tests), and enter the dimensions at the notch (the smallest cross-section).");
        Item("The result is the net-section strength: maximum load / area at the notch. With the tensile strength of an un-notched "
             "specimen of the same material, also the notch strength ratio (net-section strength / un-notched strength): "
             "above 1 the notch made it stronger (typical for ductile metals), below 1 the material is notch-sensitive.");
        Item("The E-modulus, yield and elongation are left out (in the app and in Excel): the strain gathers in the notch, so they "
             "would not describe the material. The speed question and warning do not apply.");

        ImGui::SeparatorText("Materials without a clear yield, and sudden breaks");
        Item("Brittle materials and many plastics (e.g. PLA) break without a clear yield region: Rp0.2 may not exist or may sit "
             "close to the break. The UTS is then the strength to report.");
        Item("A specimen that shatters can make the extensometer lose the markers before the load drops: the test is paused and "
             "you are asked. Choose \"End test\". Wear safety glasses for brittle specimens.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Calculations"))
    {
        ImGui::Spacing();
        ImGui::SeparatorText("Tension and compression");
        Item("Engineering stress σ_e = F / A_0, engineering strain ε_e = ΔL / L_0 (A_0: width × thickness, or π d² / 4).");
        Item("True stress σ_t = σ_e × (1 + ε_e), true strain ε_t = ln(1 + ε_e) (valid up to the UTS, before necking).");
        Item("E-modulus: slope of the least-squares line through the stress-strain points between the two E-modulus limits.");
        ImGui::SeparatorText("Automatic points (placed when a test ends)");
        Item("UTS: the maximum load.");
        Item("E-modulus limits: the ends of the steepest straight part of the curve between 10 % and 50 % of the maximum load "
             "(so the slack at the start is not used).");
        Item("Yield strength Rp0.2: the elastic line moved 0.2 % strain to the right, from where it reaches zero load; "
             "where the curve falls below it (offset method of the tensile test standards). Rp0.01 (proportional limit): the same with 0.01 %.");
        Item("The yield points need the gauge length L0, and are not placed for 3-point bending. Always check them.");
        ImGui::SeparatorText("3-point bending (span L, width w, thickness t, slope m of the load-deflection line)");
        Item("Maximum bending moment M = F × L / 4.");
        Item("Flexural strength σ_f = 3 F L / (2 w t²).");
        Item("Flexural modulus E_f = m L³ / (4 w t³).");
        ImGui::SeparatorText("Units");
        Item("SI or English Engineering (GUI Settings > Unit type). Only what is shown is converted; the .lr10k file and the setup sent to the LR 10K are always in N and mm.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Files and folders"))
    {
        ImGui::Spacing();
        Item("Tests (.lr10k) and Excel books (.xlsx): the storage folder you choose (File > Specify Storage Folder). Extensometer videos: its Recordings folder.");
        Item("Autosave: while a test runs (every 5 s) and until it is saved, a copy is kept in %LOCALAPPDATA%\\LR10K\\Autosave. "
             "After a crash or power cut, the next start offers to open the unsaved tests again.");
        Item("Settings and window layout: %LOCALAPPDATA%\\LR10K (lr10k_settings.ini, imgui.ini). Deleting a file resets it at the next start.");
        Item("Crash reports: Documents\\LR10K crash reports (PC Config. > Troubleshooting > Open crash report folder). Send both files to the developers.");
        Item("Serial logs for connection problems: PC Config. > Troubleshooting > Log serial traffic to file, then Connect PC. Saved in Documents\\LR10K serial logs.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("LR 10K commands (for developers)"))
    {
        ImGui::Spacing();
        ImGui::TextWrapped("The bytes the software exchanges with the LR 10K, found by recording the original DOS software. "
            "The full recorded sequences are in the user guide on GitHub (docs/index.md); the code is in LR10KProtocol.h.");
        ImGui::TextDisabled("\"A -> B\" = byte A followed by byte B.");
        ImGui::SeparatorText("Commands (PC to LR 10K)");
        Item("0xB6 give status, 0xC0 send data, 0xC1 stop data, 0x9F start/continue test (applies the setup), 0x80 disconnect.");
        Item("Crosshead: 0x81 stop, 0x82 set zero point, 0x83 return to zero point, 0x84 up, 0x85 down, 0x86 fast up, 0x87 fast down.");
        ImGui::SeparatorText("Setup (PC to LR 10K)");
        Item("Test speed: 0xD3 -> 0x07 -> 0x00 -> 0xD1 -> 0x02 -> 8 bytes (double).");
        Item("Jog speed: 0xD3 -> 0x02 -> 0x02 -> 0xD1 -> 0x06 -> 8 bytes (double).");
        Item("Test type: 0xD3 -> 0x06 -> 0x02 -> 0xD5 -> 0x01 -> 1 byte: 0x00 tension, 0x01 compression.");
        Item("Extensometer range: 0xD5 -> 0x09 -> 0x00 -> 0xD1 -> 0x03 -> 8 bytes (double).");
        ImGui::SeparatorText("Replies (LR 10K to PC)");
        Item("Status (0xB6 + 1 byte): 0x00 ready, 0x40 stopped fast movement, 0x41 going up, 0x61 going down.");
        Item("Warning (0xBF + 1 byte): 0x00 OK, 0x02 tension overload (down only), 0x06 compression overload (up only), 0x0C extension range exceeded (error 12).");
        Item("0xB1: the range multiplier of the load/extension readings.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Software used, and licenses"))
    {
        ImGui::Spacing();
        Item("Dear ImGui 1.92.5 (docking) with DirectX 12: the GUI (MIT).");
        Item("ImPlot 1.1: the graphs (MIT).");
        Item("JSON for Modern C++ 3.11.2: settings and .lr10k files (MIT).");
        Item("imgui-filebrowser: the open/save dialogs (MIT).");
        Item("libxlsxwriter, with zlib and minizip: the Excel books (BSD 2-clause, zlib).");
        Item("OpenCV 4.12, with FFmpeg: the optical extensometer and its videos (Apache 2.0, LGPL).");
        Item("Inter and JetBrains Mono: the fonts (SIL Open Font License).");
        Item("This software: MIT License. The licenses are in LICENSE.txt next to the program.");
        ImGui::Spacing();
    }

    // ---------------------------------------------------------------------------------------------------------
    if (ImGui::CollapsingHeader("Credits"))
    {
        ImGui::Spacing();
        Item("Rasmus Ullestad Relling (mechanical and systems engineering student, USN): creator and main developer of the software and its documentation. Made as a summer project in 2023, and improved since alongside an industry master's and work at USN as a Systems Engineer.");
        Item("Richard Thue (mechanical engineering teacher and lab engineer, USN): the idea, and support for the project.");
        Item("Joakim Bjørk and Olaf Hallan Graven (computer engineering teachers, USN): decoding the communication with the LR 10K.");
        Item("The students who used the software in the lab and gave feedback, and USN for access to the machine.");
        Item("The authors of the open source software above.");
        Item("AI assistants: Gemini helped develop the optical extensometer (2026). Claude Opus has been used since late 2026 to fix critical bugs, improve stability and performance, and improve the look and the documentation.");
        ImGui::Spacing();
    }

    ImGui::NewLine();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Text("University of South-Eastern Norway, Kongsberg.");
    ImGui::TextWrapped("Unofficial LR 10K Tensile Machine (1990's) Control Software (Open Source), v%s. Use at your own risk.", LR10KAppVersion);
    ImGui::Spacing();

    // Read-only fields, so the links can be selected and copied
    auto Link = [](const char* label, const char* id, const std::string& url) {
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", label);
        ImGui::SameLine(160.0f);
        ImGui::PushItemWidth(-1.0f);
        ImGui::InputText(id, (char*)url.c_str(), url.size() + 1, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_ReadOnly);
        ImGui::PopItemWidth();
    };
    const std::string repo = std::string("https://github.com/ravo10/") + LR10KAppRepository;
    Link("GitHub:", "##GitHubRepo", repo);
    Link("User guide:", "##UserGuide", repo + "/blob/main/docs/index.md");
    Link("Report a problem:", "##Issues", repo + "/issues");

    ImGui::End();
}
