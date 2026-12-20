#include <cmath>

#include <wx/numformatter.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/statline.h>
#include <wx/stattext.h>

#include "mr_globals.h"
#include "mr_img_engine.h"
#include "mr_point_tooltip.h"
#include "mr_settings.h"
#include "mr_utils.h"
#include "mr_vis_utils.h"

namespace {

constexpr int TOOLTIP_OFFSET = 16;
constexpr int TOOLTIP_PADDING = 6;


/* **************************************** */
/*            Value Descriptions            */
/* **************************************** */

/* Returns description for a given weather code */
wxString GetWeatherCodeDescription(int weather_code)
{
    switch (weather_code) {
        case 0:  return wxT("Clear sky");
        case 1:  return wxT("Mainly clear");
        case 2:  return wxT("Partly cloudy");
        case 3:  return wxT("Overcast");
        case 45: return wxT("Fog");
        case 48: return wxT("Freezing fog");
        case 51: return wxT("Light drizzle");
        case 53: return wxT("Moderate drizzle");
        case 55: return wxT("Dense drizzle");
        case 56: return wxT("Light freezing drizzle");
        case 57: return wxT("Dense freezing drizzle");
        case 61: return wxT("Slight rain");
        case 63: return wxT("Moderate rain");
        case 65: return wxT("Heavy rain");
        case 66: return wxT("Light freezing rain");
        case 67: return wxT("Heavy freezing rain");
        case 71: return wxT("Slight snowfall");
        case 73: return wxT("Moderate snowfall");
        case 75: return wxT("Heavy snowfall");
        case 77: return wxT("Snow grains");
        case 80: return wxT("Slight rain showers");
        case 81: return wxT("Moderate rain showers");
        case 82: return wxT("Violent rain showers");
        case 85: return wxT("Slight snow showers");
        case 86: return wxT("Heavy snow showers");
        case 95: return wxT("Thunderstorm");
        case 96: return wxT("Thunderstorm with slight hail");
        case 99: return wxT("Thunderstorm with heavy hail");
        default: return wxEmptyString;
    }
}

/* Returns description of the vector direction: wind and waves are "from" and ocean current is "to" */
wxString GetDirectionDescription(VectorParam param, double direction)
{
    const wxString from_to_label = (param == VectorParam::OCEAN_CURRENT) ? wxT("to ") : wxT("from ");

    return from_to_label + GetCompassLabel(direction);
}

/* Returns description of the side the wind comes from for a given wind direction and course */
wxString GetWindSideDescription(double wind_direction, double course)
{
    const double angle = GetWindAngle(wind_direction, course);

    wxString side = (angle < 0.0) ? wxT("left") : wxT("right");

    if (std::fabs(angle) < 60.0) return wxT("front ") + side;
    if (std::fabs(angle) > 120.0) return wxT("back ") + side;

    return side;
}

/* Returns description of the day phase for a given sun elevation */
wxString GetSunPhaseDescription(double sun_elevation)
{
    if (sun_elevation >= SUN_DAY_LIMIT_DEG) return wxT("day");
    if (sun_elevation >= SUN_CIVIL_TWILIGHT_LIMIT_DEG) return wxT("civil twilight");
    if (sun_elevation >= SUN_NAUTICAL_TWILIGHT_LIMIT_DEG) return wxT("nautical twilight");
    if (sun_elevation >= SUN_ASTRONOMICAL_TWILIGHT_LIMIT_DEG) return wxT("astronomical twilight");

    return wxT("night");
}

} // namespace

MrPointTooltip::MrPointTooltip(wxWindow* parent, const MrImgEngine& img_engine, const MrSettings& settings)
    : wxPopupWindow(parent, wxBORDER_SIMPLE),
      m_img_engine(img_engine),
      m_settings(settings)
{
    // set control colors (match system tooltip)
    const wxColour background = wxSystemSettings::GetColour(wxSYS_COLOUR_INFOBK);
    const wxColour foreground = wxSystemSettings::GetColour(wxSYS_COLOUR_INFOTEXT);

    SetBackgroundColour(background);
    SetForegroundColour(foreground);

    // set control fonts (base + base bold)
    const wxFont base_font = GetFont();
    wxFont bold_font = base_font;
    bold_font.SetWeight(wxFONTWEIGHT_BOLD);

    // create and configure header control
    m_header = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_header->SetFont(base_font);

    // create content controls (icons + labels + values)
    wxFlexGridSizer* content_sizer = new wxFlexGridSizer(3, FromDIP(2), FromDIP(8));
    for (size_t i = 0; i < m_labels.size(); i++) {
        m_icons[i] = new wxStaticBitmap(this, wxID_ANY, wxBitmapBundle());
        m_labels[i] = new wxStaticText(this, wxID_ANY, wxEmptyString);
        m_values[i] = new wxStaticText(this, wxID_ANY, wxEmptyString);

        m_labels[i]->SetFont(bold_font);
        m_values[i]->SetFont(base_font);

        content_sizer->Add(m_icons[i], 0, wxALIGN_CENTER_VERTICAL);
        content_sizer->Add(m_labels[i], 0, wxALIGN_CENTER_VERTICAL);
        content_sizer->Add(m_values[i], 0, wxALIGN_CENTER_VERTICAL);
    }

    // bind header and content to main sizer
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_header, 0, wxALL, FromDIP(TOOLTIP_PADDING));
    m_separator = new wxStaticLine(this);
    sizer->Add(m_separator, 0, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(TOOLTIP_PADDING));
    sizer->Add(content_sizer, 0, wxALL, FromDIP(TOOLTIP_PADDING));

    SetSizerAndFit(sizer);
}

MrPointTooltip::~MrPointTooltip() = default;

/* Sets header and content for tooltip */
void MrPointTooltip::SetPoint(const TrackPoint& pt, const WeatherData* data, const MetricsPoint& met_pt, const VisParams& params)
{
    SetHeader(pt, met_pt);
    SetContent(data, met_pt, params);
}

/* Takes track point and metrics and sets the header text; shows elements enabled in settings (timestamp, coords, COG, SOG) */
void MrPointTooltip::SetHeader(const TrackPoint& pt, const MetricsPoint& met_pt)
{
    wxString header;

    // helper for adding parts to header
    const auto add_part = [&header](const wxString& part) {
        if (!header.empty()) header += wxT("  |  ");
        header += part;
    };

    /* Add header parts depending on settings */

    if (m_settings.GetShowTooltipTime()) {
        const wxString timestamp = wxString::FromUTF8(FormatTimestamp(pt.timestamp, "%Y-%m-%d %H:%M", m_settings.GetUtcOffset()).c_str());
        const wxString offset = wxString::FromUTF8(FormatUtcOffset(m_settings.GetUtcOffset()).c_str());
        add_part(timestamp + wxT(" ") + offset);
    }
    if (m_settings.GetShowTooltipPosition()) {
        add_part(wxString::Format(wxT("%.3f%c, %.3f%c"), pt.lat, 0x00B0, pt.lon, 0x00B0));
    }
    if (m_settings.GetShowTooltipCourse()) {
        add_part(wxString::Format(wxT("COG %ld%c"), std::lround(met_pt.course) % 360, 0x00B0));
    }
    if (m_settings.GetShowTooltipSpeed()) {
        const wxString speed_text = wxNumberFormatter::ToString(ConvertScalarValue(ScalarParam::BOAT_SPEED, met_pt.speed, m_settings), 1);
        add_part(wxT("SOG ") + speed_text + wxT(" ") + GetScalarUnitLabel(ScalarParam::BOAT_SPEED, m_settings));
    }

    // set header text and visibility
    m_header->SetLabel(header);
    m_header->Show(!header.empty());
}

/* Takes weather data, metrics and vis params and sets content text; shows current params and their values at point */
void MrPointTooltip::SetContent(const WeatherData* data, const MetricsPoint& met_pt, const VisParams& params)
{
    const std::array<ScalarParam, 2> scalars = {params.scalar1, params.scalar2};

    const bool params_changed = (m_params.scalar1 != params.scalar1)
                             || (m_params.scalar2 != params.scalar2)
                             || (m_params.vector != params.vector)
                             || (m_params.weather_code != params.weather_code);

    size_t row_idx = 0;

    // add scalars to content
    for (const auto scalar : scalars) {
        if (scalar == ScalarParam::NONE) continue;

        if (params_changed) {
            m_labels[row_idx]->SetLabel(GetScalarLabel(scalar));
            m_icons[row_idx]->SetBitmap(m_img_engine.GetParamIcon(scalar));
        }

        double value = 0.0;
        if (!TryGetScalarValue(data, met_pt, scalar, value)) {
            m_values[row_idx]->SetLabel(wxT("No data"));
            row_idx++;
            continue;
        }

        const wxString value_text = wxNumberFormatter::ToString(ConvertScalarValue(scalar, value, m_settings), 2, wxNumberFormatter::Style_NoTrailingZeroes);
        wxString label = value_text + wxT(" ") + GetScalarUnitLabel(scalar, m_settings);

        // wind angle - add side the wind comes from
        if (scalar == ScalarParam::WIND_ANGLE) {
            label += wxT(" ") + GetWindSideDescription(data->wind_direction_10m, met_pt.course);
        }

        // sun elevation - add day phase
        if (scalar == ScalarParam::SUN_ELEVATION) {
            label += wxT(" ") + GetSunPhaseDescription(value);
        }

        m_values[row_idx]->SetLabel(label);
        row_idx++;
    }

    // add vector to content
    if (params.vector != VectorParam::NONE) {

        if (params_changed) {
            m_labels[row_idx]->SetLabel(GetVectorLabel(params.vector));
            m_icons[row_idx]->SetBitmap(m_img_engine.GetParamIcon(params.vector));
        }

        double value = 0.0;
        double direction = 0.0;

        if (!TryGetVectorValue(data, params.vector, value, direction)) {
            m_values[row_idx]->SetLabel(wxT("No data"));
        }
        else {
            const wxString value_text = wxNumberFormatter::ToString(ConvertVectorValue(params.vector, value, m_settings), 2, wxNumberFormatter::Style_NoTrailingZeroes);
            const wxString dir_text = wxNumberFormatter::ToString(direction, 0);
            const wxString desc = GetDirectionDescription(params.vector, direction);
            m_values[row_idx]->SetLabel(wxString::Format(wxT("%s %s, %s (%s%c)"), value_text, GetVectorUnitLabel(params.vector, m_settings), desc, dir_text, 0x00B0));
        }

        row_idx++;
    }

    // add weather code to content
    if (params.weather_code) {

        if (params_changed) {
            m_labels[row_idx]->SetLabel(wxT("Weather"));
            m_icons[row_idx]->SetBitmap(m_img_engine.GetWeatherCodeParamIcon());
        }

        if ((!data) || (data->weather_code < 0)) {
            m_values[row_idx]->SetLabel(wxT("No data"));
        }
        else {
            const int weather_code = data->weather_code;
            const wxString desc = GetWeatherCodeDescription(weather_code);
            const wxString value = desc.empty()
                                     ? wxString::Format(wxT("%d"), weather_code)
                                     : wxString::Format(wxT("%s (%d)"), desc, weather_code);

            m_values[row_idx]->SetLabel(value);
        }

        row_idx++;
    }

    m_params = params;

    // show rows with data
    for (size_t i = 0; i < row_idx; i++) {
        m_icons[i]->Show();
        m_labels[i]->Show();
        m_values[i]->Show();
    }

    // hide rows without data
    for (size_t i = row_idx; i < m_labels.size(); i++) {
        m_icons[i]->Hide();
        m_labels[i]->Hide();
        m_values[i]->Hide();
    }

    // show separator only in full header + content mode
    m_separator->Show((m_header->IsShown()) && (row_idx > 0));

    GetSizer()->Fit(this);
    GetSizer()->Layout();
}

/* Shows tooltip at the cursor position; scales tooltip with GUI scale */
void MrPointTooltip::ShowAtCursor(const wxPoint& cursor, double gui_scale)
{
    // hide tooltip if there is no header and no content to show
    if ((!m_header->IsShown()) && (!m_labels[0]->IsShown())) {
        Hide();
        return;
    }

    const wxPoint screen_pos = GetParent()->ClientToScreen(cursor);
    const int offset = static_cast<int>(std::lround(TOOLTIP_OFFSET * gui_scale));

    Position(screen_pos, wxSize(offset, offset));
    if (!IsShown()) Show();
}
