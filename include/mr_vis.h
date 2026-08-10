#ifndef MR_VIS_H
#define MR_VIS_H

#include "mr_types.h"
#include "TexFont.h"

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
    void InvalidateViewport();
    void InvalidateSymbolSelection();
    void InvalidateSymbolTextures();

    bool ScaleLevelChanged(float prev_scale, float curr_scale) const;

private:

    /* **************************************** */
    /*             Data Preparation             */
    /* **************************************** */
    void UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, float obj_scale);

    void PrepareScalarData(const Track& track, const VisParams& params);
    void PrepareVectorData(const Track& track, const VisParams& params);
    void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareSymbolSelection(const VisParams& params, float chart_scale, float obj_scale);
    void PrepareSymbolTextures(float obj_scale);

    /* **************************************** */
    /*                Rendering                 */
    /* **************************************** */
    void RenderProgressGL(const Track& track, float gl_vis_width) const;
    void RenderProgressDC(wxDC& dc, const Track& track, int vis_width) const;

    void RenderScalarsGL(const std::array<ScalarParam, 2>& scalars, size_t scalar_count, float scalar_offset, float gl_vis_width, float gl_und_width) const;
    void RenderScalarsDC(wxDC& dc, const std::array<ScalarParam, 2>& scalars, size_t scalar_count, double scalar_offset, int vis_width) const;

    void RenderVectorsGL(VectorParam param, double track_half_width, float obj_scale);
    void RenderVectorFallbackGL(VectorParam param, double track_half_width, float obj_scale);
    void RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width, float obj_scale) const;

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

    // Flag triggers for data preparation; each flag indicates which part of vis data is outdated
    bool m_is_scalar_valid = false;
    bool m_is_vector_valid = false;
    bool m_is_viewport_valid = false;
    bool m_is_symbol_selection_valid = false;
    bool m_are_symbol_textures_valid = false;

    // OpenGL texture containers
    std::vector<unsigned int> m_wind_arrow_textures;
    std::vector<unsigned int> m_wave_arrow_textures;
    std::vector<unsigned int> m_curr_arrow_textures;

    // OpenGL font renderer for legend
    TexFontPI m_gl_font;
};

#endif  // MR_VIS_H
