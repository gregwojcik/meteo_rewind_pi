#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
#include "wx/wx.h"
#endif

#include "meteo_rewind_pi.h"
#include "mr_utils.h"
#include "mr_globals.h"

const char* GetUserAgent()
{
    static const std::string user_agent = std::string(PLUGIN_PACKAGE_NAME) + "/" +
                                          std::to_string(PLUGIN_VERSION_MAJOR) + "." +
                                          std::to_string(PLUGIN_VERSION_MINOR);
    return user_agent.c_str();
}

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
            return value_celsius * 9.0 / 5.0 + 32.0;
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

std::time_t IsoToTimestamp(const char* iso_datetime)
{
    if (!iso_datetime) return 0;

    struct tm t = {};
    int matched = sscanf(iso_datetime, "%d-%d-%dT%d:%d:%d",
                         &t.tm_year, &t.tm_mon, &t.tm_mday,
                         &t.tm_hour, &t.tm_min, &t.tm_sec);

    // TODO: add support for other formats

    if (matched != 6) return 0;

    // adjust read values for struct tm (year from 1900, month from 0)
    t.tm_year -= 1900;
    t.tm_mon  -= 1;

    // convert to UTC epoch for each platform
#ifdef _WIN32
    return _mkgmtime(&t);
#else
    return timegm(&t);
#endif
}

std::string FormatTimestamp(std::time_t timestamp, const char* format)
{
    std::tm utc_tm = {};

#ifdef _WIN32
    gmtime_s(&utc_tm, &timestamp);
#else
    gmtime_r(&timestamp, &utc_tm);
#endif

    char buf[64];
    std::strftime(buf, sizeof(buf), format, &utc_tm);

    return std::string(buf);
}

double HaversineDistance(double lat_1, double lon_1, double lat_2, double lon_2)
{
    double d_lat = (lat_2 - lat_1) * DEG_TO_RAD;
    double d_lon = (lon_2 - lon_1) * DEG_TO_RAD;

    double a = std::sin(d_lat / 2.0) * std::sin(d_lat / 2.0)
             + std::cos(lat_1 * DEG_TO_RAD) * std::cos(lat_2 * DEG_TO_RAD)
             * std::sin(d_lon / 2.0) * std::sin(d_lon / 2.0);

    double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));

    return EARTH_RADIUS_M * c;
}

double NormalizeDirection(double direction)
{
    double normalized = std::fmod(direction, 360.0);
    if (normalized < 0.0) normalized += 360.0;

    return normalized;
}

std::vector<double> GetParsedVectorDouble(const nlohmann::json& field, const char* key)
{
    const nlohmann::json& data = field.at(key);

    std::vector<double> values;
    values.reserve(data.size());

    for (const auto& element : data) {
        // fallback to NaN when data is not available
        if (element.is_null())
            values.push_back(std::numeric_limits<double>::quiet_NaN());
        else
            values.push_back(element.get<double>());
    }

    return values;
}

std::vector<int> GetParsedVectorInt(const nlohmann::json& field, const char* key)
{
    const nlohmann::json& data = field.at(key);

    std::vector<int> values;
    values.reserve(data.size());

    for (const auto& element : data) {
        // fallback to -1 when data is not available
        if (element.is_null())
            values.push_back(-1);
        else
            values.push_back(element.get<int>());
    }

    return values;
}

double InterpolateLinear(double a, double b, double fraction)
{
    // fallbacks when data is NaN
    if (std::isnan(a) && std::isnan(b)) return std::numeric_limits<double>::quiet_NaN();
    if (std::isnan(a)) return b;
    if (std::isnan(b)) return a;

    return a + fraction * (b - a);
}

int InterpolateNearest(int a, int b, double fraction)
{
    // fallbacks when data is -1
    if (a == -1 && b == -1) return -1;
    if (a == -1) return b;
    if (b == -1) return a;
    
    return (fraction < 0.5) ? a : b;
}

std::pair<double, double> InterpolateVector(double val_a, double dir_a, double val_b, double dir_b, double fraction)
{
    // check for valid data
    bool is_a_valid = !std::isnan(val_a) && !std::isnan(dir_a);
    bool is_b_valid = !std::isnan(val_b) && !std::isnan(dir_b);

    // fallback when both values are NaN
    if (!is_a_valid && !is_b_valid) {
        return {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};
    }

    // fallback when only one point is valid
    if (!is_a_valid) {
        return {val_b, dir_b};
    }
    if (!is_b_valid) {
        return {val_a, dir_a};
    }

    // decompose vectors into U (east-west) and V (north-south) components
    double u_a = val_a * std::sin(dir_a * DEG_TO_RAD);
    double v_a = val_a * std::cos(dir_a * DEG_TO_RAD);
    double u_b = val_b * std::sin(dir_b * DEG_TO_RAD);
    double v_b = val_b * std::cos(dir_b * DEG_TO_RAD);

    // interpolate each component linearly
    double u = u_a + fraction * (u_b - u_a);
    double v = v_a + fraction * (v_b - v_a);

    // calculate speed as vector length
    double out_val = std::sqrt(u * u + v * v);
    double out_dir = 0.0;

    if (out_val < 0.05) {
        // near 0 values mean vectors cancelled each other, fallback to NN for direction and 0 for value
        out_dir = (fraction < 0.5) ? dir_a : dir_b;
        out_val = 0.0;
    }
    else {
        // calculate direction from interpolated components
        out_dir = NormalizeDirection(std::atan2(u, v) * RAD_TO_DEG);
    }

    return {out_val, out_dir};
}
