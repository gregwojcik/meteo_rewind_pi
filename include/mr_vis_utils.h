#ifndef MR_VIS_UTILS_H
#define MR_VIS_UTILS_H

#include <wx/colour.h>

#include "mr_types.h"

class MrSettings;

/* Colors */
constexpr VisColor COLOR_BASE = {64, 64, 64, 255};
constexpr VisColor COLOR_WHITE = {255, 255, 255, 255};
constexpr VisColor COLOR_BLACK = {0, 0, 0, 255};
constexpr VisColor COLOR_GREEN = {0, 255, 0, 255};
constexpr VisColor COLOR_RED = {255, 0, 0, 255};

VisColor GetScalarColor(ScalarParam param, double value);

wxColour SetWxColour(const VisColor& color);
void SetGLColor(const VisColor& color);

/* Values */
bool TryGetScalarValue(const WeatherData& data, ScalarParam param, double& out_val);
bool TryGetVectorValue(const WeatherData& data, VectorParam param, double& out_val, double& out_dir);

double ConvertScalarValue(ScalarParam param, double value, const MrSettings& settings);
double ConvertVectorValue(VectorParam param, double value, const MrSettings& settings);

wxString GetScalarLabel(ScalarParam param);
wxString GetVectorLabel(VectorParam param);

wxString GetScalarUnitLabel(ScalarParam param, const MrSettings& settings);
wxString GetVectorUnitLabel(VectorParam param, const MrSettings& settings);

/* Helpers */
double GetTrackPointFraction(const std::vector<Point>& points, size_t first_idx, size_t last_idx, size_t point_idx);
double GetVectorDrawDirection(VectorParam param, double direction);

bool NeedsNormals(const VisParams& params);

/* Chart Scale */
size_t GetChartScaleLevel(float chart_scale);

/* Legend */
wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count, const MrSettings& settings);
wxString GetLegendLabel(double value);

#endif // MR_VIS_UTILS_H
