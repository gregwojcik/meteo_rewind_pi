#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>

#include <wx/brush.h>
#include <wx/colour.h>
#include <wx/dc.h>
#include <wx/font.h>
#include <wx/geometry.h>
#include <wx/graphics.h>
#include <wx/pen.h>
#include <wx/settings.h>
#include <wx/string.h>

#include "ocpn_plugin.h"

#include "mr_globals.h"
#include "mr_img_engine.h"
#include "mr_model.h"
#include "mr_settings.h"
#include "mr_utils.h"
#include "mr_vis_engine.h"
#include "mr_vis_utils.h"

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
constexpr int VIS_SELECTION_SPACING = 112;
constexpr int VIS_SELECTION_OVERLAP = 48;
constexpr int VIS_ICON_SIZE = 40;
constexpr int VIS_ICON_GAP = 3;
constexpr int VIS_FALLBACK_ARROW_LENGTH = 32;
constexpr int VIS_FALLBACK_ARROW_WIDTH = 24;


/* **************************************** */
/*             Track Marker Vis             */
/* **************************************** */

std::array<PointIndex, 2> GetTrackMarkerIndices(const Track& track)
{
    PointIndex first = {0, 0};
    PointIndex last = {0, track.segments[0].points.size() - 1};

    // compare only sorted segment endpoints to find the global time range
    for (size_t segment_idx = 1; segment_idx < track.segments.size(); segment_idx++) {
        const auto& segment = track.segments[segment_idx];

        if (segment.points.front().timestamp < track.segments[first.segment_idx].points.front().timestamp) {
            first = {segment_idx, 0};
        }

        if (segment.points.back().timestamp > track.segments[last.segment_idx].points.back().timestamp) {
            last = {segment_idx, segment.points.size() - 1};
        }
    }

    return {first, last};
}

void DrawTrackMarkersGL(const Track& track, const VisData& vis_data, GLfloat track_width)
{
    const auto marker_idxs = GetTrackMarkerIndices(track);
    const auto& first_pt = vis_data.segments[marker_idxs[0].segment_idx].points[marker_idxs[0].point_idx];
    const auto& last_pt = vis_data.segments[marker_idxs[1].segment_idx].points[marker_idxs[1].point_idx];

    const GLfloat center_size = track_width + static_cast<GLfloat>(VIS_MARKER_CENTER_WIDTH);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_MARKER_BORDER_WIDTH * 2);

    const auto draw_marker_point = [](const VisPoint& pt, GLfloat size, const VisColor& color) {
        glPointSize(size);
        SetGLColor(color);

        glBegin(GL_POINTS);
        glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        glEnd();
    };

    // draw start marker (circle)
    glEnable(GL_POINT_SMOOTH);
    draw_marker_point(first_pt, border_size, COLOR_BLACK);
    draw_marker_point(first_pt, center_size, COLOR_WHITE);

    // draw end marker (square)
    glDisable(GL_POINT_SMOOTH);
    draw_marker_point(last_pt, border_size, COLOR_BLACK);
    draw_marker_point(last_pt, center_size, COLOR_WHITE);

    glEnable(GL_POINT_SMOOTH);
}

void DrawTrackMarkersDC(wxDC& dc, const Track& track, const VisData& vis_data, int track_width)
{
    const auto marker_idxs = GetTrackMarkerIndices(track);
    const auto& first_pt = vis_data.segments[marker_idxs[0].segment_idx].points[marker_idxs[0].point_idx];
    const auto& last_pt = vis_data.segments[marker_idxs[1].segment_idx].points[marker_idxs[1].point_idx];
    const wxPoint first_px(static_cast<int>(std::lround(first_pt.x)), static_cast<int>(std::lround(first_pt.y)));
    const wxPoint last_px(static_cast<int>(std::lround(last_pt.x)), static_cast<int>(std::lround(last_pt.y)));

    const int center_size = track_width + VIS_MARKER_CENTER_WIDTH;
    const int border_size = center_size + (VIS_MARKER_BORDER_WIDTH * 2);

    // draw start marker (circle)
    dc.SetPen(wxPen(SetWxColour(COLOR_BLACK), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_BLACK)));
    dc.DrawCircle(first_px, border_size / 2);

    dc.SetPen(wxPen(SetWxColour(COLOR_WHITE), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_WHITE)));
    dc.DrawCircle(first_px, center_size / 2);

    // draw end marker (square)
    dc.SetPen(wxPen(SetWxColour(COLOR_BLACK), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_BLACK)));
    dc.DrawRectangle(last_px.x - (border_size / 2), last_px.y - (border_size / 2), border_size, border_size);

    dc.SetPen(wxPen(SetWxColour(COLOR_WHITE), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_WHITE)));
    dc.DrawRectangle(last_px.x - (center_size / 2), last_px.y - (center_size / 2), center_size, center_size);
}


/* **************************************** */
/*            Geometry & Textures           */
/* **************************************** */

/* Returns the points for rendering a vector fallback arrow on screen.

Takes:
    - `pt` - visualization point with screen coordinates and normal vector
    - `param` - vector param
    - `track_half_width` - half of the track line width in pixels
    - `scale` - chart object scale factor for arrow size

Returns:
    - array of 3 points for the arrow tip and two base corners
*/
std::array<wxPoint2DDouble, 3> GetArrowCorners(const VisPoint& pt, VectorParam param, double track_half_width, double scale)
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

/* **************************************** */
/*              Render Setup                */
/* **************************************** */

void GetGLVisWidths(GLfloat& vis_width, GLfloat& und_width)
{
    GLfloat line_range[2] = {1.0, 1.0};
    GLfloat point_range[2] = {1.0, 1.0};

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
    const GLfloat max_line_width = (line_range[1] >= 1.0f) ? line_range[1] : 1.0f;
    const GLfloat max_point_size = (point_range[1] >= 1.0f) ? point_range[1] : 1.0f;

    // get max width; this is for track line + underlay
    const GLfloat max_width = (max_line_width < max_point_size) ? max_line_width : max_point_size;

    // get max inner width; this is for the track line only
    const GLfloat max_inner_width = max_width - VIS_LINE_UNDERLAY_WIDTH;

    vis_width = static_cast<GLfloat>(GL_VIS_LINE_WIDTH);
    und_width = vis_width + VIS_LINE_UNDERLAY_WIDTH;

    // set vis and underlay widths to the supported max if exceeded
    vis_width = std::min(vis_width, max_inner_width);
    vis_width = std::max(vis_width, 1.0f);
    und_width = std::min(und_width, max_width);
}

wxPen CreateVisPen(const wxColour& color, int width)
{
    wxPen pen(color, width);
    pen.SetCap(wxCAP_ROUND);
    pen.SetJoin(wxJOIN_ROUND);

    return pen;
}

} // namespace


MrVisEngine::MrVisEngine(const MrModel& model, MrImgEngine& img_engine, const MrSettings& settings)
    : m_model(model),
      m_img_engine(img_engine),
      m_settings(settings)
{
}

MrVisEngine::~MrVisEngine() = default;


/* **************************************** */
/*              Data Lifecycle              */
/* **************************************** */

/* Resets and initializes visualization data after track replacement

 Updates:
   - `m_vis_data` for the new track
   - `m_hovered_point` to nullopt
   - all visualization data flags to false
*/
void MrVisEngine::ResetData()
{
    const auto& track = m_model.GetTrack();

    m_vis_data = VisData();
    m_vis_data.segments.resize(track.segments.size());
    m_vis_data.sampled_points = track.sampled_points;

    m_hovered_point.reset();

    // prepare new data based on track
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {

        // resize points for each segment
        const auto& pts = track.segments[segment_idx].points;
        m_vis_data.segments[segment_idx].points.resize(pts.size());
    }

    m_is_scalar_valid = false;
    m_is_vector_valid = false;
    m_is_symbol_valid = false;
    m_is_viewport_valid = false;
    m_is_selection_valid = false;
}

void MrVisEngine::InvalidateWeather()
{
    m_is_scalar_valid = false;
    m_is_vector_valid = false;
    m_is_symbol_valid = false;
    m_is_selection_valid = false;
}

void MrVisEngine::InvalidateScalar()
{
    m_is_scalar_valid = false;
}

void MrVisEngine::InvalidateVector()
{
    m_is_vector_valid = false;
}

void MrVisEngine::InvalidateSymbol()
{
    m_is_symbol_valid = false;
}

void MrVisEngine::InvalidateViewport()
{
    m_is_viewport_valid = false;
}

void MrVisEngine::InvalidateSelection()
{
    m_is_selection_valid = false;
}

bool MrVisEngine::ScaleLevelChanged(float prev_scale, float curr_scale) const
{
    return GetChartScaleLevel(prev_scale) != GetChartScaleLevel(curr_scale);
}


/* **************************************** */
/*               Interaction                */
/* **************************************** */

/* Returns the nearest sampled track point within the GUI-scaled hit radius. */
std::optional<PointIndex> MrVisEngine::HitTestPoint(const wxPoint& cursor, double gui_scale) const
{
    if (!m_is_viewport_valid) return std::nullopt;

    const double hit_radius = VIS_HIT_RADIUS * gui_scale;
    const double hit_radius_sq = hit_radius * hit_radius;

    std::optional<PointIndex> nearest;
    double nearest_distance_sq = hit_radius_sq;

    // check and find nearest sampled point within the hit radius
    for (const auto& index : m_vis_data.sampled_points) {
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
bool MrVisEngine::SetHoveredPoint(const std::optional<PointIndex>& point)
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
   - `const Weather& weather`
   - `const VisParams& params`
   - `bool is_progress`
   - `float obj_scale`

 Requests preparation of invalidated data required by the current visualization mode.
*/
void MrVisEngine::UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const Weather& weather, const VisParams& params, bool is_progress, float obj_scale)
{
    // viewport needed for all rendering (progress, params)
    if (!m_is_viewport_valid) PrepareViewportData(vp, track, params);

    if (is_progress) return;

    // data for params rendering
    if (!m_is_scalar_valid) PrepareScalarData(track, weather, params);
    if (!m_is_vector_valid) PrepareVectorData(track, weather, params);
    if (!m_is_symbol_valid) PrepareSymbolData(track, weather, params);
    if (!m_is_selection_valid) PrepareSelection(params, vp.chart_scale, obj_scale);
}

/* Prepares scalar data for rendering.

 Takes:
   - `const Track& track`
   - `const Weather& weather`
   - `const VisParams& params`

 Updates:
   - `scalar_min_vals`, `scalar_max_vals` for each scalar; required for legend
   - `scalar_colors` for each track scalar and track point
   - `scalar_ranges` for each scalar
*/
void MrVisEngine::PrepareScalarData(const Track& track, const Weather& weather, const VisParams& params)
{
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};
    const double nan = std::numeric_limits<double>::quiet_NaN();

    m_vis_data.scalar_min_vals = {nan, nan};
    m_vis_data.scalar_max_vals = {nan, nan};

    size_t sampled_pos = 0;

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis = m_vis_data.segments[segment_idx];

        const size_t sampled_begin = sampled_pos;
        while ((sampled_pos < track.sampled_points.size())
               && (track.sampled_points[sampled_pos].segment_idx == segment_idx)) {
            sampled_pos++;
        }
        const size_t sampled_end = sampled_pos;

        for (auto& pt : vis.points) {
            pt.scalar_colors = {COLOR_WHITE, COLOR_WHITE};
        }

        for (auto& ranges : vis.scalar_ranges) {
            ranges.clear();
        }

        for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
            const ScalarParam scalar = scalars[scalar_idx];
            if (scalar == ScalarParam::NONE) continue;

            std::vector<bool> edge_has_data(pts.size() - 1, false);

            bool has_prev = false;
            bool prev_val_ok = false;
            size_t prev_idx = 0;
            double prev_val = 0.0;

            // iterate over sampled track points; get scalar value; interpolate between points; update vis points and edges
            for (size_t sample_pos = sampled_begin; sample_pos < sampled_end; sample_pos++) {
                const size_t i = track.sampled_points[sample_pos].point_idx;

                // get the current sampled value
                double curr_val = 0.0;
                const WeatherData* data = weather.Find(pts[i]);
                const bool curr_val_ok = (data != nullptr) && TryGetScalarValue(*data, scalar, curr_val);

                // update scalar value range for legend
                if (curr_val_ok) {
                    double& min_val = m_vis_data.scalar_min_vals[scalar_idx];
                    double& max_val = m_vis_data.scalar_max_vals[scalar_idx];

                    if ((!std::isfinite(min_val)) || (curr_val < min_val)) min_val = curr_val;
                    if ((!std::isfinite(max_val)) || (curr_val > max_val)) max_val = curr_val;
                }

                // update vis point and edge when both neighboring samples have valid values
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

                vis.scalar_ranges[scalar_idx].push_back({first_idx, i, has_data});
                first_idx = i;
                has_data = edge_has_data[i];
            }

            vis.scalar_ranges[scalar_idx].push_back({first_idx, pts.size() - 1, has_data});
        }
    }

    // mark scalar data as valid
    m_is_scalar_valid = true;
}

/* Prepares vector data for rendering.

 Takes:
   - `const Track& track`
   - `const Weather& weather`
   - `const VisParams& params`

 Updates:
   - `vector_val`, `vector_dir`, `vector_icon_idx` for each track point
*/
void MrVisEngine::PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        auto& vis_pts = m_vis_data.segments[segment_idx].points;

        for (auto& vis_pt : vis_pts) {
            vis_pt.vector_val = nan;
            vis_pt.vector_dir = nan;
            vis_pt.vector_icon_idx = -1;
        }
    }

    if (use_vector) {
        for (const auto& index : track.sampled_points) {
            const auto& pt = track.segments[index.segment_idx].points[index.point_idx];
            auto& vis_pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
            const WeatherData* data = weather.Find(pt);

            if ((!data) || (!TryGetVectorValue(*data, params.vector, vis_pt.vector_val, vis_pt.vector_dir))) {
                vis_pt.vector_val = nan;
                vis_pt.vector_dir = nan;
                continue;
            }

            if (!MrImgEngine::TryGetVectorIconIndex(params.vector, vis_pt.vector_val, vis_pt.vector_icon_idx)) {
                vis_pt.vector_val = nan;
                vis_pt.vector_dir = nan;
            }
        }
    }

    // mark vector data as valid
    m_is_vector_valid = true;
}

/* Prepares symbol data for rendering.

 Takes:
   - `const Track& track`
   - `const Weather& weather`
   - `const VisParams& params`

 Updates:
   - `symbol_icon_idx` for each track point
*/
void MrVisEngine::PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params)
{
    const bool use_weather_code = params.GetSymbolCount() == 1;

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        auto& vis_pts = m_vis_data.segments[segment_idx].points;

        for (auto& vis_pt : vis_pts) {
            vis_pt.symbol_icon_idx = -1;
        }
    }

    if (use_weather_code) {
        for (const auto& index : track.sampled_points) {
            const auto& pt = track.segments[index.segment_idx].points[index.point_idx];
            const WeatherData* data = weather.Find(pt);
            if (!data) continue;

            auto& vis_pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
            MrImgEngine::TryGetWeatherCodeIconIndex(data->weather_code, data->is_day, vis_pt.symbol_icon_idx);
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
void MrVisEngine::PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params)
{
    const bool needs_normals = (params.GetScalarCount() == 2)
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
void MrVisEngine::PrepareSelection(const VisParams& params, float chart_scale, float obj_scale)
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
    const bool filter_spacing = scale_level == 1;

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

            const bool has_vector_data = (use_vector)
                                      && (pt.vector_icon_idx >= 0)
                                      && (std::isfinite(pt.vector_dir));

            const bool has_symbol_data = (use_symbol)
                                      && (pt.symbol_icon_idx >= 0);

            if ((!has_vector_data) && (!has_symbol_data)) continue;

            // filter direct overlaps between all selected points
            bool overlaps = false;
            for (const auto* shown_pt : shown_pts) {
                const double distance = std::hypot(pt.x - shown_pt->x, pt.y - shown_pt->y);
                if (distance >= overlap) continue;

                overlaps = true;
                break;
            }
            if (overlaps) continue;

            // checks for minimum spacing between selected points to avoid densification
            if ((filter_spacing) && (has_prev_selected)) {
                const double distance = std::hypot(pt.x - prev_x, pt.y - prev_y);
                if (distance < spacing) continue;
            }

            shown_pts.push_back(&pt);

            pt.is_selected = true;
            has_prev_selected = true;
            prev_x = pt.x;
            prev_y = pt.y;
        }
    }

    m_is_selection_valid = true;
}

/* **************************************** */
/*                Rendering                 */
/* **************************************** */

void MrVisEngine::RenderProgressGL(const Track& track, const Weather& weather, float gl_vis_width) const
{
    glLineWidth(gl_vis_width);
    glPointSize(gl_vis_width);

    // no scalars: base track -> fetch progress points
    SetGLColor(COLOR_BASE);

    /* Track Base */
    for (const auto& seg : m_vis_data.segments) {

        // draw track lines (base shape)
        glBegin(GL_LINE_STRIP);
        for (const auto& pt : seg.points) {
            glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        }
        glEnd();

        // draw track points (rounded ends)
        glBegin(GL_POINTS);
        for (const auto& pt : seg.points) {
            glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        }
        glEnd();
    }

    /* Progress Points */
    glBegin(GL_POINTS);
    for (const auto& index : track.sampled_points) {
        const auto& pt = track.segments[index.segment_idx].points[index.point_idx];
        const auto& vis_pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
        const bool has_weather = (weather.Find(pt) != nullptr);

        SetGLColor(has_weather ? COLOR_GREEN : COLOR_RED);
        glVertex2f(static_cast<GLfloat>(vis_pt.x), static_cast<GLfloat>(vis_pt.y));
    }

    glEnd();
}

void MrVisEngine::RenderProgressDC(wxDC& dc, const Track& track, const Weather& weather, int vis_width) const
{
    // no scalars: base track -> fetch progress points
    dc.SetPen(CreateVisPen(SetWxColour(COLOR_BASE), vis_width));

    /* Track Base */
    for (const auto& seg : m_vis_data.segments) {
        const auto& pts = seg.points;

        for (size_t i = 0; i + 1 < pts.size(); i++) {
            const wxPoint p0(static_cast<int>(std::lround(pts[i].x)), static_cast<int>(std::lround(pts[i].y)));
            const wxPoint p1(static_cast<int>(std::lround(pts[i + 1].x)), static_cast<int>(std::lround(pts[i + 1].y)));
            dc.DrawLine(p0, p1);
        }
    }

    /* Progress Points */
    // create pens and brushes for progress points
    const wxPen pen_g(SetWxColour(COLOR_GREEN), 1);
    const wxPen pen_r(SetWxColour(COLOR_RED), 1);
    const wxBrush brush_g(SetWxColour(COLOR_GREEN));
    const wxBrush brush_r(SetWxColour(COLOR_RED));

    for (const auto& index : track.sampled_points) {
        const auto& pt = track.segments[index.segment_idx].points[index.point_idx];
        const auto& vis_pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
        const bool has_weather = (weather.Find(pt) != nullptr);

        dc.SetPen(has_weather ? pen_g : pen_r);
        dc.SetBrush(has_weather ? brush_g : brush_r);

        dc.DrawCircle(wxPoint(static_cast<int>(std::lround(vis_pt.x)), static_cast<int>(std::lround(vis_pt.y))), vis_width / 2);
    }
}

/* Renders the hovered track point above the track in OpenGL. */
void MrVisEngine::RenderHoveredPointGL(float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& index = m_hovered_point.value();
    const auto& pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
    const GLfloat center_size = static_cast<GLfloat>(VIS_HOVER_CENTER_WIDTH * obj_scale);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_HOVER_BORDER_WIDTH * 2 * obj_scale);

    const auto draw_point = [&](GLfloat size, const VisColor& color) {
        glPointSize(size);
        SetGLColor(color);

        glBegin(GL_POINTS);
        glVertex2f(static_cast<GLfloat>(pt.x), static_cast<GLfloat>(pt.y));
        glEnd();
    };

    glEnable(GL_POINT_SMOOTH);
    draw_point(border_size, COLOR_WHITE);
    draw_point(center_size, COLOR_RED);
}

/* Renders the hovered track point above the track in the device context. */
void MrVisEngine::RenderHoveredPointDC(wxDC& dc, float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& index = m_hovered_point.value();
    const auto& pt = m_vis_data.segments[index.segment_idx].points[index.point_idx];
    const wxPoint position(static_cast<int>(std::lround(pt.x)), static_cast<int>(std::lround(pt.y)));

    const int center_radius = static_cast<int>(std::lround((VIS_HOVER_CENTER_WIDTH * obj_scale) / 2.0));
    const int border_radius = center_radius + static_cast<int>(std::lround(VIS_HOVER_BORDER_WIDTH * obj_scale));

    dc.SetPen(wxPen(SetWxColour(COLOR_WHITE), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_WHITE)));
    dc.DrawCircle(position, border_radius);

    dc.SetPen(wxPen(SetWxColour(COLOR_RED), 1));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_RED)));
    dc.DrawCircle(position, center_radius);
}

void MrVisEngine::RenderScalarsGL(const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset, float gl_vis_width, float gl_und_width) const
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
                    SetGLColor(col);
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
            SetGLColor(COLOR_WHITE);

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
            SetGLColor(COLOR_WHITE);

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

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
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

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

void MrVisEngine::RenderScalarsDC(wxDC& dc, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset, int vis_width) const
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
            dc.SetPen(CreateVisPen(SetWxColour(COLOR_WHITE), VIS_LINE_CENTER_WIDTH));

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
            dc.SetPen(CreateVisPen(SetWxColour(COLOR_WHITE), vis_width + VIS_LINE_UNDERLAY_WIDTH));

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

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
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

                for (const auto& range : vis.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    for (size_t i = range.first_idx; i < range.last_idx; i++) {
                        const auto& p0 = vis.points[i];
                        const auto& p1 = vis.points[i + 1];
                        const auto& col = p0.scalar_colors[scalar_idx];

                        const wxPoint offset_p0 = get_offset_pt(p0, scalar_idx);
                        const wxPoint offset_p1 = get_offset_pt(p1, scalar_idx);

                        dc.SetPen(CreateVisPen(SetWxColour(col), vis_width));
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
   - `textures` - selected vector arrow textures
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Uses vector arrow textures when available; otherwise uses the triangle fallback.
*/
void MrVisEngine::RenderVectorsGL(VectorParam param, const std::vector<unsigned int>& textures, double track_half_width, float obj_scale)
{
    if (param == VectorParam::NONE) return;

    if (textures.empty()) {
        RenderVectorFallbackGL(param, track_half_width, obj_scale);
        return;
    }

    glEnable(GL_TEXTURE_2D);
    SetGLColor(COLOR_BLACK);

    // draw textures for each selected track point
    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const size_t arrow_idx = static_cast<size_t>(pt.vector_icon_idx);
            if (arrow_idx >= textures.size()) continue;

            const double direction = GetVectorDrawDirection(param, pt.vector_dir);
            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, direction, 1.0, obj_scale);

            DrawTextureGL(textures[arrow_idx], corners);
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
void MrVisEngine::RenderVectorFallbackGL(VectorParam param, double track_half_width, float obj_scale)
{
    if (param == VectorParam::NONE) return;

    SetGLColor(COLOR_BLACK);
    glBegin(GL_TRIANGLES);

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const auto arrow = GetArrowCorners(pt, param, track_half_width, obj_scale);
            for (const auto& arrow_pt : arrow) {
                glVertex2f(static_cast<GLfloat>(arrow_pt.m_x), static_cast<GLfloat>(arrow_pt.m_y));
            }
        }
    }

    glEnd();
}

/* Renders vector bitmaps in device context; falls back to triangles when unavailable. */
void MrVisEngine::RenderVectorsDC(wxDC& dc, VectorParam param, const std::vector<wxBitmap>& bitmaps, double track_half_width, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    if (bitmaps.empty()) {
        RenderVectorFallbackDC(dc, param, track_half_width, obj_scale);
        return;
    }

    // create graphics context from dc for bitmap rotation
    const std::unique_ptr<wxGraphicsContext> graphics(wxGraphicsContext::CreateFromUnknownDC(dc));
    if (!graphics) {
        RenderVectorFallbackDC(dc, param, track_half_width, obj_scale);
        return;
    }

    // draw bitmaps for each selected track point
    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const size_t arrow_idx = static_cast<size_t>(pt.vector_icon_idx);
            if (arrow_idx >= bitmaps.size()) continue;

            const auto& bitmap = bitmaps[arrow_idx];
            if (!bitmap.IsOk()) continue;

            const double direction = GetVectorDrawDirection(param, pt.vector_dir);
            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, direction, 1.0, obj_scale);
            const double center_x = (corners[0].m_x + corners[2].m_x) / 2.0;
            const double center_y = (corners[0].m_y + corners[2].m_y) / 2.0;

            graphics->PushState();
            graphics->Translate(center_x, center_y);
            graphics->Rotate(direction * DEG_TO_RAD);
            graphics->DrawBitmap(bitmap, -bitmap.GetWidth() / 2.0, -bitmap.GetHeight() / 2.0, bitmap.GetWidth(), bitmap.GetHeight());
            graphics->PopState();
        }
    }
}

/* Renders fallback vectors in device context.

 Takes:
   - `wxDC& dc`
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Draws vector arrows for each selected track point with valid vector data.
*/
void MrVisEngine::RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    dc.SetPen(wxPen(SetWxColour(COLOR_BLACK)));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_BLACK)));

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if (!pt.is_selected) continue;
            if ((pt.vector_icon_idx < 0) || (!std::isfinite(pt.vector_dir))) continue;

            const auto arrow = GetArrowCorners(pt, param, track_half_width, obj_scale);
            const wxPoint draw_pts[] = {
                wxPoint(static_cast<int>(std::lround(arrow[0].m_x)), static_cast<int>(std::lround(arrow[0].m_y))),
                wxPoint(static_cast<int>(std::lround(arrow[1].m_x)), static_cast<int>(std::lround(arrow[1].m_y))),
                wxPoint(static_cast<int>(std::lround(arrow[2].m_x)), static_cast<int>(std::lround(arrow[2].m_y)))};

            dc.DrawPolygon(3, draw_pts);
        }
    }
}

/* Renders weather code textures in OpenGL. */
void MrVisEngine::RenderSymbolGL(const std::vector<unsigned int>& textures, double track_half_width, double normal_sign, float obj_scale) const
{
    if (textures.empty()) return;

    glEnable(GL_TEXTURE_2D);
    SetGLColor(COLOR_BLACK);

    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if ((!pt.is_selected) || (pt.symbol_icon_idx < 0)) continue;

            const size_t icon_idx = static_cast<size_t>(pt.symbol_icon_idx);
            if (icon_idx >= textures.size()) continue;

            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);
            DrawTextureGL(textures[icon_idx], corners);
        }
    }

    glDisable(GL_TEXTURE_2D);
}

/* Renders weather code bitmaps in device context. */
void MrVisEngine::RenderSymbolDC(wxDC& dc, const std::vector<wxBitmap>& bitmaps, double track_half_width, double normal_sign, float obj_scale) const
{
    for (const auto& segment : m_vis_data.segments) {
        for (const auto& pt : segment.points) {
            if ((!pt.is_selected) || (pt.symbol_icon_idx < 0)) continue;

            const size_t icon_idx = static_cast<size_t>(pt.symbol_icon_idx);
            if (icon_idx >= bitmaps.size()) continue;

            const auto& bitmap = bitmaps[icon_idx];
            if (!bitmap.IsOk()) continue;

            const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);

            dc.DrawBitmap(bitmap, static_cast<int>(std::lround(corners[0].m_x)), static_cast<int>(std::lround(corners[0].m_y)), true);
        }
    }
}

// Renderer for the legend in GL; called in RenderTrackGL; draws legend for each selected scalar param
// For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale; uses TexFontPI to draw text
void MrVisEngine::RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale)
{
    /* Legend Setup */

    wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    font.SetPixelSize(wxSize(0, static_cast<int>(std::lround(VIS_LEGEND_FONT_HEIGHT * gui_scale))));

    m_gl_font.Build(font);

    wxColour text_col = SetWxColour(COLOR_BLACK);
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
    const int entry_x = vp.pix_width - margin - bar_width;
    int entry_y = vp.pix_height - bottom_margin - (entry_height * static_cast<int>(scalar_count));

    // draw text with TexFontPI (alternative to wxDC for OpenGL)
    const auto draw_text = [&](const wxString& text, int x, int y) {
        glEnable(GL_TEXTURE_2D);
        SetGLColor(COLOR_BLACK);
        m_gl_font.RenderString(text, x, y);
        glDisable(GL_TEXTURE_2D);
    };

    /* Legend Render */

    for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {

        // take scalar; skip if None
        const ScalarParam scalar = scalars[scalar_idx];
        if (scalar == ScalarParam::NONE) continue;

        const int bar_y = entry_y + font_height + title_gap;
        const int label_y = bar_y + bar_height;

        // draw legend title
        draw_text(GetLegendTitle(scalar, scalar_idx, scalar_count, m_settings), entry_x, entry_y);

        // fallback when no data is available for selected scalar; draws white rect with "NO DATA" label
        if (!std::isfinite(track_min_vals[scalar_idx])) {
            SetGLColor(COLOR_WHITE);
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

            SetGLColor(col);
            glVertex2i(entry_x + x, bar_y);
            glVertex2i(entry_x + x, bar_y + bar_height);
        }
        glEnd();

        // draw min/max labels
        const wxString min_label = GetLegendLabel(ConvertScalarValue(scalar, range_min, m_settings));
        const wxString max_label = GetLegendLabel(ConvertScalarValue(scalar, range_max, m_settings));
        int max_label_width = 0;
        m_gl_font.GetTextExtent(max_label, &max_label_width, nullptr);

        draw_text(min_label, entry_x, label_y);
        draw_text(max_label, entry_x + bar_width - max_label_width, label_y);

        entry_y += entry_height;
    }
}

// Renderer for the legend in DC; called in RenderTrackDC; draws legend for each selected scalar param
// For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale
void MrVisEngine::RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale)
{
    /* Legend Setup */

    wxFont font = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    font.SetPixelSize(wxSize(0, static_cast<int>(std::lround(VIS_LEGEND_FONT_HEIGHT * gui_scale))));

    dc.SetFont(font);
    dc.SetTextForeground(SetWxColour(COLOR_BLACK));

    wxCoord font_height = 0;
    dc.GetTextExtent(wxT("Ag"), nullptr, &font_height);

    const int bar_width = static_cast<int>(std::lround(VIS_LEGEND_BAR_WIDTH * gui_scale));
    const int bar_height = static_cast<int>(std::lround(VIS_LEGEND_BAR_HEIGHT * gui_scale));
    const int margin = static_cast<int>(std::lround(VIS_LEGEND_MARGIN * gui_scale));
    const int bottom_margin = static_cast<int>(std::lround(VIS_LEGEND_BOTTOM_MARGIN * gui_scale));
    const int title_gap = static_cast<int>(std::lround(VIS_LEGEND_TITLE_GAP * gui_scale));
    const int entry_height = (font_height * 2) + bar_height + margin + title_gap;

    // current legend entry position (x, y)
    const int entry_x = vp.pix_width - margin - bar_width;
    int entry_y = vp.pix_height - bottom_margin - (entry_height * static_cast<int>(scalar_count));

    /* Legend Render */

    for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {

        // take scalar; skip if None
        const ScalarParam scalar = scalars[scalar_idx];
        if (scalar == ScalarParam::NONE) continue;

        const int bar_y = entry_y + font_height + title_gap;
        const int label_y = bar_y + bar_height;

        // draw legend title
        dc.DrawText(GetLegendTitle(scalar, scalar_idx, scalar_count, m_settings), entry_x, entry_y);

        // fallback when no data is available for selected scalar; draws white rect with "NO DATA" label
        if (!std::isfinite(track_min_vals[scalar_idx])) {
            dc.SetPen(wxPen(SetWxColour(COLOR_WHITE), 1));
            dc.SetBrush(wxBrush(SetWxColour(COLOR_WHITE)));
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

            dc.SetPen(wxPen(SetWxColour(col), 1));
            dc.DrawLine(entry_x + x, bar_y, entry_x + x, bar_y + bar_height - 1);
        }

        // draw min/max labels
        const wxString min_label = GetLegendLabel(ConvertScalarValue(scalar, range_min, m_settings));
        const wxString max_label = GetLegendLabel(ConvertScalarValue(scalar, range_max, m_settings));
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

void MrVisEngine::RenderTrackGL(PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching)
{
    const auto& track = m_model.GetTrack();
    const auto& weather = m_model.GetWeather();
    const auto& params = m_model.GetVisParams();

    glPushAttrib(GL_ALL_ATTRIB_BITS);

    /* Vis Mode */
    const bool is_progress = (is_fetching) || (!m_model.HasTrackWeather());
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};

    // scalar/vector/symbol counts; zero in progress mode
    const size_t scalar_count = (is_progress) ? 0 : params.GetScalarCount();
    const size_t vector_count = (is_progress) ? 0 : params.GetVectorCount();
    const size_t symbol_count = (is_progress) ? 0 : params.GetSymbolCount();

    /* Data Preparation */
    UpdateVisData(vp, track, weather, params, is_progress, obj_scale);

    if (((vector_count > 0) || (symbol_count > 0)) && (!m_img_engine.AreTexturesValid())) {
        const int img_size = static_cast<int>(std::lround(VIS_ICON_SIZE * obj_scale));
        m_img_engine.PrepareTextures(img_size);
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
        scalar_offset = (gl_vis_width + static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH)) / 2.0f;
        track_half_width = scalar_offset + (gl_und_width / 2.0);
        track_marker_width = (gl_vis_width * 2.0f) + static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH);
    }

    /* Rendering */

    DrawTrackMarkersGL(track, m_vis_data, track_marker_width);

    if (scalar_count == 0) {
        RenderProgressGL(track, weather, gl_vis_width);
    }
    else {
        RenderScalarsGL(scalars, scalar_count, scalar_offset, gl_vis_width, gl_und_width);
    }

    RenderHoveredPointGL(obj_scale);

    if (vector_count > 0) {
        const auto& textures = m_img_engine.GetVectorTextures(params.vector);
        RenderVectorsGL(params.vector, textures, track_half_width, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        const auto& textures = m_img_engine.GetWeatherCodeTextures();
        RenderSymbolGL(textures, track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendGL(vp, scalars, scalar_count, m_vis_data.scalar_min_vals, m_vis_data.scalar_max_vals, gui_scale);
    }

    glPopAttrib();
}

void MrVisEngine::RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching)
{
    const auto& track = m_model.GetTrack();
    const auto& weather = m_model.GetWeather();
    const auto& params = m_model.GetVisParams();

    /* Vis Mode */
    const bool is_progress = (is_fetching) || (!m_model.HasTrackWeather());
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};

    // scalar/vector/symbol counts; zero in progress mode
    const size_t scalar_count = (is_progress) ? 0 : params.GetScalarCount();
    const size_t vector_count = (is_progress) ? 0 : params.GetVectorCount();
    const size_t symbol_count = (is_progress) ? 0 : params.GetSymbolCount();

    /* Data Preparation */
    UpdateVisData(vp, track, weather, params, is_progress, obj_scale);

    if (((vector_count > 0) || (symbol_count > 0)) && (!m_img_engine.AreBitmapsValid())) {
        const int img_size = static_cast<int>(std::lround(VIS_ICON_SIZE * obj_scale));
        m_img_engine.PrepareBitmaps(img_size);
    }

    /* Rendering Setup */
    constexpr int vis_width = DC_VIS_LINE_WIDTH;

    double scalar_offset = 0.0;

    // get symbol offset based on full rendered track width
    double track_half_width = (scalar_count > 0)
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

    DrawTrackMarkersDC(dc, track, m_vis_data, track_marker_width);

    if (scalar_count == 0) {
        RenderProgressDC(dc, track, weather, vis_width);
    }
    else {
        RenderScalarsDC(dc, scalars, scalar_count, scalar_offset, vis_width);
    }

    RenderHoveredPointDC(dc, obj_scale);

    if (vector_count > 0) {
        const auto& bitmaps = m_img_engine.GetVectorBitmaps(params.vector);
        RenderVectorsDC(dc, params.vector, bitmaps, track_half_width, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        const auto& bitmaps = m_img_engine.GetWeatherCodeBitmaps();
        RenderSymbolDC(dc, bitmaps, track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendDC(dc, vp, scalars, scalar_count, m_vis_data.scalar_min_vals, m_vis_data.scalar_max_vals, gui_scale);
    }
}
