#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include <wx/geometry.h>

#include "ocpn_plugin.h"

#include "mr_img_engine.h"
#include "mr_noaa_solar.h"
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
    - `const VisTrack& vis_track` - vis data with prepared viewport

    Returns:
    - median distance in px or 0.0 when no sample pairs found
*/
double GetMedianSampleSpacing(const VisTrack& vis_track)
{
    const auto& samples = vis_track.samples;

    std::vector<double> distances;
    distances.reserve(samples.size());

    // measure on-screen distances between neighboring samples within segments
    for (size_t i = 1; i < samples.size(); i++) {
        const auto& prev_idx = samples[i - 1].index;
        const auto& curr_idx = samples[i].index;

        // skip if points belong to different segments
        if (prev_idx.segment_idx != curr_idx.segment_idx) continue;

        const auto& prev_pt = prev_idx.GetPoint(vis_track);
        const auto& curr_pt = curr_idx.GetPoint(vis_track);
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
    - `out_vis_track` with one vis point per track point and one sample per sampled point
*/
void InitVisTrack(const Track& track, VisTrack& out_vis_track)
{
    // reset first; old data is freed before new data is allocated
    out_vis_track = VisTrack();

    // prepare new segments based on track.segments
    out_vis_track.segments.resize(track.segments.size());
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        out_vis_track.segments[segment_idx].points.resize(pts.size());
    }

    // prepare new samples based on track.sampled_points
    out_vis_track.samples.resize(track.sampled_points.size());
    for (size_t sample_idx = 0; sample_idx < track.sampled_points.size(); sample_idx++) {
        out_vis_track.samples[sample_idx].index = track.sampled_points[sample_idx];
    }
}


/* **************************************** */
/*             Data Preparation             */
/* **************************************** */

/* Prepares scalar data for rendering.
   Weather scalars are interpolated between sampled points; metrics use every track point's own value.

    Takes:
    - `const Track& track`
    - `const Metrics& metrics`
    - `const Weather& weather`
    - `const VisParams& params`

    Updates:
    - `scalar_min_vals`, `scalar_max_vals` for each scalar; required for legend
    - `scalar_colors` for each track scalar and track point
    - `scalar_ranges` for each scalar
*/
void PrepareScalarData(const Track& track, const Metrics& metrics, const Weather& weather, const VisParams& params, VisTrack& out_vis_track)
{
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};
    const double nan = std::numeric_limits<double>::quiet_NaN();

    out_vis_track.scalar_min_vals = {nan, nan};
    out_vis_track.scalar_max_vals = {nan, nan};

    size_t sampled_end = 0;

    /* Loop over all track segments */
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& trk_pts = track.segments[segment_idx].points;
        const auto& met_pts = metrics.segments[segment_idx].points;
        auto& vis_seg = out_vis_track.segments[segment_idx];

        // find sample boundaries for this segment: [sampled_begin, sampled_end)
        const size_t sampled_begin = sampled_end;
        while ((sampled_end < track.sampled_points.size()) && (track.sampled_points[sampled_end].segment_idx == segment_idx)) {
            sampled_end++;
        }

        // reset scalar colors (set to white)
        for (auto& pt : vis_seg.points) {
            pt.scalar_colors = {COLOR_WHITE, COLOR_WHITE};
        }

        // reset scalar ranges
        for (auto& ranges : vis_seg.scalar_ranges) {
            ranges.clear();
        }

        /* Loop over both scalars; skip when NONE */
        for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
            const ScalarParam scalar = scalars[scalar_idx];

            if (scalar == ScalarParam::NONE) continue;

            std::vector<bool> edge_has_data(trk_pts.size() - 1, false);

            // helper to update scalar value range for legend
            const auto update_min_max = [&](double val) {
                double& min_val = out_vis_track.scalar_min_vals[scalar_idx];
                double& max_val = out_vis_track.scalar_max_vals[scalar_idx];

                if ((!std::isfinite(min_val)) || (val < min_val)) min_val = val;
                if ((!std::isfinite(max_val)) || (val > max_val)) max_val = val;
            };

            /* Metrics (per-point) */
            if (scalar == ScalarParam::BOAT_SPEED) { // only boat speed for now
                bool prev_val_ok = false;

                // iterate over all track points; each has its own value, no interpolation; update vis points and edges
                for (size_t pt_idx = 0; pt_idx < trk_pts.size(); pt_idx++) {
                    double val = 0.0;
                    const bool val_ok = TryGetScalarValue(nullptr, met_pts[pt_idx], scalar, val);

                    if (val_ok) {
                        update_min_max(val);
                        vis_seg.points[pt_idx].scalar_colors[scalar_idx] = GetScalarColor(scalar, val);
                    }

                    // mark edge with valid data when both neighbors are ok
                    if ((pt_idx > 0) && (prev_val_ok) && (val_ok)) {
                        edge_has_data[pt_idx - 1] = true;
                    }

                    prev_val_ok = val_ok;
                }
            }

            /* Metrics (per-point) + Weather (per-sample) */
            else if (scalar == ScalarParam::WIND_ANGLE) { // only wind angle for now

                // declare prev sample flag, value, direction & idx; updated on every sample
                bool prev_ok = false;
                size_t prev_idx = 0;
                double prev_val = 0.0;
                double prev_dir = 0.0;

                // iterate over sampled track points; get wind; interpolate between points; compare it with course of every point; update vis points and edges
                for (size_t sample_pos = sampled_begin; sample_pos < sampled_end; sample_pos++) {
                    const size_t next_idx = track.sampled_points[sample_pos].point_idx;

                    // get the next sampled wind
                    double next_val = 0.0;
                    double next_dir = 0.0;
                    const WeatherData* next_data = weather.Find(trk_pts[next_idx]);
                    const bool next_ok = TryGetVectorValue(next_data, VectorParam::WIND, next_val, next_dir);

                    // update vis point and edge when both neighboring samples have wind
                    if ((prev_ok) && (next_ok)) {
                        for (size_t curr_idx = prev_idx; curr_idx <= next_idx; curr_idx++) {
                            // interpolate wind direction, get vis point value
                            const double frac = GetTrackPointFraction(trk_pts, prev_idx, next_idx, curr_idx);
                            const double wind_dir = InterpolateVector(prev_val, prev_dir, next_val, next_dir, frac).second;
                            const double vis_val = std::fabs(GetWindAngle(wind_dir, met_pts[curr_idx].course));

                            update_min_max(vis_val);

                            // set vis point color
                            vis_seg.points[curr_idx].scalar_colors[scalar_idx] = GetScalarColor(scalar, vis_val);
                        }

                        // mark every track edge with valid data
                        for (size_t curr_idx = prev_idx; curr_idx < next_idx; curr_idx++) {
                            edge_has_data[curr_idx] = true;
                        }
                    }

                    prev_ok = next_ok;
                    prev_idx = next_idx;
                    prev_val = next_val;
                    prev_dir = next_dir;
                }
            }

            /* Weather (per-sample) */
            else {

                // declare prev sample flag, value & idx; updated on every sample
                bool prev_ok = false;
                size_t prev_idx = 0;
                double prev_val = 0.0;

                // iterate over sampled track points; get scalar value; interpolate between points; update vis points and edges
                for (size_t sample_pos = sampled_begin; sample_pos < sampled_end; sample_pos++) {
                    const size_t next_idx = track.sampled_points[sample_pos].point_idx;

                    // get the next sampled value
                    double next_val = 0.0;
                    const WeatherData* next_data = weather.Find(trk_pts[next_idx]);
                    const bool next_ok = TryGetScalarValue(next_data, met_pts[next_idx], scalar, next_val);

                    if (next_ok) update_min_max(next_val);

                    // update vis point and edge when both neighboring samples have valid values
                    if ((prev_ok) && (next_ok)) {
                        for (size_t curr_idx = prev_idx; curr_idx <= next_idx; curr_idx++) {
                            // interpolate scalar value, get vis point value
                            const double frac = GetTrackPointFraction(trk_pts, prev_idx, next_idx, curr_idx);
                            const double vis_val = InterpolateLinear(prev_val, next_val, frac);

                            // set vis point color
                            vis_seg.points[curr_idx].scalar_colors[scalar_idx] = GetScalarColor(scalar, vis_val);
                        }

                        // mark every track edge with valid data
                        for (size_t curr_idx = prev_idx; curr_idx < next_idx; curr_idx++) {
                            edge_has_data[curr_idx] = true;
                        }
                    }

                    prev_ok = next_ok;
                    prev_idx = next_idx;
                    prev_val = next_val;
                }
            }

            size_t first_idx = 0;
            bool has_data = edge_has_data[0];

            // set vis ranges based on created edges for data availability
            for (size_t i = 1; i < edge_has_data.size(); i++) {
                if (edge_has_data[i] == has_data) continue;

                vis_seg.scalar_ranges[scalar_idx].push_back({first_idx, i, has_data});
                first_idx = i;
                has_data = edge_has_data[i];
            }

            vis_seg.scalar_ranges[scalar_idx].push_back({first_idx, trk_pts.size() - 1, has_data});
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
void PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params, VisTrack& out_vis_track)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (auto& sample : out_vis_track.samples) {
        sample.vector_dir = nan;
        sample.vector_icon_idx = -1;

        if (!use_vector) continue;

        const auto& pt = sample.index.GetPoint(track);
        const WeatherData* data = weather.Find(pt);

        double val = 0.0;
        double dir = 0.0;

        // try get vector val & dir, then get icon idx and save to sample
        if (!TryGetVectorValue(data, params.vector, val, dir)) continue;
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
void PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params, VisTrack& out_vis_track)
{
    const bool use_weather_code = params.GetSymbolCount() == 1;

    for (auto& sample : out_vis_track.samples) {
        sample.symbol_icon_idx = -1;

        if (!use_weather_code) continue;

        const auto& pt = sample.index.GetPoint(track);
        const WeatherData* data = weather.Find(pt);
        if (!data) continue;

        MrImgEngine::TryGetWeatherCodeIconIndex(data->weather_code, IsDaytime(pt.lat, pt.lon, pt.timestamp), sample.symbol_icon_idx);
    }
}

/* Prepares day/night state for rendering by calculating solar position for each track point.

    Takes:
    - `const Track& track`

    Updates:
    - `is_day` for each track point
*/
void PrepareDayNightData(const Track& track, VisTrack& out_vis_track)
{
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {

        // get track points and vis points references for current segment
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = out_vis_track.segments[segment_idx].points;

        // calculate day/night for each track point; save to vis point
        for (size_t i = 0; i < pts.size(); i++) {
            const auto& pt = pts[i];
            vis_pts[i].is_day = IsDaytime(pt.lat, pt.lon, pt.timestamp);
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
void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, VisTrack& out_vis_track)
{
    for (size_t segment_idx = 0; segment_idx < track.segments.size(); segment_idx++) {
        const auto& pts = track.segments[segment_idx].points;
        auto& vis_pts = out_vis_track.segments[segment_idx].points;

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
void PrepareSelection(const VisParams& params, float obj_scale, VisTrack& out_vis_track)
{
    const bool use_vector = params.GetVectorCount() == 1;
    const bool use_symbol = params.GetSymbolCount() == 1;

    const double spacing = VIS_SELECTION_BASE_SPACING * obj_scale;
    const double overlap = VIS_SELECTION_BASE_OVERLAP * obj_scale;

    // pick mode by how dense samples are on screen; one icon per too many samples is not representative
    const double median_spacing = GetMedianSampleSpacing(out_vis_track);
    const bool hide_selection = median_spacing < (VIS_SELECTION_HIDE_SPACING * obj_scale);
    const bool filter_spacing = median_spacing < (VIS_SELECTION_FULL_SPACING * obj_scale);

    // selected points in selection order; last one is the previous selected point
    std::vector<const VisPoint*> shown_pts;

    // reset and select samples as one sequence; spacing naturally handles segment boundaries
    for (auto& sample : out_vis_track.samples) {

        // reset previously selected samples
        sample.is_selected = false;

        if (hide_selection) continue;

        const bool has_vector_data = (use_vector) && (sample.vector_icon_idx >= 0);
        const bool has_symbol_data = (use_symbol) && (sample.symbol_icon_idx >= 0);

        if ((!has_vector_data) && (!has_symbol_data)) continue; // skip if no data (icons)

        const auto& pt = sample.index.GetPoint(out_vis_track);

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
