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

    // Resets and initializes visualization data after track replacement
    void ResetData(const Track& track);

    // Invalidates scalar dependent data after scalar selection or track changed
    void InvalidateScalar();

    // Invalidates vector dependent data after vector selection or track changed
    void InvalidateVector();

    // Invalidates viewport dependent data after viewport change
    void InvalidateViewport();

    // Invalidates data dependent on current chart scale level
    void InvalidateScaleLevel();

    // Returns whether chart scales belong to different visualization levels
    bool ScaleLevelChanged(float prev_scale, float curr_scale) const;

    // Renders track visualization using the active OpenGL context
    void RenderTrackGL(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

    // Renders track visualization using the provided device context
    void RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

private:
    void UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareScalarData(const Track& track, const VisParams& params);
    void PrepareVectorData(const Track& track, const VisParams& params);
    void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareScaleLevelData(const VisParams& params, float chart_scale);

    bool EnsureWindArrowTextures();
    bool EnsureWaveArrowTextures();
    bool EnsureCurrArrowTextures();
    bool EnsureVectorArrowTextures(VectorParam param);

    void RenderVectorsGL(VectorParam param, double track_half_width);
    void RenderVectorFallbackGL(VectorParam param, double track_half_width);
    void RenderVectorFallbackDC(wxDC& dc, VectorParam param, double track_half_width) const;

    void RenderLegendGL(const PlugIn_ViewPort& vp, const VisParams& params, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);
    void RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const VisParams& params, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);

    // Main vis data structure for rendering
    VisData m_vis_data;

    // Flag triggers for data preparation; each flag indicates which part of vis data is outdated
    bool m_is_scalar_valid = false;
    bool m_is_vector_valid = false;
    bool m_is_viewport_valid = false;
    bool m_is_scale_level_valid = false;

    // OpenGL texture containers & their load state flags
    std::vector<unsigned int> m_wind_arrow_textures;
    std::vector<unsigned int> m_wave_arrow_textures;
    std::vector<unsigned int> m_curr_arrow_textures;

    bool m_wind_arrow_load_failed = false;
    bool m_wave_arrow_load_failed = false;
    bool m_curr_arrow_load_failed = false;

    // OpenGL font renderer for legend
    TexFontPI m_gl_font;
};

#endif  // MR_VIS_H
