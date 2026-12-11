#ifndef MR_VIS_DATA_H
#define MR_VIS_DATA_H

#include "mr_types.h"

class PlugIn_ViewPort;

/* **************************************** */
/*                Lifecycle                 */
/* **************************************** */
void InitVisTrack(const Track& track, VisTrack& out_vis_track);

/* **************************************** */
/*             Data Preparation             */
/* **************************************** */
void PrepareScalarData(const Track& track, const Metrics& metrics, const Weather& weather, const VisParams& params, VisTrack& out_vis_track);
void PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params, VisTrack& out_vis_track);
void PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params, VisTrack& out_vis_track);
void PrepareDayNightData(const Track& track, VisTrack& out_vis_track);
void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, VisTrack& out_vis_track);
void PrepareSelection(const VisParams& params, float obj_scale, VisTrack& out_vis_track);

#endif // MR_VIS_DATA_H
