#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <iterator>

#include <wx/geometry.h>
#include <wx/numformatter.h>

#include "ocpn_plugin.h"

#include "mr_globals.h"
#include "mr_settings.h"
#include "mr_units.h"
#include "mr_utils.h"
#include "mr_vis_utils.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>

namespace {

/* **************************************** */
/*                Gradients                 */
/* **************************************** */

// clang-format off
constexpr VisGradient TEMPERATURE_GRADIENT[] = {
    { -70.0,  { 115,  70, 105, 255 } },
    { -55.0,  { 202, 172, 195, 255 } },
    { -40.0,  { 162,  70, 145, 255 } },
    { -25.0,  { 143,  89, 169, 255 } },
    { -15.0,  { 157, 219, 217, 255 } },
    {  -8.0,  { 106, 191, 181, 255 } },
    {  -4.0,  { 100, 166, 189, 255 } },
    {   0.15, {  93, 133, 198, 255 } },
    {   1.0,  {  68, 125,  99, 255 } },
    {  10.0,  { 128, 147,  24, 255 } },
    {  21.0,  { 243, 183,   4, 255 } },
    {  30.0,  { 232,  83,  25, 255 } },
    {  47.0,  {  71,  14,   0, 255 } },
};

constexpr VisGradient PRESSURE_GRADIENT[] = {
    {  900.0, {   8,  16,  48, 255 } },
    {  950.0, {   0,  32,  96, 255 } },
    {  976.0, {   0,  52, 146, 255 } },
    {  986.0, {   0,  90, 148, 255 } },
    {  995.0, {   0, 117, 146, 255 } },
    { 1002.0, {  26, 140, 147, 255 } },
    { 1007.0, { 103, 162, 155, 255 } },
    { 1011.0, { 155, 183, 172, 255 } },
    { 1013.0, { 182, 182, 182, 255 } },
    { 1015.0, { 176, 174, 152, 255 } },
    { 1019.0, { 167, 147, 107, 255 } },
    { 1024.0, { 163, 116,  67, 255 } },
    { 1030.0, { 159,  81,  44, 255 } },
    { 1038.0, { 142,  47,  57, 255 } },
    { 1046.0, { 111,  24,  64, 255 } },
    { 1080.0, {  48,   8,  24, 255 } },
};

constexpr VisGradient CLOUD_COVER_GRADIENT[] = {
    {   0.0, { 156, 142,  87, 255 } },
    {  10.0, { 143, 131,  87, 255 } },
    {  30.0, { 125, 157, 157, 255 } },
    {  90.0, { 141, 169, 169, 255 } },
    { 100.0, { 187, 187, 187, 255 } },
};

constexpr VisGradient RAIN_GRADIENT[] = {
    {  0.0, { 196, 196, 196, 255 } },
    {  0.6, {  60, 116, 160, 255 } },
    {  6.0, {  59, 161, 161, 255 } },
    {  8.0, {  59, 161,  61, 255 } },
    { 10.0, { 130, 161,  59, 255 } },
    { 15.0, { 161, 161,  59, 255 } },
    { 20.0, { 161,  59,  59, 255 } },
    { 31.0, { 161,  59, 161, 255 } },
    { 50.0, { 168, 168, 168, 255 } },
};

constexpr VisGradient SNOWFALL_GRADIENT[] = {
    { 0.00, { 196, 196, 196, 255 } },
    { 0.06, {  69,  82, 152, 255 } },
    { 0.60, {  65, 165, 167, 255 } },
    { 0.80, {  65, 141,  65, 255 } },
    { 1.50, { 168, 168,  65, 255 } },
    { 1.75, { 170, 126,  63, 255 } },
    { 2.00, { 167,  65,  65, 255 } },
    { 3.00, { 168,  65, 168, 255 } },
};

constexpr VisGradient WIND_GRADIENT[] = {
    {   0.0, {  98, 113, 183, 255 } },
    {   1.0, {  57,  97, 159, 255 } },
    {   3.0, {  74, 148, 169, 255 } },
    {   5.0, {  77, 141, 123, 255 } },
    {   7.0, {  83, 165,  83, 255 } },
    {   9.0, {  53, 159,  53, 255 } },
    {  11.0, { 167, 157,  81, 255 } },
    {  13.0, { 159, 127,  58, 255 } },
    {  15.0, { 161, 108,  92, 255 } },
    {  17.0, { 129,  58,  78, 255 } },
    {  19.0, { 175,  80, 136, 255 } },
    {  21.0, { 117,  74, 147, 255 } },
    {  24.0, { 109,  97, 163, 255 } },
    {  27.0, {  68, 105, 141, 255 } },
    {  29.0, {  92, 144, 152, 255 } },
    {  36.0, { 125,  68, 165, 255 } },
    {  46.0, { 231, 215, 215, 255 } },
    {  51.0, { 219, 212, 135, 255 } },
    {  77.0, { 205, 202, 112, 255 } },
    { 104.0, { 128, 128, 128, 255 } },
};

constexpr VisGradient WAVE_HEIGHT_GRADIENT[] = {
    {  0.0, { 159, 185, 191, 255 } },
    {  0.5, {  48, 157, 185, 255 } },
    {  1.0, {  48,  98, 141, 255 } },
    {  1.5, {  56, 104, 191, 255 } },
    {  2.0, {  57,  60, 142, 255 } },
    {  2.5, { 187,  90, 191, 255 } },
    {  3.0, { 154,  48, 151, 255 } },
    {  4.0, { 133,  48,  48, 255 } },
    {  5.0, { 191,  51,  95, 255 } },
    {  7.0, { 191, 103,  87, 255 } },
    { 10.0, { 191, 191, 191, 255 } },
    { 12.0, { 154, 127, 155, 255 } },
};

constexpr VisGradient WAVE_PERIOD_GRADIENT[] = {
    {  0.0, {  98, 113, 183, 255 } },
    {  2.0, {  57,  97, 159, 255 } },
    {  4.0, {  74, 148, 169, 255 } },
    {  6.0, {  77, 141, 123, 255 } },
    {  8.0, {  83, 165,  83, 255 } },
    { 10.0, { 167, 157,  81, 255 } },
    { 12.0, { 159, 127,  58, 255 } },
    { 15.0, { 161, 108,  92, 255 } },
    { 18.0, { 175,  80, 136, 255 } },
    { 22.0, { 117,  74, 147, 255 } },
};

constexpr VisGradient OCEAN_CURRENT_GRADIENT[] = {
    { 0.0,  {  94, 107, 173, 255 } },
    { 0.05, {  80, 116, 172, 255 } },
    { 0.1,  {  80, 153, 172, 255 } },
    { 0.15, {  94, 150, 133, 255 } },
    { 0.2,  {  80, 163,  80, 255 } },
    { 0.25, {  80, 171,  80, 255 } },
    { 0.3,  { 172, 162,  80, 255 } },
    { 0.4,  { 172, 143,  80, 255 } },
    { 0.5,  { 160, 107,  91, 255 } },
    { 0.65, { 145,  80,  98, 255 } },
    { 0.8,  { 172,  80, 134, 255 } },
    { 0.95, { 135,  98, 161, 255 } },
    { 1.1,  { 111, 100, 161, 255 } },
    { 1.5,  {  95, 128, 161, 255 } },
    { 2.0,  { 103, 152, 161, 255 } },
    { 4.0,  { 173, 173, 173, 255 } },
};

constexpr VisGradient SEA_LEVEL_HEIGHT_GRADIENT[] = {
    { -3.0, {  35,  58, 145, 255 } },
    { -1.5, {  53, 105, 179, 255 } },
    { -0.5, { 111, 174, 209, 255 } },
    {  0.0, { 210, 210, 210, 255 } },
    {  0.5, { 230, 190,  92, 255 } },
    {  1.5, { 209, 111,  64, 255 } },
    {  3.0, { 148,  45,  52, 255 } },
};

constexpr VisGradient BOAT_SPEED_GRADIENT[] = {
    {  0.0, { 120, 130, 160, 255 } },
    {  2.0, {  57,  97, 159, 255 } },
    {  4.0, {  74, 148, 169, 255 } },
    {  6.0, {  83, 165,  83, 255 } },
    {  8.0, { 167, 157,  81, 255 } },
    { 10.0, { 190, 120,  60, 255 } },
    { 12.0, { 170,  60,  60, 255 } },
    { 15.0, { 117,  74, 147, 255 } },
};

constexpr VisGradient WIND_ANGLE_GRADIENT[] = {
    {   0.0, {  30,  60, 160, 255 } },
    {  45.0, { 110, 150, 210, 255 } },
    {  90.0, { 230, 230, 230, 255 } },
    { 135.0, { 230, 140, 120, 255 } },
    { 180.0, { 210,  40,  40, 255 } },
};

// phases of the day; each step starts at its lower limit and keeps one color (no interpolation, see `GetScalarColor`)
constexpr VisGradient SUN_ELEVATION_GRADIENT[] = {
    { -90.0,                               {  50,  80, 145, 255 } }, // night
    { SUN_ASTRONOMICAL_TWILIGHT_LIMIT_DEG, { 100,  80, 175, 255 } }, // astronomical twilight
    { SUN_NAUTICAL_TWILIGHT_LIMIT_DEG,     { 165,  80, 150, 255 } }, // nautical twilight
    { SUN_CIVIL_TWILIGHT_LIMIT_DEG,        { 205,  90,  80, 255 } }, // civil twilight
    { SUN_DAY_LIMIT_DEG,                   { 250, 220, 110, 255 } }, // day
};
// clang-format on

std::uint8_t InterpolateChannel(std::uint8_t a, std::uint8_t b, double frac)
{
    const double value = InterpolateLinear(static_cast<double>(a), static_cast<double>(b), frac);

    return static_cast<std::uint8_t>(std::lround(value));
}

/* Translates value to its gradient color. Works for both: smooth and stepped gradients. */
VisColor ApplyGradient(const VisGradient* gradient, std::size_t steps, double value, bool is_smooth)
{
    // check if value is outside the gradient range; then return the closest color
    if (value <= gradient[0].value) return gradient[0].color;
    if (value >= gradient[steps - 1].value) return gradient[steps - 1].color;

    std::size_t upper_idx = 1;
    while (value >= gradient[upper_idx].value) upper_idx++;

    // find two gradient steps that surround the value
    const auto& lower = gradient[upper_idx - 1];
    const auto& upper = gradient[upper_idx];

    // no blending; color of the lower step lasts until the next one
    if (!is_smooth) return lower.color;

    // get the fraction between both steps
    const double frac = (value - lower.value) / (upper.value - lower.value);

    // interpolate each color channel separately
    VisColor color = {
        InterpolateChannel(lower.color.r, upper.color.r, frac),
        InterpolateChannel(lower.color.g, upper.color.g, frac),
        InterpolateChannel(lower.color.b, upper.color.b, frac),
        InterpolateChannel(lower.color.a, upper.color.a, frac)};

    return color;
}

const VisGradient* GetScalarGradient(ScalarParam param, std::size_t& out_steps)
{
    switch (param) {
        case ScalarParam::TEMPERATURE:
        case ScalarParam::SEA_SURFACE_TEMPERATURE:
            out_steps = std::size(TEMPERATURE_GRADIENT);
            return TEMPERATURE_GRADIENT;

        case ScalarParam::WIND_SPEED:
        case ScalarParam::WIND_GUSTS:
            out_steps = std::size(WIND_GRADIENT);
            return WIND_GRADIENT;

        case ScalarParam::SEA_LEVEL_PRESSURE:
            out_steps = std::size(PRESSURE_GRADIENT);
            return PRESSURE_GRADIENT;

        case ScalarParam::CLOUD_COVER:
            out_steps = std::size(CLOUD_COVER_GRADIENT);
            return CLOUD_COVER_GRADIENT;

        case ScalarParam::RAIN:
            out_steps = std::size(RAIN_GRADIENT);
            return RAIN_GRADIENT;

        case ScalarParam::SNOWFALL:
            out_steps = std::size(SNOWFALL_GRADIENT);
            return SNOWFALL_GRADIENT;

        case ScalarParam::WAVE_HEIGHT:
        case ScalarParam::WIND_WAVE_HEIGHT:
        case ScalarParam::SWELL_WAVE_HEIGHT:
            out_steps = std::size(WAVE_HEIGHT_GRADIENT);
            return WAVE_HEIGHT_GRADIENT;

        case ScalarParam::WAVE_PERIOD:
        case ScalarParam::WIND_WAVE_PERIOD:
        case ScalarParam::SWELL_WAVE_PERIOD:
            out_steps = std::size(WAVE_PERIOD_GRADIENT);
            return WAVE_PERIOD_GRADIENT;

        case ScalarParam::SEA_LEVEL_HEIGHT_MSL:
            out_steps = std::size(SEA_LEVEL_HEIGHT_GRADIENT);
            return SEA_LEVEL_HEIGHT_GRADIENT;

        case ScalarParam::OCEAN_CURRENT_VELOCITY:
            out_steps = std::size(OCEAN_CURRENT_GRADIENT);
            return OCEAN_CURRENT_GRADIENT;

        case ScalarParam::BOAT_SPEED:
            out_steps = std::size(BOAT_SPEED_GRADIENT);
            return BOAT_SPEED_GRADIENT;

        case ScalarParam::WIND_ANGLE:
            out_steps = std::size(WIND_ANGLE_GRADIENT);
            return WIND_ANGLE_GRADIENT;

        case ScalarParam::SUN_ELEVATION:
            out_steps = std::size(SUN_ELEVATION_GRADIENT);
            return SUN_ELEVATION_GRADIENT;

        default:
            out_steps = 0;
            return nullptr;
    }
}

} // namespace


/* **************************************** */
/*                  Colors                  */
/* **************************************** */

VisColor GetScalarColor(ScalarParam param, double value)
{
    std::size_t steps = 0;
    const VisGradient* gradient = GetScalarGradient(param, steps);

    if (!gradient) return COLOR_WHITE;

    const bool is_smooth = (param != ScalarParam::SUN_ELEVATION);

    return ApplyGradient(gradient, steps, value, is_smooth);
}

VisColor GetDayNightColor(bool is_day)
{
    return (is_day) ? COLOR_WHITE : COLOR_BLACK;
}

wxColour SetWxColour(const VisColor& color)
{
    return {color.r, color.g, color.b, color.a};
}

void SetGLColor(const VisColor& color)
{
    glColor4ub(color.r, color.g, color.b, color.a);
}


/* **************************************** */
/*             Values & Labels              */
/* **************************************** */

bool TryGetScalarValue(const WeatherData* data, const MetricsPoint& met_pt, ScalarParam param, double& out_val)
{
    // if the data pointer is missing, use default values (NaN)
    static const WeatherData no_data;
    const auto& weather = (data) ? *data : no_data;

    switch (param) {
        case ScalarParam::TEMPERATURE:
            out_val = weather.temperature_2m;
            break;

        case ScalarParam::WIND_SPEED:
            out_val = weather.wind_speed_10m;
            break;

        case ScalarParam::WIND_GUSTS:
            out_val = weather.wind_gusts_10m;
            break;

        case ScalarParam::SEA_LEVEL_PRESSURE:
            out_val = weather.pressure_msl;
            break;

        case ScalarParam::CLOUD_COVER:
            out_val = weather.cloud_cover;
            break;

        case ScalarParam::RAIN:
            out_val = weather.rain;
            break;

        case ScalarParam::SNOWFALL:
            out_val = weather.snowfall;
            break;

        case ScalarParam::WAVE_HEIGHT:
            out_val = weather.wave_height;
            break;

        case ScalarParam::WAVE_PERIOD:
            out_val = weather.wave_period;
            break;

        case ScalarParam::WIND_WAVE_HEIGHT:
            out_val = weather.wind_wave_height;
            break;

        case ScalarParam::WIND_WAVE_PERIOD:
            out_val = weather.wind_wave_period;
            break;

        case ScalarParam::SWELL_WAVE_HEIGHT:
            out_val = weather.swell_wave_height;
            break;

        case ScalarParam::SWELL_WAVE_PERIOD:
            out_val = weather.swell_wave_period;
            break;

        case ScalarParam::SEA_SURFACE_TEMPERATURE:
            out_val = weather.sea_surface_temperature;
            break;

        case ScalarParam::SEA_LEVEL_HEIGHT_MSL:
            out_val = weather.sea_level_height_msl;
            break;

        case ScalarParam::OCEAN_CURRENT_VELOCITY:
            out_val = weather.ocean_current_velocity;
            break;

        case ScalarParam::BOAT_SPEED:
            out_val = met_pt.speed;
            break;

        case ScalarParam::WIND_ANGLE:
            out_val = std::fabs(GetWindAngle(weather.wind_direction_10m, met_pt.course));
            break;

        case ScalarParam::SUN_ELEVATION:
            out_val = met_pt.sun_elevation;
            break;

        default:
            return false;
    }

    return std::isfinite(out_val);
}

bool TryGetVectorValue(const WeatherData* data, VectorParam param, double& out_val, double& out_dir)
{
    // if the data pointer is missing, use default values (NaN)
    static const WeatherData no_data;
    const auto& weather = (data) ? *data : no_data;

    switch (param) {
        case VectorParam::WIND:
            out_val = weather.wind_speed_10m;
            out_dir = weather.wind_direction_10m;
            break;

        case VectorParam::WAVE:
            out_val = weather.wave_height;
            out_dir = weather.wave_direction;
            break;

        case VectorParam::WIND_WAVE:
            out_val = weather.wind_wave_height;
            out_dir = weather.wind_wave_direction;
            break;

        case VectorParam::SWELL:
            out_val = weather.swell_wave_height;
            out_dir = weather.swell_wave_direction;
            break;

        case VectorParam::OCEAN_CURRENT:
            out_val = weather.ocean_current_velocity;
            out_dir = weather.ocean_current_direction;
            break;

        default:
            return false;
    }

    return (std::isfinite(out_val)) && (std::isfinite(out_dir));
}

double ConvertScalarValue(ScalarParam param, double value, const MrSettings& settings)
{
    switch (param) {
        case ScalarParam::TEMPERATURE:
        case ScalarParam::SEA_SURFACE_TEMPERATURE:
            return ConvertTempUnit(value, TempUnit::CELSIUS, settings.GetTempUnit());

        case ScalarParam::WIND_SPEED:
        case ScalarParam::WIND_GUSTS:
            return ConvertWindUnit(value, WindUnit::KT, settings.GetWindUnit());

        case ScalarParam::OCEAN_CURRENT_VELOCITY:
        case ScalarParam::BOAT_SPEED:
            return ConvertSpeedUnit(value, SpeedUnit::KT, settings.GetSpeedUnit());

        case ScalarParam::SEA_LEVEL_PRESSURE:
            return ConvertPressUnit(value, PressUnit::HPA, settings.GetPressUnit());

        case ScalarParam::RAIN:
            return ConvertRainUnit(value, RainUnit::MM, settings.GetRainUnit());

        case ScalarParam::SNOWFALL:
            return ConvertSnowUnit(value, SnowUnit::CM, settings.GetSnowUnit());

        case ScalarParam::WAVE_HEIGHT:
        case ScalarParam::WIND_WAVE_HEIGHT:
        case ScalarParam::SWELL_WAVE_HEIGHT:
        case ScalarParam::SEA_LEVEL_HEIGHT_MSL:
            return ConvertHeightUnit(value, HeightUnit::M, settings.GetHeightUnit());

        default:
            return value;
    }
}

double ConvertVectorValue(VectorParam param, double value, const MrSettings& settings)
{
    switch (param) {
        case VectorParam::WIND:
            return ConvertWindUnit(value, WindUnit::KT, settings.GetWindUnit());

        case VectorParam::OCEAN_CURRENT:
            return ConvertSpeedUnit(value, SpeedUnit::KT, settings.GetSpeedUnit());

        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            return ConvertHeightUnit(value, HeightUnit::M, settings.GetHeightUnit());

        default:
            return value;
    }
}

wxString GetScalarLabel(ScalarParam param)
{
    for (const auto& def : SCALAR_PARAMS) {
        if (def.id == param) return def.label;
    }

    return wxEmptyString;
}

wxString GetVectorLabel(VectorParam param)
{
    for (const auto& def : VECTOR_PARAMS) {
        if (def.id == param) return def.label;
    }

    return wxEmptyString;
}

wxString GetScalarUnitLabel(ScalarParam param, const MrSettings& settings)
{
    switch (param) {
        case ScalarParam::TEMPERATURE:
        case ScalarParam::SEA_SURFACE_TEMPERATURE:
            return GetUnitLabel(settings.GetTempUnit(), TEMP_UNITS);

        case ScalarParam::WIND_SPEED:
        case ScalarParam::WIND_GUSTS:
            return GetUnitLabel(settings.GetWindUnit(), WIND_UNITS);

        case ScalarParam::OCEAN_CURRENT_VELOCITY:
        case ScalarParam::BOAT_SPEED:
            return GetUnitLabel(settings.GetSpeedUnit(), SPEED_UNITS);

        case ScalarParam::SEA_LEVEL_PRESSURE:
            return GetUnitLabel(settings.GetPressUnit(), PRESS_UNITS);

        case ScalarParam::RAIN:
            return GetUnitLabel(settings.GetRainUnit(), RAIN_UNITS);

        case ScalarParam::SNOWFALL:
            return GetUnitLabel(settings.GetSnowUnit(), SNOW_UNITS);

        case ScalarParam::WAVE_HEIGHT:
        case ScalarParam::WIND_WAVE_HEIGHT:
        case ScalarParam::SWELL_WAVE_HEIGHT:
        case ScalarParam::SEA_LEVEL_HEIGHT_MSL:
            return GetUnitLabel(settings.GetHeightUnit(), HEIGHT_UNITS);

        case ScalarParam::WAVE_PERIOD:
        case ScalarParam::WIND_WAVE_PERIOD:
        case ScalarParam::SWELL_WAVE_PERIOD:
            return wxT("s");

        case ScalarParam::CLOUD_COVER:
            return wxT("%");

        case ScalarParam::WIND_ANGLE:
        case ScalarParam::SUN_ELEVATION:
            return {wxUniChar(0x00B0)};

        default:
            return wxEmptyString;
    }
}

wxString GetVectorUnitLabel(VectorParam param, const MrSettings& settings)
{
    switch (param) {
        case VectorParam::WIND:
            return GetUnitLabel(settings.GetWindUnit(), WIND_UNITS);

        case VectorParam::OCEAN_CURRENT:
            return GetUnitLabel(settings.GetSpeedUnit(), SPEED_UNITS);

        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            return GetUnitLabel(settings.GetHeightUnit(), HEIGHT_UNITS);

        default:
            return wxEmptyString;
    }
}

// Takes scalar param, its index and total count; returns legend title for this scalar
wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count, const MrSettings& settings)
{
    const wxString label = GetScalarLabel(param);
    const wxString unit = GetScalarUnitLabel(param, settings);
    const wxString side = (scalar_idx == 0) ? wxT("Left") : wxT("Right");

    if (scalar_count == 2) return wxString::Format(wxT("%s - %s [%s]"), side, label, unit);

    return wxString::Format(wxT("%s [%s]"), label, unit);
}

// Takes scalar value, returns its label for legend (formats, removes trailing zeroes)
wxString GetLegendLabel(double value)
{
    return wxNumberFormatter::ToString(value, 2, wxNumberFormatter::Style_NoTrailingZeroes);
}


/* **************************************** */
/*                 Geometry                 */
/* **************************************** */

/* Returns the points for rendering a vector fallback arrow on screen.

    Takes:
    - `pt` - visualization point with screen coordinates and normal vector
    - `dir` - arrow draw direction (in °)
    - `track_half_width` - half of the track line width in pixels
    - `scale` - chart object scale factor for arrow size

    Returns:
    - array of 3 points for the arrow tip and two base corners
*/
std::array<wxPoint2DDouble, 3> GetArrowCorners(const VisPoint& pt, double dir, double track_half_width, double scale)
{
    const double angle = dir * DEG_TO_RAD;
    const double dir_x = std::sin(angle);
    const double dir_y = -std::cos(angle);

    double normal_x = pt.normal_x;
    double normal_y = pt.normal_y;

    // keep a stable left-side offset when the track normal cannot be determined
    if ((normal_x == 0.0) && (normal_y == 0.0)) {
        normal_x = dir_y;
        normal_y = -dir_x;
    }

    const double half_length = (VIS_FALLBACK_ARROW_LENGTH * scale) / 2.0;
    const double half_width = (VIS_FALLBACK_ARROW_WIDTH * scale) / 2.0;
    const double offset = track_half_width + half_length + (VIS_ICON_GAP * scale);

    const double center_x = pt.x + (normal_x * offset);
    const double center_y = pt.y + (normal_y * offset);
    const double base_x = center_x - (dir_x * half_length);
    const double base_y = center_y - (dir_y * half_length);
    const double side_x = dir_y * half_width;
    const double side_y = -dir_x * half_width;

    return {
        wxPoint2DDouble(center_x + (dir_x * half_length), center_y + (dir_y * half_length)),
        wxPoint2DDouble(base_x + side_x, base_y + side_y),
        wxPoint2DDouble(base_x - side_x, base_y - side_y)};
}

/* Returns the four corners of a texture to draw on screen.

    Takes:
    - `pt` - visualization point with screen coordinates and normal vector
    - `track_half_width` - half of the track line width in pixels
    - `icon_size` - base width and height of the icon in pixels
    - `direction` - vector direction from weather data
    - `normal_sign` - side of the track normal used for symbol offset
    - `scale` - chart object scale factor for texture size and offset

    Returns:
    - array of 4 points for the texture corners in clockwise order
*/
std::array<wxPoint2DDouble, 4> GetTextureCorners(const VisPoint& pt, double track_half_width, double icon_size, double direction, double normal_sign, double scale)
{
    const double half_size = (icon_size * scale) / 2.0;
    const double offset = track_half_width + half_size + (VIS_ICON_GAP * scale);
    const double angle = direction * DEG_TO_RAD;
    const double cos_angle = std::cos(angle);
    const double sin_angle = std::sin(angle);

    double normal_x = pt.normal_x;
    double normal_y = pt.normal_y;

    // keep a stable left-side offset when the track normal cannot be determined
    if ((normal_x == 0.0) && (normal_y == 0.0)) {
        normal_x = -cos_angle;
        normal_y = -sin_angle;
    }

    normal_x *= normal_sign;
    normal_y *= normal_sign;

    const double center_x = pt.x + (normal_x * offset);
    const double center_y = pt.y + (normal_y * offset);

    const std::array<wxPoint2DDouble, 4> corners = {
        wxPoint2DDouble(-half_size, -half_size),
        wxPoint2DDouble(half_size, -half_size),
        wxPoint2DDouble(half_size, half_size),
        wxPoint2DDouble(-half_size, half_size)};

    std::array<wxPoint2DDouble, 4> rotated;
    for (size_t i = 0; i < corners.size(); i++) {
        rotated[i].m_x = center_x + (corners[i].m_x * cos_angle) - (corners[i].m_y * sin_angle);
        rotated[i].m_y = center_y + (corners[i].m_x * sin_angle) + (corners[i].m_y * cos_angle);
    }

    return rotated;
}

/* Returns vector direction to draw on screen.
   API returns wind/wave as 'from' direction, and sea current as 'to' direction.

    Takes:
    - `param` - vector param
    - `direction` - vector direction from weather data
    - `rotation` - viewport rotation (in °)

    Returns:
    - vector direction; range <0, 360)
*/
double GetVectorDrawDirection(VectorParam param, double direction, double rotation)
{
    switch (param) {
        case VectorParam::WIND:
        case VectorParam::WAVE:
        case VectorParam::WIND_WAVE:
        case VectorParam::SWELL:
            return NormalizeDirection(direction + 180.0 + rotation);

        default:
            return NormalizeDirection(direction + rotation);
    }
}

/* Returns the viewport rotation in degrees (translates from radians). */
double GetViewportRotation(const PlugIn_ViewPort& vp)
{
    return vp.rotation * RAD_TO_DEG;
}

/* Returns the screen distance in px between two vis points. */
double GetScreenDistance(const VisPoint& p0, const VisPoint& p1)
{
    return std::hypot(static_cast<double>(p1.x) - p0.x, static_cast<double>(p1.y) - p0.y);
}


/* **************************************** */
/*                 Helpers                  */
/* **************************************** */

double GetTrackPointFraction(const std::vector<TrackPoint>& points, size_t first_idx, size_t last_idx, size_t point_idx)
{
    // calculate time-based interpolation fraction between two relevant weather samples
    const double first_to_last_timespan = std::difftime(points[last_idx].timestamp, points[first_idx].timestamp);
    const double first_to_point_timespan = std::difftime(points[point_idx].timestamp, points[first_idx].timestamp);

    return first_to_point_timespan / first_to_last_timespan;
}

/* Returns indicies for the start and finish markers.
 * Track is sorted by time on processing so those points are first in seg 0 and last in seg N.
 */
std::array<PointIndex, 2> GetTrackMarkerIndices(const Track& track)
{
    // segments are sorted by time; start is first point of first segment, end is last point of last segment
    const size_t last_seg_idx = track.segments.size() - 1;

    const PointIndex first = {0, 0};
    const PointIndex last = {last_seg_idx, track.segments[last_seg_idx].points.size() - 1};

    return {first, last};
}

/* Returns if current params need track normals:

    - Two scalars drawn on both sides
    - A vector or symbols drawn beside the track
*/
bool NeedsNormals(const VisParams& params)
{
    return (params.GetScalarCount() == 2) || (params.GetVectorCount() == 1) || (params.GetSymbolCount() == 1);
}
