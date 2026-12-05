#include <cmath>
#include <limits>

#include "mr_units.h"

namespace {

constexpr double MPS_PER_KT = 1852.0 / 3600.0;
constexpr double MPS_PER_MPH = 1609.344 / 3600.0;
constexpr double M_PER_NM = 1852.0;
constexpr double M_PER_MI = 1609.344;
constexpr double M_PER_FT = 0.3048;
constexpr double MM_PER_IN = 25.4;
constexpr double CM_PER_IN = 2.54;
constexpr double HPA_PER_INHG = 33.86389;
constexpr double HPA_PER_MMHG = 1.333224;

constexpr int BFT_LIMITS_KT[] = {1, 4, 7, 11, 17, 22, 28, 34, 41, 48, 56, 64};

} // namespace

const UnitDef<TempUnit> TEMP_UNITS[] = {
    {TempUnit::CELSIUS, "celsius", wxString::Format(wxT("%cC"), 0x00B0)},
    {TempUnit::FAHRENHEIT, "fahrenheit", wxString::Format(wxT("%cF"), 0x00B0)}};

const UnitDef<SpeedUnit> SPEED_UNITS[] = {
    {SpeedUnit::KT, "knot", wxT("kt")},
    {SpeedUnit::KMPH, "kilometer_per_hour", wxT("km/h")},
    {SpeedUnit::MPS, "meter_per_second", wxT("m/s")},
    {SpeedUnit::MPH, "mile_per_hour", wxT("mph")}};

const UnitDef<WindUnit> WIND_UNITS[] = {
    {WindUnit::KT, "knot", wxT("kt")},
    {WindUnit::KMPH, "kilometer_per_hour", wxT("km/h")},
    {WindUnit::MPS, "meter_per_second", wxT("m/s")},
    {WindUnit::MPH, "mile_per_hour", wxT("mph")},
    {WindUnit::BFT, "beaufort", wxT("Bft")}};

const UnitDef<DistUnit> DIST_UNITS[] = {
    {DistUnit::NM, "nautical_mile", wxT("NM")},
    {DistUnit::KM, "kilometer", wxT("km")},
    {DistUnit::M, "meter", wxT("m")},
    {DistUnit::MI, "mile", wxT("mi")}};

const UnitDef<HeightUnit> HEIGHT_UNITS[] = {
    {HeightUnit::M, "meter", wxT("m")},
    {HeightUnit::FT, "foot", wxT("ft")}};

const UnitDef<RainUnit> RAIN_UNITS[] = {
    {RainUnit::MM, "millimeter", wxT("mm")},
    {RainUnit::INCH, "inch", wxT("in")}};

const UnitDef<SnowUnit> SNOW_UNITS[] = {
    {SnowUnit::CM, "centimeter", wxT("cm")},
    {SnowUnit::INCH, "inch", wxT("in")}};

const UnitDef<PressUnit> PRESS_UNITS[] = {
    {PressUnit::HPA, "hectopascal", wxT("hPa")},
    {PressUnit::MMHG, "millimeter_of_mercury", wxT("mmHg")},
    {PressUnit::INHG, "inch_of_mercury", wxT("inHg")}};

double ConvertTempUnit(double value, TempUnit from, TempUnit to)
{
    if (from == to) return value;

    double value_celsius = value;

    switch (from) {
        case TempUnit::CELSIUS:
            break;

        case TempUnit::FAHRENHEIT:
            value_celsius = (value - 32.0) * 5.0 / 9.0;
            break;
    }

    switch (to) {
        case TempUnit::CELSIUS:
            return value_celsius;

        case TempUnit::FAHRENHEIT:
            return (value_celsius * 9.0 / 5.0) + 32.0;
    }

    return value;
}

double ConvertSpeedUnit(double value, SpeedUnit from, SpeedUnit to)
{
    if (from == to) return value;

    double value_ms = value;

    switch (from) {
        case SpeedUnit::KMPH:
            value_ms = value / 3.6;
            break;

        case SpeedUnit::MPS:
            break;

        case SpeedUnit::KT:
            value_ms = value * MPS_PER_KT;
            break;

        case SpeedUnit::MPH:
            value_ms = value * MPS_PER_MPH;
            break;
    }

    switch (to) {
        case SpeedUnit::KMPH:
            return value_ms * 3.6;

        case SpeedUnit::MPS:
            return value_ms;

        case SpeedUnit::KT:
            return value_ms / MPS_PER_KT;

        case SpeedUnit::MPH:
            return value_ms / MPS_PER_MPH;
    }

    return value;
}

double ConvertWindUnit(double value, WindUnit from, WindUnit to)
{
    if (from == to) return value;

    double value_kt = value;

    switch (from) {
        case WindUnit::KT:
            break;

        case WindUnit::KMPH:
            value_kt = ConvertSpeedUnit(value, SpeedUnit::KMPH, SpeedUnit::KT);
            break;

        case WindUnit::MPS:
            value_kt = ConvertSpeedUnit(value, SpeedUnit::MPS, SpeedUnit::KT);
            break;

        case WindUnit::MPH:
            value_kt = ConvertSpeedUnit(value, SpeedUnit::MPH, SpeedUnit::KT);
            break;

        // no conversion from bft; a force is a range of speeds, so the value would be made up
        case WindUnit::BFT:
            return std::numeric_limits<double>::quiet_NaN();
    }

    switch (to) {
        case WindUnit::KT:
            return value_kt;

        case WindUnit::KMPH:
            return ConvertSpeedUnit(value_kt, SpeedUnit::KT, SpeedUnit::KMPH);

        case WindUnit::MPS:
            return ConvertSpeedUnit(value_kt, SpeedUnit::KT, SpeedUnit::MPS);

        case WindUnit::MPH:
            return ConvertSpeedUnit(value_kt, SpeedUnit::KT, SpeedUnit::MPH);

        case WindUnit::BFT:
            break;
    }

    // round to whole kt for bft conversion (limits are whole numbers so rounding chooses closest step)
    const double val_rnd = std::round(value_kt);

    int bft_force = 0;
    for (const int limit : BFT_LIMITS_KT) {
        if (val_rnd < limit) break;
        bft_force++;
    }

    return bft_force;
}

double ConvertDistUnit(double value, DistUnit from, DistUnit to)
{
    if (from == to) return value;

    double value_m = value;

    switch (from) {
        case DistUnit::M:
            break;

        case DistUnit::KM:
            value_m = value * 1000.0;
            break;

        case DistUnit::NM:
            value_m = value * M_PER_NM;
            break;

        case DistUnit::MI:
            value_m = value * M_PER_MI;
            break;
    }

    switch (to) {
        case DistUnit::M:
            return value_m;

        case DistUnit::KM:
            return value_m / 1000.0;

        case DistUnit::NM:
            return value_m / M_PER_NM;

        case DistUnit::MI:
            return value_m / M_PER_MI;
    }

    return value;
}

double ConvertHeightUnit(double value, HeightUnit from, HeightUnit to)
{
    if (from == to) return value;

    double value_m = value;

    switch (from) {
        case HeightUnit::M:
            break;

        case HeightUnit::FT:
            value_m = value * M_PER_FT;
            break;
    }

    switch (to) {
        case HeightUnit::M:
            return value_m;

        case HeightUnit::FT:
            return value_m / M_PER_FT;
    }

    return value;
}

double ConvertRainUnit(double value, RainUnit from, RainUnit to)
{
    if (from == to) return value;

    double value_mm = value;

    switch (from) {
        case RainUnit::MM:
            break;

        case RainUnit::INCH:
            value_mm = value * MM_PER_IN;
            break;
    }

    switch (to) {
        case RainUnit::MM:
            return value_mm;

        case RainUnit::INCH:
            return value_mm / MM_PER_IN;
    }

    return value;
}

double ConvertSnowUnit(double value, SnowUnit from, SnowUnit to)
{
    if (from == to) return value;

    double value_cm = value;

    switch (from) {
        case SnowUnit::CM:
            break;

        case SnowUnit::INCH:
            value_cm = value * CM_PER_IN;
            break;
    }

    switch (to) {
        case SnowUnit::CM:
            return value_cm;

        case SnowUnit::INCH:
            return value_cm / CM_PER_IN;
    }

    return value;
}

double ConvertPressUnit(double value, PressUnit from, PressUnit to)
{
    if (from == to) return value;

    double value_hpa = value;

    switch (from) {
        case PressUnit::HPA:
            break;

        case PressUnit::INHG:
            value_hpa = value * HPA_PER_INHG;
            break;

        case PressUnit::MMHG:
            value_hpa = value * HPA_PER_MMHG;
            break;
    }

    switch (to) {
        case PressUnit::HPA:
            return value_hpa;

        case PressUnit::INHG:
            return value_hpa / HPA_PER_INHG;

        case PressUnit::MMHG:
            return value_hpa / HPA_PER_MMHG;
    }

    return value;
}
