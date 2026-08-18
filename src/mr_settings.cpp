#include "mr_settings.h"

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
