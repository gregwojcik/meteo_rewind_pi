#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

#include <wx/bitmap.h>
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
#include "mr_noaa_solar.h"
#include "mr_settings.h"
#include "mr_utils.h"
#include "mr_vis_engine.h"
#include "mr_vis_utils.h"

namespace {

/* **************************************** */
/*              Render Setup                */
/* **************************************** */

wxPen CreateVisPen(const wxColour& color, int width)
{
    wxPen pen(color, width);
    pen.SetCap(wxCAP_ROUND);
    pen.SetJoin(wxJOIN_ROUND);

    return pen;
}

} // namespace


/* **************************************** */
/*                Rendering                 */
/* **************************************** */

void MrVisEngine::RenderProgressDC(wxDC& dc, const Track& track, const Weather& weather) const
{
    // no scalars: base track -> fetch progress points
    dc.SetPen(CreateVisPen(SetWxColour(COLOR_BASE), VIS_LINE_WIDTH));

    /* Track Base */
    for (const auto& seg : m_vis_track.segments) {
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

    for (const auto& sample : m_vis_track.samples) {
        const auto& pt = sample.index.GetPoint(track);
        const auto& vis_pt = sample.index.GetPoint(m_vis_track);
        const bool has_weather = (weather.Find(pt) != nullptr);

        dc.SetPen(has_weather ? pen_g : pen_r);
        dc.SetBrush(has_weather ? brush_g : brush_r);

        dc.DrawCircle(wxPoint(static_cast<int>(std::lround(vis_pt.x)), static_cast<int>(std::lround(vis_pt.y))), VIS_LINE_WIDTH / 2);
    }
}

/* Renders the hovered track point above the track in the device context. */
void MrVisEngine::RenderHoveredPointDC(wxDC& dc, float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& pt = m_hovered_point.value().GetPoint(m_vis_track);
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

void MrVisEngine::DrawTrackMarkersDC(wxDC& dc, const Track& track, int track_width) const
{
    const auto marker_idxs = GetTrackMarkerIndices(track);
    const auto& first_pt = marker_idxs[0].GetPoint(m_vis_track);
    const auto& last_pt = marker_idxs[1].GetPoint(m_vis_track);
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

void MrVisEngine::RenderScalarsDC(wxDC& dc, const Metrics& metrics, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset) const
{
    const bool settings_draw_day_night = m_settings.GetDrawDayNight();

    /* Track segments */
    for (size_t seg_idx = 0; seg_idx < m_vis_track.segments.size(); seg_idx++) {

        const auto& vis_seg = m_vis_track.segments[seg_idx];
        const auto& met_pts = metrics.segments[seg_idx].points;

        // get the point shifted to the selected scalar side
        const auto get_offset_pt = [&](const VisPoint& pt, size_t scalar_idx) {
            const double offset = (scalar_idx == 0) ? scalar_offset : -scalar_offset;

            return wxPoint(
                static_cast<int>(std::lround(pt.x + (pt.normal_x * offset))),
                static_cast<int>(std::lround(pt.y + (pt.normal_y * offset))));
        };

        const auto draw_center_line = [&]() {
            dc.SetPen(CreateVisPen(SetWxColour(COLOR_BLACK), VIS_LINE_CENTER_WIDTH));

            for (size_t i = 0; i + 1 < vis_seg.points.size(); i++) {
                const auto& p0 = vis_seg.points[i];
                const auto& p1 = vis_seg.points[i + 1];

                dc.DrawLine(
                    static_cast<int>(std::lround(p0.x)),
                    static_cast<int>(std::lround(p0.y)),
                    static_cast<int>(std::lround(p1.x)),
                    static_cast<int>(std::lround(p1.y)));
            }
        };

        const auto draw_underlay = [&]() {
            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

                for (const auto& range : vis_seg.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    for (size_t i = range.first_idx; i < range.last_idx; i++) {
                        const wxPoint p0 = get_offset_pt(vis_seg.points[i], scalar_idx);
                        const wxPoint p1 = get_offset_pt(vis_seg.points[i + 1], scalar_idx);

                        const auto col = (settings_draw_day_night)
                                           ? GetDayNightColor(IsDaytime(met_pts[i + 1].sun_elevation))
                                           : COLOR_BLACK;

                        dc.SetPen(CreateVisPen(SetWxColour(col), VIS_LINE_UNDERLAY_WIDTH));
                        dc.DrawLine(p0, p1);
                    }
                }
            }
        };

        const auto draw_gradient = [&]() {
            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

                for (const auto& range : vis_seg.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    for (size_t i = range.first_idx; i < range.last_idx; i++) {
                        const auto& p0 = vis_seg.points[i];
                        const auto& p1 = vis_seg.points[i + 1];
                        const auto& col = p0.scalar_colors[scalar_idx];

                        const wxPoint offset_p0 = get_offset_pt(p0, scalar_idx);
                        const wxPoint offset_p1 = get_offset_pt(p1, scalar_idx);

                        dc.SetPen(CreateVisPen(SetWxColour(col), VIS_LINE_WIDTH));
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

/* Renders vector bitmaps in device context; falls back to triangles when unavailable. */
void MrVisEngine::RenderVectorsDC(wxDC& dc, VectorParam param, const std::vector<wxBitmap>& bitmaps, double track_half_width, double rotation, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    if (bitmaps.empty()) {
        RenderVectorFallbackDC(dc, param, track_half_width, rotation, obj_scale);
        return;
    }

    // create graphics context from dc for bitmap rotation
    const std::unique_ptr<wxGraphicsContext> graphics(wxGraphicsContext::CreateFromUnknownDC(dc));
    if (!graphics) {
        RenderVectorFallbackDC(dc, param, track_half_width, rotation, obj_scale);
        return;
    }

    // draw bitmaps for each selected sample
    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.vector_icon_idx < 0)) continue;

        const size_t arrow_idx = static_cast<size_t>(sample.vector_icon_idx);
        if (arrow_idx >= bitmaps.size()) continue;

        const auto& bitmap = bitmaps[arrow_idx];
        if (!bitmap.IsOk()) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const double dir = GetVectorDrawDirection(param, sample.vector_dir, rotation);
        const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, dir, 1.0, obj_scale);
        const double center_x = (corners[0].m_x + corners[2].m_x) / 2.0;
        const double center_y = (corners[0].m_y + corners[2].m_y) / 2.0;

        graphics->PushState();
        graphics->Translate(center_x, center_y);
        graphics->Rotate(dir * DEG_TO_RAD);
        graphics->DrawBitmap(bitmap, -bitmap.GetWidth() / 2.0, -bitmap.GetHeight() / 2.0, bitmap.GetWidth(), bitmap.GetHeight());
        graphics->PopState();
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
void MrVisEngine::RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, double rotation, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    dc.SetPen(wxPen(SetWxColour(COLOR_BLACK)));
    dc.SetBrush(wxBrush(SetWxColour(COLOR_BLACK)));

    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.vector_icon_idx < 0)) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const double dir = GetVectorDrawDirection(param, sample.vector_dir, rotation);
        const auto arrow = GetArrowCorners(pt, dir, track_half_width, obj_scale);
        const wxPoint draw_pts[] = {
            wxPoint(static_cast<int>(std::lround(arrow[0].m_x)), static_cast<int>(std::lround(arrow[0].m_y))),
            wxPoint(static_cast<int>(std::lround(arrow[1].m_x)), static_cast<int>(std::lround(arrow[1].m_y))),
            wxPoint(static_cast<int>(std::lround(arrow[2].m_x)), static_cast<int>(std::lround(arrow[2].m_y)))};

        dc.DrawPolygon(3, draw_pts);
    }
}

/* Renders weather code bitmaps in device context. */
void MrVisEngine::RenderSymbolDC(wxDC& dc, const std::vector<wxBitmap>& bitmaps, double track_half_width, double normal_sign, float obj_scale) const
{
    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.symbol_icon_idx < 0)) continue;

        const size_t icon_idx = static_cast<size_t>(sample.symbol_icon_idx);
        if (icon_idx >= bitmaps.size()) continue;

        const auto& bitmap = bitmaps[icon_idx];
        if (!bitmap.IsOk()) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);

        dc.DrawBitmap(bitmap, static_cast<int>(std::lround(corners[0].m_x)), static_cast<int>(std::lround(corners[0].m_y)), true);
    }
}

/* Renderer for the legend in DC; called in RenderTrackDC; draws legend for each selected scalar param
 * For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale
 */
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
