#ifndef MR_VIS_H
#define MR_VIS_H

#include "mr_types.h"
#include "TexFont.h"

#include <wx/bitmap.h>
#include <wx/gdicmn.h>

class PlugIn_ViewPort;
class wxDC;

class MrVis {
public:
    MrVis();
    ~MrVis();

    /* **************************************** */
    /*              Data Lifecycle              */
    /* **************************************** */
    void ResetData(const Track& track);

    void InvalidateScalar();
    void InvalidateVector();
    void InvalidateSymbol();
    void InvalidateViewport();
    void InvalidateSelection();
    void InvalidateTextures();
    void InvalidateBitmaps();

    bool ScaleLevelChanged(float prev_scale, float curr_scale) const;

    /* **************************************** */
    /*               Interaction                */
    /* **************************************** */
    std::optional<TrackPointIndex> HitTestPoint(const wxPoint& cursor, double gui_scale) const;
    bool SetHoveredPoint(const std::optional<TrackPointIndex>& point);

private:

    /* **************************************** */
    /*             Data Preparation             */
    /* **************************************** */
    void UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale);

    void PrepareScalarData(const Track& track, const VisParams& params);
    void PrepareVectorData(const Track& track, const VisParams& params);
    void PrepareSymbolData(const Track& track, const VisParams& params);
    void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareSelection(const VisParams& params, float chart_scale, float obj_scale);
    void PrepareTextures(float obj_scale);
    void PrepareBitmaps(float obj_scale);

    /* **************************************** */
    /*                Rendering                 */
    /* **************************************** */
    void RenderProgressGL(const Track& track, float gl_vis_width) const;
    void RenderProgressDC(wxDC& dc, const Track& track, int vis_width) const;

    void RenderHoveredPointGL(float obj_scale) const;
    void RenderHoveredPointDC(wxDC& dc, float obj_scale) const;

    void RenderScalarsGL(const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset, float gl_vis_width, float gl_und_width) const;
    void RenderScalarsDC(wxDC& dc, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset, int vis_width) const;

    void RenderVectorsGL(VectorParam param, double track_half_width, float obj_scale);
    void RenderVectorFallbackGL(VectorParam param, double track_half_width, float obj_scale);
    void RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, float obj_scale) const;

    void RenderSymbolGL(double track_half_width, double normal_sign, float obj_scale) const;
    void RenderSymbolDC(wxDC& dc, double track_half_width, double normal_sign, float obj_scale) const;

    void RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale);
    void RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals, double gui_scale);

public:

    /* **************************************** */
    /*              Main Renderers              */
    /* **************************************** */
    void RenderTrackGL(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale, double gui_scale);
    void RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale, double gui_scale);

private:
    // Main vis data structure for rendering
    VisData m_vis_data;

    // Current hover state
    std::optional<TrackPointIndex> m_hovered_point;

    // Flag triggers for data preparation; each flag indicates which part of vis data is outdated
    bool m_is_scalar_valid = false;
    bool m_is_vector_valid = false;
    bool m_is_symbol_valid = false;
    bool m_is_viewport_valid = false;
    bool m_is_selection_valid = false;

    // Backend resource validity
    bool m_are_textures_valid = false;
    bool m_are_bitmaps_valid = false;

    // OpenGL texture containers
    std::vector<unsigned int> m_wind_arrow_textures;
    std::vector<unsigned int> m_wave_arrow_textures;
    std::vector<unsigned int> m_curr_arrow_textures;
    std::vector<unsigned int> m_weather_code_textures;

    // Device Context bitmap containers
    std::vector<wxBitmap> m_weather_code_bitmaps;

    // OpenGL font renderer for legend
    TexFontPI m_gl_font;
};

#endif  // MR_VIS_H
