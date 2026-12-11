#include <cmath>
#include <cstddef>

#include "ocpn_plugin.h"

#include "mr_img_engine.h"
#include "mr_model.h"
#include "mr_vis_data.h"
#include "mr_vis_engine.h"
#include "mr_vis_utils.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>

namespace {

// hover interaction
constexpr int VIS_HIT_RADIUS = 24;

/* Returns offset of each scalar line from track center for two scalar mode. */
double GetScalarOffset(size_t scalar_count)
{
    if (scalar_count != 2) return 0.0;

    return (VIS_LINE_WIDTH + VIS_LINE_CENTER_WIDTH) / 2.0;
}

/* Returns width of drawn track for scalars. */
double GetTrackWidth(size_t scalar_count)
{
    // no scalars: single line
    if (scalar_count == 0) return VIS_LINE_WIDTH;

    // scalars: lines on underlays, shifted by scalar offset when two scalar mode
    return (GetScalarOffset(scalar_count) * 2.0) + VIS_LINE_UNDERLAY_WIDTH;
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
    - `m_vis_track` for the new track
    - `m_hovered_point` to nullopt
    - all visualization data flags to false
*/
void MrVisEngine::ResetVisData()
{
    // reset old vis_track and init new based on new track (only segments + samples)
    InitVisTrack(m_model.GetTrack(), m_vis_track);

    m_hovered_point.reset();

    m_is_scalar_valid = false;
    m_is_vector_valid = false;
    m_is_symbol_valid = false;
    m_is_day_night_valid = false;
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

void MrVisEngine::InvalidateParams(const VisParams& prev, const VisParams& curr)
{
    const bool scalar_changed = ((prev.scalar1 != curr.scalar1) || (prev.scalar2 != curr.scalar2));
    const bool vector_changed = prev.vector != curr.vector;
    const bool symbol_changed = prev.weather_code != curr.weather_code;

    if (scalar_changed) m_is_scalar_valid = false;
    if (vector_changed) m_is_vector_valid = false;
    if (symbol_changed) m_is_symbol_valid = false;

    // vector and symbol require selection update as they are drawn on selected points only
    if ((vector_changed) || (symbol_changed)) m_is_selection_valid = false;

    // viewport requires update when need for normals flips
    if (NeedsNormals(prev) != NeedsNormals(curr)) m_is_viewport_valid = false;
}

void MrVisEngine::InvalidateViewport()
{
    m_is_viewport_valid = false;
}

void MrVisEngine::InvalidateSelection()
{
    m_is_selection_valid = false;
}

/* Updates visualization data for rendering.

    Takes:
    - `PlugIn_ViewPort& vp`
    - `const Track& track`
    - `const Metrics& metrics`
    - `const Weather& weather`
    - `const VisParams& params`
    - `bool is_progress`
    - `float obj_scale`

    Prepares invalidated data required by the current visualization mode and marks it valid.
*/
void MrVisEngine::UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const Metrics& metrics, const Weather& weather, const VisParams& params, bool is_progress, float obj_scale)
{
    // viewport needed for all rendering (progress, params)
    if (!m_is_viewport_valid) {
        PrepareViewportData(vp, track, params, m_vis_track);
        m_is_viewport_valid = true;
    }

    if (is_progress) return;

    // data for params rendering
    if (!m_is_scalar_valid) {
        PrepareScalarData(track, metrics, weather, params, m_vis_track);
        m_is_scalar_valid = true;
    }

    if (!m_is_vector_valid) {
        PrepareVectorData(track, weather, params, m_vis_track);
        m_is_vector_valid = true;
    }

    if (!m_is_symbol_valid) {
        PrepareSymbolData(track, weather, params, m_vis_track);
        m_is_symbol_valid = true;
    }

    if (!m_is_day_night_valid) {
        PrepareDayNightData(track, m_vis_track);
        m_is_day_night_valid = true;
    }

    // selection reads vector and symbol data, so it runs after them
    if (!m_is_selection_valid) {
        PrepareSelection(params, obj_scale, m_vis_track);
        m_is_selection_valid = true;
    }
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
    for (const auto& sample : m_vis_track.samples) {
        const auto& pt = sample.index.GetPoint(m_vis_track);
        const double diff_x = static_cast<double>(pt.x) - cursor.x;
        const double diff_y = static_cast<double>(pt.y) - cursor.y;
        const double distance_sq = (diff_x * diff_x) + (diff_y * diff_y);

        if (distance_sq > hit_radius_sq) continue;
        if ((nearest.has_value()) && (distance_sq >= nearest_distance_sq)) continue;

        nearest = sample.index;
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
/*              Main Renderers              */
/* **************************************** */

void MrVisEngine::RenderTrackGL(PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching)
{
    const auto& track = m_model.GetTrack();
    const auto& metrics = m_model.GetMetrics();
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
    UpdateVisData(vp, track, metrics, weather, params, is_progress, obj_scale);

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
    const double track_width = GetTrackWidth(scalar_count);
    const double track_half_width = track_width / 2.0;
    const double scalar_offset = GetScalarOffset(scalar_count);
    const double rotation = GetViewportRotation(vp);

    /* Rendering */

    // draw track endpoints below all layers
    DrawTrackMarkersGL(track, static_cast<GLfloat>(track_width));

    if (scalar_count == 0) {
        RenderProgressGL(track, weather);
    }
    else {
        RenderScalarsGL(scalars, scalar_count, static_cast<GLfloat>(scalar_offset));
    }

    RenderHoveredPointGL(obj_scale);

    if (vector_count > 0) {
        const auto& textures = m_img_engine.GetVectorTextures(params.vector);
        RenderVectorsGL(params.vector, textures, track_half_width, rotation, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        const auto& textures = m_img_engine.GetWeatherCodeTextures();
        RenderSymbolGL(textures, track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendGL(vp, scalars, scalar_count, m_vis_track.scalar_min_vals, m_vis_track.scalar_max_vals, gui_scale);
    }

    glPopAttrib();
}

void MrVisEngine::RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, float obj_scale, double gui_scale, bool is_fetching)
{
    const auto& track = m_model.GetTrack();
    const auto& metrics = m_model.GetMetrics();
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
    UpdateVisData(vp, track, metrics, weather, params, is_progress, obj_scale);

    if (((vector_count > 0) || (symbol_count > 0)) && (!m_img_engine.AreBitmapsValid())) {
        const int img_size = static_cast<int>(std::lround(VIS_ICON_SIZE * obj_scale));
        m_img_engine.PrepareBitmaps(img_size);
    }

    /* Rendering Setup */
    const double track_width = GetTrackWidth(scalar_count);
    const double track_half_width = track_width / 2.0;
    const double scalar_offset = GetScalarOffset(scalar_count);
    const double rotation = GetViewportRotation(vp);

    /* Rendering */

    // draw track endpoints below all layers
    DrawTrackMarkersDC(dc, track, static_cast<int>(track_width));

    if (scalar_count == 0) {
        RenderProgressDC(dc, track, weather);
    }
    else {
        RenderScalarsDC(dc, scalars, scalar_count, scalar_offset);
    }

    RenderHoveredPointDC(dc, obj_scale);

    if (vector_count > 0) {
        const auto& bitmaps = m_img_engine.GetVectorBitmaps(params.vector);
        RenderVectorsDC(dc, params.vector, bitmaps, track_half_width, rotation, obj_scale);
    }

    if (symbol_count > 0) {
        const double normal_sign = (vector_count > 0) ? -1.0 : 1.0;
        const auto& bitmaps = m_img_engine.GetWeatherCodeBitmaps();
        RenderSymbolDC(dc, bitmaps, track_half_width, normal_sign, obj_scale);
    }

    if (scalar_count > 0) {
        RenderLegendDC(dc, vp, scalars, scalar_count, m_vis_track.scalar_min_vals, m_vis_track.scalar_max_vals, gui_scale);
    }
}
