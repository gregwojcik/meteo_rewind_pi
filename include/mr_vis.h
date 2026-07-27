#ifndef MR_VIS_H
#define MR_VIS_H

#include "mr_types.h"
#include "TexFont.h"

class PlugIn_ViewPort;
class wxDC;

class MrVis {
public:
    // Renders track visualization using the active OpenGL context
    void RenderTrackGL(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

    // Renders track visualization using the provided device context
    void RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

    // Resets and initializes visualization data after track replacement
    void ResetData(const Track& track);

    // Invalidates scalar dependent data after scalar selection or track changed
    void InvalidateScalar();

    // Invalidates vector dependent data after vector selection or track changed
    void InvalidateVector();

    // Invalidates viewport dependent data after viewport change
    void InvalidateViewport();

private:
    void UpdateVisData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
    void PrepareScalarData(const Track& track, const VisParams& params);
    void PrepareVectorData(const Track& track, const VisParams& params);
    void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

    void RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);
    void RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);

    VisData m_vis_data;

    bool m_is_scalar_valid = false;
    bool m_is_vector_valid = false;
    bool m_is_viewport_valid = false;

    TexFontPI m_gl_font;
};

#endif  // MR_VIS_H
