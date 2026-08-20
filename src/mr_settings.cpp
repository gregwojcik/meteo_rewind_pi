#include "mr_settings.h"

#include <string>

#include <nlohmann/json.hpp>

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

namespace {

constexpr int SETTINGS_VERSION = 1;

template <typename Unit>
struct UnitId {
    Unit unit;
    const char* id;
};

constexpr UnitId<TempUnit> TEMP_UNIT_IDS[] = {
    { TempUnit::CELSIUS, "celsius" },
    { TempUnit::FAHRENHEIT, "fahrenheit" }
};

constexpr UnitId<SpeedUnit> SPEED_UNIT_IDS[] = {
    { SpeedUnit::KMPH, "kmh" },
    { SpeedUnit::MPS, "mps" },
    { SpeedUnit::KT, "kt" },
    { SpeedUnit::MPH, "mph" }
};

constexpr UnitId<DistUnit> DIST_UNIT_IDS[] = {
    { DistUnit::M, "meter" },
    { DistUnit::KM, "kilometer" },
    { DistUnit::NM, "nautical_mile" },
    { DistUnit::MI, "mile" }
};

constexpr UnitId<HeightUnit> HEIGHT_UNIT_IDS[] = {
    { HeightUnit::M, "meter" },
    { HeightUnit::FT, "foot" }
};

constexpr UnitId<RainUnit> RAIN_UNIT_IDS[] = {
    { RainUnit::MM, "millimeter" },
    { RainUnit::INCH, "inch" }
};

constexpr UnitId<SnowUnit> SNOW_UNIT_IDS[] = {
    { SnowUnit::CM, "centimeter" },
    { SnowUnit::INCH, "inch" }
};

constexpr UnitId<PressUnit> PRESS_UNIT_IDS[] = {
    { PressUnit::HPA, "hectopascal" },
    { PressUnit::INHG, "inch_of_mercury" },
    { PressUnit::MMHG, "millimeter_of_mercury" }
};

/* Takes unit and matches with its ID.

    Takes:
    - `unit` - unit to match (ex. TempUnit::CELSIUS)
    - `unit_ids` - array of UnitId<Unit> to match against

    Returns:
    - `id` - string (ex. "celsius") if match found
    - `""` - empty string if no match found
*/
template <typename Unit, size_t N>
const char* GetUnitId(Unit unit, const UnitId<Unit> (&unit_ids)[N])
{
    // look through all units; when unit matched, return corresponding ID
    for (const auto& entry : unit_ids) {
        if (entry.unit == unit) return entry.id;
    }

    return "";
}

/* Loads unit from JSON object.

    Takes:
    - `units` - JSON object containing unit IDs
    - `key` - key to look up in `units` (ex. "temperature")
    - `default_unit` - unit returned when ID is missing or invalid
    - `unit_ids` - array of UnitId<Unit> to match against

    Returns:
    - matched unit if found, otherwise `default_unit`
*/
template <typename Unit, size_t N>
Unit LoadUnit(const nlohmann::json& units, const char* key, Unit default_unit, const UnitId<Unit> (&unit_ids)[N])
{
    // get unit type from JSON; if missing or invalid, return default unit
    const auto it = units.find(key);
    if ((it == units.end()) || (!it->is_string())) return default_unit;

    // get unit ID from read type
    const auto& id = it->get_ref<const std::string&>();

    // look through all units; when ID matched, return corresponding unit
    for (const auto& entry : unit_ids) {
        if (id == entry.id) return entry.unit;
    }

    return default_unit;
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
        { "temperature", GetUnitId(m_temp_unit, TEMP_UNIT_IDS) },
        { "speed", GetUnitId(m_speed_unit, SPEED_UNIT_IDS) },
        { "distance", GetUnitId(m_dist_unit, DIST_UNIT_IDS) },
        { "height", GetUnitId(m_height_unit, HEIGHT_UNIT_IDS) },
        { "rain", GetUnitId(m_rain_unit, RAIN_UNIT_IDS) },
        { "snowfall", GetUnitId(m_snow_unit, SNOW_UNIT_IDS) },
        { "pressure", GetUnitId(m_press_unit, PRESS_UNIT_IDS) }
    };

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

    // read and load units from JSON; when missing/invalid, retain defaults
    const auto units_it = settings.find("units");
    if ((units_it != settings.end()) && (units_it->is_object())) {
        const auto& units = *units_it;

        loaded.SetTempUnit(
            LoadUnit(units, "temperature", loaded.GetTempUnit(), TEMP_UNIT_IDS));
        loaded.SetSpeedUnit(
            LoadUnit(units, "speed", loaded.GetSpeedUnit(), SPEED_UNIT_IDS));
        loaded.SetDistUnit(
            LoadUnit(units, "distance", loaded.GetDistUnit(), DIST_UNIT_IDS));
        loaded.SetHeightUnit(
            LoadUnit(units, "height", loaded.GetHeightUnit(), HEIGHT_UNIT_IDS));
        loaded.SetRainUnit(
            LoadUnit(units, "rain", loaded.GetRainUnit(), RAIN_UNIT_IDS));
        loaded.SetSnowUnit(
            LoadUnit(units, "snowfall", loaded.GetSnowUnit(), SNOW_UNIT_IDS));
        loaded.SetPressUnit(
            LoadUnit(units, "pressure", loaded.GetPressUnit(), PRESS_UNIT_IDS));
    }

    *this = loaded;
    wxLogMessage("MeteoRewind: [CONF] Settings loaded from '%s'", filepath.c_str());
    return true;
}

void MrSettings::SetUnitPreset(UnitPreset preset)
{
    switch (preset) {
        case UnitPreset::Nautical:
            m_temp_unit   = TempUnit::CELSIUS;
            m_speed_unit  = SpeedUnit::KT;
            m_dist_unit   = DistUnit::NM;
            m_height_unit = HeightUnit::M;
            m_rain_unit   = RainUnit::MM;
            m_snow_unit   = SnowUnit::CM;
            m_press_unit  = PressUnit::HPA;
            break;

        case UnitPreset::Metric:
            m_temp_unit   = TempUnit::CELSIUS;
            m_speed_unit  = SpeedUnit::KMPH;
            m_dist_unit   = DistUnit::KM;
            m_height_unit = HeightUnit::M;
            m_rain_unit   = RainUnit::MM;
            m_snow_unit   = SnowUnit::CM;
            m_press_unit  = PressUnit::HPA;
            break;

        case UnitPreset::Imperial:
            m_temp_unit   = TempUnit::FAHRENHEIT;
            m_speed_unit  = SpeedUnit::MPH;
            m_dist_unit   = DistUnit::MI;
            m_height_unit = HeightUnit::FT;
            m_rain_unit   = RainUnit::INCH;
            m_snow_unit   = SnowUnit::INCH;
            m_press_unit  = PressUnit::INHG;
            break;

        case UnitPreset::Custom:
            return;
    }
}

UnitPreset MrSettings::GetUnitPreset() const
{
    MrSettings expected;

    if (IsSameUnitSet(expected)) return UnitPreset::Nautical;

    expected.SetUnitPreset(UnitPreset::Metric);
    if (IsSameUnitSet(expected)) return UnitPreset::Metric;

    expected.SetUnitPreset(UnitPreset::Imperial);
    if (IsSameUnitSet(expected)) return UnitPreset::Imperial;

    return UnitPreset::Custom;
}

bool MrSettings::IsSameUnitSet(const MrSettings& other) const
{
    return (m_temp_unit == other.m_temp_unit)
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
    return IsSameUnitSet(other);
}

bool MrSettings::operator!=(const MrSettings& other) const
{
    return !(*this == other);
}
