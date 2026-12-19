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

    bool GetDrawDayNight() const { return m_draw_day_night; }
    void SetDrawDayNight(bool state) { m_draw_day_night = state; }

    /* **************************************** */
    /*               Time Display               */
    /* **************************************** */

    // Returns UTC offset (minutes) applied to displayed times; manual or auto, depending what's selected
    int GetUtcOffset() const { return m_use_auto_utc_offset ? m_auto_utc_offset : m_manual_utc_offset; }

    // Manual UTC offset selected by user from UTC_OFFSETS_MINS
    int GetManualUtcOffset() const { return m_manual_utc_offset; }
    void SetManualUtcOffset(int offset) { m_manual_utc_offset = offset; }

    // Automatic UTC offset; nautical zone time calculated from first track point, set by controller after processing
    int GetAutoUtcOffset() const { return m_auto_utc_offset; }
    void SetAutoUtcOffset(int offset) { m_auto_utc_offset = offset; }

    bool GetUseAutoUtcOffset() const { return m_use_auto_utc_offset; }
    void SetUseAutoUtcOffset(bool state) { m_use_auto_utc_offset = state; }

    /* **************************************** */
    /*              Tooltip Header              */
    /* **************************************** */

    bool GetShowTooltipTime() const { return m_show_tooltip_time; }
    void SetShowTooltipTime(bool state) { m_show_tooltip_time = state; }

    bool GetShowTooltipPosition() const { return m_show_tooltip_position; }
    void SetShowTooltipPosition(bool state) { m_show_tooltip_position = state; }

    bool GetShowTooltipCourse() const { return m_show_tooltip_course; }
    void SetShowTooltipCourse(bool state) { m_show_tooltip_course = state; }

    bool GetShowTooltipSpeed() const { return m_show_tooltip_speed; }
    void SetShowTooltipSpeed(bool state) { m_show_tooltip_speed = state; }

    /* **************************************** */
    /*             Unit Management              */
    /* **************************************** */

    // Applies predefined unit set; "Custom" leaves the current selections unchanged
    void SetUnitPreset(UnitPreset preset);

    // Returns currently selected unit set; returns "Custom" when there is no match
    UnitPreset GetUnitPreset() const;

    TempUnit GetTempUnit() const { return m_temp_unit; }
    void SetTempUnit(TempUnit unit) { m_temp_unit = unit; }

    WindUnit GetWindUnit() const { return m_wind_unit; }
    void SetWindUnit(WindUnit unit) { m_wind_unit = unit; }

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

    // clang-format off

    // Units; defaults to "Nautical" preset
    TempUnit   m_temp_unit   = TempUnit::CELSIUS;
    WindUnit   m_wind_unit   = WindUnit::KT;
    SpeedUnit  m_speed_unit  = SpeedUnit::KT;
    DistUnit   m_dist_unit   = DistUnit::NM;
    HeightUnit m_height_unit = HeightUnit::M;
    RainUnit   m_rain_unit   = RainUnit::MM;
    SnowUnit   m_snow_unit   = SnowUnit::CM;
    PressUnit  m_press_unit  = PressUnit::HPA;

    // Behavior
    bool m_open_vis_after_fetch = false;
    bool m_draw_day_night = false;

    // Time
    int  m_manual_utc_offset = 0;
    int  m_auto_utc_offset = 0; // runtime-only
    bool m_use_auto_utc_offset = false;

    // Tooltip
    bool m_show_tooltip_time     = true;  // time + UTC offset
    bool m_show_tooltip_position = true;  // lat/lon
    bool m_show_tooltip_course   = false; // COG
    bool m_show_tooltip_speed    = false; // SOG

    // clang-format on
};

#endif // MR_SETTINGS_H
