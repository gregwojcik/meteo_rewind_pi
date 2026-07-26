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

private:
    void RenderLegendGL(const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);
    void RenderLegendDC(wxDC& dc, const PlugIn_ViewPort& vp, const std::array<ScalarParam, 2>& scalars, const std::array<double, 2>& track_min_vals, const std::array<double, 2>& track_max_vals);

    TexFontPI m_gl_font;
};

#endif  // MR_VIS_H
