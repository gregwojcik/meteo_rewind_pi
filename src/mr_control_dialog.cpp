#include <algorithm>
#include <iterator>

#include <wx/datectrl.h>
#include <wx/dateevt.h>
#include <wx/dcmemory.h>
#include <wx/event.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/hyperlink.h>
#include <wx/icon.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/timectrl.h>
#include <wx/wupdlock.h>

#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>

#include <commctrl.h>
#endif

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"
#include "mr_globals.h"
#include "mr_img_engine.h"
#include "mr_settings.h"
#include "mr_units.h"
#include "mr_utils.h"


namespace {

/* Custom ComboBox for parameter selection */
#ifdef __WXMSW__
class MrParamComboBox : public wxBitmapComboBox {
public:
    using wxBitmapComboBox::wxBitmapComboBox;

protected:
    bool MSWOnDraw(WXDRAWITEMSTRUCT* item) override
    {
        auto* draw_item = reinterpret_cast<DRAWITEMSTRUCT*>(item);
        const UINT item_state = draw_item->itemState;

        // keep the closed field neutral while preserving selection in the popup list
        if ((item_state & ODS_COMBOBOXEDIT) != 0) {
            draw_item->itemState &= ~ODS_SELECTED;
        }

        const bool handled = wxBitmapComboBox::MSWOnDraw(item);
        draw_item->itemState = item_state;
        return handled;
    }
};
#else
using MrParamComboBox = wxBitmapComboBox;
#endif

} // namespace


/* Constructor */
MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin, const MrModel& model, const MrImgEngine& img_engine, const MrSettings& settings)
    : wxDialog(parent, wxID_ANY, _("Meteo Rewind") + wxT(" ") + wxString::FromUTF8(GetPluginVersion().c_str()),
          wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
      m_plugin(plugin),
      m_model(model),
      m_img_engine(img_engine),
      m_settings(settings)
{
    /* Icon */
    const wxBitmap* plugin_bitmap = m_plugin->GetPlugInBitmap();
    if (plugin_bitmap && plugin_bitmap->IsOk()) {
        wxIcon icon;
        icon.CopyFromBitmap(*plugin_bitmap);
        SetIcon(icon);
    }

    /* Main sizer */
    wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);
    m_notebook = new wxNotebook(this, wxID_ANY);

    /* Pages */
    wxPanel* data_page = new wxPanel(m_notebook);
    wxPanel* vis_page = new wxPanel(m_notebook);
    wxPanel* export_page = new wxPanel(m_notebook);
    wxScrolledWindow* settings_page = new wxScrolledWindow(m_notebook, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);

    settings_page->SetScrollRate(0, FromDIP(10)); // scroll rate of settings page, 10px vertically, no horizontal


    /* ************************* */
    /* TAB 1 - Tracks & Weather  */
    /* ************************* */
    wxBoxSizer* data_sizer = new wxBoxSizer(wxVERTICAL);

    /* Files */
    wxStaticBoxSizer* file_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Track Files"));

    // `Add` and `Remove` buttons row
    {
        wxBoxSizer* file_btn_row = new wxBoxSizer(wxHORIZONTAL);

        m_btn_add_file = new wxButton(data_page, wxID_ANY, wxT("(+) Add File..."));

        m_btn_remove_file = new wxButton(data_page, wxID_ANY, wxT("(-) Remove File"));
        m_btn_remove_file->Enable(false);

        file_btn_row->Add(m_btn_add_file, 1, wxRIGHT, 4);
        file_btn_row->Add(m_btn_remove_file, 1, wxLEFT, 4);

        file_sizer->Add(file_btn_row, 0, wxALL, 6);
    }

    // `File list`, resizes to fit up to 10 rows
    {
        m_file_list = new wxListCtrl(data_page, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
        m_file_list->EnableCheckBoxes(true);

        const wxString offset = wxString::FromUTF8(FormatUtcOffset(m_settings.GetUtcOffset()).c_str());

        m_file_list->InsertColumn(0, wxT("Filename"), wxLIST_FORMAT_LEFT, m_file_list->FromDIP(130));
        m_file_list->InsertColumn(1, wxString::Format(wxT("Start (%s)"), offset), wxLIST_FORMAT_LEFT, m_file_list->FromDIP(100));
        m_file_list->InsertColumn(2, wxString::Format(wxT("End (%s)"), offset), wxLIST_FORMAT_LEFT, m_file_list->FromDIP(100));

        file_sizer->Add(m_file_list, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    /* Time Trim */
    wxStaticBoxSizer* trim_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Time Trim"));
    m_box_trim = trim_sizer->GetStaticBox();

    // `Time Trim Range`, optional start and end boundaries in display time (UTC + offset)
    {
        wxBoxSizer* range_row = new wxBoxSizer(wxHORIZONTAL);
        wxFlexGridSizer* range_grid = new wxFlexGridSizer(2, 3, 6, 6);

        // time trim checkboxes
        m_chk_trim_start = new wxCheckBox(data_page, wxID_ANY, wxT("Start:"));
        m_chk_trim_end = new wxCheckBox(data_page, wxID_ANY, wxT("End:"));

        // time trim calendars
        m_date_trim_start = new wxDatePickerCtrl(data_page, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DROPDOWN | wxDP_SHOWCENTURY);
        m_date_trim_end = new wxDatePickerCtrl(data_page, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DROPDOWN | wxDP_SHOWCENTURY);

        // time trim time pickers
#ifdef __WXMSW__
        const wxSize time_picker_size = FromDIP(wxSize(55, -1));
#else
        const wxSize time_picker_size = wxDefaultSize;
#endif
        m_time_trim_start = new wxTimePickerCtrl(data_page, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, time_picker_size);
        m_time_trim_end = new wxTimePickerCtrl(data_page, wxID_ANY, wxDefaultDateTime, wxDefaultPosition, time_picker_size);

        // time trim reset button
        m_btn_trim_reset = new wxButton(data_page, wxID_ANY, wxT("Reset Range"));

        // disable "Today" section in calendars
#ifdef __WXMSW__
        const LRESULT start_calendar_style = ::SendMessage(static_cast<HWND>(m_date_trim_start->GetHandle()), DTM_GETMCSTYLE, 0, 0);
        ::SendMessage(static_cast<HWND>(m_date_trim_start->GetHandle()), DTM_SETMCSTYLE, 0,
            start_calendar_style | MCS_NOTODAY);

        const LRESULT end_calendar_style = ::SendMessage(static_cast<HWND>(m_date_trim_end->GetHandle()), DTM_GETMCSTYLE, 0, 0);
        ::SendMessage(static_cast<HWND>(m_date_trim_end->GetHandle()), DTM_SETMCSTYLE, 0,
            end_calendar_style | MCS_NOTODAY);
#endif

        // add and align controls in grid
        range_grid->Add(m_chk_trim_start, 0, wxALIGN_CENTER_VERTICAL);
        range_grid->Add(m_date_trim_start, 0, wxALIGN_CENTER_VERTICAL);
        range_grid->Add(m_time_trim_start, 0, wxALIGN_CENTER_VERTICAL);
        range_grid->Add(m_chk_trim_end, 0, wxALIGN_CENTER_VERTICAL);
        range_grid->Add(m_date_trim_end, 0, wxALIGN_CENTER_VERTICAL);
        range_grid->Add(m_time_trim_end, 0, wxALIGN_CENTER_VERTICAL);

        range_row->Add(range_grid, 0, wxALIGN_CENTER_VERTICAL);
        range_row->AddStretchSpacer(1);

        range_row->Add(m_btn_trim_reset, 0, wxALIGN_CENTER_VERTICAL);
        range_row->AddStretchSpacer(1);

        trim_sizer->Add(range_row, 0, wxEXPAND | wxALL, 6);

        ToggleTrimControls(false);
    }

    /* Track Summary */
    wxStaticBoxSizer* summary_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Track Summary"));

    // shows statistics for processed track
    {
        m_txt_track_summary = new wxStaticText(data_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
        m_txt_track_summary->SetMinSize(wxSize(-1, 3 * m_txt_track_summary->GetCharHeight()));

        summary_sizer->Add(m_txt_track_summary, 0, wxEXPAND | wxALL, 6);
    }

    /* Weather Data */
    wxStaticBoxSizer* weather_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Weather Data"));

    // `Weather Status`, shows weather coverage for processed track
    {
        wxBoxSizer* weather_status_row = new wxBoxSizer(wxHORIZONTAL);

        m_bmp_weather_indctr = new wxStaticBitmap(data_page, wxID_ANY, wxBitmap(FromDIP(wxSize(16, 16))));
        m_txt_weather_status = new wxStaticText(data_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);

        weather_status_row->Add(m_bmp_weather_indctr, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        weather_status_row->Add(m_txt_weather_status, 1, wxALIGN_CENTER_VERTICAL);

        weather_sizer->Add(weather_status_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);
    }

    // `Fetch Data` button, enabled after file processing, triggers data fetching
    {
        m_btn_fetch = new wxButton(data_page, wxID_ANY, wxT("Get Weather Data"));
        m_btn_fetch->Enable(false);

        weather_sizer->Add(m_btn_fetch, 0, wxEXPAND | wxALL, 6);
    }

    data_sizer->Add(file_sizer, 0, wxEXPAND | wxALL, 10);
    data_sizer->Add(trim_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    data_sizer->Add(summary_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    data_sizer->Add(weather_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    data_page->SetSizer(data_sizer);


    /* ************************* */
    /* TAB 2 - Visualization     */
    /* ************************* */
    wxBoxSizer* vis_sizer = new wxBoxSizer(wxVERTICAL);

    /* Param Selection */
    wxStaticBoxSizer* layers_sizer = new wxStaticBoxSizer(wxVERTICAL, vis_page, wxT("Map Layers"));

    // Grid for parameter selection (2 cols, 4 rows)
    wxFlexGridSizer* param_grid = new wxFlexGridSizer(2, 8, 10);
    param_grid->AddGrowableCol(1, 1);

    // `Primary` parameter, lets to choose main scalar
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Left Line:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_scalar1 = new MrParamComboBox(
            vis_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
            0, nullptr, wxCB_READONLY);

        param_grid->Add(m_choice_scalar1, 1, wxEXPAND);
    }

    // `Secondary` parameter, lets to choose additional scalar
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Right Line:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_scalar2 = new MrParamComboBox(
            vis_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
            0, nullptr, wxCB_READONLY);

        param_grid->Add(m_choice_scalar2, 1, wxEXPAND);
    }

    // `Arrows` parameter, lets to choose vector field
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Arrows:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_vector = new MrParamComboBox(
            vis_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
            0, nullptr, wxCB_READONLY);

        param_grid->Add(m_choice_vector, 1, wxEXPAND);
    }

    // `Symbols` parameter, lets to choose weather code
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Symbols:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_symbol = new MrParamComboBox(
            vis_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
            0, nullptr, wxCB_READONLY);

        param_grid->Add(m_choice_symbol, 1, wxEXPAND);
    }

    wxStaticText* side_info = new wxStaticText(vis_page, wxID_ANY,
        wxT("Left and right refer to the corresponding sides of the track."));

    layers_sizer->Add(param_grid, 0, wxEXPAND | wxALL, 6);
    layers_sizer->Add(side_info, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    vis_sizer->Add(layers_sizer, 0, wxEXPAND | wxALL, 10);
    vis_sizer->AddStretchSpacer(1);
    vis_page->SetSizer(vis_sizer);


    /* ************************* */
    /* TAB 3 - Export            */
    /* ************************* */

    wxBoxSizer* export_sizer = new wxBoxSizer(wxVERTICAL);
    wxStaticBoxSizer* export_opts_sizer = new wxStaticBoxSizer(wxVERTICAL, export_page, wxT("Export Mode"));
    wxStaticBoxSizer* export_prev_sizer = new wxStaticBoxSizer(wxVERTICAL, export_page, wxT("Export Preview"));

    // export mode selection
    m_radbtn_exp_src_mode = new wxRadioButton(export_page, wxID_ANY, wxT("Source (tracks from checked input files)"), wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    m_radbtn_exp_prc_mode = new wxRadioButton(export_page, wxID_ANY, wxT("Processed (combined result of processing)"));

    export_opts_sizer->Add(m_radbtn_exp_src_mode, 0, wxLEFT | wxRIGHT | wxTOP, 6);
    export_opts_sizer->Add(m_radbtn_exp_prc_mode, 0, wxLEFT | wxRIGHT | wxTOP, 6);

    // "Processed" mode options
    {
        wxBoxSizer* prc_opts_row = new wxBoxSizer(wxHORIZONTAL);
        wxBoxSizer* prc_opts_sizer = new wxBoxSizer(wxVERTICAL);

        m_chk_exp_weather = new wxCheckBox(export_page, wxID_ANY, wxT("Add weather data"));
        m_chk_exp_weather->SetToolTip(wxT("Add available MeteoRewind weather data to exported track points."));

        m_chk_exp_name = new wxCheckBox(export_page, wxID_ANY, wxT("Set track name"));
        m_chk_exp_name->SetToolTip(wxT("Replace the processed track name in the exported GPX file."));
        m_txt_exp_name = new wxTextCtrl(export_page, wxID_ANY);

        wxBoxSizer* track_name_row = new wxBoxSizer(wxHORIZONTAL);
        track_name_row->AddSpacer(FromDIP(20));
        track_name_row->Add(m_txt_exp_name, 1, wxEXPAND);
        track_name_row->AddSpacer(FromDIP(20));

        prc_opts_sizer->Add(m_chk_exp_weather, 0, wxBOTTOM, 6);
        prc_opts_sizer->Add(m_chk_exp_name, 0, wxBOTTOM, 6);
        prc_opts_sizer->Add(track_name_row, 0, wxEXPAND);

        prc_opts_row->AddSpacer(FromDIP(20));
        prc_opts_row->Add(prc_opts_sizer, 1, wxEXPAND);
        prc_opts_row->AddSpacer(FromDIP(20));

        export_opts_sizer->Add(prc_opts_row, 0, wxEXPAND | wxALL, 6);
    }

    // export content preview
    {
        wxFlexGridSizer* preview_grid = new wxFlexGridSizer(2, FromDIP(4), FromDIP(10));
        preview_grid->AddGrowableCol(1, 1);

        m_txt_exp_status = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_tracks = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_segments = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_points = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_time_start = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_time_end = new wxStaticText(export_page, wxID_ANY, wxT("-"));
        m_txt_exp_weather_points = new wxStaticText(export_page, wxID_ANY, wxT("-"));

        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Status:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_status, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Tracks:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_tracks, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Segments:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_segments, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Points:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_points, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Start:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_time_start, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("End:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_time_end, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(new wxStaticText(export_page, wxID_ANY, wxT("Weather points:")), 0, wxALIGN_CENTER_VERTICAL);
        preview_grid->Add(m_txt_exp_weather_points, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);

        export_prev_sizer->Add(preview_grid, 0, wxEXPAND | wxALL, 6);
    }

    m_btn_export = new wxButton(export_page, wxID_ANY, wxT("Export Track to GPX..."));

    export_sizer->Add(export_opts_sizer, 0, wxEXPAND | wxALL, 10);
    export_sizer->Add(export_prev_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    export_sizer->Add(m_btn_export, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    export_page->SetSizer(export_sizer);


    /* ************************* */
    /* TAB 4 - Settings          */
    /* ************************* */

    wxBoxSizer* settings_sizer = new wxBoxSizer(wxVERTICAL);

    /* Units */
    wxStaticBoxSizer* units_sizer = new wxStaticBoxSizer(wxVERTICAL, settings_page, wxT("Units"));

    wxStaticText* preset_label = new wxStaticText(settings_page, wxID_ANY, wxT("Preset:"));
    const int preset_indent = preset_label->GetBestSize().GetWidth() + FromDIP(8);

    // preset selection row
    {
        wxFlexGridSizer* preset_grid = new wxFlexGridSizer(2, FromDIP(4), FromDIP(8));
        preset_grid->AddGrowableCol(1, 1);
        preset_grid->Add(preset_label, 0, wxALIGN_CENTER_VERTICAL);

        m_choice_unit_preset = new wxChoice(settings_page, wxID_ANY);
        m_choice_unit_preset->Append(wxT("Nautical"));
        m_choice_unit_preset->Append(wxT("Metric"));
        m_choice_unit_preset->Append(wxT("Imperial"));
        m_choice_unit_preset->Append(wxT("Custom"));
        preset_grid->Add(m_choice_unit_preset, 1, wxEXPAND);

        units_sizer->Add(preset_grid, 0, wxEXPAND | wxALL, 6);
    }

    // individual unit selection grid
    {
        wxStaticBoxSizer* unit_box = new wxStaticBoxSizer(wxVERTICAL, settings_page, wxEmptyString);

        wxFlexGridSizer* unit_grid = new wxFlexGridSizer(2, FromDIP(4), FromDIP(8));
        unit_grid->AddGrowableCol(1, 1);

        const auto add_choice = [&](const wxString& label, wxChoice*& choice) {
            unit_grid->Add(new wxStaticText(settings_page, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);

            choice = new wxChoice(settings_page, wxID_ANY);
            unit_grid->Add(choice, 1, wxEXPAND);
        };

        add_choice(wxT("Temperature:"), m_choice_temp_unit);
        add_choice(wxT("Wind:"), m_choice_wind_unit);
        add_choice(wxT("Speed:"), m_choice_speed_unit);
        add_choice(wxT("Distance:"), m_choice_dist_unit);
        add_choice(wxT("Height:"), m_choice_height_unit);
        add_choice(wxT("Rain:"), m_choice_rain_unit);
        add_choice(wxT("Snowfall:"), m_choice_snow_unit);
        add_choice(wxT("Pressure:"), m_choice_press_unit);

        BuildUnitChoices(m_choice_temp_unit, TEMP_UNITS);
        BuildUnitChoices(m_choice_wind_unit, WIND_UNITS);
        BuildUnitChoices(m_choice_speed_unit, SPEED_UNITS);
        BuildUnitChoices(m_choice_dist_unit, DIST_UNITS);
        BuildUnitChoices(m_choice_height_unit, HEIGHT_UNITS);
        BuildUnitChoices(m_choice_rain_unit, RAIN_UNITS);
        BuildUnitChoices(m_choice_snow_unit, SNOW_UNITS);
        BuildUnitChoices(m_choice_press_unit, PRESS_UNITS);

        unit_box->Add(unit_grid, 0, wxEXPAND | wxALL, 6);

        wxBoxSizer* unit_row = new wxBoxSizer(wxHORIZONTAL);
        unit_row->AddSpacer(preset_indent);
        unit_row->Add(unit_box, 1, wxEXPAND);
        units_sizer->Add(unit_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    settings_sizer->Add(units_sizer, 0, wxEXPAND | wxALL, 10);

    /* Time */
    wxStaticBoxSizer* time_sizer = new wxStaticBoxSizer(wxVERTICAL, settings_page, wxT("Time"));

    {
        wxFlexGridSizer* time_grid = new wxFlexGridSizer(2, FromDIP(4), FromDIP(8));
        time_grid->AddGrowableCol(1, 1);
        time_grid->Add(new wxStaticText(settings_page, wxID_ANY, wxT("Display offset from UTC:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_manual_utc_offset = new wxChoice(settings_page, wxID_ANY);
        m_choice_manual_utc_offset->SetToolTip(wxT("Set your preferred time zone offset from UTC.\nDISPLAY-ONLY, does not affect track data."));

        // fill dropdown for manual offsets
        for (const int offset_minutes : UTC_OFFSETS_MINS) {
            m_choice_manual_utc_offset->Append(wxString::FromUTF8(FormatUtcOffset(offset_minutes).c_str()));
        }

        m_chk_auto_utc_offset = new wxCheckBox(settings_page, wxID_ANY, wxT("Use nautical zone time"));
        m_chk_auto_utc_offset->SetToolTip(wxString::FromUTF8("Automatically set the time zone offset based on the track's location. Uses the nautical time zone system (24 zones, 15° longitude each).\nDISPLAY-ONLY, does not affect track data."));

        time_grid->Add(m_choice_manual_utc_offset, 1, wxEXPAND);
        time_grid->AddSpacer(0);
        time_grid->Add(m_chk_auto_utc_offset, 0, wxALIGN_CENTER_VERTICAL);

        time_sizer->Add(time_grid, 0, wxEXPAND | wxALL, 6);
    }

    settings_sizer->Add(time_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    /* Behavior */
    wxStaticBoxSizer* behavior_sizer = new wxStaticBoxSizer(wxVERTICAL, settings_page, wxT("Behavior"));

    {
        m_chk_open_vis_after_fetch = new wxCheckBox(settings_page, wxID_ANY, wxT("Open \"Visualization\" page after weather download."));

        behavior_sizer->Add(m_chk_open_vis_after_fetch, 0, wxALL, 6);

        m_chk_draw_day_night = new wxCheckBox(settings_page, wxID_ANY, wxT("Color track underlay by day/night."));
        m_chk_draw_day_night->SetToolTip(wxT("Colors the underlay of the track: white during the day, black at night.\nDay and night are calculated from the sun's position at each track point.\nVisible when at least one scalar parameter is selected."));

        behavior_sizer->Add(m_chk_draw_day_night, 0, wxALL, 6);
    }

    settings_sizer->Add(behavior_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    /* Tooltip Header */
    wxStaticBoxSizer* tooltip_sizer = new wxStaticBoxSizer(wxVERTICAL, settings_page, wxT("Tooltip Header"));

    {
        m_chk_tooltip_time = new wxCheckBox(settings_page, wxID_ANY, wxT("Date and time"));
        m_chk_tooltip_position = new wxCheckBox(settings_page, wxID_ANY, wxT("Position"));
        m_chk_tooltip_course = new wxCheckBox(settings_page, wxID_ANY, wxT("COG"));
        m_chk_tooltip_speed = new wxCheckBox(settings_page, wxID_ANY, wxT("SOG"));

        wxFlexGridSizer* tooltip_grid = new wxFlexGridSizer(4, FromDIP(4), FromDIP(16));
        tooltip_grid->Add(m_chk_tooltip_time, 0, wxALIGN_CENTER_VERTICAL);
        tooltip_grid->Add(m_chk_tooltip_position, 0, wxALIGN_CENTER_VERTICAL);
        tooltip_grid->Add(m_chk_tooltip_course, 0, wxALIGN_CENTER_VERTICAL);
        tooltip_grid->Add(m_chk_tooltip_speed, 0, wxALIGN_CENTER_VERTICAL);

        tooltip_sizer->Add(tooltip_grid, 0, wxEXPAND | wxALL, 6);
    }

    settings_sizer->Add(tooltip_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    /* Other Controls */
    {
        m_btn_info = new wxButton(settings_page, wxID_ANY, wxT("More Info"));
        settings_sizer->AddStretchSpacer(1);
    }

    settings_sizer->Add(m_btn_info, 0, wxEXPAND | wxALL, 10);

    settings_page->SetSizer(settings_sizer);


    /* ************************* */
    /*          Layout           */
    /* ************************* */
    m_notebook->AddPage(data_page, wxT(" Tracks && Weather "), true);
    m_notebook->AddPage(vis_page, wxT(" Visualization "));
    m_notebook->AddPage(export_page, wxT(" Export "));
    m_notebook->AddPage(settings_page, wxT(" Settings "));

    main_sizer->Add(m_notebook, 1, wxEXPAND | wxALL, 10);
    SetSizerAndFit(main_sizer);

    // set section header fonts
    wxFont section_font = file_sizer->GetStaticBox()->GetFont();
    section_font.SetWeight(wxFONTWEIGHT_BOLD);
    file_sizer->GetStaticBox()->SetFont(section_font);
    trim_sizer->GetStaticBox()->SetFont(section_font);
    summary_sizer->GetStaticBox()->SetFont(section_font);
    weather_sizer->GetStaticBox()->SetFont(section_font);
    layers_sizer->GetStaticBox()->SetFont(section_font);
    export_opts_sizer->GetStaticBox()->SetFont(section_font);
    export_prev_sizer->GetStaticBox()->SetFont(section_font);
    units_sizer->GetStaticBox()->SetFont(section_font);
    time_sizer->GetStaticBox()->SetFont(section_font);
    behavior_sizer->GetStaticBox()->SetFont(section_font);
    tooltip_sizer->GetStaticBox()->SetFont(section_font);

    // build choices for scalar, vector and symbol parameters
    BuildScalarChoices();
    BuildVectorChoices();
    BuildSymbolChoices();

    // toggle activation state of sections at init
    ToggleVisSection(false);
    ToggleExportSection(false);

    // update controls state, content or size on startup
    UpdateFileListSize();
    UpdateTrackSummary();
    UpdateWeatherStatus();
    UpdateExportMode();
    UpdateExportPreview();
    UpdateSettingsSelection();
    UpdateTimeDisplay();

    // fit dialog to content if controls were changed (now only file list)
    main_sizer->Fit(this);


    /* ************************* */
    /*        Bind Events        */
    /* ************************* */
    Bind(wxEVT_CLOSE_WINDOW, &MrControlDialog::OnClose, this);

    m_btn_add_file->Bind(wxEVT_BUTTON, &MrControlDialog::OnAddFile, this);
    m_btn_remove_file->Bind(wxEVT_BUTTON, &MrControlDialog::OnRemoveFile, this);

    m_file_list->Bind(wxEVT_LIST_ITEM_SELECTED, &MrControlDialog::OnFileSelectionChanged, this);
    m_file_list->Bind(wxEVT_LIST_ITEM_DESELECTED, &MrControlDialog::OnFileSelectionChanged, this);
    m_file_list->Bind(wxEVT_LIST_ITEM_CHECKED, &MrControlDialog::OnFileCheckToggle, this);
    m_file_list->Bind(wxEVT_LIST_ITEM_UNCHECKED, &MrControlDialog::OnFileCheckToggle, this);
    m_file_list->Bind(wxEVT_LIST_COL_CLICK, &MrControlDialog::OnFileColumnClick, this);
    m_file_list->Bind(wxEVT_LIST_COL_END_DRAG, &MrControlDialog::OnFileColumnResize, this);

    m_chk_trim_start->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTrimToggle, this);
    m_chk_trim_end->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTrimToggle, this);
    m_btn_trim_reset->Bind(wxEVT_BUTTON, &MrControlDialog::OnTrimReset, this);
    m_date_trim_start->Bind(wxEVT_DATE_CHANGED, &MrControlDialog::OnTrimChanged, this);
    m_date_trim_end->Bind(wxEVT_DATE_CHANGED, &MrControlDialog::OnTrimChanged, this);
    m_time_trim_start->Bind(wxEVT_TIME_CHANGED, &MrControlDialog::OnTrimChanged, this);
    m_time_trim_end->Bind(wxEVT_TIME_CHANGED, &MrControlDialog::OnTrimChanged, this);

    m_btn_fetch->Bind(wxEVT_BUTTON, &MrControlDialog::OnFetchWeather, this);

    m_choice_scalar1->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnScalarChanged, this);
    m_choice_scalar2->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnScalarChanged, this);
    m_choice_vector->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnVisSelectionChanged, this);
    m_choice_symbol->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnVisSelectionChanged, this);

    m_radbtn_exp_prc_mode->Bind(wxEVT_RADIOBUTTON, &MrControlDialog::OnExportModeChanged, this);
    m_radbtn_exp_src_mode->Bind(wxEVT_RADIOBUTTON, &MrControlDialog::OnExportModeChanged, this);
    m_chk_exp_weather->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnExportWeatherToggle, this);
    m_chk_exp_name->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnExportNameToggle, this);
    m_btn_export->Bind(wxEVT_BUTTON, &MrControlDialog::OnExportTracks, this);

    m_choice_unit_preset->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitPresetChanged, this);
    m_choice_temp_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_wind_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_speed_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_dist_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_height_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_rain_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_snow_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_choice_press_unit->Bind(wxEVT_CHOICE, &MrControlDialog::OnUnitChanged, this);
    m_chk_open_vis_after_fetch->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnOpenVisAfterFetchChanged, this);
    m_chk_draw_day_night->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnDrawDayNightChanged, this);
    m_chk_tooltip_time->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTooltipHeaderChanged, this);
    m_chk_tooltip_position->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTooltipHeaderChanged, this);
    m_chk_tooltip_course->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTooltipHeaderChanged, this);
    m_chk_tooltip_speed->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnTooltipHeaderChanged, this);
    m_choice_manual_utc_offset->Bind(wxEVT_CHOICE, &MrControlDialog::OnManualUtcOffsetChanged, this);
    m_chk_auto_utc_offset->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnAutoUtcOffsetToggle, this);

    m_btn_info->Bind(wxEVT_BUTTON, &MrControlDialog::OnInfo, this);
}

/* Destructor */
MrControlDialog::~MrControlDialog() = default;


/* Controller Callbacks */

void MrControlDialog::OnFileListChanged()
{
    // locks file list while rebuilding content to avoid flickering
    const wxWindowUpdateLocker update_lock(m_file_list);

    // update controls that depend on file list content
    UpdateFileListContent();
    UpdateFileListSize();
    UpdateFileListSort();
    UpdateTrimRange();
    UpdateTrackSummary();
    UpdateWeatherStatus();
    UpdateExportPreview();

    // toggle state of buttons that depend on file list content
    ToggleFileControls(true);
    ToggleTrimControls(HasCheckedFiles());
    ToggleFetchButton();
    ToggleExportSection();

    // show or hide Add button based on file count limit
    m_btn_add_file->Show(m_model.GetFiles().entries.size() < MAX_FILE_COUNT);

    // fit dialog height after updating all dependent controls
    FitDialogHeight();
}

void MrControlDialog::OnFileOpStarted(FileOpMode op_mode)
{
    ToggleFileControls(false);
    ToggleTrimControls((op_mode == FileOpMode::PROCESS) && (HasCheckedFiles())); // keeps controls enabled while processing; trim can be changed mid-process, it will just trigger next on next tick
    ToggleFetchButton(false);
    ToggleExportSection(false);

    // update button/summary labels to indicate op is in progress
    switch (op_mode) {

        case FileOpMode::PARSE:
            m_btn_add_file->SetLabel(wxT("Importing..."));
            break;

        case FileOpMode::PROCESS:
            m_txt_track_summary->SetLabel(wxT("Updating track..."));
            break;

        case FileOpMode::EXPORT:
            m_txt_exp_status->SetLabel(wxT("Exporting..."));
            break;

        default:
            break;
    }
}

void MrControlDialog::OnFileOpCompleted(FileOpMode op_mode, FileError error)
{
    // based on file op mode, update labels and controls state
    switch (op_mode) {

        case FileOpMode::PARSE:
            m_btn_add_file->SetLabel(wxT("(+) Add File..."));

            if (error == FileError::OK) {
                OnFileListChanged();
                return;
            }
            break;

        case FileOpMode::PROCESS: {
            UpdateTimeDisplay();
            UpdateTrackSummary();
            UpdateWeatherStatus();
            UpdateExportMode();
            UpdateExportPreview();
            UpdateSettingsSelection();

            // empty or failed processing clears the old result, not the input snapshot
            if (!m_model.HasTrack()) {
                m_btn_fetch->SetLabel(wxT("Get Weather Data"));
                ToggleVisSection(false);
                break;
            }

            const bool has_weather = m_model.HasTrackWeather();
            const bool has_missing = m_model.HasMissingTrackWeather();

            // update fetch button label if there is any weather data already in model
            m_btn_fetch->SetLabel((has_weather && has_missing)
                                      ? wxT("Get Missing Data")
                                      : wxT("Get Weather Data"));

            ToggleVisSection(has_weather);
            break;
        }

        case FileOpMode::EXPORT:
            m_btn_export->SetLabel(wxT("Export Track to GPX..."));
            break;

        default:
            break;
    }

    ToggleFileControls(true);
    ToggleTrimControls(HasCheckedFiles());
    ToggleFetchButton();
    ToggleExportSection();

    if (error != FileError::OK) {
        ShowFileOpError(op_mode, error);
    }
}

void MrControlDialog::OnFetchStarted()
{
    ToggleFileControls(false);
    ToggleTrimControls(false);
    ToggleVisSection(false);
    ToggleExportSection(false);

    m_btn_fetch->SetLabel(wxT("Cancel"));
    m_btn_fetch->Enable(true);

    m_txt_exp_status->SetLabel(wxT("Weather download in progress..."));
}

void MrControlDialog::OnPointFetched()
{
    UpdateWeatherStatus();
}

void MrControlDialog::OnFetchCompleted(FetchError error)
{
    ToggleFileControls(true);
    ToggleTrimControls(HasCheckedFiles());
    ToggleFetchButton();
    ToggleExportSection();
    ToggleVisSection(m_model.HasTrackWeather());

    UpdateWeatherStatus();
    UpdateExportPreview();

    if (m_model.HasMissingTrackWeather()) {
        m_btn_fetch->SetLabel(wxT("Get Missing Data"));
    }
    else {
        m_btn_fetch->SetLabel(wxT("Get Weather Data"));
    }

    if (error != FetchError::OK) {
        ShowFetchError(error);
    }

    if (m_settings.GetOpenVisAfterFetch()) {
        if (error == FetchError::OK && m_model.HasTrackWeather() && !m_model.HasMissingTrackWeather()) {
            m_notebook->SetSelection(1);
        }
    }
}

/* UI Getters */

std::vector<int> MrControlDialog::GetCheckedFilesIds() const
{
    std::vector<int> file_ids;

    for (long idx = 0; idx < m_file_list->GetItemCount(); ++idx) {
        if (m_file_list->IsItemChecked(idx)) file_ids.push_back(static_cast<int>(m_file_list->GetItemData(idx)));
    }

    std::sort(file_ids.begin(), file_ids.end());
    return file_ids;
}

/* Returns UTC time trim range (m_trim_start/m_trim_end); if no files checked, returns empty set */
std::pair<std::time_t, std::time_t> MrControlDialog::GetTrimRange() const
{
    if (!HasCheckedFiles()) return {};

    return {m_trim_start, m_trim_end};
}

ExportMode MrControlDialog::GetSelectedExportMode() const
{
    return m_radbtn_exp_prc_mode->GetValue()
             ? ExportMode::PROCESSED
             : ExportMode::SOURCE;
}

/* UI Event Handlers */

void MrControlDialog::OnClose(wxCloseEvent& /*event*/)
{
    if (m_plugin) m_plugin->ShowDialog(false); // hide instead of destroy (keeps dialog state)
}

void MrControlDialog::OnAddFile(wxCommandEvent& /*event*/)
{
    if (!m_plugin) return;

    // set label while file dialog is active
    const wxString import_label = m_btn_add_file->GetLabel();
    m_btn_add_file->SetLabel(wxT("Selecting..."));
    m_btn_add_file->Refresh();
    m_btn_add_file->Update();

    wxFileDialog dlg(
        this,
        wxT("Select GPX File"),
        wxEmptyString,
        wxEmptyString,
        wxT("GPX Files (*.gpx)|*.gpx|All Files (*.*)|*.*"),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);

    // if file dialog canceled, reset label to default and return early
    if (dlg.ShowModal() != wxID_OK) {
        m_btn_add_file->SetLabel(import_label);
        return;
    }

    // request file adding from controller; read error
    const FileError error = m_plugin->AddFile(dlg.GetPath());
    if (error == FileError::OK) return;

    m_btn_add_file->SetLabel(import_label);
    ShowFileOpError(FileOpMode::PARSE, error);
}

void MrControlDialog::OnRemoveFile(wxCommandEvent& /*event*/)
{
    // get selected file index from file list
    const long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (idx < 0) return;

    // get file id stored in item data
    const int file_id = static_cast<int>(m_file_list->GetItemData(idx));

    // request file removal from controller
    m_plugin->RemoveFile(file_id);
}

void MrControlDialog::OnFileSelectionChanged(wxListEvent& /*event*/)
{
    // get selected file index from file list
    const long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);

    // manage actions for selected file
    m_btn_remove_file->Enable(idx >= 0);
}

void MrControlDialog::OnFileCheckToggle(wxListEvent&)
{
    // update controls that depend on checked files
    UpdateTrimRange();
    UpdateTrackSummary();
    UpdateWeatherStatus();
    UpdateExportPreview();

    // toggle state of buttons that depend on checked files
    ToggleTrimControls(HasCheckedFiles());
    ToggleFetchButton();
    ToggleExportSection();
}

void MrControlDialog::OnFileColumnClick(wxListEvent& event)
{
    const int col = event.GetColumn();
    const bool is_asc = m_file_list->GetUpdatedAscendingSortIndicator(col);

    // show visual sort indicator and update sort order
    m_file_list->ShowSortIndicator(col, is_asc);
    UpdateFileListSort();
}

void MrControlDialog::OnFileColumnResize(wxListEvent& event)
{
    event.Skip();

    CallAfter([this]() {
        UpdateFileListHeight();
        FitDialogHeight();
    });
}

void MrControlDialog::OnTrimToggle(wxCommandEvent&)
{
    UpdateTrimRange();
    ToggleTrimControls(true); // enable pickers of checked boundaries

    wxDateEvent evt;
    OnTrimChanged(evt);
}

void MrControlDialog::OnTrimReset(wxCommandEvent&)
{
    UpdateTrimRange(true);

    wxDateEvent evt;
    OnTrimChanged(evt);
}

/* Handles changes applied to time trim. Reads picker values and stores them in `m_trim_start/m_trim_end` as UTC timestamps. */
void MrControlDialog::OnTrimChanged(wxDateEvent&)
{
    // read trim pickers shown in display time
    const std::time_t offset_s = m_settings.GetUtcOffset() * static_cast<std::time_t>(MINUTE_SEC);
    const wxString start = m_date_trim_start->GetValue().FormatISODate() + "T" + m_time_trim_start->GetValue().Format("%H:%M:00");
    const wxString end = m_date_trim_end->GetValue().FormatISODate() + "T" + m_time_trim_end->GetValue().Format("%H:%M:00");

    // convert to UTC timestamps and store in member variables
    m_trim_start = IsoToTimestamp(start.utf8_str()) - offset_s;
    m_trim_end = IsoToTimestamp(end.utf8_str()) - offset_s;

    UpdateTrackSummary();
    UpdateWeatherStatus();
    ToggleFetchButton();
    ToggleExportSection();
}

void MrControlDialog::OnFetchWeather(wxCommandEvent& /*event*/)
{
    if (!m_plugin) return;

    // "cancel button" behaviour
    if (m_plugin->IsFetching()) {
        m_plugin->CancelFetch();
        return;
    }

    m_plugin->StartFetch();
}

void MrControlDialog::OnScalarChanged(wxCommandEvent& event)
{
    // get state of control that triggered event
    auto* choice = static_cast<wxBitmapComboBox*>(event.GetEventObject());
    const auto selected = static_cast<ScalarParam>(reinterpret_cast<intptr_t>(choice->GetClientData(choice->GetSelection())));

    // get state of other scalar control
    const auto& params = m_model.GetVisParams();
    const auto other = (choice == m_choice_scalar1)
                         ? params.scalar2
                         : params.scalar1;

    // keepthe  scalar which was selected first
    if ((selected != ScalarParam::NONE) && (selected == other)) {
        choice->SetSelection(0);
    }

    OnVisSelectionChanged(event);
}

void MrControlDialog::OnVisSelectionChanged(wxCommandEvent& /*event*/)
{
    if (!m_plugin) return;

    VisParams params;

    const int sel1 = m_choice_scalar1->GetSelection();
    params.scalar1 = (sel1 != wxNOT_FOUND)
                       ? static_cast<ScalarParam>(reinterpret_cast<intptr_t>(m_choice_scalar1->GetClientData(sel1)))
                       : ScalarParam::NONE;

    const int sel2 = m_choice_scalar2->GetSelection();
    params.scalar2 = (sel2 != wxNOT_FOUND)
                       ? static_cast<ScalarParam>(reinterpret_cast<intptr_t>(m_choice_scalar2->GetClientData(sel2)))
                       : ScalarParam::NONE;

    const int sel_vec = m_choice_vector->GetSelection();
    params.vector = (sel_vec != wxNOT_FOUND)
                      ? static_cast<VectorParam>(reinterpret_cast<intptr_t>(m_choice_vector->GetClientData(sel_vec)))
                      : VectorParam::NONE;

    params.weather_code = m_choice_symbol->GetSelection() == 1; // order set in `BuildSymbolChoices`

    m_plugin->UpdateVis(params);
}

void MrControlDialog::OnExportModeChanged(wxCommandEvent&)
{
    // if "Source" mode selected, disable "Processed" mode options
    if (GetSelectedExportMode() == ExportMode::SOURCE) {
        m_chk_exp_name->SetValue(false);
        m_chk_exp_weather->SetValue(false);
    }

    ToggleExportSection();
    UpdateExportPreview();
}

void MrControlDialog::OnExportWeatherToggle(wxCommandEvent&)
{
    UpdateExportPreview();
}

void MrControlDialog::OnExportNameToggle(wxCommandEvent&)
{
    ToggleExportSection();
}

void MrControlDialog::OnExportTracks(wxCommandEvent& /*event*/)
{
    if (!m_plugin) return;

    const ExportMode exp_mode = GetSelectedExportMode(); // keep export mode before opening file dialog

    // set label while file dialog is active
    const wxString export_label = m_btn_export->GetLabel();
    m_btn_export->SetLabel(wxT("Selecting..."));
    m_btn_export->Refresh();
    m_btn_export->Update();

    wxFileDialog dlg(
        this,
        wxT("Save GPX file"),
        wxEmptyString,
        wxEmptyString,
        wxT("GPX files (*.gpx)|*.gpx"),
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);

    // if file dialog canceled, reset label to default and return early
    if (dlg.ShowModal() != wxID_OK) {
        m_btn_export->SetLabel(export_label);
        return;
    }

    FileError error = FileError::ERR;

    switch (exp_mode) {

        case ExportMode::SOURCE:
            error = m_plugin->ExportTracks(dlg.GetPath(), exp_mode);
            break;

        case ExportMode::PROCESSED: {
            const wxString track_name = m_chk_exp_name->GetValue()
                                          ? m_txt_exp_name->GetValue()
                                          : wxString();
            const bool add_weather = m_chk_exp_weather->GetValue();

            error = m_plugin->ExportTracks(dlg.GetPath(), exp_mode, track_name, add_weather);
            break;
        }

        default:
            break;
    }

    if (error == FileError::OK) return;

    m_btn_export->SetLabel(export_label);
    ShowFileOpError(FileOpMode::EXPORT, error);
}

/* Calls controler to update unit settings when a unit choice is changed. */
void MrControlDialog::OnUnitChanged(wxCommandEvent& event)
{
    // read current settings and event source
    MrSettings settings = m_settings;
    const wxObject* source = event.GetEventObject();

    // update settings based on which control triggered the event
    if (source == m_choice_temp_unit) {
        settings.SetTempUnit(static_cast<TempUnit>(m_choice_temp_unit->GetSelection()));
    }
    else if (source == m_choice_wind_unit) {
        settings.SetWindUnit(static_cast<WindUnit>(m_choice_wind_unit->GetSelection()));
    }
    else if (source == m_choice_speed_unit) {
        settings.SetSpeedUnit(static_cast<SpeedUnit>(m_choice_speed_unit->GetSelection()));
    }
    else if (source == m_choice_dist_unit) {
        settings.SetDistUnit(static_cast<DistUnit>(m_choice_dist_unit->GetSelection()));
    }
    else if (source == m_choice_height_unit) {
        settings.SetHeightUnit(static_cast<HeightUnit>(m_choice_height_unit->GetSelection()));
    }
    else if (source == m_choice_rain_unit) {
        settings.SetRainUnit(static_cast<RainUnit>(m_choice_rain_unit->GetSelection()));
    }
    else if (source == m_choice_snow_unit) {
        settings.SetSnowUnit(static_cast<SnowUnit>(m_choice_snow_unit->GetSelection()));
    }
    else if (source == m_choice_press_unit) {
        settings.SetPressUnit(static_cast<PressUnit>(m_choice_press_unit->GetSelection()));
    }
    else {
        return;
    }

    // call controller to update settings and update unit selection in the dialog
    m_plugin->SetSettings(settings);
    UpdateSettingsSelection();
}

void MrControlDialog::OnUnitPresetChanged(wxCommandEvent& /*event*/)
{
    // read selected preset
    const UnitPreset preset = static_cast<UnitPreset>(m_choice_unit_preset->GetSelection());

    // if not "Custom", load preset, else keep current
    if (preset != UnitPreset::CUSTOM) {

        MrSettings settings = m_settings;
        settings.SetUnitPreset(preset);

        m_plugin->SetSettings(settings);
    }

    UpdateSettingsSelection();
}

void MrControlDialog::OnOpenVisAfterFetchChanged(wxCommandEvent& /*event*/)
{
    MrSettings settings = m_settings;
    settings.SetOpenVisAfterFetch(m_chk_open_vis_after_fetch->GetValue());

    m_plugin->SetSettings(settings);
}

void MrControlDialog::OnDrawDayNightChanged(wxCommandEvent& /*event*/)
{
    MrSettings settings = m_settings;
    settings.SetDrawDayNight(m_chk_draw_day_night->GetValue());

    m_plugin->SetSettings(settings);
}

void MrControlDialog::OnManualUtcOffsetChanged(wxCommandEvent&)
{
    const int selection = m_choice_manual_utc_offset->GetSelection();
    if (selection == wxNOT_FOUND) return;

    MrSettings settings = m_settings;
    settings.SetManualUtcOffset(UTC_OFFSETS_MINS[selection]);

    if (!m_plugin->SetSettings(settings)) return;

    // display times with new offset
    UpdateTimeDisplay();
}

void MrControlDialog::OnAutoUtcOffsetToggle(wxCommandEvent&)
{
    MrSettings settings = m_settings;
    settings.SetUseAutoUtcOffset(m_chk_auto_utc_offset->GetValue());

    if (!m_plugin->SetSettings(settings)) return;

    // display times with new offset; update manual offset to match
    UpdateTimeDisplay();
    UpdateSettingsSelection();
}

void MrControlDialog::OnTooltipHeaderChanged(wxCommandEvent& /*event*/)
{
    MrSettings settings = m_settings;
    settings.SetShowTooltipTime(m_chk_tooltip_time->GetValue());
    settings.SetShowTooltipPosition(m_chk_tooltip_position->GetValue());
    settings.SetShowTooltipCourse(m_chk_tooltip_course->GetValue());
    settings.SetShowTooltipSpeed(m_chk_tooltip_speed->GetValue());

    m_plugin->SetSettings(settings);
}

void MrControlDialog::OnInfo(wxCommandEvent& /*event*/)
{
    wxDialog dlg(this, wxID_ANY, _("About MeteoRewind"));
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

    // row layout flags
    const wxSizerFlags row_flags = wxSizerFlags().CenterHorizontal().Border(wxLEFT | wxRIGHT | wxTOP, 10);

    // plugin logo; skipped if failed to load
    const wxBitmap* logo = m_plugin->GetPlugInBitmap();
    if (logo && logo->IsOk()) {
        sizer->Add(new wxStaticBitmap(&dlg, wxID_ANY, *logo), row_flags);
    }

    // name and version
    wxStaticText* title = new wxStaticText(&dlg, wxID_ANY, m_plugin->GetCommonName() + wxT(" ") + wxString::FromUTF8(GetPluginVersion().c_str()));
    title->SetFont(title->GetFont().Bold().Larger());
    sizer->Add(title, row_flags);

    // description and data source/license info
    const wxString description = wxString::FromUTF8("© 2026 Grzegorz Wójcik") + wxT("\n\n")
                               + m_plugin->GetShortDescription() + wxT("\n\n")
                               + _("Developed as part of a master's thesis at the Jagiellonian University.") + wxT("\n")
                               + _("Supervisor: ") + wxString::FromUTF8("dr Iwona Grabska-Gradzińska") + wxT("\n\n")
                               + _("Weather data by Open-Meteo.com (CC BY 4.0)") + wxT("\n")
                               + _("License: GNU GPL v3 or later");
    sizer->Add(new wxStaticText(&dlg, wxID_ANY, description, wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL), row_flags);

    // link to repository
    const wxString repo_url = wxT("https://github.com/gregwojcik/meteo_rewind_pi");
    sizer->Add(new wxHyperlinkCtrl(&dlg, wxID_ANY, repo_url, repo_url), row_flags);

    // OK button
    sizer->Add(new wxButton(&dlg, wxID_OK), wxSizerFlags().CenterHorizontal().Border(wxALL, 10));

    dlg.SetSizerAndFit(sizer);
    dlg.CentreOnParent();
    dlg.ShowModal();
}

/* Helpers */

bool MrControlDialog::IsFileChecked(int file_id) const
{
    for (int idx = 0; idx < m_file_list->GetItemCount(); idx++) {
        if (m_file_list->GetItemData(idx) == file_id) {
            return m_file_list->IsItemChecked(idx);
        }
    }

    return false;
}

bool MrControlDialog::IsTrimRangeValid() const
{
    const auto [trim_start, trim_end] = GetTrimRange();
    return (trim_start < trim_end);
}

bool MrControlDialog::HasCheckedFiles() const
{
    for (int idx = 0; idx < m_file_list->GetItemCount(); idx++) {
        if (m_file_list->IsItemChecked(idx)) return true;
    }

    return false;
}

/* Fits dialog height to content. Some controls (like file list) can change their height dynamically. */
void MrControlDialog::FitDialogHeight()
{
    // fit height to content while preserving width
    SetSize(GetSize().GetWidth(), GetSizer()->ComputeFittingWindowSize(this).GetHeight());
    GetSizer()->Layout();

    // layout all notebook pages
    for (size_t page = 0; page < m_notebook->GetPageCount(); page++) {
        m_notebook->GetPage(page)->Layout();
    }
}

void MrControlDialog::UpdateFileListContent()
{
    std::vector<int> unchecked_file_ids;

    // remember unchecked files (new are added checked by default)
    for (int idx = 0; idx < m_file_list->GetItemCount(); idx++) {
        if (!m_file_list->IsItemChecked(idx)) {
            unchecked_file_ids.push_back(static_cast<int>(m_file_list->GetItemData(idx)));
        }
    }

    // silence events while rebuilding list (prevents unnecesary OnFileCheckToggle calls)
    const wxEventBlocker event_blocker(m_file_list);

    // remove all previous items from file list
    m_file_list->DeleteAllItems();

    // rebuild list with current file entries from model; return their checked state
    for (const auto& entry : m_model.GetFiles().entries) {

        const wxFileName fn(wxString(entry.file_path.c_str()));
        const long idx = m_file_list->InsertItem(m_file_list->GetItemCount(), fn.GetFullName());

        // store file id for identification in events
        m_file_list->SetItemData(idx, entry.file_id);

        // preserve checked state for existing entries; new entries stay checked
        const bool is_checked = std::find(unchecked_file_ids.begin(), unchecked_file_ids.end(), entry.file_id) == unchecked_file_ids.end();
        m_file_list->CheckItem(idx, is_checked);
        m_file_list->SetItem(idx, 1, wxString::FromUTF8(FormatTimestamp(entry.stats.time_min, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str()));
        m_file_list->SetItem(idx, 2, wxString::FromUTF8(FormatTimestamp(entry.stats.time_max, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str()));
    }
}

void MrControlDialog::UpdateFileListTime()
{
    // read current offset from settings
    const wxString offset = wxString::FromUTF8(FormatUtcOffset(m_settings.GetUtcOffset()).c_str());

    // apply offset to column headers
    wxListItem column;
    column.SetText(wxString::Format(wxT("Start (%s)"), offset));
    m_file_list->SetColumn(1, column);
    column.SetText(wxString::Format(wxT("End (%s)"), offset));
    m_file_list->SetColumn(2, column);

    // iterate over file list content and update timestamps
    for (long row = 0; row < m_file_list->GetItemCount(); row++) {
        const int file_id = static_cast<int>(m_file_list->GetItemData(row));
        const auto entry = std::find_if(m_model.GetFiles().entries.begin(), m_model.GetFiles().entries.end(),
            [file_id](const auto& item) { return item.file_id == file_id; });
        if (entry == m_model.GetFiles().entries.end()) continue;

        m_file_list->SetItem(row, 1, wxString::FromUTF8(FormatTimestamp(entry->stats.time_min, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str()));
        m_file_list->SetItem(row, 2, wxString::FromUTF8(FormatTimestamp(entry->stats.time_max, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str()));
    }
}

void MrControlDialog::UpdateFileListSize()
{
    UpdateFileListWidth();
    UpdateFileListHeight();
}

/* Fits date columns to their content so dates are never cut. */
void MrControlDialog::UpdateFileListWidth()
{
    if (m_file_list->GetItemCount() == 0) return;

    m_file_list->SetColumnWidth(1, wxLIST_AUTOSIZE);
    m_file_list->SetColumnWidth(2, wxLIST_AUTOSIZE);
}

/* Sets list height to fit all rows. Minimal height is 3 rows. Manages horizontal scrollbar. */
void MrControlDialog::UpdateFileListHeight()
{
    const int min_rows = 3;
    const int item_count = m_file_list->GetItemCount();
    const int rows_count = (item_count > min_rows) ? item_count : min_rows;

    wxRect row_rect;

    // get row rectangle; if list is empty, insert temp row just to calculate height
    if (item_count == 0) {
        m_file_list->InsertItem(0, wxEmptyString);
        m_file_list->GetItemRect(0, row_rect);
        m_file_list->DeleteItem(0);
    }
    else {
        m_file_list->GetItemRect(m_file_list->GetTopItem(), row_rect);
    }

    if (row_rect.IsEmpty()) return;

    // sum column widths; horizontal scrollbar shows when they exceed list's client width
    int columns_width = 0;
    for (int col = 0; col < m_file_list->GetColumnCount(); col++) {
        columns_width += m_file_list->GetColumnWidth(col);
    }

    // check if horizontal scrollbar will appear; if so, we need to add its' height to the list
    const bool has_scroll_line = (columns_width > m_file_list->GetClientSize().GetWidth()) && (item_count >= rows_count);

    const int scroll_height = has_scroll_line ? wxSystemSettings::GetMetric(wxSYS_HSCROLL_Y, m_file_list) : 0;
    const int list_height = row_rect.GetTop() + (rows_count * row_rect.GetHeight());
    const int border_height = m_file_list->GetWindowBorderSize().GetHeight();

    m_file_list->SetMinSize(wxSize(-1, list_height + border_height + scroll_height));
}

void MrControlDialog::UpdateFileListSort()
{
    // get current sort indicator; if no sort is set, return early
    if (m_file_list->GetSortIndicator() < 0) return;

    m_file_list->SortItems(&MrControlDialog::CompareFileListItems, reinterpret_cast<wxIntPtr>(this));
}

/**
 * Updates the trim range based on the current state of the checked files, displays it in trim pickers (UTC + offset).
 * Unchecked boundaries follow checked files' range, checked keep user's value. If reset is true, both gets reverted to default values (checked files' range).
 */
void MrControlDialog::UpdateTrimRange(bool reset)
{
    const int offset_mins = m_settings.GetUtcOffset();

    // set label with current offset
    m_box_trim->SetLabel(wxString::Format(wxT("Time Trim (%s)"), wxString::FromUTF8(FormatUtcOffset(offset_mins).c_str())));

    const auto file_ids = GetCheckedFilesIds();

    // if no files are checked, disable trim controls; keep user's trim values
    if (file_ids.empty()) {

#ifdef __WXMSW__
        // display disabled native date/time pickers as empty
        ::SendMessage(static_cast<HWND>(m_date_trim_start->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"' '"));
        ::SendMessage(static_cast<HWND>(m_date_trim_end->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"' '"));
        ::SendMessage(static_cast<HWND>(m_time_trim_start->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"' '"));
        ::SendMessage(static_cast<HWND>(m_time_trim_end->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"' '"));
#endif

        return;
    }

    // get min/max time from checked files; match control precision (up to minutes)
    auto [range_min, range_max] = m_model.GetFilesTimeRange(file_ids);
    range_min -= wxDateTime(range_min).GetSecond(wxDateTime::UTC);
    range_max += 60 - wxDateTime(range_max).GetSecond(wxDateTime::UTC);

#ifdef __WXMSW__
    // restore date display and show native time pickers without seconds
    ::SendMessage(static_cast<HWND>(m_date_trim_start->GetHandle()), DTM_SETFORMAT, 0, 0);
    ::SendMessage(static_cast<HWND>(m_date_trim_end->GetHandle()), DTM_SETFORMAT, 0, 0);
    ::SendMessage(static_cast<HWND>(m_time_trim_start->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"HH':'mm"));
    ::SendMessage(static_cast<HWND>(m_time_trim_end->GetHandle()), DTM_SETFORMAT, 0, reinterpret_cast<LPARAM>(L"HH':'mm"));
#endif

    // set trim range; keep user's selection if checkbox checked; on reset, force default
    if ((reset) || (!m_chk_trim_start->GetValue())) m_trim_start = range_min;
    if ((reset) || (!m_chk_trim_end->GetValue())) m_trim_end = range_max;

    // display trim range in pickers; shift UTC by offset
    const std::time_t offset_s = offset_mins * static_cast<std::time_t>(MINUTE_SEC);
    const auto dt_start = wxDateTime(m_trim_start + offset_s).GetTm(wxDateTime::UTC);
    const auto dt_end = wxDateTime(m_trim_end + offset_s).GetTm(wxDateTime::UTC);

    m_date_trim_start->SetValue(wxDateTime(dt_start.mday, dt_start.mon, dt_start.year));
    m_time_trim_start->SetTime(dt_start.hour, dt_start.min, 0);
    m_date_trim_end->SetValue(wxDateTime(dt_end.mday, dt_end.mon, dt_end.year));
    m_time_trim_end->SetTime(dt_end.hour, dt_end.min, 0);
}

/**
 * Updates track summary info based on current data state (result of processing). Displays:
 * - number of checked/total files and nuber of track points
 * - time range of track points (UTC +/- offset)
 * - time span of track points (day:hour:minute) (difference between first and last points)
*/
void MrControlDialog::UpdateTrackSummary()
{
    // set default text color
    m_txt_track_summary->SetForegroundColour(GetForegroundColour());

    if (!m_model.HasFiles()) {
        m_txt_track_summary->SetLabel(wxT("No files loaded."));
        return;
    }

    if (!HasCheckedFiles()) {
        m_txt_track_summary->SetLabel(wxT("No files checked."));
        return;
    }

    if (!IsTrimRangeValid()) {
        m_txt_track_summary->SetForegroundColour(wxColour(255, 0, 0));
        m_txt_track_summary->SetLabel(wxT("Start must be earlier than End."));
        return;
    }

    if (m_plugin->HasProcessInputChanged()) {
        m_txt_track_summary->SetLabel(wxT("Updating track..."));
        return;
    }

    if (!m_model.HasTrack()) {
        m_txt_track_summary->SetForegroundColour(wxColour(255, 0, 0));
        m_txt_track_summary->SetLabel(wxT("No track points remain after processing."));
        return;
    }

    const auto& track = m_model.GetTrack();
    const std::time_t range_min = track.segments.front().points.front().timestamp;
    const std::time_t range_max = track.segments.back().points.back().timestamp;
    const long long total_minutes = static_cast<long long>(std::difftime(range_max, range_min)) / 60;
    const long long days = total_minutes / (24LL * 60);
    const long long hours = (total_minutes / 60) % 24;
    const long long minutes = total_minutes % 60;

    const wxString time_min = wxString::FromUTF8(FormatTimestamp(range_min, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str());
    const wxString time_max = wxString::FromUTF8(FormatTimestamp(range_max, "%d.%m.%Y %H:%M", m_settings.GetUtcOffset()).c_str());
    const wxString offset = wxString::FromUTF8(FormatUtcOffset(m_settings.GetUtcOffset()).c_str());

    // clang-format off
    m_txt_track_summary->SetLabel(wxString::Format(
        wxT("Files: %d / %d checked - (%d points)\n")
        wxT("Time range (%s): %s - %s\n")
        wxT("Time span: %lldd %lldh %lldm"),
        static_cast<int>(GetCheckedFilesIds().size()), static_cast<int>(m_model.GetFiles().entries.size()), m_model.GetProcessStats().pt_count,
        offset, time_min, time_max,
        days, hours, minutes
    ));
    // clang-format on
}

void MrControlDialog::UpdateWeatherStatus()
{
    const auto& track = m_model.GetTrack();
    const int total = static_cast<int>(track.sampled_points.size());
    wxColour indctr_color;

    // gray = no track
    if (total == 0 || !IsTrimRangeValid()) {
        indctr_color = wxColour(128, 128, 128);
        m_txt_weather_status->SetLabel(wxT("Coverage: None."));
    }
    else {
        int fetched = 0;
        const auto& weather = m_model.GetWeather();

        // check how many sampled points has data in model
        for (const auto& index : track.sampled_points) {
            const auto& point = index.GetPoint(track);
            if (weather.Find(point)) fetched++;
        }

        // red = no fetched pts
        if (fetched == 0) {
            indctr_color = wxColour(255, 0, 0);
            m_txt_weather_status->SetLabel(wxString::Format(
                wxT("Coverage: None (%d / %d points)"), fetched, total));
        }
        // yellow = partial fetch
        else if (fetched < total) {
            indctr_color = wxColour(220, 160, 0);
            m_txt_weather_status->SetLabel(wxString::Format(
                wxT("Coverage: Partial (%d / %d points)"), fetched, total));
        }
        // green = all points fetched
        else {
            indctr_color = wxColour(0, 160, 0);
            m_txt_weather_status->SetLabel(wxString::Format(
                wxT("Coverage: Complete (%d / %d points)"), fetched, total));
        }
    }

    // draw bitmap dot for weather coverage
    const wxSize indctr_size = FromDIP(wxSize(16, 16));
    wxBitmap indctr_bitmap(indctr_size);
    wxMemoryDC dc(indctr_bitmap);
    dc.SetBackground(wxBrush(m_bmp_weather_indctr->GetParent()->GetBackgroundColour()));
    dc.Clear();
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(indctr_color));
    dc.DrawEllipse(1, 1, indctr_size.x - 2, indctr_size.y - 2);
    dc.SelectObject(wxNullBitmap);

    m_bmp_weather_indctr->SetBitmap(indctr_bitmap);
}

void MrControlDialog::UpdateExportMode()
{
    const bool has_track = m_model.HasTrack();

    // reset "Processed" mode options if no track is available
    if (!has_track) {
        m_chk_exp_name->SetValue(false);
        m_chk_exp_weather->SetValue(false);
    }

    m_radbtn_exp_prc_mode->SetValue(has_track);
    m_radbtn_exp_src_mode->SetValue(!has_track);
}

void MrControlDialog::UpdateExportPreview()
{
    const int offset_mins = m_settings.GetUtcOffset();
    const wxString offset = wxString::FromUTF8(FormatUtcOffset(offset_mins).c_str());

    wxString status;
    wxString tracks = wxT("-");
    wxString segments = wxT("-");
    wxString points = wxT("-");
    wxString time_start = wxT("-");
    wxString time_end = wxT("-");
    wxString weather_points = wxT("-");

    switch (GetSelectedExportMode()) {

        case ExportMode::SOURCE: {

            if (!HasCheckedFiles()) {
                status = wxT("No source files checked.");
                break;
            }

            int track_count = 0;
            int segment_count = 0;
            int point_count = 0;
            std::time_t time_min = 0;
            std::time_t time_max = 0;

            // loop over all checked files and sum stats
            for (const auto& entry : m_model.GetFiles().entries) {

                if (!IsFileChecked(entry.file_id)) continue;

                // get entry stats
                const auto& stats = entry.stats;

                track_count += stats.trk_count;
                segment_count += stats.seg_count;
                point_count += stats.pt_count;

                // find min/max time across all checked files
                if ((time_min == 0) || (stats.time_min < time_min)) {
                    time_min = stats.time_min;
                }
                if ((time_max == 0) || (stats.time_max > time_max)) {
                    time_max = stats.time_max;
                }
            }

            status = wxT("Ready to export.");
            tracks = wxString::Format(wxT("%d"), track_count);
            segments = wxString::Format(wxT("%d"), segment_count);
            points = wxString::Format(wxT("%d"), point_count);
            weather_points = wxT("0");

            const wxString time_min_str = wxString::FromUTF8(FormatTimestamp(time_min, "%d.%m.%Y %H:%M", offset_mins).c_str());
            const wxString time_max_str = wxString::FromUTF8(FormatTimestamp(time_max, "%d.%m.%Y %H:%M", offset_mins).c_str());
            time_start = wxString::Format(wxT("%s (%s)"), time_min_str, offset);
            time_end = wxString::Format(wxT("%s (%s)"), time_max_str, offset);
            break;
        }

        case ExportMode::PROCESSED: {

            if (!m_model.HasTrack()) {
                status = wxT("No processed track available.");
                break;
            }

            const auto& track = m_model.GetTrack();

            const int segment_count = static_cast<int>(track.segments.size());
            int point_count = 0;
            int weather_count = 0;
            std::time_t time_min = 0;
            std::time_t time_max = 0;

            // loop over all segments and points in processed track
            for (const auto& segment : track.segments) {
                for (const auto& point : segment.points) {
                    point_count++;

                    // find min/max time across all track points
                    if ((time_min == 0) || (point.timestamp < time_min)) {
                        time_min = point.timestamp;
                    }
                    if ((time_max == 0) || (point.timestamp > time_max)) {
                        time_max = point.timestamp;
                    }

                    if (m_chk_exp_weather->GetValue()
                        && m_model.GetWeather().Find(point)) {
                        weather_count++;
                    }
                }
            }

            status = wxT("Ready to export.");
            tracks = wxT("1");
            segments = wxString::Format(wxT("%d"), segment_count);
            points = wxString::Format(wxT("%d"), point_count);
            weather_points = wxString::Format(wxT("%d"), weather_count);

            const wxString time_min_str = wxString::FromUTF8(FormatTimestamp(time_min, "%d.%m.%Y %H:%M", offset_mins).c_str());
            const wxString time_max_str = wxString::FromUTF8(FormatTimestamp(time_max, "%d.%m.%Y %H:%M", offset_mins).c_str());
            time_start = wxString::Format(wxT("%s (%s)"), time_min_str, offset);
            time_end = wxString::Format(wxT("%s (%s)"), time_max_str, offset);
            break;
        }

        default:
            break;
    }

    // set final labels in export preview section
    m_txt_exp_status->SetLabel(status);
    m_txt_exp_tracks->SetLabel(tracks);
    m_txt_exp_segments->SetLabel(segments);
    m_txt_exp_points->SetLabel(points);
    m_txt_exp_time_start->SetLabel(time_start);
    m_txt_exp_time_end->SetLabel(time_end);
    m_txt_exp_weather_points->SetLabel(weather_points);
}

/* Updates all Settings page controls with current settings; used on init and when one setting changes state of other settings. */
void MrControlDialog::UpdateSettingsSelection()
{
    /* Units */
    m_choice_unit_preset->SetSelection(static_cast<int>(m_settings.GetUnitPreset()));
    m_choice_temp_unit->SetSelection(static_cast<int>(m_settings.GetTempUnit()));
    m_choice_wind_unit->SetSelection(static_cast<int>(m_settings.GetWindUnit()));
    m_choice_speed_unit->SetSelection(static_cast<int>(m_settings.GetSpeedUnit()));
    m_choice_dist_unit->SetSelection(static_cast<int>(m_settings.GetDistUnit()));
    m_choice_height_unit->SetSelection(static_cast<int>(m_settings.GetHeightUnit()));
    m_choice_rain_unit->SetSelection(static_cast<int>(m_settings.GetRainUnit()));
    m_choice_snow_unit->SetSelection(static_cast<int>(m_settings.GetSnowUnit()));
    m_choice_press_unit->SetSelection(static_cast<int>(m_settings.GetPressUnit()));

    /* Time */
    const bool use_auto = m_settings.GetUseAutoUtcOffset();

    // select applied offset (manual or auto) in choice control; if not found, keep previous selection
    const auto* const offsets_end = std::end(UTC_OFFSETS_MINS);
    const auto* const offset_it = std::find(std::begin(UTC_OFFSETS_MINS), offsets_end, m_settings.GetUtcOffset());
    if (offset_it != offsets_end) m_choice_manual_utc_offset->SetSelection(static_cast<int>(offset_it - std::begin(UTC_OFFSETS_MINS)));

    m_choice_manual_utc_offset->Enable(!use_auto);
    m_chk_auto_utc_offset->SetValue(use_auto);

    /* Behavior */
    m_chk_open_vis_after_fetch->SetValue(m_settings.GetOpenVisAfterFetch());
    m_chk_draw_day_night->SetValue(m_settings.GetDrawDayNight());

    /* Tooltip Header */
    m_chk_tooltip_time->SetValue(m_settings.GetShowTooltipTime());
    m_chk_tooltip_position->SetValue(m_settings.GetShowTooltipPosition());
    m_chk_tooltip_course->SetValue(m_settings.GetShowTooltipCourse());
    m_chk_tooltip_speed->SetValue(m_settings.GetShowTooltipSpeed());
}

/* Updates controls that display time. */
void MrControlDialog::UpdateTimeDisplay()
{
    UpdateFileListTime();
    UpdateTrimRange();
    UpdateTrackSummary();
    UpdateExportPreview();
}

void MrControlDialog::ToggleFileControls(bool state)
{
    m_file_list->Enable(state);
    m_btn_add_file->Enable(state);

    if (!state) {
        m_btn_remove_file->Enable(false);
        return;
    }

    const long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    m_btn_remove_file->Enable(idx >= 0);
}

void MrControlDialog::ToggleTrimControls(bool state)
{
    m_chk_trim_start->Enable(state);
    m_chk_trim_end->Enable(state);

    m_date_trim_start->Enable(state && m_chk_trim_start->GetValue());
    m_time_trim_start->Enable(state && m_chk_trim_start->GetValue());
    m_date_trim_end->Enable(state && m_chk_trim_end->GetValue());
    m_time_trim_end->Enable(state && m_chk_trim_end->GetValue());

    m_btn_trim_reset->Enable(state);
}

void MrControlDialog::ToggleFetchButton(bool state)
{
    m_btn_fetch->Enable(
        (state)
        && (!m_plugin->IsFileWorking())
        && (!m_plugin->IsFetching())
        && (!m_plugin->HasProcessInputChanged())
        && (m_model.HasTrack())
        && (m_model.HasMissingTrackWeather()));
}

void MrControlDialog::ToggleVisSection(bool state)
{
    m_choice_scalar1->Enable(state);
    m_choice_scalar2->Enable(state);
    m_choice_vector->Enable(state);
    m_choice_symbol->Enable(state);
}

void MrControlDialog::ToggleExportSection(bool state)
{
    state = (state) && (!m_plugin->IsFileWorking()) && (!m_plugin->IsFetching());
    const bool has_track = m_model.HasTrack();
    const bool has_sources = HasCheckedFiles();
    const bool track_current = (state) && (has_track) && (!m_plugin->HasProcessInputChanged());

    m_radbtn_exp_prc_mode->Enable(track_current);
    m_radbtn_exp_src_mode->Enable(state && has_sources);

    switch (GetSelectedExportMode()) {

        case ExportMode::PROCESSED:
            m_chk_exp_name->Enable(track_current);
            m_txt_exp_name->Enable((track_current) && (m_chk_exp_name->GetValue()));
            m_chk_exp_weather->Enable((track_current) && (m_model.HasTrackWeather()));
            m_btn_export->Enable(track_current);
            break;

        case ExportMode::SOURCE:
            m_chk_exp_name->Enable(false);
            m_txt_exp_name->Enable(false);
            m_chk_exp_weather->Enable(false);
            m_btn_export->Enable(state && has_sources);
            break;

        default:
            break;
    }
}

/* Populates unit choices in settings page.

    Takes:
    - `choice`: pointer to the wxChoice control to populate
    - `unit_defs`: array of unit definitions to use for populating the choices
*/
template <typename Unit, std::size_t N>
void MrControlDialog::BuildUnitChoices(wxChoice* choice, const UnitDef<Unit> (&unit_defs)[N])
{
    // add all units form `unit_def` to choice control
    for (const auto& def : unit_defs) {
        choice->Append(def.label);
    }
}

void MrControlDialog::BuildScalarChoices()
{
    const std::array<wxBitmapComboBox*, 2> choices = {m_choice_scalar1, m_choice_scalar2};

    // run and build list for both scalar choices
    for (auto* choice : choices) {

        choice->Clear();

        for (const auto& def : SCALAR_PARAMS) {
            // add to list, store id as client data
            choice->Append(def.label, m_img_engine.GetParamIcon(def.id), reinterpret_cast<void*>(static_cast<intptr_t>(def.id))); // NOLINT(performance-no-int-to-ptr)
        }

        choice->SetSelection(0);
    }
}

void MrControlDialog::BuildVectorChoices()
{
    // rebuild vector choices
    m_choice_vector->Clear();

    for (const auto& def : VECTOR_PARAMS) {
        // add to list, store id as client data
        m_choice_vector->Append(def.label, m_img_engine.GetParamIcon(def.id), reinterpret_cast<void*>(static_cast<intptr_t>(def.id))); // NOLINT(performance-no-int-to-ptr)
    }

    m_choice_vector->SetSelection(0);
}

void MrControlDialog::BuildSymbolChoices()
{
    // rebuild symbol choices (weather code only)
    m_choice_symbol->Clear();

    m_choice_symbol->Append(wxT("(None)"), m_img_engine.GetParamIcon(VectorParam::NONE));
    m_choice_symbol->Append(wxT("Weather Code"), m_img_engine.GetWeatherCodeParamIcon());

    m_choice_symbol->SetSelection(0);
}

void MrControlDialog::ShowFileOpError(FileOpMode op_mode, FileError error)
{
    wxString title = wxT("File Error");

    switch (op_mode) {

        case FileOpMode::PARSE:
            title = wxT("Import Error");
            break;

        case FileOpMode::PROCESS:
            title = wxT("Process Error");
            break;

        case FileOpMode::EXPORT:
            title = wxT("Export Error");
            break;

        default:
            break;
    }

    wxString err_msg;
    int icon = wxICON_ERROR;

    switch (error) {
        case FileError::ERR_DUPLICATED_FILE:
            err_msg = wxT("This file is already in the list.");
            icon = wxICON_INFORMATION;
            break;

        case FileError::ERR_FILE_LIMIT_REACHED:
            err_msg = wxT("Maximum number of files reached. Remove a file before adding another one.");
            icon = wxICON_INFORMATION;
            break;

        case FileError::ERR_FILE_NOT_FOUND:
            err_msg = wxT("Selected file could not be found. Try again or choose another file.");
            break;

        case FileError::ERR_FILE_MALFORMED:
            err_msg = wxT("Selected file is malformed. Try again or choose another file.");
            break;

        case FileError::ERR_TRACKS_NOT_FOUND:
            if (op_mode == FileOpMode::PARSE) {
                err_msg = wxT("No usable track points were found. Check that the GPX contains a track points with lat, lon, and time.");
            }
            else if (op_mode == FileOpMode::EXPORT) {
                err_msg = wxT("No processed track is available to export. Process the checked files first.");
            }
            break;

        case FileError::ERR_EXPORT_FAILED:
            err_msg = wxT("The GPX file could not be exported. Try again or choose another file path.");
            break;

        case FileError::ERR_OUT_OF_MEMORY:
            if (op_mode == FileOpMode::PARSE) {
                err_msg = wxT("This GPX file is too large to import. Split it into smaller files or try different file.");
            }
            else if (op_mode == FileOpMode::PROCESS) {
                err_msg = wxT("There is not enough memory to process these tracks. Select fewer files or shorter time range.");
            }
            else if (op_mode == FileOpMode::EXPORT) {
                err_msg = wxT("There is not enough memory to export the GPX file. Select fewer files or shorter time range.");
            }
            break;

        case FileError::ERR_OPERATION_IN_PROGRESS:
            err_msg = wxT("Another operation is still running. Wait for it to finish and try again.");
            title = wxT("Operation In Progress");
            icon = wxICON_INFORMATION;
            break;

        case FileError::ERR:
        case FileError::ERR_INTERNAL:
            err_msg = wxT("The operation could not be completed. Try again. If the problem continues, restart OpenCPN.");
            break;
    }

    wxMessageBox(err_msg, title, wxOK | icon, this);
}

void MrControlDialog::ShowFetchError(FetchError error)
{
    wxString msg;
    int icon = wxICON_ERROR;

    switch (error) {
        case FetchError::ERR_CONNECTION:
            msg = wxT("Could not connect to API.\nCheck your connection and try again.");
            break;

        case FetchError::ERR_ALL_FAILED:
            msg = wxT("Could not fetch any points.\nError could be caused by API limits, monitor your usage.\nYou can retry by clicking 'Get Missing Data' later.");
            break;

        case FetchError::ERR_PARTIAL:
            msg = wxT("Some points could not be fetched.\nError could be caused by API limits, monitor your usage.\nYou can retry by clicking 'Get Missing Data'.");
            icon = wxICON_WARNING;
            break;

        case FetchError::ERR_CANCELLED:
            msg = wxT("Fetch was cancelled.\nIt can be resumed by clicking 'Get Missing Data' button.");
            icon = wxICON_INFORMATION;
            break;

        case FetchError::ERR:
        case FetchError::ERR_INTERNAL:
            msg = wxT("An internal error occurred.\nYou can retry by clicking 'Get Missing Data'.");
            break;

        default:
            msg = wxT("How did we get here?");
            break;
    }

    wxMessageBox(msg, wxT("Fetch Error"), wxOK | icon, this);
}

int wxCALLBACK MrControlDialog::CompareFileListItems(wxIntPtr first_id, wxIntPtr second_id, wxIntPtr sort_data)
{
    const auto* dialog = reinterpret_cast<const MrControlDialog*>(sort_data); // NOLINT(performance-no-int-to-ptr)
    const auto& entries = dialog->m_model.GetFiles().entries;

    const FileEntry* first_ptr = nullptr;
    const FileEntry* second_ptr = nullptr;

    // find file entries with given ids
    for (const auto& entry : entries) {
        if (entry.file_id == static_cast<int>(first_id)) first_ptr = &entry;
        if (entry.file_id == static_cast<int>(second_id)) second_ptr = &entry;
        if (first_ptr && second_ptr) break;
    }

    if (!first_ptr || !second_ptr) return 0;

    const auto& first = *first_ptr;
    const auto& second = *second_ptr;

    // compare entries based on set sort indicator (0 - filename, 1 - start time, 2 - end time)
    int result = 0;
    switch (dialog->m_file_list->GetSortIndicator()) {

        case 0: {
            const wxFileName first_path(wxString(first.file_path.c_str()));
            const wxFileName second_path(wxString(second.file_path.c_str()));
            result = first_path.GetFullName().CmpNoCase(second_path.GetFullName());
            break;
        }

        case 1:
            result = static_cast<int>(first.stats.time_min > second.stats.time_min)
                   - static_cast<int>(first.stats.time_min < second.stats.time_min);
            break;

        case 2:
            result = static_cast<int>(first.stats.time_max > second.stats.time_max)
                   - static_cast<int>(first.stats.time_max < second.stats.time_max);
            break;

        default:
            break;
    }

    // handle equal values (smaller file id wins)
    if (result == 0) {
        result = static_cast<int>(first.file_id > second.file_id) - static_cast<int>(first.file_id < second.file_id);
    }

    // return result based on sort type (asc/desc)
    return dialog->m_file_list->IsAscendingSortIndicator() ? result : -result;
}
