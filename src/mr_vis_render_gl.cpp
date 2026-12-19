#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <wx/colour.h>
#include <wx/font.h>
#include <wx/geometry.h>
#include <wx/settings.h>
#include <wx/string.h>

#include "ocpn_plugin.h"

#include "mr_globals.h"
#include "mr_noaa_solar.h"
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
/*            Geometry & Textures           */
/* **************************************** */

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

// GL line width clamp; disabled while line + underlay (10 px) fit common driver limits; restore or replace when GL track drawing changes (line strip limit)
// /* Returns GL track line width; clamped so line with underlay fits the driver's max smooth line and point width. */
// GLfloat GetGLVisWidth()
// {
//     GLfloat line_range[2] = {1.0, 1.0};
//     GLfloat point_range[2] = {1.0, 1.0};
//
//     // get the maximum supported line and point widths from OpenGL
//     glGetFloatv(GL_SMOOTH_LINE_WIDTH_RANGE, line_range);
//     if (glGetError() != GL_NO_ERROR) {
//         glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, line_range);
//     }
//
//     glGetFloatv(GL_SMOOTH_POINT_SIZE_RANGE, point_range);
//     if (glGetError() != GL_NO_ERROR) {
//         glGetFloatv(GL_ALIASED_POINT_SIZE_RANGE, point_range);
//     }
//
//     // get max widths for line and point
//     const GLfloat max_line_width = (line_range[1] >= 1.0f) ? line_range[1] : 1.0f;
//     const GLfloat max_point_size = (point_range[1] >= 1.0f) ? point_range[1] : 1.0f;
//
//     // get max width; this is for track line + underlay
//     const GLfloat max_width = (max_line_width < max_point_size) ? max_line_width : max_point_size;
//
//     // get max inner width; this is for the track line only
//     const GLfloat max_inner_width = max_width - (VIS_LINE_BORDER_WIDTH * 2);
//
//     // set line width to the supported max if exceeded; underlay is always line + underlay width
//     GLfloat vis_width = static_cast<GLfloat>(VIS_LINE_WIDTH);
//     vis_width = std::min(vis_width, max_inner_width);
//     vis_width = std::max(vis_width, 1.0f);
//
//     // wxLogMessage("GL primitives size: line_range[1] %f, point_range[1] %f, max_width %f, vis_width %f, und_width %f", line_range[1], point_range[1], max_width, vis_width, vis_width + (VIS_LINE_BORDER_WIDTH * 2));
//
//     return vis_width;
// }

} // namespace


/* **************************************** */
/*                Rendering                 */
/* **************************************** */

void MrVisEngine::RenderProgressGL(const Track& track, const Weather& weather) const
{
    glLineWidth(static_cast<GLfloat>(VIS_LINE_WIDTH));
    glPointSize(static_cast<GLfloat>(VIS_LINE_WIDTH));

    // no scalars: base track -> fetch progress points
    SetGLColor(COLOR_BASE);

    /* Track Base */
    for (const auto& seg : m_vis_track.segments) {

        // draw track lines (base shape)
        glBegin(GL_LINE_STRIP);
        for (const auto& pt : seg.points) {
            glVertex2f(pt.x, pt.y);
        }
        glEnd();

        // draw track points (rounded ends)
        glBegin(GL_POINTS);
        for (const auto& pt : seg.points) {
            glVertex2f(pt.x, pt.y);
        }
        glEnd();
    }

    /* Progress Points */
    glBegin(GL_POINTS);
    for (const auto& sample : m_vis_track.samples) {
        const auto& pt = sample.index.GetPoint(track);
        const auto& vis_pt = sample.index.GetPoint(m_vis_track);
        const bool has_weather = (weather.Find(pt) != nullptr);

        SetGLColor(has_weather ? COLOR_GREEN : COLOR_RED);
        glVertex2f(vis_pt.x, vis_pt.y);
    }

    glEnd();
}

/* Renders the hovered track point above the track in OpenGL. */
void MrVisEngine::RenderHoveredPointGL(float obj_scale) const
{
    if (!m_hovered_point.has_value()) return;

    const auto& pt = m_hovered_point.value().GetPoint(m_vis_track);
    const GLfloat center_size = static_cast<GLfloat>(VIS_HOVER_CENTER_WIDTH * obj_scale);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_HOVER_BORDER_WIDTH * 2 * obj_scale);

    const auto draw_point = [&](GLfloat size, const VisColor& color) {
        glPointSize(size);
        SetGLColor(color);

        glBegin(GL_POINTS);
        glVertex2f(pt.x, pt.y);
        glEnd();
    };

    glEnable(GL_POINT_SMOOTH);
    draw_point(border_size, COLOR_WHITE);
    draw_point(center_size, COLOR_RED);
}

void MrVisEngine::DrawTrackMarkersGL(const Track& track, float track_width) const
{
    const auto marker_idxs = GetTrackMarkerIndices(track);
    const auto& first_pt = marker_idxs[0].GetPoint(m_vis_track);
    const auto& last_pt = marker_idxs[1].GetPoint(m_vis_track);

    const GLfloat center_size = track_width + static_cast<GLfloat>(VIS_MARKER_CENTER_WIDTH);
    const GLfloat border_size = center_size + static_cast<GLfloat>(VIS_MARKER_BORDER_WIDTH * 2);

    const auto draw_marker_point = [](const VisPoint& pt, GLfloat size, const VisColor& color) {
        glPointSize(size);
        SetGLColor(color);

        glBegin(GL_POINTS);
        glVertex2f(pt.x, pt.y);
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

void MrVisEngine::RenderScalarsGL(const Metrics& metrics, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset) const
{
    const bool settings_draw_day_night = m_settings.GetDrawDayNight();

    /* Track segments */
    for (size_t seg_idx = 0; seg_idx < m_vis_track.segments.size(); seg_idx++) {

        const auto& vis_seg = m_vis_track.segments[seg_idx];
        const auto& met_pts = metrics.segments[seg_idx].points;

        // draw prepared range; use stored scalar colors for the gradient, day/night colors (if enabled) or black for the underlay
        const auto draw_range = [&](const VisRange& range, GLenum primitive, size_t scalar_idx, bool is_gradient) {
            glBegin(primitive);

            for (size_t i = range.first_idx; i <= range.last_idx; i++) {
                const auto& pt = vis_seg.points[i];

                const VisColor underlay_col = (settings_draw_day_night)
                                                ? GetDayNightColor(IsDaytime(met_pts[i].sun_elevation))
                                                : COLOR_BLACK;
                const VisColor col = (is_gradient)
                                       ? pt.scalar_colors[scalar_idx]
                                       : underlay_col;
                SetGLColor(col);

                const GLfloat offset = (scalar_idx == 0) ? scalar_offset : -scalar_offset;
                glVertex2f(pt.x + (pt.normal_x * offset), pt.y + (pt.normal_y * offset));
            }

            glEnd();
        };

        const auto draw_center_line = [&]() {
            glLineWidth(static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH));
            glPointSize(static_cast<GLfloat>(VIS_LINE_CENTER_WIDTH));
            SetGLColor(COLOR_BLACK);

            glBegin(GL_LINE_STRIP);
            for (const auto& pt : vis_seg.points) {
                glVertex2f(pt.x, pt.y);
            }
            glEnd();

            glBegin(GL_POINTS);
            for (const auto& pt : vis_seg.points) {
                glVertex2f(pt.x, pt.y);
            }
            glEnd();
        };

        const auto draw_underlay = [&]() {
            glLineWidth(static_cast<GLfloat>(VIS_LINE_UNDERLAY_WIDTH));
            glPointSize(static_cast<GLfloat>(VIS_LINE_UNDERLAY_WIDTH));

            glShadeModel(GL_FLAT); // keep sharp edges for underlay

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

                for (const auto& range : vis_seg.scalar_ranges[scalar_idx]) {
                    if (!range.has_data) continue;

                    draw_range(range, GL_LINE_STRIP, scalar_idx, false);
                    draw_range(range, GL_POINTS, scalar_idx, false);
                }
            }

            glShadeModel(GL_SMOOTH); // restore smooth for gradient
        };

        const auto draw_gradient = [&]() {
            glLineWidth(static_cast<GLfloat>(VIS_LINE_WIDTH));
            glPointSize(static_cast<GLfloat>(VIS_LINE_WIDTH));

            for (size_t scalar_idx = 0; scalar_idx < scalars.size(); scalar_idx++) {
                if (scalars[scalar_idx] == ScalarParam::NONE) continue;

                for (const auto& range : vis_seg.scalar_ranges[scalar_idx]) {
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

/* Selects the vector renderer for the active parameter.

Takes:
   - `textures` - selected vector arrow textures
   - `VectorParam param`
   - `double track_half_width`
   - `float obj_scale`

 Uses vector arrow textures when available; otherwise uses the triangle fallback.
*/
void MrVisEngine::RenderVectorsGL(VectorParam param, const std::vector<unsigned int>& textures, double track_half_width, double rotation, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    if (textures.empty()) {
        RenderVectorFallbackGL(param, track_half_width, rotation, obj_scale);
        return;
    }

    glEnable(GL_TEXTURE_2D);
    SetGLColor(COLOR_BLACK);

    // draw textures for each selected sample
    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.vector_icon_idx < 0)) continue;

        const size_t arrow_idx = static_cast<size_t>(sample.vector_icon_idx);
        if (arrow_idx >= textures.size()) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const double dir = GetVectorDrawDirection(param, sample.vector_dir, rotation);
        const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, dir, 1.0, obj_scale);

        DrawTextureGL(textures[arrow_idx], corners);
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
void MrVisEngine::RenderVectorFallbackGL(VectorParam param, double track_half_width, double rotation, float obj_scale) const
{
    if (param == VectorParam::NONE) return;

    SetGLColor(COLOR_BLACK);
    glBegin(GL_TRIANGLES);

    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.vector_icon_idx < 0)) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const double dir = GetVectorDrawDirection(param, sample.vector_dir, rotation);
        const auto arrow = GetArrowCorners(pt, dir, track_half_width, obj_scale);

        for (const auto& arrow_pt : arrow) {
            glVertex2f(static_cast<GLfloat>(arrow_pt.m_x), static_cast<GLfloat>(arrow_pt.m_y));
        }
    }

    glEnd();
}

/* Renders weather code textures in OpenGL. */
void MrVisEngine::RenderSymbolGL(const std::vector<unsigned int>& textures, double track_half_width, double normal_sign, float obj_scale) const
{
    if (textures.empty()) return;

    glEnable(GL_TEXTURE_2D);
    SetGLColor(COLOR_BLACK);

    for (const auto& sample : m_vis_track.samples) {
        if ((!sample.is_selected) || (sample.symbol_icon_idx < 0)) continue;

        const size_t icon_idx = static_cast<size_t>(sample.symbol_icon_idx);
        if (icon_idx >= textures.size()) continue;

        const auto& pt = sample.index.GetPoint(m_vis_track);
        const auto corners = GetTextureCorners(pt, track_half_width, VIS_ICON_SIZE, 0.0, normal_sign, obj_scale);
        DrawTextureGL(textures[icon_idx], corners);
    }

    glDisable(GL_TEXTURE_2D);
}

/* Renderer for the legend in GL; called in RenderTrackGL; draws legend for each selected scalar param
 * For each scalar, draws title, gradient bar, min/max labels; if no data, draws "NO DATA" label; gradient is drawn in range of min/max and uses real scale; uses TexFontPI to draw text
 */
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
