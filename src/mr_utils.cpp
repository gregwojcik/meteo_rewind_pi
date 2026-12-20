#include "wx/wxprec.h"

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

#include "mr_globals.h"
#include "mr_utils.h"
#include "version.h"

const char* GetUserAgent()
{
    static const std::string user_agent = std::string(PLUGIN_PACKAGE_NAME) + "/"
                                        + std::to_string(PLUGIN_VERSION_MAJOR) + "."
                                        + std::to_string(PLUGIN_VERSION_MINOR);
    return user_agent.c_str();
}

std::string GetPluginVersion()
{
    return std::to_string(PLUGIN_VERSION_MAJOR) + "."
         + std::to_string(PLUGIN_VERSION_MINOR) + "."
         + std::to_string(PLUGIN_VERSION_PATCH) + "."
         + std::to_string(PLUGIN_VERSION_TWEAK);
}

std::time_t IsoToTimestamp(const char* iso_datetime)
{
    if (!iso_datetime) return 0;

    struct tm t = {};

    // NOLINTNEXTLINE(bugprone-unchecked-string-to-number-conversion)
    const int matched = sscanf(iso_datetime, "%d-%d-%dT%d:%d:%d",
        &t.tm_year, &t.tm_mon, &t.tm_mday,
        &t.tm_hour, &t.tm_min, &t.tm_sec);

    // TODO: add support for other formats

    if (matched != 6) return 0;

    // adjust read values for struct tm (year from 1900, month from 0)
    t.tm_year -= 1900;
    t.tm_mon -= 1;

    // convert to UTC epoch for each platform
#ifdef _WIN32
    return _mkgmtime(&t);
#else
    return timegm(&t);
#endif
}

/* Formats a timestamp with a given format and UTC offset. */
std::string FormatTimestamp(std::time_t timestamp, const char* format, int offset_mins)
{
    timestamp += offset_mins * static_cast<std::time_t>(MINUTE_SEC); // apply UTC offset

    std::tm utc_tm = {};

#ifdef _WIN32
    gmtime_s(&utc_tm, &timestamp);
#else
    gmtime_r(&timestamp, &utc_tm);
#endif

    char buf[64];
    std::strftime(buf, sizeof(buf), format, &utc_tm);

    return {buf};
}

/* Takes int offset in minutes, returns formatted string with UTC offset. */
std::string FormatUtcOffset(int offset_mins)
{
    if (offset_mins == 0) return "UTC";

    // determine sign and absolute value
    const std::string sign = (offset_mins > 0) ? "+" : "-";
    const int abs_mins = std::abs(offset_mins);

    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%02d", abs_mins / 60, abs_mins % 60);

    return "UTC" + sign + buf;
}

/* Takes longitude, returns nautical zone time offset in minutes; zones are 15 degrees wide, centered on multiples of 15 */
int GetNauticalZoneOffset(double lon)
{
    // round to nearest zone; return in minutes
    const int zone_hours = static_cast<int>(std::lround(lon / 15.0));

    return zone_hours * 60;
}

double HaversineDistance(double lat_1, double lon_1, double lat_2, double lon_2)
{
    const double d_lat = (lat_2 - lat_1) * DEG_TO_RAD;
    const double d_lon = (lon_2 - lon_1) * DEG_TO_RAD;

    const double a = (std::sin(d_lat / 2.0) * std::sin(d_lat / 2.0))
                   + (std::cos(lat_1 * DEG_TO_RAD) * std::cos(lat_2 * DEG_TO_RAD)
                       * std::sin(d_lon / 2.0) * std::sin(d_lon / 2.0));

    const double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));

    return EARTH_RADIUS_M * c;
}

double InitialBearing(double lat_1, double lon_1, double lat_2, double lon_2)
{
    const double phi_1 = lat_1 * DEG_TO_RAD;
    const double phi_2 = lat_2 * DEG_TO_RAD;
    const double d_lon = (lon_2 - lon_1) * DEG_TO_RAD;

    const double y = std::sin(d_lon) * std::cos(phi_2);
    const double x = (std::cos(phi_1) * std::sin(phi_2))
                   - (std::sin(phi_1) * std::cos(phi_2) * std::cos(d_lon));

    return NormalizeDirection(std::atan2(y, x) * RAD_TO_DEG);
}

double NormalizeCoordinate(double coordinate)
{
    const long long scaled = std::llround(coordinate * 1'000'000.0);
    if (scaled == 0) return 0.0;

    return static_cast<double>(scaled) / 1'000'000.0;
}

std::string FormatCoordinate(double coordinate)
{
    return wxString::FromCDouble(coordinate, 6).ToStdString();
}

double NormalizeDirection(double direction)
{
    double normalized = std::fmod(direction, 360.0);
    if (normalized < 0.0) normalized += 360.0;

    return normalized;
}

std::string GetCompassLabel(double direction)
{
    // round to the nearest label, each idx is 22.5°, first: [-11.25°, 11.25°)
    const auto idx = static_cast<size_t>(std::lround(NormalizeDirection(direction) / 22.5)) % std::size(COMPASS_LABELS);

    return COMPASS_LABELS[idx];
}

double GetWindAngle(double wind_direction, double course)
{
    const double angle = NormalizeDirection(wind_direction - course); // both start north and goes clockwise; result is in range [0, 360)

    return (angle > 180.0) ? (angle - 360.0) : angle;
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

    return a + (fraction * (b - a));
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
    const bool is_a_valid = !std::isnan(val_a) && !std::isnan(dir_a);
    const bool is_b_valid = !std::isnan(val_b) && !std::isnan(dir_b);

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
    const double u_a = val_a * std::sin(dir_a * DEG_TO_RAD);
    const double v_a = val_a * std::cos(dir_a * DEG_TO_RAD);
    const double u_b = val_b * std::sin(dir_b * DEG_TO_RAD);
    const double v_b = val_b * std::cos(dir_b * DEG_TO_RAD);

    // interpolate each component linearly
    const double u = u_a + (fraction * (u_b - u_a));
    const double v = v_a + (fraction * (v_b - v_a));

    // calculate speed as vector length
    double out_val = std::sqrt((u * u) + (v * v));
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
