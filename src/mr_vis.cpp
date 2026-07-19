#include "mr_vis.h"

#include "mr_utils.h"
#include "ocpn_plugin.h"

#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>

#include <wx/brush.h>
#include <wx/dc.h>
#include <wx/pen.h>

#ifdef __OCPN__ANDROID__
#include "qopengl.h"
#else
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#include <GL/glext.h>
#endif

namespace {

constexpr int GL_VIS_LINE_WIDTH = 10;
constexpr int DC_VIS_LINE_WIDTH = 7;
constexpr int VIS_LINE_UNDERLAY_WIDTH = 4;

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
    { 8000.0, {  24,   0,   0, 255 } },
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

/* Scalar Params */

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

VisColor GetScalarColor(ScalarParam param, double value)
{
    switch (param) {
        case ScalarParam::Temperature:
            return InterpolateGradient(TEMPERATURE_GRADIENT, std::size(TEMPERATURE_GRADIENT), value);

        case ScalarParam::WindSpeed:
        case ScalarParam::WindGusts:
            return InterpolateGradient(WIND_GRADIENT, std::size(WIND_GRADIENT), value);

        case ScalarParam::SeaLevelPressure:
            return InterpolateGradient(PRESSURE_GRADIENT, std::size(PRESSURE_GRADIENT), value);

        case ScalarParam::CloudCover:
            return InterpolateGradient(CLOUD_COVER_GRADIENT, std::size(CLOUD_COVER_GRADIENT), value);

        case ScalarParam::Precipitation:
            return InterpolateGradient(PRECIPITATION_GRADIENT, std::size(PRECIPITATION_GRADIENT), value);

        case ScalarParam::WaveHeight:
        case ScalarParam::WindWaveHeight:
        case ScalarParam::SwellWaveHeight:
            return InterpolateGradient(WAVE_HEIGHT_GRADIENT, std::size(WAVE_HEIGHT_GRADIENT), value);

        case ScalarParam::WavePeriod:
            // temporary reused wave-height gradient, TODO: create dedicated one
            return InterpolateGradient(WAVE_HEIGHT_GRADIENT, std::size(WAVE_HEIGHT_GRADIENT), value);

        case ScalarParam::OceanCurrentVelocity:
            return InterpolateGradient(OCEAN_CURRENT_GRADIENT, std::size(OCEAN_CURRENT_GRADIENT), value);

        default:
            return { 255, 255, 255, 255 };
    }
}

bool TryGetScalarValue(const TrackPoint& pt, ScalarParam param, double& out_val)
{
    if ((!pt.is_relevant) || (!pt.weather.has_value())) return false;

    out_val = GetScalarValue(pt.weather.value(), param);

    return std::isfinite(out_val);
}

/* Track Samples */

double GetTrackPointFraction(const std::vector<TrackPoint>& points, size_t first_idx, size_t last_idx, size_t point_idx)
{
    // calculate time-based interpolation fraction between two relevant weather samples
    const double first_to_last_timespan = std::difftime(points[last_idx].timestamp, points[first_idx].timestamp);
    const double first_to_point_timespan = std::difftime(points[point_idx].timestamp, points[first_idx].timestamp);

    return first_to_point_timespan / first_to_last_timespan;
}

/* Rendering */

void GetGLVisWidths(GLfloat& vis_width, GLfloat& und_width)
{
    GLfloat line_range[2] = { 1.0, 1.0 };
    GLfloat point_range[2] = { 1.0, 1.0 };

    // get the maximum supported line and point widths from OpenGL
#ifdef __OCPN__ANDROID__
    glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, line_range);
    glGetFloatv(GL_ALIASED_POINT_SIZE_RANGE, point_range);
#else
    glGetFloatv(GL_SMOOTH_LINE_WIDTH_RANGE, line_range);
    if (glGetError() != GL_NO_ERROR) {
        glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, line_range);
    }

    glGetFloatv(GL_SMOOTH_POINT_SIZE_RANGE, point_range);
    if (glGetError() != GL_NO_ERROR) {
        glGetFloatv(GL_ALIASED_POINT_SIZE_RANGE, point_range);
    }
#endif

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

void RenderTrackGL(const Track& track, const VisParams& params, PlugIn_ViewPort& vp)
{
    /* OpenGL setup */
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
#ifndef __OCPN__ANDROID__
    glEnable(GL_POINT_SMOOTH);
#endif
    glPointSize(5.0);

    // get selected scalar parameter
    const ScalarParam scalar = params.scalar1;

    // get supported line and point widths
    GLfloat gl_vis_width = 1.0;
    GLfloat gl_und_width = 1.0;
    GetGLVisWidths(gl_vis_width, gl_und_width);

    /* Track segments */
    for (const auto& segment : track.segments) {
        const auto& pts = segment.points;

        // use gray for fetch progress and white as the base for active visualization
        const GLubyte track_col = (scalar == ScalarParam::None) ? 128 : 255;

        // draw the segment with the selected primitive; convert geographic points to canvas coordinates
        const auto draw_track = [&](GLenum primitive) {
            glBegin(primitive);

            for (size_t i = 0; i < pts.size(); i++) {
                wxPoint pt;
                GetCanvasPixLL(&vp, &pt, pts[i].lat, pts[i].lon);
                glVertex2i(pt.x, pt.y);
            }

            glEnd();
        };

        // no scalar selected = draw fetch progress points
        if (scalar == ScalarParam::None) {
            glBegin(GL_POINTS);

            for (size_t i = 0; i < pts.size(); i++) {
                if (pts[i].weather.has_value()) {
                    glColor4ub(255, 0, 0, 200);
                    wxPoint pp;
                    GetCanvasPixLL(&vp, &pp, pts[i].lat, pts[i].lon);
                    glVertex2i(pp.x, pp.y);
                }
                else if (pts[i].is_relevant) {
                    glColor4ub(0, 0, 0, 255);
                    wxPoint pp;
                    GetCanvasPixLL(&vp, &pp, pts[i].lat, pts[i].lon);
                    glVertex2i(pp.x, pp.y);
                }
            }

            glEnd();
        }

        // scalar selected = draw white underlay (line + points)
        if (scalar != ScalarParam::None) {
            glLineWidth(gl_und_width);
            glPointSize(gl_und_width);
            glColor4ub(255, 255, 255, 255);
            draw_track(GL_LINE_STRIP);
            draw_track(GL_POINTS);
        }

        // draw base track; visible where scalar data is missing
        glLineWidth(static_cast<GLfloat>(scalar == ScalarParam::None ? 2.0 : gl_vis_width));
        glColor4ub(track_col, track_col, track_col, 200);
        draw_track(GL_LINE_STRIP);

        if (scalar == ScalarParam::None) continue;

        glPointSize(gl_vis_width);
        glColor4ub(track_col, track_col, track_col, 200);
        draw_track(GL_POINTS);

        // draw scalar gradient between next 2 relevant samples; interpolate values for points between them
        const auto draw_scalar_gradient = [&](GLenum primitive) {
            bool has_prev = false;
            bool prev_val_ok = false;
            size_t prev_idx = 0;
            double prev_val = 0.0;
            bool grad_open = false;

            for (size_t i = 0; i < pts.size(); i++) {
                if (!pts[i].is_relevant) continue;

                double curr_val = 0.0;
                const bool curr_val_ok = TryGetScalarValue(pts[i], scalar, curr_val);

                // start a new range when there is no previous valid sample to interpolate from
                if ((!has_prev) || (!prev_val_ok) || (!curr_val_ok)) {
                    if (grad_open) {
                        glEnd();
                        grad_open = false;
                    }

                    has_prev = true;
                    prev_val_ok = curr_val_ok;
                    prev_idx = i;
                    prev_val = curr_val;
                    continue;
                }

                // open primitive at previous relevant sample
                if (!grad_open) {
                    const VisColor col = GetScalarColor(scalar, prev_val);

                    wxPoint pt;
                    GetCanvasPixLL(&vp, &pt, pts[prev_idx].lat, pts[prev_idx].lon);

                    glBegin(primitive);
                    glColor4ub(col.r, col.g, col.b, col.a);
                    glVertex2i(pt.x, pt.y);
                    grad_open = true;
                }

                // calculate and draw interpolated value for each point in the range
                for (size_t j = prev_idx + 1; j <= i; j++) {
                    const double frac = GetTrackPointFraction(pts, prev_idx, i, j);
                    const double val = InterpolateLinear(prev_val, curr_val, frac);

                    const VisColor col = GetScalarColor(scalar, val);

                    wxPoint pt;
                    GetCanvasPixLL(&vp, &pt, pts[j].lat, pts[j].lon);
                    glColor4ub(col.r, col.g, col.b, col.a);
                    glVertex2i(pt.x, pt.y);
                }

                has_prev = true;
                prev_val_ok = curr_val_ok;
                prev_idx = i;
                prev_val = curr_val;
            }

            if (grad_open) glEnd();
        };

        // draw gradient line
        glLineWidth(gl_vis_width);
        draw_scalar_gradient(GL_LINE_STRIP);

        // draw gradient points
        glPointSize(gl_vis_width);
        draw_scalar_gradient(GL_POINTS);
    }

    glPopMatrix();
    glPopAttrib();
}

void RenderTrackDC(wxDC& dc, const Track& track, const VisParams& params, PlugIn_ViewPort& vp)
{
    /* Rendering setup */
    const ScalarParam scalar = params.scalar1;
    constexpr int vis_width = DC_VIS_LINE_WIDTH;

    /* Track segments */
    for (const auto& segment : track.segments) {
        const auto& pts = segment.points;

        // set track color black when no param and white otherwise
        wxColour track_col(0, 0, 0);
        if (scalar != ScalarParam::None) {
            track_col = wxColour(255, 255, 255);
        }

        // no scalar selected = draw fetch progress points
        if (scalar == ScalarParam::None) {
            for (size_t i = 0; i < pts.size(); i++) {

                if (pts[i].weather.has_value()) {
                    dc.SetPen(wxPen(wxColour(255, 0, 0), 1));
                    dc.SetBrush(wxBrush(wxColour(255, 0, 0)));
                    wxPoint pp;
                    GetCanvasPixLL(&vp, &pp, pts[i].lat, pts[i].lon);
                    dc.DrawCircle(pp, 2);
                }
                else if (pts[i].is_relevant) {
                    dc.SetPen(wxPen(wxColour(0, 0, 0), 1));
                    dc.SetBrush(wxBrush(wxColour(0, 0, 0)));
                    wxPoint pp;
                    GetCanvasPixLL(&vp, &pp, pts[i].lat, pts[i].lon);
                    dc.DrawCircle(pp, 2);
                }
            }
        }

        // scalar selected = draw white underlay (line + points)
        if (scalar != ScalarParam::None) {
            dc.SetPen(CreateVisPen(
                wxColour(255, 255, 255),
                vis_width + VIS_LINE_UNDERLAY_WIDTH));

            for (size_t i = 0; i + 1 < pts.size(); i++) {
                wxPoint p0, p1;
                GetCanvasPixLL(&vp, &p0, pts[i].lat, pts[i].lon);
                GetCanvasPixLL(&vp, &p1, pts[i + 1].lat, pts[i + 1].lon);
                dc.DrawLine(p0, p1);
            }
        }

        // draw base track; visible where scalar data is missing
        dc.SetPen(CreateVisPen(
            track_col,
            scalar == ScalarParam::None ? 2 : vis_width));

        for (size_t i = 0; i + 1 < pts.size(); i++) {
            wxPoint p0, p1;
            GetCanvasPixLL(&vp, &p0, pts[i].lat, pts[i].lon);
            GetCanvasPixLL(&vp, &p1, pts[i + 1].lat, pts[i + 1].lon);
            dc.DrawLine(p0, p1);
        }

        if (scalar == ScalarParam::None) continue;

        // draw scalar gradient between next 2 relevant samples; interpolate values for points between them
        bool has_prev = false;
        bool prev_val_ok = false;
        size_t prev_idx = 0;
        double prev_val = 0.0;

        for (size_t i = 0; i < pts.size(); i++) {
            if (!pts[i].is_relevant) continue;

            double curr_val = 0.0;
            const bool curr_val_ok = TryGetScalarValue(pts[i], scalar, curr_val);

            // draw a range only when both relevant samples contain a valid scalar value
            if ((has_prev) &&
                (prev_val_ok) &&
                (curr_val_ok)) {
                // calculate and draw the interpolated value for each route edge in the range
                for (size_t j = prev_idx; j < i; j++) {
                    const double frac0 = GetTrackPointFraction(pts, prev_idx, i, j);
                    const double frac1 = GetTrackPointFraction(pts, prev_idx, i, j + 1);
                    const double val = InterpolateLinear(prev_val, curr_val, (frac0 + frac1) / 2.0);

                    const VisColor col = GetScalarColor(scalar, val);

                    dc.SetPen(CreateVisPen(wxColour(col.r, col.g, col.b, col.a), vis_width));

                    wxPoint p0, p1;
                    GetCanvasPixLL(&vp, &p0, pts[j].lat, pts[j].lon);
                    GetCanvasPixLL(&vp, &p1, pts[j + 1].lat, pts[j + 1].lon);
                    dc.DrawLine(p0, p1);
                }
            }

            has_prev = true;
            prev_val_ok = curr_val_ok;
            prev_idx = i;
            prev_val = curr_val;
        }
    }
}
