#ifndef MR_POINT_TOOLTIP_H
#define MR_POINT_TOOLTIP_H

#include <array>

#include <wx/popupwin.h>

#include "mr_types.h"

class MrImgEngine;
class MrSettings;
class wxStaticBitmap;
class wxStaticLine;
class wxStaticText;

class MrPointTooltip : public wxPopupWindow {
public:
    MrPointTooltip(wxWindow* parent, const MrImgEngine& img_engine, const MrSettings& settings);
    ~MrPointTooltip();

    void SetPoint(const TrackPoint& pt, const WeatherData* data, const MetricsPoint& met_pt, const VisParams& params);
    void ShowAtCursor(const wxPoint& cursor, double gui_scale);

private:
    void SetHeader(const TrackPoint& pt, const MetricsPoint& met_pt);
    void SetContent(const WeatherData* data, const MetricsPoint& met_pt, const VisParams& params);

    // Reference to prepared parameter icons (read-only)
    const MrImgEngine& m_img_engine;

    // Reference to plugin settings (read-only)
    const MrSettings& m_settings;

    // Parameters represented by current content icons and labels
    VisParams m_params;

    // Tooltip header (timestamp + coordinates)
    wxStaticText* m_header;

    // Tooltip separator (only for full header + content mode)
    wxStaticLine* m_separator;

    // Tooltip content (icons + labels + values)
    std::array<wxStaticBitmap*, 4> m_icons = {};
    std::array<wxStaticText*, 4> m_labels = {};
    std::array<wxStaticText*, 4> m_values = {};
};

#endif // MR_POINT_TOOLTIP_H
