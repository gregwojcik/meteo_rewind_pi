#include "mr_vis_utils.h"

#include "mr_settings.h"
#include "mr_units.h"
#include "mr_utils.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <iterator>

#include <wx/numformatter.h>

namespace {

/* **************************************** */
/*                Gradients                 */
/* **************************************** */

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

std::uint8_t InterpolateChannel(std::uint8_t a, std::uint8_t b, double frac)
{
    const double value = InterpolateLinear(static_cast<double>(a), static_cast<double>(b), frac);

    return static_cast<std::uint8_t>(std::lround(value));
}

VisColor InterpolateGradient(const VisGradient* gradient, std::size_t steps, double value)
{
    // check if value is outside the gradient range; then return the closest color
    if (value <= gradient[0].value) return gradient[0].color;
    if (value >= gradient[steps - 1].value) return gradient[steps - 1].color;

    std::size_t upper_idx = 1;
    while (value > gradient[upper_idx].value) upper_idx++;

    // find two gradient steps that surround the value and get the fraction between them
    const auto& lower = gradient[upper_idx - 1];
    const auto& upper = gradient[upper_idx];
    const double frac = (value - lower.value) / (upper.value - lower.value);

    // interpolate each color channel separately
    VisColor color = {
        InterpolateChannel(lower.color.r, upper.color.r, frac),
        InterpolateChannel(lower.color.g, upper.color.g, frac),
        InterpolateChannel(lower.color.b, upper.color.b, frac),
        InterpolateChannel(lower.color.a, upper.color.a, frac)
    };

    return color;
}

const VisGradient* GetScalarGradient(ScalarParam param, std::size_t& out_steps)
{
    switch (param) {
        case ScalarParam::Temperature:
        case ScalarParam::SeaSurfaceTemperature:
            out_steps = std::size(TEMPERATURE_GRADIENT);
            return TEMPERATURE_GRADIENT;

        case ScalarParam::WindSpeed:
        case ScalarParam::WindGusts:
            out_steps = std::size(WIND_GRADIENT);
            return WIND_GRADIENT;

        case ScalarParam::SeaLevelPressure:
            out_steps = std::size(PRESSURE_GRADIENT);
            return PRESSURE_GRADIENT;

        case ScalarParam::CloudCover:
            out_steps = std::size(CLOUD_COVER_GRADIENT);
            return CLOUD_COVER_GRADIENT;

        case ScalarParam::Rain:
            out_steps = std::size(RAIN_GRADIENT);
            return RAIN_GRADIENT;

        case ScalarParam::Snowfall:
            out_steps = std::size(SNOWFALL_GRADIENT);
            return SNOWFALL_GRADIENT;

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
            out_steps = std::size(WAVE_HEIGHT_GRADIENT);
            return WAVE_HEIGHT_GRADIENT;

        case ScalarParam::WavePeriod:
        case ScalarParam::WindWavePeriod:
        case ScalarParam::SwellWavePeriod:
            out_steps = std::size(WAVE_PERIOD_GRADIENT);
            return WAVE_PERIOD_GRADIENT;

        case ScalarParam::SeaLevelHeightMSL:
            out_steps = std::size(SEA_LEVEL_HEIGHT_GRADIENT);
            return SEA_LEVEL_HEIGHT_GRADIENT;

        case ScalarParam::OceanCurrentVelocity:
            out_steps = std::size(OCEAN_CURRENT_GRADIENT);
            return OCEAN_CURRENT_GRADIENT;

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

    if (!gradient) return { 255, 255, 255, 255 };

    return InterpolateGradient(gradient, steps, value);
}

VisColor GetFetchProgressColor(const TrackPoint& pt)
{
    bool has_data = pt.weather.has_value();
    bool is_complete = pt.is_weather_complete;

    // green = full data, all APIs
    if (has_data && is_complete) return { 0, 255, 0, 255 };
    // orange = partial data
    if (has_data && !is_complete) return { 255, 224, 0, 255 };
    // red = no data, no fetch or all APIs failed
    return { 255, 0, 0, 255 };
}


/* **************************************** */
/*                  Values                  */
/* **************************************** */

bool TryGetScalarValue(const TrackPoint& pt, ScalarParam param, double& out_val)
{
    if (!pt.weather.has_value()) return false;

    const auto& weather = pt.weather.value();

    switch (param) {
        case ScalarParam::Temperature:
            out_val = weather.temperature_2m;
            break;

        case ScalarParam::WindSpeed:
            out_val = weather.wind_speed_10m;
            break;

        case ScalarParam::WindGusts:
            out_val = weather.wind_gusts_10m;
            break;

        case ScalarParam::SeaLevelPressure:
            out_val = weather.pressure_msl;
            break;

        case ScalarParam::CloudCover:
            out_val = weather.cloud_cover;
            break;

        case ScalarParam::Rain:
            out_val = weather.rain;
            break;

        case ScalarParam::Snowfall:
            out_val = weather.snowfall;
            break;

        case ScalarParam::WaveHeight:
            out_val = weather.wave_height;
            break;

        case ScalarParam::WavePeriod:
            out_val = weather.wave_period;
            break;

        case ScalarParam::WindWaveHeight:
            out_val = weather.wind_wave_height;
            break;

        case ScalarParam::WindWavePeriod:
            out_val = weather.wind_wave_period;
            break;

        case ScalarParam::SwellWaveHeight:
            out_val = weather.swell_wave_height;
            break;

        case ScalarParam::SwellWavePeriod:
            out_val = weather.swell_wave_period;
            break;

        case ScalarParam::SeaSurfaceTemperature:
            out_val = weather.sea_surface_temperature;
            break;

        case ScalarParam::SeaLevelHeightMSL:
            out_val = weather.sea_level_height_msl;
            break;

        case ScalarParam::OceanCurrentVelocity:
            out_val = weather.ocean_current_velocity;
            break;

        default:
            return false;
    }

    return std::isfinite(out_val);
}

bool TryGetVectorValue(const TrackPoint& pt, VectorParam param, double& out_val, double& out_dir)
{
    if (!pt.weather.has_value()) return false;

    const auto& weather = pt.weather.value();

    switch (param) {
        case VectorParam::Wind:
            out_val = weather.wind_speed_10m;
            out_dir = weather.wind_direction_10m;
            break;

        case VectorParam::Wave:
            out_val = weather.wave_height;
            out_dir = weather.wave_direction;
            break;

        case VectorParam::WindWave:
            out_val = weather.wind_wave_height;
            out_dir = weather.wind_wave_direction;
            break;

        case VectorParam::Swell:
            out_val = weather.swell_wave_height;
            out_dir = weather.swell_wave_direction;
            break;

        case VectorParam::OceanCurrent:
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
        case ScalarParam::Temperature:
        case ScalarParam::SeaSurfaceTemperature:
            return ConvertTempUnit(value, TempUnit::CELSIUS, settings.GetTempUnit());

        case ScalarParam::WindSpeed:
        case ScalarParam::WindGusts:
        case ScalarParam::OceanCurrentVelocity:
            return ConvertSpeedUnit(value, SpeedUnit::KT, settings.GetSpeedUnit());

        case ScalarParam::SeaLevelPressure:
            return ConvertPressUnit(value, PressUnit::HPA, settings.GetPressUnit());

        case ScalarParam::Rain:
            return ConvertRainUnit(value, RainUnit::MM, settings.GetRainUnit());

        case ScalarParam::Snowfall:
            return ConvertSnowUnit(value, SnowUnit::CM, settings.GetSnowUnit());

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
        case ScalarParam::SeaLevelHeightMSL:
            return ConvertHeightUnit(value, HeightUnit::M, settings.GetHeightUnit());

        default:
            return value;
    }
}

double ConvertVectorValue(VectorParam param, double value, const MrSettings& settings)
{
    switch (param) {
        case VectorParam::Wind:
        case VectorParam::OceanCurrent:
            return ConvertSpeedUnit(value, SpeedUnit::KT, settings.GetSpeedUnit());

        case VectorParam::Wave:
        case VectorParam::WindWave:
        case VectorParam::Swell:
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

wxString GetVectorUnitLabel(VectorParam param, const MrSettings& settings)
{
    switch (param) {
        case VectorParam::Wind:
        case VectorParam::OceanCurrent:
            return GetUnitLabel(settings.GetSpeedUnit(), SPEED_UNITS);

        case VectorParam::Wave:
        case VectorParam::WindWave:
        case VectorParam::Swell:
            return GetUnitLabel(settings.GetHeightUnit(), HEIGHT_UNITS);

        default:
            return wxEmptyString;
    }
}

wxString GetScalarUnitLabel(ScalarParam param, const MrSettings& settings)
{
    switch (param) {
        case ScalarParam::Temperature:
        case ScalarParam::SeaSurfaceTemperature:
            return GetUnitLabel(settings.GetTempUnit(), TEMP_UNITS);

        case ScalarParam::WindSpeed:
        case ScalarParam::WindGusts:
        case ScalarParam::OceanCurrentVelocity:
            return GetUnitLabel(settings.GetSpeedUnit(), SPEED_UNITS);

        case ScalarParam::SeaLevelPressure:
            return GetUnitLabel(settings.GetPressUnit(), PRESS_UNITS);

        case ScalarParam::CloudCover:
            return wxT("%");

        case ScalarParam::Rain:
            return GetUnitLabel(settings.GetRainUnit(), RAIN_UNITS);

        case ScalarParam::Snowfall:
            return GetUnitLabel(settings.GetSnowUnit(), SNOW_UNITS);

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
        case ScalarParam::SeaLevelHeightMSL:
            return GetUnitLabel(settings.GetHeightUnit(), HEIGHT_UNITS);

        case ScalarParam::WavePeriod:
        case ScalarParam::WindWavePeriod:
        case ScalarParam::SwellWavePeriod:
            return wxT("s");

        default:
            return wxEmptyString;
    }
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

/* Returns vector direction to draw on screen.
   API returns wind/wave as 'from' direction, and sea current as 'to' direction.

Takes:
    - `param` - vector param
    - `direction` - vector direction from weather data

Returns:
    - vector direction; range <0, 360)
*/
double GetVectorDrawDirection(VectorParam param, double direction)
{
    switch (param) {
        case VectorParam::Wind:
        case VectorParam::Wave:
        case VectorParam::WindWave:
        case VectorParam::Swell:
            return NormalizeDirection(direction + 180.0);

        default:
            return NormalizeDirection(direction);
    }
}

/* Chart Scale */

/* Returns current scale level for vector and symbol deduplication.

Takes:
    - `chart_scale` - current chart scale from viewport

Returns:
    - 0: hide symbols
    - 1: apply regular screen spacing
    - 2: show all symbols; filter overlaps
*/
size_t GetChartScaleLevel(float chart_scale)
{
    if (chart_scale > 20000000.0f) return 0;
    if (chart_scale > 400000.0f) return 1;

    return 2;
}


/* **************************************** */
/*                  Legend                  */
/* **************************************** */

// Takes scalar param, its index and total count; returns legend title for this scalar
wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count, const MrSettings& settings)
{
    const wxString label = GetScalarLabel(param);
    const wxString unit = GetScalarUnitLabel(param, settings);
    const wxString side = (scalar_idx == 0) ? wxT("Left") : wxT("Right");

    if (scalar_count == 2) return wxString::Format(wxT("%s - %s [%s]"), side, label, unit);

    return wxString::Format(wxT("%s [%s]"), label, unit);
}

// Takes scalar value, returns its label for legeng (formats, removes trailing zeroes)
wxString GetLegendLabel(double value)
{
    return wxNumberFormatter::ToString(value, 2, wxNumberFormatter::Style_NoTrailingZeroes);
}
