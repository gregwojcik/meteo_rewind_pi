#ifndef MR_VIS_UTILS_H
#define MR_VIS_UTILS_H

#include "mr_types.h"

class MrSettings;

/* Colors */
VisColor GetScalarColor(ScalarParam param, double value);
VisColor GetFetchProgressColor(const TrackPoint& pt);

/* Values */
bool TryGetScalarValue(const TrackPoint& pt, ScalarParam param, double& out_val);
bool TryGetVectorValue(const TrackPoint& pt, VectorParam param, double& out_val, double& out_dir);

double ConvertScalarValue(ScalarParam param, double value, const MrSettings& settings);
double ConvertVectorValue(VectorParam param, double value, const MrSettings& settings);

wxString GetScalarLabel(ScalarParam param);
wxString GetVectorLabel(VectorParam param);

wxString GetScalarUnitLabel(ScalarParam param, const MrSettings& settings);
wxString GetVectorUnitLabel(VectorParam param, const MrSettings& settings);

/* Helpers */
double GetTrackPointFraction(const std::vector<TrackPoint>& points, size_t first_idx, size_t last_idx, size_t point_idx);
double GetVectorDrawDirection(VectorParam param, double direction);

/* Chart Scale */
size_t GetChartScaleLevel(float chart_scale);

/* Legend */
wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count, const MrSettings& settings);
wxString GetLegendLabel(double value);

#endif // MR_VIS_UTILS_H
