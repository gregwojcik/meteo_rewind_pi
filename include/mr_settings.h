#ifndef MR_SETTINGS_H
#define MR_SETTINGS_H

#include <wx/string.h>

#include "mr_units.h"

class MrSettings {
public:
    MrSettings() = default;

    /* **************************************** */
    /*              Configuration               */
    /* **************************************** */

    // Saves `settings.json` in plugin's private data directory
    bool SaveSettings(const wxString& plugin_dir) const;

    // Loads `settings.json`; missing values retain their defaults
    bool LoadSettings(const wxString& plugin_dir);

    /* **************************************** */
    /*                Behavior                  */
    /* **************************************** */

    bool GetOpenVisAfterFetch() const { return m_open_vis_after_fetch; }
    void SetOpenVisAfterFetch(bool state) { m_open_vis_after_fetch = state; }

    int GetUtcOffsetHours() const { return m_utc_offset_hours; }
    void SetUtcOffsetHours(int offset_hours) { m_utc_offset_hours = offset_hours; }

    /* **************************************** */
    /*             Unit Management              */
    /* **************************************** */

    // Applies predefined unit set; "Custom" leaves the current selections unchanged
    void SetUnitPreset(UnitPreset preset);

    // Returns currently selected unit set; returns "Custom" when there is no match
    UnitPreset GetUnitPreset() const;

    TempUnit GetTempUnit() const { return m_temp_unit; }
    void SetTempUnit(TempUnit unit) { m_temp_unit = unit; }

    SpeedUnit GetSpeedUnit() const { return m_speed_unit; }
    void SetSpeedUnit(SpeedUnit unit) { m_speed_unit = unit; }

    DistUnit GetDistUnit() const { return m_dist_unit; }
    void SetDistUnit(DistUnit unit) { m_dist_unit = unit; }

    HeightUnit GetHeightUnit() const { return m_height_unit; }
    void SetHeightUnit(HeightUnit unit) { m_height_unit = unit; }

    RainUnit GetRainUnit() const { return m_rain_unit; }
    void SetRainUnit(RainUnit unit) { m_rain_unit = unit; }

    SnowUnit GetSnowUnit() const { return m_snow_unit; }
    void SetSnowUnit(SnowUnit unit) { m_snow_unit = unit; }

    PressUnit GetPressUnit() const { return m_press_unit; }
    void SetPressUnit(PressUnit unit) { m_press_unit = unit; }

    bool operator==(const MrSettings& other) const;
    bool operator!=(const MrSettings& other) const;

private:
    bool IsSameUnitSet(const MrSettings& other) const;

    // Units; defaults to "Nautical" preset
    TempUnit   m_temp_unit   = TempUnit::CELSIUS;
    SpeedUnit  m_speed_unit  = SpeedUnit::KT;
    DistUnit   m_dist_unit   = DistUnit::NM;
    HeightUnit m_height_unit = HeightUnit::M;
    RainUnit   m_rain_unit   = RainUnit::MM;
    SnowUnit   m_snow_unit   = SnowUnit::CM;
    PressUnit  m_press_unit  = PressUnit::HPA;

    // Behavior
    bool m_open_vis_after_fetch = false;

    // Display
    int m_utc_offset_hours = 0;
};

#endif // MR_SETTINGS_H
