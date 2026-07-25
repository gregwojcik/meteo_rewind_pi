#ifndef MR_VIS_H
#define MR_VIS_H

#include "mr_types.h"

class PlugIn_ViewPort;
class wxDC;

class MrVis {
public:
    // Renders track visualization using the active OpenGL context
    void RenderTrackGL(PlugIn_ViewPort& vp, const Track& track, const VisParams& params);

    // Renders track visualization using the provided device context
    void RenderTrackDC(wxDC& dc, PlugIn_ViewPort& vp, const Track& track, const VisParams& params);
};

#endif  // MR_VIS_H
