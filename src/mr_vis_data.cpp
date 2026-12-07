#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <limits>
#include <vector>

#include <wx/geometry.h>

#include "ocpn_plugin.h"

#include "mr_img_engine.h"
#include "mr_utils.h"
#include "mr_vis_data.h"
#include "mr_vis_utils.h"

namespace {

/* **************************************** */
/*                Constants                 */
/* **************************************** */

// vector and symbol selection
constexpr int VIS_SELECTION_BASE_SPACING = 112; // minimal distance px between icons at scale 1.0; show above
constexpr int VIS_SELECTION_HIDE_SPACING = 2;   // threshold: hide all icons below this distance in px
constexpr int VIS_SELECTION_FULL_SPACING = 85;  // threshold: show all icons above this distance in px
constexpr int VIS_SELECTION_BASE_OVERLAP = 48;  // overlap distance between icons at scale 1.0; hide below


/* **************************************** */
/*                 Geometry                 */
/* **************************************** */

/* Returns the left-side unit (1px) normal of the track at `curr` point.

    Takes:
    - `prev`, `curr`, `next` - 3 neighboring vis points with screen coordinates

    Returns:
    - unit normal pointing to the left side of the track or (0, 0) when no direction can be determined
*/
wxPoint2DDouble GetTrackNormal(const VisPoint& prev, const VisPoint& curr, const VisPoint& next)
{
    double dir_x = 0.0;
    double dir_y = 0.0;

    // add unit direction of an edge; zero-length edges are skipped
    const auto add_direction = [&](const VisPoint& p0, const VisPoint& p1) {
        const double diff_x = static_cast<double>(p1.x) - p0.x;
        const double diff_y = static_cast<double>(p1.y) - p0.y;
        const double len = std::hypot(diff_x, diff_y);

        if (len == 0.0) return;

        dir_x += diff_x / len;
        dir_y += diff_y / len;
    };

    add_direction(prev, curr);
    add_direction(curr, next);

    const double len = std::hypot(dir_x, dir_y);
    if (len == 0.0) return {0.0, 0.0};

    return {dir_y / len, -dir_x / len};
}

/* Returns median screen distance between neighboring samples within segments.

    Takes:
    - `const VisData& vis_data` - vis data with prepared viewport

    Returns:
    - median distance in px or 0.0 when no sample pairs found
*/
double GetMedianSampleSpacing(const VisData& vis_data)
{
    const auto& samples = vis_data.samples;

    std::vector<double> distances;
    distances.reserve(samples.size());

    // measure on-screen distances between neighboring samples within segments
    for (size_t i = 1; i < samples.size(); i++) {
        const auto& prev_idx = samples[i - 1].index;
        const auto& curr_idx = samples[i].index;

        // skip if points belong to different segments
        if (prev_idx.segment_idx != curr_idx.segment_idx) continue;

        const auto& prev_pt = prev_idx.GetPoint(vis_data);
        const auto& curr_pt = curr_idx.GetPoint(vis_data);
        distances.push_back(GetScreenDistance(prev_pt, curr_pt));
    }

    if (distances.empty()) return 0.0;

    // prepare for median calculation
    std::sort(distances.begin(), distances.end());
    const size_t mid = distances.size() / 2;
    const bool is_even = (distances.size() % 2) == 0;

    return (is_even)
             ? (distances[mid - 1] + distances[mid]) / 2.0
             : distances[mid];
}

} // namespace


/* **************************************** */
/*              Data Lifecycle              */
/* **************************************** */

/* Resets visualization data and shapes it after the track; all values are defaults.

    Takes:
    - `const Track& track`

    Updates:
    - `out_vis_data` with one vis point per track point and one sample per sampled point
*/
void InitVisData(const Track& track, VisData& out_vis_data)
{
    // reset first; old data is freed before new data is allocated
    out_vis_data = VisData();

    // prepare new segments based on track.segments
    out_vis_data.segments.resize(track.segments.size());
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        out_vis_data.segments[segment_idx].points.resize(pts.size());
    }

    // prepare new samples based on track.sampled_points
    out_vis_data.samples.resize(track.sampled_points.size());
    for (size_t sample_idx = 0; sample_idx < track.sampled_points.size(); sample_idx++) {
        out_vis_data.samples[sample_idx].index = track.sampled_points[sample_idx];
    }
}


/* **************************************** */
/*             Data Preparation             */
/* **************************************** */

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
void PrepareScalarData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data)
{
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};
    const double nan = std::numeric_limits<double>::quiet_NaN();

    out_vis_data.scalar_min_vals = {nan, nan};
    out_vis_data.scalar_max_vals = {nan, nan};

    size_t sampled_pos = 0;

    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis = out_vis_data.segments[segment_idx];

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
                    double& min_val = out_vis_data.scalar_min_vals[scalar_idx];
                    double& max_val = out_vis_data.scalar_max_vals[scalar_idx];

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
}

/* Prepares vector data for rendering.

    Takes:
    - `const Track& track`
    - `const Weather& weather`
    - `const VisParams& params`

    Updates:
    - `vector_dir`, `vector_icon_idx` for each sample
*/
void PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (auto& sample : out_vis_data.samples) {
        sample.vector_dir = nan;
        sample.vector_icon_idx = -1;

        if (!use_vector) continue;

        const auto& pt = sample.index.GetPoint(track);
        const WeatherData* data = weather.Find(pt);

        double val = 0.0;
        double dir = 0.0;

        // try get vector val & dir, then get icon idx and save to sample
        if ((!data) || (!TryGetVectorValue(*data, params.vector, val, dir))) continue;
        if (!MrImgEngine::TryGetVectorIconIndex(params.vector, val, sample.vector_icon_idx)) continue;

        sample.vector_dir = dir;
    }
}

/* Prepares symbol data for rendering (for now only weather code).

    Takes:
    - `const Track& track`
    - `const Weather& weather`
    - `const VisParams& params`

    Updates:
    - `symbol_icon_idx` for each sample
*/
void PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data)
{
    const bool use_weather_code = params.GetSymbolCount() == 1;

    for (auto& sample : out_vis_data.samples) {
        sample.symbol_icon_idx = -1;

        if (!use_weather_code) continue;

        const auto& pt = sample.index.GetPoint(track);
        const WeatherData* data = weather.Find(pt);
        if (!data) continue;

        MrImgEngine::TryGetWeatherCodeIconIndex(data->weather_code, data->is_day, sample.symbol_icon_idx);
    }
}

/* Prepares day/night state for rendering.

    Takes:
    - `const Track& track`
    - `const Weather& weather`

    Updates:
    - `is_day` for each track point
*/
void PrepareDayNightData(const Track& track, const Weather& weather, VisData& out_vis_data)
{
    const auto& samples = track.sampled_points;

    // get is_day of a sample; -1 when the sample has no weather
    const auto get_is_day = [&](const Point& pt) -> std::int8_t {
        const WeatherData* data = weather.Find(pt);
        return (data) ? static_cast<std::int8_t>(data->is_day) : std::int8_t{-1};
    };

    // iterate over consecutive sample pairs of one segment; split points between them at the time midpoint
    // (first and last segment points are always sampled, so every point is covered)
    for (size_t sample_pos = 0; sample_pos + 1 < samples.size(); sample_pos++) {
        const auto& idx_a = samples[sample_pos];
        const auto& idx_b = samples[sample_pos + 1];
        if (idx_a.segment_idx != idx_b.segment_idx) continue;

        const auto& pts = track.segments[idx_a.segment_idx].points;
        auto& vis_pts = out_vis_data.segments[idx_a.segment_idx].points;

        const auto& pt_a = pts[idx_a.point_idx];
        const auto& pt_b = pts[idx_b.point_idx];
        const std::int8_t is_day_a = get_is_day(pt_a);
        const std::int8_t is_day_b = get_is_day(pt_b);
        const std::time_t mid_time = pt_a.timestamp + ((pt_b.timestamp - pt_a.timestamp) / 2);

        for (size_t i = idx_a.point_idx; i <= idx_b.point_idx; i++) {
            vis_pts[i].is_day = (pts[i].timestamp < mid_time) ? is_day_a : is_day_b;
        }
    }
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
void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, VisData& out_vis_data)
{
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = out_vis_data.segments[segment_idx].points;

        for (size_t i = 0; i < pts.size(); i++) {
            wxPoint2DDouble pt;

            // convert track points to screen coordinates
            GetDoubleCanvasPixLL(&vp, &pt, pts[i].lat, pts[i].lon);

            // init vis point with screen coords and default vals
            vis_pts[i].x = static_cast<float>(pt.m_x);
            vis_pts[i].y = static_cast<float>(pt.m_y);
            vis_pts[i].normal_x = 0.0f;
            vis_pts[i].normal_y = 0.0f;
        }

        if (!NeedsNormals(params)) continue;

        // calculate normals for shifted scalar lines, vectors and symbols
        for (size_t i = 0; i < vis_pts.size(); i++) {

            // get prev/next of curr; handle track edges by duping points
            const size_t prev_idx = (i > 0) ? (i - 1) : i;
            const size_t next_idx = ((i + 1) < vis_pts.size()) ? (i + 1) : i;

            // get normal and save it in vis point
            const wxPoint2DDouble normal = GetTrackNormal(vis_pts[prev_idx], vis_pts[i], vis_pts[next_idx]);
            vis_pts[i].normal_x = static_cast<float>(normal.m_x);
            vis_pts[i].normal_y = static_cast<float>(normal.m_y);
        }
    }
}

/* Selects points used for vector and symbol rendering. Checks for minimum spacing and filters overlaps.
   Mode depends on median screen spacing of samples: hide all, overlaps + spacing, or overlaps only.

    Takes:
    - `float obj_scale`

    Updates:
    - `is_selected` for each sample
*/
void PrepareSelection(const VisParams& params, float obj_scale, VisData& out_vis_data)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const bool use_symbol = params.GetSymbolCount() == 1;

    const double spacing = VIS_SELECTION_BASE_SPACING * obj_scale;
    const double overlap = VIS_SELECTION_BASE_OVERLAP * obj_scale;

    // pick mode by how dense samples are on screen; one icon per too many samples is not representative
    const double median_spacing = GetMedianSampleSpacing(out_vis_data);
    const bool hide_selection = median_spacing < (VIS_SELECTION_HIDE_SPACING * obj_scale);
    const bool filter_spacing = median_spacing < (VIS_SELECTION_FULL_SPACING * obj_scale);

    // selected points in selection order; last one is the previous selected point
    std::vector<const VisPoint*> shown_pts;

    // reset and select samples as one sequence; spacing naturally handles segment boundaries
    for (auto& sample : out_vis_data.samples) {

        // reset previously selected samples
        sample.is_selected = false;

        if (hide_selection) continue;

        const bool has_vector_data = (use_vector) && (sample.vector_icon_idx >= 0);
        const bool has_symbol_data = (use_symbol) && (sample.symbol_icon_idx >= 0);

        if ((!has_vector_data) && (!has_symbol_data)) continue; // skip if no data (icons)

        const auto& pt = sample.index.GetPoint(out_vis_data);

        // filter direct overlaps between all selected points
        bool overlaps = false;
        for (const auto* shown_pt : shown_pts) {
            if (GetScreenDistance(*shown_pt, pt) >= overlap) continue;

            overlaps = true;
            break;
        }
        if (overlaps) continue;

        // checks for minimum spacing between selected points to avoid densification
        if ((filter_spacing) && (!shown_pts.empty())) {
            if (GetScreenDistance(*shown_pts.back(), pt) < spacing) continue;
        }

        shown_pts.push_back(&pt);
        sample.is_selected = true;
    }
}
