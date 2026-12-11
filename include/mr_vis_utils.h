#ifndef MR_VIS_UTILS_H
#define MR_VIS_UTILS_H

#include <array>

#include <wx/colour.h>
#include <wx/geometry.h>

#include "mr_types.h"

class MrSettings;
class PlugIn_ViewPort;

/* **************************************** */
/*               Render Sizes               */
/* **************************************** */

// Scalar track rendering
constexpr int VIS_LINE_WIDTH = 6;
constexpr int VIS_LINE_BORDER_WIDTH = 2;
constexpr int VIS_LINE_UNDERLAY_WIDTH = VIS_LINE_WIDTH + (VIS_LINE_BORDER_WIDTH * 2);
constexpr int VIS_LINE_CENTER_WIDTH = 2;

// Vector and symbol rendering
constexpr int VIS_ICON_SIZE = 40;
constexpr int VIS_ICON_GAP = 3;
constexpr int VIS_FALLBACK_ARROW_LENGTH = 32;
constexpr int VIS_FALLBACK_ARROW_WIDTH = 24;

// Start/End markers rendering
constexpr int VIS_MARKER_CENTER_WIDTH = 6;
constexpr int VIS_MARKER_BORDER_WIDTH = 3;

// Hover rendering
constexpr int VIS_HOVER_CENTER_WIDTH = 12;
constexpr int VIS_HOVER_BORDER_WIDTH = 3;

// Legend rendering
constexpr int VIS_LEGEND_BAR_WIDTH = 236;
constexpr int VIS_LEGEND_BAR_HEIGHT = 16;
constexpr int VIS_LEGEND_MARGIN = 16;
constexpr int VIS_LEGEND_BOTTOM_MARGIN = 48;
constexpr int VIS_LEGEND_FONT_HEIGHT = 16;
constexpr int VIS_LEGEND_TITLE_GAP = 3;


/* **************************************** */
/*                  Colors                  */
/* **************************************** */
constexpr VisColor COLOR_BASE = {64, 64, 64, 255};
constexpr VisColor COLOR_WHITE = {255, 255, 255, 255};
constexpr VisColor COLOR_BLACK = {0, 0, 0, 255};
constexpr VisColor COLOR_GREEN = {0, 255, 0, 255};
constexpr VisColor COLOR_RED = {255, 0, 0, 255};

VisColor GetScalarColor(ScalarParam param, double value);

VisColor GetDayNightColor(bool is_day);

wxColour SetWxColour(const VisColor& color);
void SetGLColor(const VisColor& color);


/* **************************************** */
/*             Values & Labels              */
/* **************************************** */
bool TryGetScalarValue(const WeatherData* data, const MetricsPoint& met_pt, ScalarParam param, double& out_val);
bool TryGetVectorValue(const WeatherData& data, VectorParam param, double& out_val, double& out_dir);

double ConvertScalarValue(ScalarParam param, double value, const MrSettings& settings);
double ConvertVectorValue(VectorParam param, double value, const MrSettings& settings);

wxString GetScalarLabel(ScalarParam param);
wxString GetVectorLabel(VectorParam param);

wxString GetScalarUnitLabel(ScalarParam param, const MrSettings& settings);
wxString GetVectorUnitLabel(VectorParam param, const MrSettings& settings);

wxString GetLegendTitle(ScalarParam param, size_t scalar_idx, size_t scalar_count, const MrSettings& settings);
wxString GetLegendLabel(double value);


/* **************************************** */
/*                 Geometry                 */
/* **************************************** */
std::array<wxPoint2DDouble, 3> GetArrowCorners(const VisPoint& pt, double dir, double track_half_width, double scale);
std::array<wxPoint2DDouble, 4> GetTextureCorners(const VisPoint& pt, double track_half_width, double icon_size, double direction, double normal_sign, double scale);

double GetVectorDrawDirection(VectorParam param, double direction, double rotation);
double GetViewportRotation(const PlugIn_ViewPort& vp);

double GetScreenDistance(const VisPoint& p0, const VisPoint& p1);


/* **************************************** */
/*                 Helpers                  */
/* **************************************** */
double GetTrackPointFraction(const std::vector<TrackPoint>& points, size_t first_idx, size_t last_idx, size_t point_idx);
std::array<PointIndex, 2> GetTrackMarkerIndices(const Track& track);

bool NeedsNormals(const VisParams& params);

#endif // MR_VIS_UTILS_H
