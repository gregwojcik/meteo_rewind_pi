#include <algorithm>
#include <iterator>
#include <string>

#include <nlohmann/json.hpp>

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

#include "mr_globals.h"
#include "mr_settings.h"
#include "mr_units.h"

namespace {

constexpr int SETTINGS_VERSION = 10;

/* Returns string value from JSON object; missing or invalid values return empty string. */
std::string GetStringValue(const nlohmann::json& object, const char* key)
{
    const auto it = object.find(key);
    if ((it == object.end()) || (!it->is_string())) return "";

    return it->get<std::string>();
}

/* Returns path to settings file. */
wxString GetSettingsPath(const wxString& plugin_dir)
{
    return wxFileName(plugin_dir, wxS("settings.json")).GetFullPath();
}

} // namespace

/* Saves current settings to JSON file in a plugin directory. */
bool MrSettings::SaveSettings(const wxString& plugin_dir) const
{
    // create JSON object and fill it with current settings
    nlohmann::ordered_json settings;
    settings["version"] = SETTINGS_VERSION;
    settings["units"] = {
        {"temperature", GetUnitIdForUnit(m_temp_unit, TEMP_UNITS)},
        {"wind", GetUnitIdForUnit(m_wind_unit, WIND_UNITS)},
        {"speed", GetUnitIdForUnit(m_speed_unit, SPEED_UNITS)},
        {"distance", GetUnitIdForUnit(m_dist_unit, DIST_UNITS)},
        {"height", GetUnitIdForUnit(m_height_unit, HEIGHT_UNITS)},
        {"rain", GetUnitIdForUnit(m_rain_unit, RAIN_UNITS)},
        {"snowfall", GetUnitIdForUnit(m_snow_unit, SNOW_UNITS)},
        {"pressure", GetUnitIdForUnit(m_press_unit, PRESS_UNITS)}};
    settings["display"] = {
        {"manual_utc_offset", m_manual_utc_offset},
        {"use_auto_utc_offset", m_use_auto_utc_offset}};
    settings["behavior"] = {
        {"open_vis_after_fetch", m_open_vis_after_fetch},
        {"draw_day_night", m_draw_day_night}};
    settings["tooltip"] = {
        {"time", m_show_tooltip_time},
        {"position", m_show_tooltip_position},
        {"course", m_show_tooltip_course},
        {"speed", m_show_tooltip_speed}};

    // get filepath and format contents
    const wxString filepath = GetSettingsPath(plugin_dir);
    const wxString contents = wxString::FromUTF8(settings.dump(4)) + wxS("\n");

    // create temp file, write content and commit to replace original file
    wxTempFile file(filepath);
    if (!file.IsOpened()) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to open '%s' for writing", filepath.c_str());
        return false;
    }
    if (!file.Write(contents)) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to write '%s'", filepath.c_str());
        return false;
    }
    if (!file.Commit()) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to replace '%s'", filepath.c_str());
        return false;
    }

    wxLogMessage("MeteoRewind: [CONF] Settings saved to '%s'", filepath.c_str());
    return true;
}

/* Loads settings from JSON file in a plugin directory. */
bool MrSettings::LoadSettings(const wxString& plugin_dir)
{
    // get filepath and check if it exists; if not, reset to defaults and return
    const wxString filepath = GetSettingsPath(plugin_dir);
    if (!wxFile::Exists(filepath)) {
        *this = MrSettings();
        wxLogMessage("MeteoRewind: [CONF] Settings file not found at '%s'; using defaults", filepath.c_str());
        return true;
    }

    // open file and read contents; return early on error
    wxFile file(filepath);
    if (!file.IsOpened()) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to open '%s' for reading", filepath.c_str());
        return false;
    }
    wxString contents;
    if (!file.ReadAll(&contents, wxConvUTF8)) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to read '%s'", filepath.c_str());
        return false;
    }

    // parse JSON settings; return early on error
    nlohmann::json settings;
    try {
        settings = nlohmann::json::parse(contents.ToStdString(wxConvUTF8));
    }
    catch (const nlohmann::json::exception& e) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Failed to parse '%s': %s", filepath.c_str(), e.what());
        return false;
    }
    if (!settings.is_object()) {
        wxLogMessage("MeteoRewind: [CONF] ERROR: Invalid root object in '%s'", filepath.c_str());
        return false;
    }

    // check settings version; when missing/invalid/outdated, log warning
    const auto version_it = settings.find("version");
    if ((version_it == settings.end()) || (!version_it->is_number_integer()) || (*version_it != SETTINGS_VERSION)) {
        wxLogMessage("MeteoRewind: [CONF] WARNING: Incompatible settings version in '%s'; loading supported settings", filepath.c_str());
    }

    MrSettings loaded;

    /* Settings loading:
     * - for each setting, check if it exists and is valid; if so, load it
     * - if a setting is missing or invalid, retain the default value
     * - this allows for backward compatibility with older settings files
    */

    /* Units */
    const auto units_it = settings.find("units");
    if ((units_it != settings.end()) && (units_it->is_object())) {
        const auto& units = *units_it;

        loaded.SetTempUnit(
            GetUnitForUnitId(GetStringValue(units, "temperature"), loaded.GetTempUnit(), TEMP_UNITS));
        loaded.SetWindUnit(
            GetUnitForUnitId(GetStringValue(units, "wind"), loaded.GetWindUnit(), WIND_UNITS));
        loaded.SetSpeedUnit(
            GetUnitForUnitId(GetStringValue(units, "speed"), loaded.GetSpeedUnit(), SPEED_UNITS));
        loaded.SetDistUnit(
            GetUnitForUnitId(GetStringValue(units, "distance"), loaded.GetDistUnit(), DIST_UNITS));
        loaded.SetHeightUnit(
            GetUnitForUnitId(GetStringValue(units, "height"), loaded.GetHeightUnit(), HEIGHT_UNITS));
        loaded.SetRainUnit(
            GetUnitForUnitId(GetStringValue(units, "rain"), loaded.GetRainUnit(), RAIN_UNITS));
        loaded.SetSnowUnit(
            GetUnitForUnitId(GetStringValue(units, "snowfall"), loaded.GetSnowUnit(), SNOW_UNITS));
        loaded.SetPressUnit(
            GetUnitForUnitId(GetStringValue(units, "pressure"), loaded.GetPressUnit(), PRESS_UNITS));
    }

    /* Display */
    const auto display_it = settings.find("display");
    if ((display_it != settings.end()) && (display_it->is_object())) {

        // load manual time offset; only accept values available in the UI (UTC_OFFSETS_MINS)
        const auto manual_offset_it = display_it->find("manual_utc_offset");

        if ((manual_offset_it != display_it->end()) && (manual_offset_it->is_number_integer())) {
            const int offset = manual_offset_it->get<int>();

            if (std::find(std::begin(UTC_OFFSETS_MINS), std::end(UTC_OFFSETS_MINS), offset) != std::end(UTC_OFFSETS_MINS)) {
                loaded.SetManualUtcOffset(offset);
            }
        }

        // load automatic time offset flag
        const auto use_auto_offset_it = display_it->find("use_auto_utc_offset");

        if ((use_auto_offset_it != display_it->end()) && (use_auto_offset_it->is_boolean())) {
            loaded.SetUseAutoUtcOffset(use_auto_offset_it->get<bool>());
        }
    }

    /* Behavior */
    const auto behavior_it = settings.find("behavior");
    if ((behavior_it != settings.end()) && (behavior_it->is_object())) {

        const auto open_vis_it = behavior_it->find("open_vis_after_fetch");

        if ((open_vis_it != behavior_it->end()) && (open_vis_it->is_boolean())) {
            loaded.SetOpenVisAfterFetch(open_vis_it->get<bool>());
        }

        const auto day_night_it = behavior_it->find("draw_day_night");

        if ((day_night_it != behavior_it->end()) && (day_night_it->is_boolean())) {
            loaded.SetDrawDayNight(day_night_it->get<bool>());
        }
    }

    /* Tooltip */
    const auto tooltip_it = settings.find("tooltip");
    if ((tooltip_it != settings.end()) && (tooltip_it->is_object())) {

        const auto time_it = tooltip_it->find("time");
        if ((time_it != tooltip_it->end()) && (time_it->is_boolean())) {
            loaded.SetShowTooltipTime(time_it->get<bool>());
        }

        const auto position_it = tooltip_it->find("position");
        if ((position_it != tooltip_it->end()) && (position_it->is_boolean())) {
            loaded.SetShowTooltipPosition(position_it->get<bool>());
        }

        const auto course_it = tooltip_it->find("course");
        if ((course_it != tooltip_it->end()) && (course_it->is_boolean())) {
            loaded.SetShowTooltipCourse(course_it->get<bool>());
        }

        const auto speed_it = tooltip_it->find("speed");
        if ((speed_it != tooltip_it->end()) && (speed_it->is_boolean())) {
            loaded.SetShowTooltipSpeed(speed_it->get<bool>());
        }
    }

    *this = loaded;
    wxLogMessage("MeteoRewind: [CONF] Settings loaded from '%s'", filepath.c_str());
    return true;
}

void MrSettings::SetUnitPreset(UnitPreset preset)
{
    switch (preset) {
            // clang-format off
        case UnitPreset::NAUTICAL:
            m_temp_unit   = TempUnit::CELSIUS;
            m_wind_unit   = WindUnit::KT;
            m_speed_unit  = SpeedUnit::KT;
            m_dist_unit   = DistUnit::NM;
            m_height_unit = HeightUnit::M;
            m_rain_unit   = RainUnit::MM;
            m_snow_unit   = SnowUnit::CM;
            m_press_unit  = PressUnit::HPA;
            break;

        case UnitPreset::METRIC:
            m_temp_unit   = TempUnit::CELSIUS;
            m_wind_unit   = WindUnit::KMPH;
            m_speed_unit  = SpeedUnit::KMPH;
            m_dist_unit   = DistUnit::KM;
            m_height_unit = HeightUnit::M;
            m_rain_unit   = RainUnit::MM;
            m_snow_unit   = SnowUnit::CM;
            m_press_unit  = PressUnit::HPA;
            break;

        case UnitPreset::IMPERIAL:
            m_temp_unit   = TempUnit::FAHRENHEIT;
            m_wind_unit   = WindUnit::MPH;
            m_speed_unit  = SpeedUnit::MPH;
            m_dist_unit   = DistUnit::MI;
            m_height_unit = HeightUnit::FT;
            m_rain_unit   = RainUnit::INCH;
            m_snow_unit   = SnowUnit::INCH;
            m_press_unit  = PressUnit::INHG;
            break;
            // clang-format on

        case UnitPreset::CUSTOM:
            return;
    }
}

UnitPreset MrSettings::GetUnitPreset() const
{
    // create default settings (Nautical)
    MrSettings expected;

    // check if current unit set is "Nautical"
    if (m_wind_unit == WindUnit::BFT) expected.m_wind_unit = WindUnit::BFT; // allow BFT for wind
    if (IsSameUnitSet(expected)) return UnitPreset::NAUTICAL;

    // check if current unit set is "Metric"
    expected.SetUnitPreset(UnitPreset::METRIC);
    if ((m_wind_unit == WindUnit::MPS) || (m_wind_unit == WindUnit::BFT)) expected.m_wind_unit = m_wind_unit; // allow MPS, BFT for wind
    if (m_speed_unit == SpeedUnit::MPS) expected.m_speed_unit = SpeedUnit::MPS;                               // allow MPS for speed
    if (m_dist_unit == DistUnit::M) expected.m_dist_unit = DistUnit::M;                                       // allow M for distance
    if (IsSameUnitSet(expected)) return UnitPreset::METRIC;

    // check if current unit set is "Imperial"
    expected.SetUnitPreset(UnitPreset::IMPERIAL);
    if (m_wind_unit == WindUnit::BFT) expected.m_wind_unit = WindUnit::BFT; // allow BFT for wind
    if (IsSameUnitSet(expected)) return UnitPreset::IMPERIAL;

    return UnitPreset::CUSTOM;
}

bool MrSettings::IsSameUnitSet(const MrSettings& other) const
{
    return (m_temp_unit == other.m_temp_unit)
        && (m_wind_unit == other.m_wind_unit)
        && (m_speed_unit == other.m_speed_unit)
        && (m_dist_unit == other.m_dist_unit)
        && (m_height_unit == other.m_height_unit)
        && (m_rain_unit == other.m_rain_unit)
        && (m_snow_unit == other.m_snow_unit)
        && (m_press_unit == other.m_press_unit);
}

bool MrSettings::operator==(const MrSettings& other) const
{
    // Add future non-unit settings here so this remains a full-state comparison.
    return IsSameUnitSet(other)
        && (m_open_vis_after_fetch == other.m_open_vis_after_fetch)
        && (m_draw_day_night == other.m_draw_day_night)
        && (m_manual_utc_offset == other.m_manual_utc_offset)
        && (m_auto_utc_offset == other.m_auto_utc_offset)
        && (m_use_auto_utc_offset == other.m_use_auto_utc_offset)
        && (m_show_tooltip_time == other.m_show_tooltip_time)
        && (m_show_tooltip_position == other.m_show_tooltip_position)
        && (m_show_tooltip_course == other.m_show_tooltip_course)
        && (m_show_tooltip_speed == other.m_show_tooltip_speed);
}

bool MrSettings::operator!=(const MrSettings& other) const
{
    return !(*this == other);
}
