#ifndef MR_POINT_TOOLTIP_H
#define MR_POINT_TOOLTIP_H

#include "mr_types.h"

#include <array>
#include <wx/popupwin.h>

class wxStaticText;

class MrPointTooltip : public wxPopupWindow {
public:
    MrPointTooltip(wxWindow* parent);
    ~MrPointTooltip();

    void SetPoint(const TrackPoint& pt, const VisParams& params);
    void ShowAtCursor(const wxPoint& cursor, double gui_scale);

private:
    void SetHeader(const TrackPoint& pt);
    void SetContent(const TrackPoint& pt, const VisParams& params);

    // Tooltip header (timestamp + coordinates)
    wxStaticText* m_header;

    // Tooltip content (labels + values)
    std::array<wxStaticText*, 4> m_labels = {};
    std::array<wxStaticText*, 4> m_values = {};
};

#endif // MR_POINT_TOOLTIP_H
