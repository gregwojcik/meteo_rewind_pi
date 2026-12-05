#ifndef MR_UNITS_H
#define MR_UNITS_H

#include <cstddef>
#include <cstdint>
#include <string>

#include <wx/string.h>

/* **************************************** */
/*                Unit Types                */
/* **************************************** */

// `UnitPreset` - predefined sets of user-facing units
enum class UnitPreset : std::uint8_t {
    NAUTICAL,
    METRIC,
    IMPERIAL,
    CUSTOM
};

// `TempUnit` - supported temperature units
enum class TempUnit : std::uint8_t {
    CELSIUS,
    FAHRENHEIT
};

// `SpeedUnit` - supported (boat, sea current) speed units
enum class SpeedUnit : std::uint8_t {
    KT,
    KMPH,
    MPS,
    MPH
};

// `WindUnit` - supported wind speed units
enum class WindUnit : std::uint8_t {
    KT,
    KMPH,
    MPS,
    MPH,
    BFT
};

// `DistUnit` - supported horizontal distance units
enum class DistUnit : std::uint8_t {
    NM,
    KM,
    M,
    MI
};

// `HeightUnit` - supported vertical length units
enum class HeightUnit : std::uint8_t {
    M,
    FT
};

// `RainUnit` - supported rainfall units
enum class RainUnit : std::uint8_t {
    MM,
    INCH
};

// `SnowUnit` - supported snowfall units
enum class SnowUnit : std::uint8_t {
    CM,
    INCH
};

// `PressUnit` - supported atmospheric pressure units
enum class PressUnit : std::uint8_t {
    HPA,
    MMHG,
    INHG
};


/* **************************************** */
/*             Unit Conversions             */
/* **************************************** */

double ConvertTempUnit(double value, TempUnit from, TempUnit to);
double ConvertSpeedUnit(double value, SpeedUnit from, SpeedUnit to);
double ConvertWindUnit(double value, WindUnit from, WindUnit to);
double ConvertDistUnit(double value, DistUnit from, DistUnit to);
double ConvertHeightUnit(double value, HeightUnit from, HeightUnit to);
double ConvertRainUnit(double value, RainUnit from, RainUnit to);
double ConvertSnowUnit(double value, SnowUnit from, SnowUnit to);
double ConvertPressUnit(double value, PressUnit from, PressUnit to);


/* **************************************** */
/*             Unit Definitions             */
/* **************************************** */

template <typename Unit>
struct UnitDef {
    Unit unit;
    const char* id = nullptr;
    wxString label;
};

extern const UnitDef<TempUnit> TEMP_UNITS[2];
extern const UnitDef<SpeedUnit> SPEED_UNITS[4];
extern const UnitDef<WindUnit> WIND_UNITS[5];
extern const UnitDef<DistUnit> DIST_UNITS[4];
extern const UnitDef<HeightUnit> HEIGHT_UNITS[2];
extern const UnitDef<RainUnit> RAIN_UNITS[2];
extern const UnitDef<SnowUnit> SNOW_UNITS[2];
extern const UnitDef<PressUnit> PRESS_UNITS[3];


/* **************************************** */
/*            Utility Functions             */
/* **************************************** */

/* Returns the label for a given unit from an array of unit definitions. */
template <typename Unit, std::size_t N>
wxString GetUnitLabel(Unit unit, const UnitDef<Unit> (&unit_defs)[N])
{
    for (const auto& def : unit_defs) {
        if (def.unit == unit) return def.label;
    }

    return wxEmptyString;
}

/* Returns the ID for a given unit from an array of unit definitions. */
template <typename Unit, std::size_t N>
const char* GetUnitIdForUnit(Unit unit, const UnitDef<Unit> (&unit_defs)[N])
{
    for (const auto& def : unit_defs) {
        if (def.unit == unit) return def.id;
    }

    return "";
}

/* Returns the unit for a given ID from an array of unit definitions. */
template <typename Unit, std::size_t N>
Unit GetUnitForUnitId(const std::string& id, Unit default_unit, const UnitDef<Unit> (&unit_defs)[N])
{
    for (const auto& def : unit_defs) {
        if (id == def.id) return def.unit;
    }

    return default_unit;
}

#endif // MR_UNITS_H
