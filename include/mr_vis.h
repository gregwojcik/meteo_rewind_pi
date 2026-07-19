#ifndef MR_VIS_H
#define MR_VIS_H

#include "mr_types.h"

class PlugIn_ViewPort;
class wxDC;

// Renders track visualization using the active OpenGL context
void RenderTrackGL(const Track& track, const VisParams& params, PlugIn_ViewPort& vp);

// Renders track visualization using the provided device context
void RenderTrackDC(wxDC& dc, const Track& track, const VisParams& params, PlugIn_ViewPort& vp);

#endif  // MR_VIS_H
