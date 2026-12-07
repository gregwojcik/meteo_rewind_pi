#ifndef MR_VIS_DATA_H
#define MR_VIS_DATA_H

#include "mr_types.h"

class PlugIn_ViewPort;

/* **************************************** */
/*                Lifecycle                 */
/* **************************************** */
void InitVisData(const Track& track, VisData& out_vis_data);

/* **************************************** */
/*             Data Preparation             */
/* **************************************** */
void PrepareScalarData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data);
void PrepareVectorData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data);
void PrepareSymbolData(const Track& track, const Weather& weather, const VisParams& params, VisData& out_vis_data);
void PrepareDayNightData(const Track& track, const Weather& weather, VisData& out_vis_data);
void PrepareViewportData(PlugIn_ViewPort& vp, const Track& track, const VisParams& params, VisData& out_vis_data);
void PrepareSelection(const VisParams& params, float obj_scale, VisData& out_vis_data);

#endif // MR_VIS_DATA_H
