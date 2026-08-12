#include "mr_vis.h"

#include "mr_globals.h"
#include "mr_utils.h"
#include "ocpn_plugin.h"

#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>

#include <wx/bitmap.h>
#include <wx/brush.h>
#include <wx/colour.h>
#include <wx/dc.h>
#include <wx/filename.h>
#include <wx/geometry.h>
#include <wx/font.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/numformatter.h>
#include <wx/pen.h>
#include <wx/settings.h>
#include <wx/string.h>

#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#include <GL/glext.h>

namespace {

/* **************************************** */
/*                Constants                 */
/* **************************************** */

// track rendering
constexpr int GL_VIS_LINE_WIDTH = 12;
constexpr int DC_VIS_LINE_WIDTH = 8;
constexpr int VIS_LINE_UNDERLAY_WIDTH = 4;
constexpr int VIS_LINE_CENTER_WIDTH = 2;

// start / end markers rendering
constexpr int VIS_MARKER_CENTER_WIDTH = 6;
constexpr int VIS_MARKER_BORDER_WIDTH = 3;

// hover interaction and rendering
constexpr int VIS_HIT_RADIUS = 24;
constexpr int VIS_HOVER_CENTER_WIDTH = 12;
constexpr int VIS_HOVER_BORDER_WIDTH = 3;

// legend rendering
constexpr int VIS_LEGEND_BAR_WIDTH = 236;
constexpr int VIS_LEGEND_BAR_HEIGHT = 16;
constexpr int VIS_LEGEND_MARGIN = 16;
constexpr int VIS_LEGEND_BOTTOM_MARGIN = 48;
constexpr int VIS_LEGEND_FONT_HEIGHT = 16;
constexpr int VIS_LEGEND_TITLE_GAP = 3;

// vector and symbol rendering
constexpr int VIS_SELECTION_SPACING = 72;
constexpr int VIS_SELECTION_OVERLAP = 24;
constexpr int VIS_ICON_SIZE = 40;
constexpr int VIS_ICON_GAP = 3;
constexpr int VIS_FALLBACK_ARROW_LENGTH = 32;
constexpr int VIS_FALLBACK_ARROW_WIDTH = 24;


/* **************************************** */
/*               File Paths                 */
/* **************************************** */

constexpr const char* WIND_ARROW_FILES[] = {
    "wind_0.svg",
    "wind_2.svg",
    "wind_5.svg",
    "wind_10.svg",
    "wind_15.svg",
    "wind_20.svg",
    "wind_25.svg",
    "wind_30.svg",
    "wind_35.svg",
    "wind_40.svg",
    "wind_45.svg",
    "wind_50.svg",
    "wind_55.svg",
    "wind_60.svg",
    "wind_65.svg",
    "wind_70.svg",
    "wind_75.svg",
    "wind_80.svg",
    "wind_85.svg",
    "wind_90.svg",
    "wind_95.svg",
    "wind_100.svg",
    "wind_inf.svg",
};

constexpr const char* WAVE_ARROW_FILES[] = {
    "wave_0.svg",
    "wave_1.svg",
    "wave_2.svg",
    "wave_3.svg",
    "wave_4.svg",
    "wave_6.svg",
    "wave_8.svg",
    "wave_inf.svg",
};

constexpr const char* CURR_ARROW_FILES[] = {
    "curr_0.svg",
    "curr_02.svg",
    "curr_1.svg",
    "curr_2.svg",
    "curr_3.svg",
    "curr_inf.svg",
};

/* Icons for weather code; when paired, first icon is night, then day */
constexpr const char* WEATHER_CODE_FILES[] = {
    "wi-night-clear.svg",
    "wi-day-sunny.svg",
    "wi-night-alt-partly-cloudy.svg",
    "wi-day-sunny-overcast.svg",
    "wi-night-alt-cloudy.svg",
    "wi-day-cloudy.svg",
    "wi-cloudy.svg",
    "wi-night-fog.svg",
    "wi-day-fog.svg",
    "wi-night-alt-sprinkle.svg",
    "wi-day-sprinkle.svg",
    "wi-night-alt-sleet.svg",
    "wi-day-sleet.svg",
    "wi-night-alt-rain.svg",
    "wi-day-rain.svg",
    "wi-night-alt-rain-mix.svg",
    "wi-day-rain-mix.svg",
    "wi-night-alt-snow.svg",
    "wi-day-snow.svg",
    "wi-snowflake-cold.svg",
    "wi-night-alt-showers.svg",
    "wi-day-showers.svg",
    "wi-night-alt-thunderstorm.svg",
    "wi-day-thunderstorm.svg",
    "wi-night-alt-sleet-storm.svg",
    "wi-day-sleet-storm.svg",
};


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

constexpr VisGradient PRECIPITATION_GRADIENT[] = {
    {    0.0, {  97,  97,  97, 255 } },
    {    1.0, {  64,  64, 163, 255 } },
    {    5.0, {  70, 106, 227, 255 } },
    {   10.0, {  41, 187, 236, 255 } },
    {   30.0, {  49, 241, 153, 255 } },
    {   50.0, { 163, 253,  61, 255 } },
    {   80.0, { 237, 208,  59, 255 } },
    {  120.0, { 251, 128,  34, 255 } },
    {  200.0, { 210,  49,   4, 255 } },
    {  320.0, { 122,   4,   3, 255 } },
    {  600.0, {  48,   0,   0, 255 } },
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

constexpr VisGradient OCEAN_CURRENT_GRADIENT[] = {
    { 0.0,  {  64,  77, 143, 255 } },
    { 0.02, {  50,  86, 142, 255 } },
    { 0.06, {  50, 123, 142, 255 } },
    { 0.1,  {  64, 120, 103, 255 } },
    { 0.15, {  50, 133,  50, 255 } },
    { 0.2,  {  50, 141,  50, 255 } },
    { 0.3,  { 142, 132,  50, 255 } },
    { 0.4,  { 142, 113,  50, 255 } },
    { 0.5,  { 130,  77,  61, 255 } },
    { 0.6,  { 115,  50,  68, 255 } },
    { 0.7,  { 142,  50, 104, 255 } },
    { 0.8,  { 105,  68, 131, 255 } },
    { 0.85, {  81,  70, 131, 255 } },
    { 0.9,  {  65,  98, 131, 255 } },
    { 1.0,  {  73, 122, 131, 255 } },
    { 1.5,  { 143, 143, 143, 255 } },
    { 4.0,  { 143, 143, 143, 255 } },
};


/* **************************************** */
/*            Fetch Progress Vis            */
/* **************************************** */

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
/*             Track Marker Vis             */
/* **************************************** */

void DrawTrackMarkersGL(const VisData& vis_data, GLfloat track_width)
{
    const auto& first_pt = vis_data.segments.front().points.front();
    const auto& last_pt = vis_data.segments.back().points.back();

    const GLfloat center_size = track_width + static_cast<GLfloat>(VIS_MARKER_CENTER_WIDTH);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_MARKER_BORDER_WIDTH * 2);

    const auto draw_marker_point = [](const VisPoint& pt, GLfloat size, GLubyte color) {
        glPointSize(size);
        glColor4ub(color, color, color, 255);

        glBegin(GL_POINTS);
        glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        glEnd();
    };

    // draw start marker (circle)
    glEnable(GL_POINT_SMOOTH);
    draw_marker_point(first_pt, border_size, 0);
    draw_marker_point(first_pt, center_size, 255);

    // draw end marker (square)
    glDisable(GL_POINT_SMOOTH);
    draw_marker_point(last_pt, border_size, 0);
    draw_marker_point(last_pt, center_size, 255);

    glEnable(GL_POINT_SMOOTH);
}

void DrawTrackMarkersDC(wxDC& dc, const VisData& vis_data, int track_width)
{
    const auto& first_pt = vis_data.segments.front().points.front();
    const auto& last_pt = vis_data.segments.back().points.back();
    const wxPoint first_px(static_cast<int>(std::lround(first_pt.x)), static_cast<int>(std::lround(first_pt.y)));
    const wxPoint last_px(static_cast<int>(std::lround(last_pt.x)), static_cast<int>(std::lround(last_pt.y)));

    const int center_size = track_width + VIS_MARKER_CENTER_WIDTH;
    const int border_size = center_size + (VIS_MARKER_BORDER_WIDTH * 2);

    // draw start marker (circle)
    dc.SetPen(wxPen(wxColour(0, 0, 0), 1));
    dc.SetBrush(wxBrush(wxColour(0, 0, 0)));
    dc.DrawCircle(first_px, border_size / 2);

    dc.SetPen(wxPen(wxColour(255, 255, 255), 1));
    dc.SetBrush(wxBrush(wxColour(255, 255, 255)));
    dc.DrawCircle(first_px, center_size / 2);

    // draw end marker (square)
    dc.SetPen(wxPen(wxColour(0, 0, 0), 1));
    dc.SetBrush(wxBrush(wxColour(0, 0, 0)));
    dc.DrawRectangle(last_px.x - (border_size / 2), last_px.y - (border_size / 2), border_size, border_size);

    dc.SetPen(wxPen(wxColour(255, 255, 255), 1));
    dc.SetBrush(wxBrush(wxColour(255, 255, 255)));
    dc.DrawRectangle(last_px.x - (center_size / 2), last_px.y - (center_size / 2), center_size, center_size);
}


/* **************************************** */
/*                Scalar Vis                */
/* **************************************** */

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

        case ScalarParam::Precipitation:
            out_steps = std::size(PRECIPITATION_GRADIENT);
            return PRECIPITATION_GRADIENT;

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
            out_steps = std::size(WAVE_HEIGHT_GRADIENT);
            return WAVE_HEIGHT_GRADIENT;

        case ScalarParam::WavePeriod:
            // temporary reused wave-height gradient, TODO: create dedicated one
            out_steps = std::size(WAVE_HEIGHT_GRADIENT);
            return WAVE_HEIGHT_GRADIENT;

        case ScalarParam::OceanCurrentVelocity:
            out_steps = std::size(OCEAN_CURRENT_GRADIENT);
            return OCEAN_CURRENT_GRADIENT;

        default:
            out_steps = 0;
            return nullptr;
    }
}

VisColor GetScalarColor(ScalarParam param, double value)
{
    std::size_t steps = 0;
    const VisGradient* gradient = GetScalarGradient(param, steps);

    if (!gradient) return { 255, 255, 255, 255 };

    return InterpolateGradient(gradient, steps, value);
}

double GetScalarValue(const WeatherData& weather, ScalarParam param)
{
    switch (param) {
        case ScalarParam::Temperature:
            return weather.temperature_2m;

        case ScalarParam::WindSpeed:
            return ConvertSpeed(weather.wind_speed_10m, SpeedUnit::KMPH, SpeedUnit::KT);

        case ScalarParam::WindGusts:
            return ConvertSpeed(weather.wind_gusts_10m, SpeedUnit::KMPH, SpeedUnit::KT);

        case ScalarParam::SeaLevelPressure:
            return weather.pressure_msl;

        case ScalarParam::CloudCover:
            return weather.cloud_cover;

        case ScalarParam::Precipitation:
            return weather.precipitation;

        case ScalarParam::WaveHeight:
            return weather.wave_height;

        case ScalarParam::WavePeriod:
            return weather.wave_period;

        case ScalarParam::WindWaveHeight:
            return weather.wind_wave_height;

        case ScalarParam::SwellWaveHeight:
            return weather.swell_wave_height;

        case ScalarParam::OceanCurrentVelocity:
            return ConvertSpeed(weather.ocean_current_velocity, SpeedUnit::KMPH, SpeedUnit::KT);

        default:
            return std::numeric_limits<double>::quiet_NaN();
    }
}

bool TryGetScalarValue(const TrackPoint& pt, ScalarParam param, double& out_val)
{
    if (!pt.weather.has_value()) return false;

    out_val = GetScalarValue(pt.weather.value(), param);

    return std::isfinite(out_val);
}

double GetTrackPointFraction(const std::vector<TrackPoint>& points, size_t first_idx, size_t last_idx, size_t point_idx)
{
    // calculate time-based interpolation fraction between two relevant weather samples
    const double first_to_last_timespan = std::difftime(points[last_idx].timestamp, points[first_idx].timestamp);
    const double first_to_point_timespan = std::difftime(points[point_idx].timestamp, points[first_idx].timestamp);

    return first_to_point_timespan / first_to_last_timespan;
}


/* **************************************** */
/*                 Scaling                  */
/* **************************************** */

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
    if (chart_scale > 25600000.0f) return 0;
    if (chart_scale > 600000.0f) return 1;

    return 2;
}


/* **************************************** */
/*                Vector Vis                */
/* **************************************** */

bool TryGetVectorValue(const TrackPoint& pt, VectorParam param, double& out_val, double& out_dir)
{
    if (!pt.weather.has_value()) return false;

    const auto& weather = pt.weather.value();

    switch (param) {
        case VectorParam::Wind:
            out_val = ConvertSpeed(weather.wind_speed_10m, SpeedUnit::KMPH, SpeedUnit::KT);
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
            out_val = ConvertSpeed(weather.ocean_current_velocity, SpeedUnit::KMPH, SpeedUnit::KT);
            out_dir = weather.ocean_current_direction;
            break;

        default:
            return false;
    }

    return (std::isfinite(out_val)) && (std::isfinite(out_dir));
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

/* Returns the points for rendering a vector fallback arrow on screen.

Takes:
    - `pt` - visualization point with screen coordinates and normal vector
    - `param` - vector param
    - `track_half_width` - half of the track line width in pixels
    - `scale` - chart object scale factor for arrow size

Returns:
    - array of 3 points for the arrow tip and two base corners
*/
std::array<wxPoint2DDouble, 3> GetVectorFallbackArrowPoints(const VisPoint& pt, VectorParam param, double track_half_width, double scale)
{
    const double angle = GetVectorDrawDirection(param, pt.vector_dir) * DEG_TO_RAD;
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
    const double offset = track_half_width + half_length + (3 * scale);

    const double center_x = pt.x + (normal_x * offset);
    const double center_y = pt.y + (normal_y * offset);
    const double base_x = center_x - (dir_x * half_length);
    const double base_y = center_y - (dir_y * half_length);
    const double side_x = dir_y * half_width;
    const double side_y = -dir_x * half_width;

    return {
        wxPoint2DDouble(center_x + (dir_x * half_length), center_y + (dir_y * half_length)),
        wxPoint2DDouble(base_x + side_x, base_y + side_y),
        wxPoint2DDouble(base_x - side_x, base_y - side_y)
    };
}

/* Returns index of wind arrow texture (0 - 22) to use based on speed (kt). */
size_t GetWindArrowIndex(double speed_kt)
{
    if (speed_kt < 0.5) return 0;
    if (speed_kt < 2.5) return 1;
    if (speed_kt < 7.5) return 2;
    if (speed_kt < 12.5) return 3;
    if (speed_kt < 17.5) return 4;
    if (speed_kt < 22.5) return 5;
    if (speed_kt < 27.5) return 6;
    if (speed_kt < 32.5) return 7;
    if (speed_kt < 37.5) return 8;
    if (speed_kt < 42.5) return 9;
    if (speed_kt < 47.5) return 10;
    if (speed_kt < 52.5) return 11;
    if (speed_kt < 57.5) return 12;
    if (speed_kt < 62.5) return 13;
    if (speed_kt < 67.5) return 14;
    if (speed_kt < 72.5) return 15;
    if (speed_kt < 77.5) return 16;
    if (speed_kt < 82.5) return 17;
    if (speed_kt < 87.5) return 18;
    if (speed_kt < 92.5) return 19;
    if (speed_kt < 97.5) return 20;
    if (speed_kt < 102.5) return 21;

    return 22;
}

/* Returns index of wave arrow texture (0 - 7) to use based on wave height (m). */
size_t GetWaveArrowIndex(double height_m)
{
    if (height_m < 0.5) return 0;
    if (height_m < 1.5) return 1;
    if (height_m < 2.5) return 2;
    if (height_m < 3.5) return 3;
    if (height_m < 5.0) return 4;
    if (height_m < 7.0) return 5;
    if (height_m < 9.0) return 6;

    return 7;
}

/* Returns index of sea current arrow texture (0 - 5) to use based on current speed (kt). */
size_t GetCurrArrowIndex(double speed_kt)
{
    if (speed_kt < 0.1) return 0;
    if (speed_kt < 0.7) return 1;
    if (speed_kt < 1.5) return 2;
    if (speed_kt < 2.5) return 3;
    if (speed_kt < 3.5) return 4;

    return 5;
}

/* Returns index of vector arrow texture to use based on vector parameter and value. */
size_t GetVectorArrowIndex(VectorParam param, double value)
{
    switch (param) {
        case VectorParam::Wind:
            return GetWindArrowIndex(value);

        case VectorParam::Wave:
        case VectorParam::WindWave:
        case VectorParam::Swell:
            return GetWaveArrowIndex(value);

        case VectorParam::OceanCurrent:
            return GetCurrArrowIndex(value);

        default:
            return 0;
    }
}


/* **************************************** */
/*            Weather Code Vis              */
/* **************************************** */

/* Maps Open-Meteo weather code and daylight state to a weather icon index. */
bool TryGetWeatherCodeIconIndex(int weather_code, int is_day, int& out_idx)
{
    out_idx = -1;
    if ((is_day != 0) && (is_day != 1)) return false;

    switch (weather_code) {
        case 0:
            out_idx = 0 + is_day;
            break;

        case 1:
            out_idx = 2 + is_day;
            break;

        case 2:
            out_idx = 4 + is_day;
            break;

        case 3:
            out_idx = 6;
            break;

        case 45:
        case 48:
            out_idx = 7 + is_day;
            break;

        case 51:
        case 53:
        case 55:
            out_idx = 9 + is_day;
            break;

        case 56:
        case 57:
            out_idx = 11 + is_day;
            break;

        case 61:
        case 63:
        case 65:
            out_idx = 13 + is_day;
            break;

        case 66:
        case 67:
            out_idx = 15 + is_day;
            break;

        case 71:
        case 73:
        case 75:
            out_idx = 17 + is_day;
            break;

        case 77:
            out_idx = 19;
            break;

        case 80:
        case 81:
        case 82:
            out_idx = 20 + is_day;
            break;

        case 85:
        case 86:
            out_idx = 17 + is_day;
            break;

        case 95:
            out_idx = 22 + is_day;
            break;

        case 96:
        case 99:
            out_idx = 24 + is_day;
            break;

        default:
            return false;
    }

    return true;
}


/* **************************************** */
/*              OpenGL Textures             */
/* **************************************** */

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
        wxPoint2DDouble(-half_size, half_size)
    };

    std::array<wxPoint2DDouble, 4> rotated;
    for (size_t i = 0; i < corners.size(); i++) {
        rotated[i].m_x = center_x + (corners[i].m_x * cos_angle) - (corners[i].m_y * sin_angle);
        rotated[i].m_y = center_y + (corners[i].m_x * sin_angle) + (corners[i].m_y * cos_angle);
    }

    return rotated;
}

/* Draws a texture on screen using OpenGL.

Takes:
    - `texture` - OpenGL texture ID
    - `corners` - array of 4 points for the texture corners in clockwise order
*/
void DrawTextureGL(unsigned int texture, const std::array<wxPoint2DDouble, 4>& corners)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glBegin(GL_QUADS);

    glTexCoord2f(0.0, 0.0);
    glVertex2f(static_cast<GLfloat>(corners[0].m_x), static_cast<GLfloat>(corners[0].m_y));
    glTexCoord2f(1.0, 0.0);
    glVertex2f(static_cast<GLfloat>(corners[1].m_x), static_cast<GLfloat>(corners[1].m_y));
    glTexCoord2f(1.0, 1.0);
    glVertex2f(static_cast<GLfloat>(corners[2].m_x), static_cast<GLfloat>(corners[2].m_y));
    glTexCoord2f(0.0, 1.0);
    glVertex2f(static_cast<GLfloat>(corners[3].m_x), static_cast<GLfloat>(corners[3].m_y));

    glEnd();
}

/* Loads an SVG file and creates an OpenGL texture.

Takes:
    - `file_path` - path to the SVG file
    - `size` - size of the texture in pixels (width and height)

Returns:
    - `texture` - OpenGL texture ID
*/
unsigned int CreateGLTextureFromSVG(const wxString& file_path, int size)
{
    // rasterize SVG from file
    const wxBitmap bitmap = GetBitmapFromSVGFile(file_path, size, size);
    if (!bitmap.IsOk()) {
        wxLogError(wxT("Meteo Rewind: cannot load SVG texture %s"), file_path);
        return 0;
    }

    // check image transparency
    const wxImage image = bitmap.ConvertToImage();
    if ((!image.IsOk()) || (!image.HasAlpha())) {
        wxLogError(wxT("Meteo Rewind: SVG texture has no transparency %s"), file_path);
        return 0;
    }

    // get opacity mask from image
    const unsigned char* opacity = image.GetAlpha();

    // create OpenGL texture
    unsigned int texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLint unpack_alignment = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, size, size, 0, GL_ALPHA, GL_UNSIGNED_BYTE, opacity);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);

    return texture;
}

/* Deletes OpenGL textures.

Takes:
    - `textures` - vector of OpenGL texture IDs to delete
*/
void DeleteGLTextures(std::vector<unsigned int>& textures)
{
    if (textures.empty()) return;

    glDeleteTextures(static_cast<GLsizei>(textures.size()), textures.data());
    textures.clear();
}

/* Loads SVG files and creates OpenGL textures.

    Takes:
    - `files` - array of SVG file names
    - `file_count` - number of files in array
    - `dir_name` - name of the directory of SVG files
    - `texture_size` - size used to rasterize SVG files
    - `textures` - vector to store the created OpenGL texture IDs

    Updates:
    - `textures` - vector for OpenGL texture IDs
*/
void CreateGLTextures(const char* const files[], size_t file_count, const wxString& dir_name, int texture_size, std::vector<unsigned int>& textures)
{
    // skip if textures already fully loaded
    if (textures.size() == file_count) return;

    // prepare for loading new textures
    DeleteGLTextures(textures);
    textures.reserve(file_count);

    // locate directory of SVG set
    wxFileName texture_dir(GetPluginDataDir("meteo_rewind_pi"), wxEmptyString);
    texture_dir.AppendDir(wxT("data"));
    texture_dir.AppendDir(dir_name);

    // create OpenGL textures for all SVGs 
    for (size_t i = 0; i < file_count; i++) {
        wxFileName file_path = texture_dir;
        file_path.SetFullName(wxString::FromUTF8(files[i]));

        const unsigned int texture = CreateGLTextureFromSVG(file_path.GetFullPath(), texture_size);
        if (texture == 0) {
            DeleteGLTextures(textures);
            return;
        }

        textures.push_back(texture);
    }
}


/* **************************************** */
/*               Legend Vis                 */
/* **************************************** */

// Takes scalar param; returns its label for UI
wxString GetScalarLabel(ScalarParam param)
{
    for (const auto& def : SCALAR_PARAMS) {
        if (def.id == param) return def.label;
    }

    return wxEmptyString;
}

// Takes scalar param; returns its unit for UI
wxString GetScalarUnit(ScalarParam param)
{
    switch (param) {
        case ScalarParam::Temperature:
            return wxString::Format(wxT("%cC"), 0x00B0);

        case ScalarParam::WindSpeed:
        case ScalarParam::WindGusts:
        case ScalarParam::OceanCurrentVelocity:
            return wxT("kt");

        case ScalarParam::SeaLevelPressure:
            return wxT("hPa");

        case ScalarParam::CloudCover:
            return wxT("%");

        case ScalarParam::Precipitation:
            return wxT("mm");

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
            return wxT("m");

        case ScalarParam::WavePeriod:
            return wxT("s");

        default:
            return wxEmptyString;
    }
}

// Takes scalar param, its index and total count; returns legend title for this scalar
wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count)
{
    const wxString label = GetScalarLabel(param);
    const wxString unit = GetScalarUnit(param);
    const wxString side = (scalar_idx == 0) ? wxT("Left") : wxT("Right");

    if (scalar_count == 2) return wxString::Format(wxT("%s - %s [%s]"), side, label, unit);

    return wxString::Format(wxT("%s [%s]"), label, unit);
}

// Takes scalar value, returns its label for legeng (formats, removes trailing zeroes)
wxString GetLegendLabel(double value)
{
    return wxNumberFormatter::ToString(value, 2, wxNumberFormatter::Style_NoTrailingZeroes);
}


/* **************************************** */
/*              Render Setup                */
/* **************************************** */

void GetGLVisWidths(GLfloat& vis_width, GLfloat& und_width)
{
    GLfloat line_range[2] = { 1.0, 1.0 };
    GLfloat point_range[2] = { 1.0, 1.0 };

    // get the maximum supported line and point widths from OpenGL
    glGetFloatv(GL_SMOOTH_LINE_WIDTH_RANGE, line_range);
    if (glGetError() != GL_NO_ERROR) {
        glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, line_range);
    }

    glGetFloatv(GL_SMOOTH_POINT_SIZE_RANGE, point_range);
    if (glGetError() != GL_NO_ERROR) {
        glGetFloatv(GL_ALIASED_POINT_SIZE_RANGE, point_range);
    }

    // get max widths for line and point
    const GLfloat max_line_width = (line_range[1] >= 1.0) ? line_range[1] : 1.0;
    const GLfloat max_point_size = (point_range[1] >= 1.0) ? point_range[1] : 1.0;

    // get max width; this is for track line + underlay
    const GLfloat max_width = (max_line_width < max_point_size) ? max_line_width : max_point_size;

    // get max inner width; this is for the track line only
    const GLfloat max_inner_width = max_width - VIS_LINE_UNDERLAY_WIDTH;

    vis_width = static_cast<GLfloat>(GL_VIS_LINE_WIDTH);
    und_width = vis_width + VIS_LINE_UNDERLAY_WIDTH;

    // set vis and underlay widths to the supported max if exceeded
    if (vis_width > max_inner_width) vis_width = max_inner_width;
    if (vis_width < 1.0) vis_width = 1.0;
    if (und_width > max_width) und_width = max_width;
}

wxPen CreateVisPen(const wxColour& color, int width)
{
    wxPen pen(color, width);
    pen.SetCap(wxCAP_ROUND);
    pen.SetJoin(wxJOIN_ROUND);

    return pen;
}

} // namespace


MrVis::MrVis()
{
}

MrVis::~MrVis()
{
    DeleteGLTextures(m_wind_arrow_textures);
    DeleteGLTextures(m_wave_arrow_textures);
    DeleteGLTextures(m_curr_arrow_textures);
    DeleteGLTextures(m_weather_code_textures);
}


/* **************************************** */
/*              Data Lifecycle              */
/* **************************************** */

/* Resets and initializes visualization data after track replacement

 Takes:
   - `const Track& track`

 Updates:
   - `m_vis_data` for the new track
   - `m_hovered_point` to nullopt
   - all visualization data flags to false
*/
void MrVis::ResetData(const Track& track)
{
    m_vis_data = VisData();
    m_vis_data.segments.resize(track.segments.size());

    m_hovered_point.reset();

    // prepare new data based on track
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {

        // resize points for each segment
        const auto& pts = track.segments[segment_idx].points;
        m_vis_data.segments[segment_idx].points.resize(pts.size());

        // add relevant points for hit testing
        for (size_t point_idx = 0; point_idx < pts.size(); point_idx++) {
            if (pts[point_idx].is_relevant) {
                m_vis_data.relevant_points.push_back({ segment_idx, point_idx });
            }
        }
    }

    m_is_scalar_valid = false;
    m_is_vector_valid = false;
    m_is_symbol_valid = false;
    m_is_viewport_valid = false;
    m_is_selection_valid = false;
}

void MrVis::InvalidateScalar()
{
    m_is_scalar_valid = false;
}

void MrVis::InvalidateVector()
{
    m_is_vector_valid = false;
}

void MrVis::InvalidateSymbol()
{
    m_is_symbol_valid = false;
}

void MrVis::InvalidateViewport()
{
    m_is_viewport_valid = false;
}

void MrVis::InvalidateSelection()
{
    m_is_selection_valid = false;
}

void MrVis::InvalidateTextures()
{
    m_are_textures_valid = false;
}

void MrVis::InvalidateBitmaps()
{
    m_are_bitmaps_valid = false;
}

bool MrVis::ScaleLevelChanged(float prev_scale, float curr_scale) const
{
    return GetChartScaleLevel(prev_scale) != GetChartScaleLevel(curr_scale);
}


/* **************************************** */
/*               Interaction                */
/* **************************************** */

/* Returns the nearest relevant track point within the GUI-scaled hit radius. */
std::optional<TrackPointIndex> MrVis::HitTestPoint(const wxPoint& cursor, double gui_scale) const
{
    if (!m_is_viewport_valid) return std::nullopt;

    const double hit_radius = VIS_HIT_RADIUS * gui_scale;
    const double hit_radius_sq = hit_radius * hit_radius;

    std::optional<TrackPointIndex> nearest;
    double nearest_distance_sq = hit_radius_sq;

    // check and find nearest relevant point within the hit radius
    for (const auto& index : m_vis_data.relevant_points) {
        const auto& pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
        const double diff_x = pt.x - cursor.x;
        const double diff_y = pt.y - cursor.y;
        const double distance_sq = (diff_x * diff_x) + (diff_y * diff_y);

        if (distance_sq > hit_radius_sq) continue;
        if ((nearest.has_value()) && (distance_sq >= nearest_distance_sq)) continue;

        nearest = index;
        nearest_distance_sq = distance_sq;
    }

    return nearest;
}

/* Updates the current hover point; returns true only when the state changed. */
bool MrVis::SetHoveredPoint(const std::optional<TrackPointIndex>& point)
{
    if (m_hovered_point == point) return false;

    m_hovered_point = point;
    return true;
}

/* **************************************** */
/*             Data Preparation             */
/* **************************************** */

/* Updates visualization data for rendering.

 Takes:
   - `PlugIn_ViewPort& vp`
   - `const Track& track`
   - `const VisParams& params`
   - `float obj_scale`

 Requests preparation of invalidated data required by the current visualization mode.
*/
void MrVis::UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale)
{
    if (!m_is_scalar_valid) PrepareScalarData(track, params);
    if (!m_is_vector_valid) PrepareVectorData(track, params);
    if (!m_is_symbol_valid) PrepareSymbolData(track, params);
    if (!m_is_viewport_valid) PrepareViewportData(vp, track, params);
    if (!m_is_selection_valid) PrepareSelection(params, vp.chart_scale, obj_scale);
}

/* Prepares scalar data for rendering.

 Takes:
   - `const Track& track`
   - `const VisParams& params`

 Updates:
   - `scalar_min_vals`, `scalar_max_vals` for each scalar; required for legend
   - `scalar_colors` for each track scalar and track point
   - `scalar_ranges` for each scalar
*/
void MrVis::PrepareScalarData(const Track& track, const VisParams& params)
{
    const std::array<ScalarParam, 2> scalars = { params.scalar1, params.scalar2 };
    const double nan = std::numeric_limits<double>::quiet_NaN();

    m_vis_data.scalar_min_vals = { nan, nan };
    m_vis_data.scalar_max_vals = { nan, nan };

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis = m_vis_data.segments[segment_idx];

        for (auto& pt : vis.points) {
            pt.scalar_colors = { VisColor{ 255, 255, 255, 255 }, VisColor{ 255, 255, 255, 255 } };
        }

        for (auto& ranges : vis.scalar_ranges) {
            ranges.clear();
        }

        for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
            const ScalarParam scalar = scalars[scalar_idx];
            if (scalar == ScalarParam::None) continue;

            std::vector<bool> edge_has_data(pts.size() - 1, false);

            bool has_prev = false;
            bool prev_val_ok = false;
            size_t prev_idx = 0;
            double prev_val = 0.0;

            // iterate over all relevant track points; get scalar value; interpolate between points; update vis points and edges
            for (size_t i = 0; i < pts.size(); i++) {
                if (!pts[i].is_relevant) continue;

                // get the current relevant sample value
                double curr_val = 0.0;
                const bool curr_val_ok = TryGetScalarValue(pts[i], scalar, curr_val);

                // update scalar value range for legend
                if (curr_val_ok) {
                    double& min_val = m_vis_data.scalar_min_vals[scalar_idx];
                    double& max_val = m_vis_data.scalar_max_vals[scalar_idx];

                    if ((!std::isfinite(min_val)) || (curr_val < min_val)) min_val = curr_val;
                    if ((!std::isfinite(max_val)) || (curr_val > max_val)) max_val = curr_val;
                }

                // update vis point and edge when both neighboring relevant points have valid values
                if ((has_prev) && (prev_val_ok) && (curr_val_ok)) {
                    for (size_t j = prev_idx; j <= i; j++) {
                        // interpolate scalar value, get vis point value
                        const double frac = GetTrackPointFraction(pts, prev_idx, i, j);
                        const double val = InterpolateLinear(prev_val, curr_val, frac);

                        // set vis point color
                        vis.points[j].scalar_colors[scalar_idx] = GetScalarColor(scalar, val);
                    }

                    // mark every track edge with valid data
                    for (size_t j = prev_idx; j < i; j++) {
                        edge_has_data[j] = true;
                    }
                }

                has_prev = true;
                prev_val_ok = curr_val_ok;
                prev_idx = i;
                prev_val = curr_val;
            }

            size_t first_idx = 0;
            bool has_data = edge_has_data[0];

            // set vis ranges based on created edges for data availability
            for (size_t i = 1; i < edge_has_data.size(); i++) {
                if (edge_has_data[i] == has_data) continue;

                vis.scalar_ranges[scalar_idx].push_back({ first_idx, i, has_data });
                first_idx = i;
                has_data = edge_has_data[i];
            }

            vis.scalar_ranges[scalar_idx].push_back({ first_idx, pts.size() - 1, has_data });
        }
    }

    // mark scalar data as valid
    m_is_scalar_valid = true;
}

/* Prepares vector data for rendering.

 Takes:
   - `const Track& track`
   - `const VisParams& params`

 Updates:
   - `vector_val`, `vector_dir`, `vector_icon_idx` for each track point
*/
void MrVis::PrepareVectorData(const Track& track, const VisParams& params)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = m_vis_data.segments[segment_idx].points;

        for (size_t i = 0; i < pts.size(); i++) {
            auto& vis_pt = vis_pts[i];
            vis_pt.vector_val = nan;
            vis_pt.vector_dir = nan;
            vis_pt.vector_icon_idx = -1;

            if ((!use_vector) || (!pts[i].is_relevant)) continue;

            if (!TryGetVectorValue(pts[i], params.vector, vis_pt.vector_val, vis_pt.vector_dir)) {
                vis_pt.vector_val = nan;
                vis_pt.vector_dir = nan;
                continue;
            }

            vis_pt.vector_icon_idx = static_cast<int>(GetVectorArrowIndex(params.vector, vis_pt.vector_val));
        }
    }

    // mark vector data as valid
    m_is_vector_valid = true;
}

/* Prepares symbol data for rendering.

 Takes:
   - `const Track& track`
   - `const VisParams& params`

 Updates:
   - `symbol_icon_idx` for each track point
*/
void MrVis::PrepareSymbolData(const Track& track, const VisParams& params)
{
    const bool use_weather_code = params.GetSymbolCount() == 1;

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = m_vis_data.segments[segment_idx].points;

        for (size_t i = 0; i < pts.size(); i++) {
            auto& vis_pt = vis_pts[i];
            vis_pt.symbol_icon_idx = -1;

            if ((!use_weather_code) || (!pts[i].is_relevant) || (!pts[i].weather.has_value())) continue;

            const auto& weather = pts[i].weather.value();
            TryGetWeatherCodeIconIndex(weather.weather_code, weather.is_day, vis_pt.symbol_icon_idx);
        }
    }

    // mark symbol data as valid
    m_is_symbol_valid = true;
}

/* Prepares viewport data for rendering.

 Takes:
   - `PlugIn_ViewPort& vp`
   - `const Track& track`
   - `const VisParams& params`

 Updates:
   - `x`, `y` screen coordinates for each track point
   - `normal_x`, `normal_y` for each track point (when 2 scalars, vector or symbols are selected)
*/
void MrVis::PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params)
{
    const bool needs_normals =
        (params.GetScalarCount() == 2)
        || (params.GetVectorCount() == 1)
        || (params.GetSymbolCount() == 1);

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = m_vis_data.segments[segment_idx].points;

        for (size_t i = 0; i < pts.size(); i++) {
            wxPoint2DDouble pt;

            // convert track points to screen coordinates
            GetDoubleCanvasPixLL(&vp, &pt, pts[i].lat, pts[i].lon);

            // init vis point with screen coords and default vals
            vis_pts[i].x = pt.m_x;
            vis_pts[i].y = pt.m_y;
            vis_pts[i].normal_x = 0.0;
            vis_pts[i].normal_y = 0.0;
        }

        if (!needs_normals) continue;

        // calculate normals for shifted scalar lines, vectors and symbols
        for (size_t i = 0; i < vis_pts.size(); i++) {
            double dir_x = 0.0;
            double dir_y = 0.0;

            const auto add_direction = [&](const VisPoint& p0, const VisPoint& p1) {
                const double diff_x = p1.x - p0.x;
                const double diff_y = p1.y - p0.y;
                const double len = std::hypot(diff_x, diff_y);

                if (len == 0.0) return;

                dir_x += diff_x / len;
                dir_y += diff_y / len;
            };

            if (i > 0) add_direction(vis_pts[i - 1], vis_pts[i]);
            if (i + 1 < vis_pts.size()) add_direction(vis_pts[i], vis_pts[i + 1]);

            const double len = std::hypot(dir_x, dir_y);
            if (len == 0.0) continue;

            // screen Y grows downwards; positive normal points to the left side of the track
            vis_pts[i].normal_x = dir_y / len;
            vis_pts[i].normal_y = -dir_x / len;
        }
    }

    // mark viewport data as valid
    m_is_viewport_valid = true;
}

/* Selects points used for vector and symbol rendering.

 Takes:
   - `float chart_scale`
   - `float obj_scale`

 Updates:
   - `is_selected` for each track point
*/
void MrVis::PrepareSelection(const VisParams& params, float chart_scale, float obj_scale)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const bool use_symbol = params.GetSymbolCount() == 1;

    // if no vector or symbols selected, skip rebuilding data
    if ((!use_vector) && (!use_symbol)) {
        m_is_selection_valid = true;
        return;
    }

    const double spacing = VIS_SELECTION_SPACING * obj_scale;
    const double overlap = VIS_SELECTION_OVERLAP * obj_scale;

    const size_t scale_level = GetChartScaleLevel(chart_scale);
    const bool hide_selection = scale_level == 0;
    const bool filter_overlaps = scale_level == 2;

    bool has_prev_selected = false;
    double prev_x = 0.0;
    double prev_y = 0.0;

    std::vector<const VisPoint*> shown_pts;

    // reset and select points as one sequence; spacing naturally handles segment boundaries
    for (auto& segment : m_vis_data.segments) {
        for (auto& pt : segment.points) {

            // reset previously selected points
            pt.is_selected = false;

            if (hide_selection) continue;

            const bool has_vector_data =
                (use_vector)
                && (pt.vector_icon_idx >= 0)
                && (std::isfinite(pt.vector_dir));

            const bool has_symbol_data =
                (use_symbol)
                && (pt.symbol_icon_idx >= 0);

            if ((!has_vector_data) && (!has_symbol_data)) continue;

            // filter direct overlaps between all selected points at close scale
            bool overlaps = false;
            if (filter_overlaps) {
                for (const auto* shown_pt : shown_pts) {
                    const double distance = std::hypot(pt.x - shown_pt->x, pt.y - shown_pt->y);
                    if (distance >= overlap) continue;

                    overlaps = true;
                    break;
                }
            }
            if (overlaps) continue;

            // checks for minimum spacing between selected points to avoid densification
            if ((!filter_overlaps) && (has_prev_selected)) {
                const double distance = std::hypot(pt.x - prev_x, pt.y - prev_y);
                if (distance < spacing) continue;
            }

            if (filter_overlaps) shown_pts.push_back(&pt);

            pt.is_selected = true;
            has_prev_selected = true;
            prev_x = pt.x;
            prev_y = pt.y;
        }
    }

    m_is_selection_valid = true;
}

/* Prepares all textures for the current chart object scale. */
void MrVis::PrepareTextures(float obj_scale)
{
    DeleteGLTextures(m_wind_arrow_textures);
    DeleteGLTextures(m_wave_arrow_textures);
    DeleteGLTextures(m_curr_arrow_textures);
    DeleteGLTextures(m_weather_code_textures);

    const int texture_size = static_cast<int>(std::lround(VIS_ICON_SIZE * obj_scale));

    CreateGLTextures(WIND_ARROW_FILES, std::size(WIND_ARROW_FILES), wxT("wind"), texture_size, m_wind_arrow_textures);
    CreateGLTextures(WAVE_ARROW_FILES, std::size(WAVE_ARROW_FILES), wxT("wave"), texture_size, m_wave_arrow_textures);
    CreateGLTextures(CURR_ARROW_FILES, std::size(CURR_ARROW_FILES), wxT("current"), texture_size, m_curr_arrow_textures);
    CreateGLTextures(WEATHER_CODE_FILES, std::size(WEATHER_CODE_FILES), wxT("weather_code"), texture_size, m_weather_code_textures);

    m_are_textures_valid = true;
}

/* Prepares all weather code bitmaps for the current chart object scale. */
void MrVis::PrepareBitmaps(float obj_scale)
{
    const size_t bitmap_count = std::size(WEATHER_CODE_FILES);
    const int bitmap_size = static_cast<int>(std::lround(VIS_ICON_SIZE * obj_scale));

    wxFileName bitmap_dir(GetPluginDataDir("meteo_rewind_pi"), wxEmptyString);
    bitmap_dir.AppendDir(wxT("data"));
    bitmap_dir.AppendDir(wxT("weather_code"));

    std::vector<wxBitmap> loaded;
    loaded.reserve(bitmap_count);

    for (size_t i = 0; i < bitmap_count; i++) {
        wxFileName file_path = bitmap_dir;
        file_path.SetFullName(wxString::FromUTF8(WEATHER_CODE_FILES[i]));

        const wxBitmap bitmap = GetBitmapFromSVGFile(file_path.GetFullPath(), bitmap_size, bitmap_size);
        if (!bitmap.IsOk()) {
            wxLogError(wxT("MeteoRewind [VIS] ERROR: cannot load SVG bitmap %s"), file_path.GetFullPath());

            // preserve the failed preparation state to avoid retrying every frame
            m_weather_code_bitmaps.clear();
            m_are_bitmaps_valid = true;
            return;
        }

        loaded.push_back(bitmap);
    }

    m_weather_code_bitmaps.swap(loaded);
    m_are_bitmaps_valid = true;
}


/* **************************************** */
/*                Rendering                 */
/* **************************************** */

void MrVis::RenderProgressGL(const Track& track, float gl_vis_width) const
{
    /* Track segments */
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        const auto& vis_pts = m_vis_data.segments[segment_idx].points;

        // no scalars: base track -> fetch progress points
        glLineWidth(gl_vis_width);
        glColor4ub(64, 64, 64, 255);

        glBegin(GL_LINE_STRIP);

        for (const auto& pt : vis_pts) {
            glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        }

        glEnd();

        glPointSize(gl_vis_width);
        glBegin(GL_POINTS);

        for (size_t i = 0; i < pts.size(); i++) {
            if (!pts[i].is_relevant) continue;

            const auto col = GetFetchProgressColor(pts[i]);
            glColor4ub(col.r, col.g, col.b, col.a);

            glVertex2f(static_cast<GLfloat>(vis_pts[i].x), static_cast<GLfloat>(vis_pts[i].y));
        }

        glEnd();
    }
}

void MrVis::RenderProgressDC(wxDC& dc, const Track& track, int vis_width) const
{
    /* Track segments */
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        const auto& vis_pts = m_vis_data.segments[segment_idx].points;

        // no scalar selected = draw fetch progress points
        dc.SetPen(CreateVisPen(wxColour(64, 64, 64, 255), vis_width));

        for (size_t i = 0; i + 1 < vis_pts.size(); i++) {
            const auto& vis_p0 = vis_pts[i];
            const auto& vis_p1 = vis_pts[i + 1];
            const wxPoint p0(static_cast<int>(std::lround(vis_p0.x)), static_cast<int>(std::lround(vis_p0.y)));
            const wxPoint p1(static_cast<int>(std::lround(vis_p1.x)), static_cast<int>(std::lround(vis_p1.y)));
            dc.DrawLine(p0, p1);
        }

        for (size_t i = 0; i < pts.size(); i++) {
            if (!pts[i].is_relevant) continue;

            const auto col = GetFetchProgressColor(pts[i]);
            const wxColour wx_col(col.r, col.g, col.b, col.a);

            dc.SetPen(wxPen(wx_col, 1));
            dc.SetBrush(wxBrush(wx_col));

            dc.DrawCircle(wxPoint(static_cast<int>(std::lround(vis_pts[i].x)), static_cast<int>(std::lround(vis_pts[i].y))), vis_width / 2);
        }
    }
}

/* Renders the hovered track point above the track in OpenGL. */
void MrVis::RenderHoveredPointGL(float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& index = m_hovered_point.value();
    const auto& pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
    const GLfloat center_size = static_cast<GLfloat>(VIS_HOVER_CENTER_WIDTH * obj_scale);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_HOVER_BORDER_WIDTH * 2 * obj_scale);

    const auto draw_point = [&](GLfloat size, GLubyte red, GLubyte green, GLubyte blue) {
        glPointSize(size);
        glColor4ub(red, green, blue, 255);

        glBegin(GL_POINTS);
        glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        glEnd();
    };

    glEnable(GL_POINT_SMOOTH);
    draw_point(border_size, 255, 255, 255);
    draw_point(center_size, 255, 0, 0);
}

/* Renders the hovered track point above the track in the device context. */
void MrVis::RenderHoveredPointDC(wxDC& dc, float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& index = m_hovered_point.value();
    const auto& pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
    const wxPoint position(static_cast<int>(std::lround(pt.x)), static_cast<int>(std::lround(pt.y)));

    const int center_radius = static_cast<int>(std::lround((VIS_HOVER_CENTER_WIDTH * obj_scale) / 2.0));
    const int border_radius = center_radius + static_cast<int>(std::lround(VIS_HOVER_BORDER_WIDTH * obj_scale));

    dc.SetPen(wxPen(wxColour(255, 255, 255), 1));
    dc.SetBrush(wxBrush(wxColour(255, 255, 255)));
    dc.DrawCircle(position, border_radius);

    dc.SetPen(wxPen(wxColour(255, 0, 0), 1));
    dc.SetBrush(wxBrush(wxColour(255, 0, 0)));
    dc.DrawCircle(position, center_radius);
}

void MrVis::RenderScalarsGL(const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset, float gl_vis_width, float gl_und_width) const
{
    /* Track segments */
    for (const auto& vis : m_vis_data.segments) {

        // draw prepared range; use stored colors for the gradient
        const auto draw_range = [&](const VisRange& range, GLenum primitive, size_t scalar_idx, bool use_colors) {
            glBegin(primitive);

            for (size_t i = range.first_idx; i <= range.last_idx; i++) {
                const auto& pt = vis.points[i];

                if (use_colors) {
                    const auto& col = pt.scalar_colors[scalar_idx];
                    glColor4ub(col.r, col.g, col.b, col.a);
                }

                const GLfloat offset = (scalar_idx == 0) ? scalar_offset : -scalar_offset;
                glVertex2f(
                    static_cast<GLfloat>(pt.x + (pt.normal_x * offset)),
                    static_cast<GLfloat>(pt.y + (pt.normal_y * offset)));
            }

            glEnd();
        };

        const auto draw_center_line = [&]() {
            glLineWidth(static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH));
            glPointSize(static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH));
            glColor4ub(255, 255, 255, 255);

            glBegin(GL_LINE_STRIP);
            for (const auto& pt : vis.points) {
                glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
            }
            glEnd();

            glBegin(GL_POINTS);
            for (const auto& pt : vis.points) {
                glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
            }
            glEnd();
        };

        const auto draw_underlay = [&]() {
            glLineWidth(gl_und_width);
            glPointSize(gl_und_width);
            glColor4ub(255, 255, 255, 255);

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::None) continue;

                for (const auto& range : vis.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    draw_range(range, GL_LINE_STRIP, scalar_idx, false);
                    draw_range(range, GL_POINTS, scalar_idx, false);
                }
            }
        };

        const auto draw_gradient = [&]() {
            glLineWidth(gl_vis_width);
            glPointSize(gl_vis_width);

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::None) continue;

                for (const auto& range : vis.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    draw_range(range, GL_LINE_STRIP, scalar_idx, true);
                    draw_range(range, GL_POINTS, scalar_idx, true);
                }
            }
        };

        // one scalar selected = center line -> underlay -> gradient
        if (scalar_count == 1) {
            draw_center_line();
            draw_underlay();
            draw_gradient();
        }

        // two scalars selected = underlay -> gradient -> center line
        if (scalar_count == 2) {
            draw_underlay();
            draw_gradient();
            draw_center_line();
        }
    }
}

void MrVis::RenderScalarsDC(wxDC& dc, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset, int vis_width) const
{
    /* Track segments */
    for (const auto& vis : m_vis_data.segments) {

        // get the point shifted to the selected scalar side
        const auto get_offset_pt = [&](const VisPoint& pt, size_t scalar_idx) {
            const double offset = (scalar_idx == 0) ? scalar_offset : -scalar_offset;

            return wxPoint(
                static_cast<int>(std::lround(pt.x + (pt.normal_x * offset))),
                static_cast<int>(std::lround(pt.y + (pt.normal_y * offset))));
        };

        const auto draw_center_line = [&]() {
            dc.SetPen(CreateVisPen(wxColour(255, 255, 255), VIS_LINE_CENTER_WIDTH));

            for (size_t i = 0; i + 1 < vis.points.size(); i++) {
                const auto& p0 = vis.points[i];
                const auto& p1 = vis.points[i + 1];

                dc.DrawLine(
                    static_cast<int>(std::lround(p0.x)),
                    static_cast<int>(std::lround(p0.y)),
                    static_cast<int>(std::lround(p1.x)),
                    static_cast<int>(std::lround(p1.y)));
            }
        };

        const auto draw_underlay = [&]() {
            dc.SetPen(CreateVisPen(wxColour(255, 255, 255), vis_width + VIS_LINE_UNDERLAY_WIDTH));

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::None) continue;

                for (const auto& range : vis.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    for (size_t i = range.first_idx; i < range.last_idx; i++) {
                        const wxPoint p0 = get_offset_pt(vis.points[i], scalar_idx);
                        const wxPoint p1 = get_offset_pt(vis.points[i + 1], scalar_idx);

                        dc.DrawLine(p0, p1);
                    }
                }
            }
        };

        const auto draw_gradient = [&]() {
            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::None) continue;

                for (const auto& range : vis.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    for (size_t i = range.first_idx; i < range.last_idx; i++) {
                        const auto& p0 = vis.points[i];
                        const auto& p1 = vis.points[i + 1];
                        const auto& col = p0.scalar_colors[scalar_idx];

                        const wxPoint offset_p0 = get_offset_pt(p0, scalar_idx);
                        const wxPoint offset_p1 = get_offset_pt(p1, scalar_idx);

                        dc.SetPen(CreateVisPen(wxColour(col.r, col.g, col.b, col.a), vis_width));
                        dc.DrawLine(offset_p0, offset_p1);
                    }
                }
            }
        };

        // one scalar selected = center line -> underlay -> gradient
        if (scalar_count == 1) {
            draw_center_line();
            draw_underlay();
            draw_gradient();
        }

        // two scalars selected = underlays -> gradients -> center line
        if (scalar_count == 2) {
            draw_underlay();
            draw_gradient();
            draw_center_line();
        }
    }
}

/* Selects the vector renderer for the active parameter.

 Takes:
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Uses vector arrow textures when available; otherwise uses the triangle fallback.
*/
void MrVis::RenderVectorsGL(VectorParam param, double track_half_width, float obj_scale)
{
    if (param == VectorParam::None) return;

    const std::vector<unsigned int>* textures = nullptr;

    // select correct texture set for given vector param
    switch (param) {
        case VectorParam::Wind:
            textures = &m_wind_arrow_textures;
            break;

        case VectorParam::Wave:
        case VectorParam::WindWave:
        case VectorParam::Swell:
            textures = &m_wave_arrow_textures;
            break;

        case VectorParam::OceanCurrent:
            textures = &m_curr_arrow_textures;
            break;

        default:
            return;
    }

    if (textures->empty()) {
        RenderVectorFallbackGL(param, track_half_width, obj_scale);
        return;
    }

    glEnable(GL_TEXTURE_2D);
    glColor4ub(0, 0, 0, 255);

    // draw textures for each selected track point
    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const size_t arrow_idx = static_cast<size_t>(pt.vector_icon_idx);
            if (arrow_idx >= textures->size()) continue;

            const double direction = GetVectorDrawDirection(param, pt.vector_dir);
            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, direction, 1.0, obj_scale);

            DrawTextureGL((*textures)[arrow_idx], corners);
        }
    }

    glDisable(GL_TEXTURE_2D);
}

/* Renders fallback vectors in OpenGL.

 Takes:
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Draws vector arrows for each selected track point with valid vector data.
*/
void MrVis::RenderVectorFallbackGL(VectorParam param, double track_half_width, float obj_scale)
{
    if (param == VectorParam::None) return;

    glColor4ub(0, 0, 0, 255);
    glBegin(GL_TRIANGLES);

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const auto arrow = GetVectorFallbackArrowPoints(pt, param, track_half_width, obj_scale);
            for (const auto& arrow_pt : arrow) {
                glVertex2f(static_cast<GLfloat>(arrow_pt.m_x), static_cast<GLfloat>(arrow_pt.m_y));
            }
        }
    }

    glEnd();
}

/* Renders fallback vectors in device context.

 Takes:
   - `wxDC& dc`
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Draws vector arrows for each selected track point with valid vector data.
*/
void MrVis::RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, float obj_scale) const
{
    if (param == VectorParam::None) return;

    dc.SetPen(wxPen(wxColour(0, 0, 0)));
    dc.SetBrush(wxBrush(wxColour(0, 0, 0)));

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const auto arrow = GetVectorFallbackArrowPoints(pt, param, track_half_width, obj_scale);
            const wxPoint draw_pts[] = {
                wxPoint(static_cast<int>(std::lround(arrow[0].m_x)), static_cast<int>(std::lround(arrow[0].m_y))),
                wxPoint(static_cast<int>(std::lround(arrow[1].m_x)), static_cast<int>(std::lround(arrow[1].m_y))),
                wxPoint(static_cast<int>(std::lround(arrow[2].m_x)), static_cast<int>(std::lround(arrow[2].m_y)))
            };

            dc.DrawPolygon(3, draw_pts);
        }
    }
}

/* Renders weather code textures in OpenGL. */
void MrVis::RenderSymbolGL(double track_half_width, double normal_sign, float obj_scale) const
{
    if (m_weather_code_textures.empty()) return;

    glEnable(GL_TEXTURE_2D);
    glColor4ub(0, 0, 0, 255);

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if ((!pt.is_selected) || (pt.symbol_icon_idx < 0)) continue;

            const size_t icon_idx = static_cast<size_t>(pt.symbol_icon_idx);
            if (icon_idx >= m_weather_code_textures.size()) continue;

            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);
            DrawTextureGL(m_weather_code_textures[icon_idx], corners);
        }
    }

    glDisable(GL_TEXTURE_2D);
}

/* Renders weather code bitmaps in device context. */
void MrVis::RenderSymbolDC(wxDC& dc, double track_half_width, double normal_sign, float obj_scale) const
{
    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if ((!pt.is_selected) || (pt.symbol_icon_idx < 0)) continue;

            const size_t icon_idx = static_cast<size_t>(pt.symbol_icon_idx);
            if (icon_idx >= m_weather_code_bitmaps.size()) continue;

            const auto& bitmap = m_weather_code_bitmaps[icon_idx];
            if (!bitmap.IsOk()) continue;

            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);

            dc.DrawBitmap(bitmap, static_cast<int>(std::lround(corners[0].m_x)), static_cast<int>(std::lround(corners[0].m_y)), true);
        }
    }
}

// Renderer for the legend in GL; called in RenderTrackGL; draws legend for each selected scalar param
// For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale; uses TexFontPI to draw text
void MrVis::RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale)
{
    /* Legend Setup */

    wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    font.SetPixelSize(wxSize(0, static_cast<int>(std::lround(VIS_LEGEND_FONT_HEIGHT * gui_scale))));

    m_gl_font.Build(font);

    wxColour text_col(0, 0, 0);
    m_gl_font.SetColor(text_col);

    int font_height = 0;
    m_gl_font.GetTextExtent(wxT("Ag"), nullptr, &font_height);

    const int bar_width = static_cast<int>(std::lround(VIS_LEGEND_BAR_WIDTH * gui_scale));
    const int bar_height = static_cast<int>(std::lround(VIS_LEGEND_BAR_HEIGHT * gui_scale));
    const int margin = static_cast<int>(std::lround(VIS_LEGEND_MARGIN * gui_scale));
    const int bottom_margin = static_cast<int>(std::lround(VIS_LEGEND_BOTTOM_MARGIN * gui_scale));
    const int title_gap = static_cast<int>(std::lround(VIS_LEGEND_TITLE_GAP * gui_scale));
    const int entry_height = (font_height * 2) + bar_height + margin + title_gap;

    // current legend entry position (x, y)
    int entry_x = vp.pix_width - margin - bar_width;
    int entry_y = vp.pix_height - bottom_margin - (entry_height * static_cast<int>(scalar_count));

    // draw text with TexFontPI (alternative to wxDC for OpenGL)
    const auto draw_text = [&](const wxString& text, int x, int y) {
        glEnable(GL_TEXTURE_2D);
        glColor4ub(0, 0, 0, 255);
        m_gl_font.RenderString(text, x, y);
        glDisable(GL_TEXTURE_2D);
    };

    /* Legend Render */

    for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {

        // take scalar; skip if None
        const ScalarParam scalar = scalars[scalar_idx];
        if (scalar == ScalarParam::None) continue;

        const int bar_y = entry_y + font_height + title_gap;
        const int label_y = bar_y + bar_height;

        // draw legend title
        draw_text(GetLegendTitle(scalar, scalar_idx, scalar_count), entry_x, entry_y);

        // fallback when no data is available for selected scalar; draws white rect with "NO DATA" label
        if (!std::isfinite(track_min_vals[scalar_idx])) {
            glColor4ub(255, 255, 255, 255);
            glBegin(GL_QUAD_STRIP);
            glVertex2i(entry_x, bar_y);
            glVertex2i(entry_x, bar_y + bar_height);
            glVertex2i(entry_x + bar_width, bar_y);
            glVertex2i(entry_x + bar_width, bar_y + bar_height);
            glEnd();

            const wxString no_data_label = wxT("NO DATA");
            int no_data_width = 0;
            int no_data_height = 0;
            m_gl_font.GetTextExtent(no_data_label, &no_data_width, &no_data_height);

            const int no_data_y = bar_y + ((bar_height - no_data_height) / 2) + static_cast<int>(std::lround(2.0 * gui_scale));
            draw_text(no_data_label, entry_x + ((bar_width - no_data_width) / 2), no_data_y);

            entry_y += entry_height;
            continue;
        }

        const double range_min = track_min_vals[scalar_idx];
        const double range_max = track_max_vals[scalar_idx];

        // draw continuous gradient; calculate color for each bar pixel
        glBegin(GL_QUAD_STRIP);
        for (int x = 0; x <= bar_width; x++) {
            const double frac = static_cast<double>(x) / static_cast<double>(bar_width);
            const VisColor col = GetScalarColor(scalar, InterpolateLinear(range_min, range_max, frac));

            glColor4ub(col.r, col.g, col.b, col.a);
            glVertex2i(entry_x + x, bar_y);
            glVertex2i(entry_x + x, bar_y + bar_height);
        }
        glEnd();

        // draw min/max labels
        const wxString min_label = GetLegendLabel(range_min);
        const wxString max_label = GetLegendLabel(range_max);
        int max_label_width = 0;
        m_gl_font.GetTextExtent(max_label, &max_label_width, nullptr);

        draw_text(min_label, entry_x, label_y);
        draw_text(max_label, entry_x + bar_width - max_label_width, label_y);

        entry_y += entry_height;
    }
}

// Renderer for the legend in DC; called in RenderTrackDC; draws legend for each selected scalar param
// For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale
void MrVis::RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale)
{
    /* Legend Setup */

    wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    font.SetPixelSize(wxSize(0, static_cast<int>(std::lround(VIS_LEGEND_FONT_HEIGHT * gui_scale))));

    dc.SetFont(font);
    dc.SetTextForeground(wxColour(0, 0, 0));

    wxCoord font_height = 0;
    dc.GetTextExtent(wxT("Ag"), nullptr, &font_height);

    const int bar_width = static_cast<int>(std::lround(VIS_LEGEND_BAR_WIDTH * gui_scale));
    const int bar_height = static_cast<int>(std::lround(VIS_LEGEND_BAR_HEIGHT * gui_scale));
    const int margin = static_cast<int>(std::lround(VIS_LEGEND_MARGIN * gui_scale));
    const int bottom_margin = static_cast<int>(std::lround(VIS_LEGEND_BOTTOM_MARGIN * gui_scale));
    const int title_gap = static_cast<int>(std::lround(VIS_LEGEND_TITLE_GAP * gui_scale));
    const int entry_height = (font_height * 2) + bar_height + margin + title_gap;

    // current legend entry position (x, y)
    int entry_x = vp.pix_width - margin - bar_width;
    int entry_y = vp.pix_height - bottom_margin - (entry_height * static_cast<int>(scalar_count));

    /* Legend Render */

    for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {

        // take scalar; skip if None
        const ScalarParam scalar = scalars[scalar_idx];
        if (scalar == ScalarParam::None) continue;

        const int bar_y = entry_y + font_height + title_gap;
        const int label_y = bar_y + bar_height;

        // draw legend title
        dc.DrawText(GetLegendTitle(scalar, scalar_idx, scalar_count), entry_x, entry_y);

        // fallback when no data is available for selected scalar; draws white rect with "NO DATA" label
        if (!std::isfinite(track_min_vals[scalar_idx])) {
            dc.SetPen(wxPen(wxColour(255, 255, 255), 1));
            dc.SetBrush(wxBrush(wxColour(255, 255, 255)));
            dc.DrawRectangle(entry_x, bar_y, bar_width, bar_height);

            const wxString no_data_label = wxT("NO DATA");
            wxCoord no_data_width = 0;
            wxCoord no_data_height = 0;
            dc.GetTextExtent(no_data_label, &no_data_width, &no_data_height);
            dc.DrawText(no_data_label, entry_x + ((bar_width - no_data_width) / 2), bar_y + ((bar_height - no_data_height) / 2));

            entry_y += entry_height;
            continue;
        }

        const double range_min = track_min_vals[scalar_idx];
        const double range_max = track_max_vals[scalar_idx];

        // draw continuous gradient; calculate color for each bar pixel
        for (int x = 0; x < bar_width; x++) {
            const double frac = static_cast<double>(x) / static_cast<double>(bar_width - 1);
            const VisColor col = GetScalarColor(scalar, InterpolateLinear(range_min, range_max, frac));

            dc.SetPen(wxPen(wxColour(col.r, col.g, col.b, col.a), 1));
            dc.DrawLine(entry_x + x, bar_y, entry_x + x, bar_y + bar_height - 1);
        }

        // draw min/max labels
        const wxString min_label = GetLegendLabel(range_min);
        const wxString max_label = GetLegendLabel(range_max);
        wxCoord max_label_width = 0;
        dc.GetTextExtent(max_label, &max_label_width, nullptr);

        dc.DrawText(min_label, entry_x, label_y);
        dc.DrawText(max_label, entry_x + bar_width - max_label_width, label_y);

        entry_y += entry_height;
    }
}


/* **************************************** */
/*              Main Renderers              */
/* **************************************** */

void MrVis::RenderTrackGL(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale, double gui_scale)
{
    glPushAttrib(GL_ALL_ATTRIB_BITS);

    /* Vis Mode */
    const std::array<ScalarParam, 2> scalars = { params.scalar1, params.scalar2 };
    const size_t scalar_count = params.GetScalarCount();
    const size_t vector_count = params.GetVectorCount();
    const size_t symbol_count = params.GetSymbolCount();

    /* Data Preparation */
    UpdateVisData(vp, track, params, obj_scale);
    if (((vector_count > 0) || (symbol_count > 0)) && (!m_are_textures_valid)) {
        PrepareTextures(obj_scale);
    }

    /* OpenGL Setup */
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_POINT_SMOOTH);

    /* Rendering Setup */
    GLfloat gl_vis_width = 1.0;
    GLfloat gl_und_width = 1.0;
    GetGLVisWidths(gl_vis_width, gl_und_width);

    GLfloat scalar_offset = 0.0;

    // get symbol offset based on full rendered track width
    double track_half_width = (scalar_count > 0) ? (gl_und_width / 2.0) : (gl_vis_width / 2.0);

    // draw track endpoints below all layers
    GLfloat track_marker_width = gl_vis_width;

    if (scalar_count == 2) {
        scalar_offset = (gl_vis_width + static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH)) / 2.0;
        track_half_width = scalar_offset + (gl_und_width / 2.0);
        track_marker_width = (gl_vis_width * 2.0f) + static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH);
    }

    /* Rendering */

    DrawTrackMarkersGL(m_vis_data, track_marker_width);

    if (scalar_count == 0) {
        RenderProgressGL(track, gl_vis_width);
    }
    else {
        RenderScalarsGL(scalars, scalar_count, scalar_offset, gl_vis_width, gl_und_width);
    }

    RenderHoveredPointGL(obj_scale);

    if (vector_count > 0) {
        RenderVectorsGL(params.vector, track_half_width, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        RenderSymbolGL(track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendGL(vp, scalars, scalar_count, m_vis_data.scalar_min_vals, m_vis_data.scalar_max_vals, gui_scale);
    }

    glPopAttrib();
}

void MrVis::RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale, double gui_scale)
{
    /* Vis Mode */
    const std::array<ScalarParam, 2> scalars = { params.scalar1, params.scalar2 };
    const size_t scalar_count = params.GetScalarCount();
    const size_t vector_count = params.GetVectorCount();
    const size_t symbol_count = params.GetSymbolCount();

    /* Data Preparation */
    UpdateVisData(vp, track, params, obj_scale);
    if ((symbol_count > 0) && (!m_are_bitmaps_valid)) {
        PrepareBitmaps(obj_scale);
    }

    /* Rendering Setup */
    constexpr int vis_width = DC_VIS_LINE_WIDTH;

    double scalar_offset = 0.0;

    // get symbol offset based on full rendered track width
    double track_half_width =
        (scalar_count > 0)
            ? (static_cast<double>(vis_width + VIS_LINE_UNDERLAY_WIDTH) / 2.0)
            : (static_cast<double>(vis_width) / 2.0);

    // draw track endpoints below all layers
    int track_marker_width = vis_width;

    if (scalar_count == 2) {
        scalar_offset = static_cast<double>(vis_width + VIS_LINE_CENTER_WIDTH) / 2.0;
        track_half_width = scalar_offset + (static_cast<double>(vis_width + VIS_LINE_UNDERLAY_WIDTH) / 2.0);
        track_marker_width = (vis_width * 2) + VIS_LINE_CENTER_WIDTH;
    }

    /* Rendering */

    DrawTrackMarkersDC(dc, m_vis_data, track_marker_width);

    if (scalar_count == 0) {
        RenderProgressDC(dc, track, vis_width);
    }
    else {
        RenderScalarsDC(dc, scalars, scalar_count, scalar_offset, vis_width);
    }

    RenderHoveredPointDC(dc, obj_scale);

    if (vector_count > 0) {
        RenderVectorFallbackDC(dc, params.vector, track_half_width, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        RenderSymbolDC(dc, track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendDC(dc, vp, scalars, scalar_count, m_vis_data.scalar_min_vals, m_vis_data.scalar_max_vals, gui_scale);
    }
}
