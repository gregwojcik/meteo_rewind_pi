#include <algorithm>

#include <wx/sizer.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/filedlg.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/filename.h>
#include <wx/datectrl.h>
#include <wx/dateevt.h>
#include <wx/notebook.h>
#include <wx/panel.h>

#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>
#endif

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"
#include "mr_img_engine.h"
#include "mr_utils.h"


namespace {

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

}


/* Constructor */
MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin, const MrModel& model, const MrImgEngine& img_engine)
    : wxDialog(parent, wxID_ANY, _("Meteo Rewind"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin),
      m_model(model),
      m_img_engine(img_engine),
      m_file_list(nullptr),
      m_btn_add_file(nullptr),
      m_btn_remove_file(nullptr),
      m_txt_tracks_summary(nullptr),
      m_date_from(nullptr),
      m_date_to(nullptr),
      m_btn_process(nullptr),
      m_btn_export(nullptr),
      m_chk_api_basic(nullptr),
      m_chk_api_marine(nullptr),
      m_btn_fetch(nullptr),
      m_choice_scalar1(nullptr),
      m_choice_scalar2(nullptr),
      m_choice_vector(nullptr),
      m_chk_weather_code(nullptr),
      m_btn_info(nullptr)
{

    /* Main sizer */
    wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);
    wxNotebook* notebook = new wxNotebook(this, wxID_ANY);

    /* Pages */
    wxPanel* data_page = new wxPanel(notebook);
    wxPanel* vis_page = new wxPanel(notebook);
    wxPanel* settings_page = new wxPanel(notebook);


    /* ************************* */
    /* TAB 1 - Data & Fetch      */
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

    // `File list`, scrollable, fixed size (maybe to change later)
    {
        m_file_list = new wxListCtrl(data_page, wxID_ANY, wxDefaultPosition, wxSize(-1, 120), wxLC_REPORT | wxLC_SINGLE_SEL);
        m_file_list->EnableCheckBoxes(true);

        m_file_list->InsertColumn(0, wxT("Filename"), wxLIST_FORMAT_LEFT, 170);
        m_file_list->InsertColumn(1, wxT("Start Date"), wxLIST_FORMAT_LEFT, 110);
        m_file_list->InsertColumn(2, wxT("End Date"), wxLIST_FORMAT_LEFT, 110);
        m_file_list->InsertColumn(3, wxT("Points"), wxLIST_FORMAT_LEFT, 80);

        file_sizer->Add(m_file_list, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // `Tracks Summary`, read-only text box, shows aggregated scan info from checked files
    {
        wxStaticBoxSizer* summary_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Tracks Summary"));

        m_txt_tracks_summary = new wxTextCtrl(data_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(-1, 56), wxTE_MULTILINE | wxTE_READONLY | wxTE_NO_VSCROLL);
        
        summary_sizer->Add(m_txt_tracks_summary, 0, wxEXPAND | wxALL, 6);
        file_sizer->Add(summary_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // `Analysis range` date pickers row
    {
        file_sizer->AddSpacer(6);
        wxBoxSizer* date_row = new wxBoxSizer(wxHORIZONTAL);

        date_row->Add(new wxStaticText(data_page, wxID_ANY, wxT("From:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        m_date_from = new wxDatePickerCtrl(data_page, wxID_ANY);
        date_row->Add(m_date_from, 1, wxRIGHT, 12);

        date_row->Add(new wxStaticText(data_page, wxID_ANY, wxT("To:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        m_date_to = new wxDatePickerCtrl(data_page, wxID_ANY);
        date_row->Add(m_date_to, 1);

        file_sizer->Add(date_row, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // `Process Files` button, parses checked files and triggers sampling
    {
        m_btn_process = new wxButton(data_page, wxID_ANY, wxT("Process Files"));
        m_btn_process->Enable(false);

        file_sizer->Add(m_btn_process, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);
    }

    // `Export Tracks` button, exports processed track to a GPX file
    {
        m_btn_export = new wxButton(data_page, wxID_ANY, wxT("Export to GPX"));
        m_btn_export->Enable(false);

        file_sizer->Add(m_btn_export, 0, wxEXPAND | wxALL, 6);
    }


    /* API */
    wxStaticBoxSizer* api_sizer = new wxStaticBoxSizer(wxVERTICAL, data_page, wxT("Weather Data"));

    // API selection checkboxes row
    {
        wxBoxSizer* api_row = new wxBoxSizer(wxHORIZONTAL);

        api_row->Add(new wxStaticText(data_page, wxID_ANY, wxT("APIs:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

        m_chk_api_basic = new wxCheckBox(data_page, wxID_ANY, wxT("Basic"));
        m_chk_api_basic->SetValue(false);

        m_chk_api_marine = new wxCheckBox(data_page, wxID_ANY, wxT("Marine"));
        m_chk_api_marine->SetValue(false);

        api_row->Add(m_chk_api_basic, 0, wxRIGHT, 8);
        api_row->Add(m_chk_api_marine, 0);

        api_sizer->Add(api_row, 0, wxALL, 6);
    }

    // `Fetch Data` button, enabled after file processing, triggers data fetching
    {
        m_btn_fetch = new wxButton(data_page, wxID_ANY, wxT("Fetch Data"));
        m_btn_fetch->Enable(false);

        api_sizer->Add(m_btn_fetch, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    data_sizer->Add(file_sizer, 0, wxEXPAND | wxALL, 10);
    data_sizer->Add(api_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    data_page->SetSizer(data_sizer);


    /* ************************* */
    /* TAB 2 - Visualization     */
    /* ************************* */
    wxBoxSizer* vis_sizer = new wxBoxSizer(wxVERTICAL);

    /* Param Selection */
    wxStaticBoxSizer* layers_sizer = new wxStaticBoxSizer(wxVERTICAL, vis_page, wxT("Route Layers"));

    // Grid for parameter selection (2 cols, 4 rows)
    wxFlexGridSizer* param_grid = new wxFlexGridSizer(2, 8, 10);
    param_grid->AddGrowableCol(1, 1);

    // `Primary` parameter, lets to choose main scalar
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Left scalar:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_scalar1 = new MrParamComboBox(
            vis_page, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
            0, nullptr, wxCB_READONLY);

        param_grid->Add(m_choice_scalar1, 1, wxEXPAND);
    }

    // `Secondary` parameter, lets to choose additional scalar
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Right scalar:")), 0, wxALIGN_CENTER_VERTICAL);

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

    // `Symbols` parameter, checkboxes for discrete parameters (for now only WeatherCode)
    {
        param_grid->Add(new wxStaticText(vis_page, wxID_ANY, wxT("Symbols:")), 0, wxALIGN_CENTER_VERTICAL);

        m_chk_weather_code = new wxCheckBox(vis_page, wxID_ANY, wxT("Weather Code"));

        param_grid->Add(m_chk_weather_code, 0, wxALIGN_CENTER_VERTICAL);
    }

    wxStaticText* side_info = new wxStaticText(
        vis_page,
        wxID_ANY,
        wxT("Left and right refer to the corresponding sides of the track on the map."));

    layers_sizer->Add(param_grid, 0, wxEXPAND | wxALL, 6);
    layers_sizer->Add(side_info, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    vis_sizer->Add(layers_sizer, 0, wxEXPAND | wxALL, 10);
    vis_sizer->AddStretchSpacer(1);
    vis_page->SetSizer(vis_sizer);


    /* ************************* */
    /* TAB 3 - Settings          */
    /* ************************* */

    wxBoxSizer* settings_sizer = new wxBoxSizer(wxVERTICAL);

    // `Info` button
    {
        m_btn_info = new wxButton(settings_page, wxID_ANY, wxT("More Info"));
        settings_sizer->AddStretchSpacer(1);
        settings_sizer->Add(m_btn_info, 0, wxEXPAND | wxALL, 10);
    }

    settings_page->SetSizer(settings_sizer);


    /* ************************* */
    /*          Layout           */
    /* ************************* */
    notebook->AddPage(data_page, wxT(" Data && Fetch "), true);
    notebook->AddPage(vis_page, wxT(" Visualization "));
    notebook->AddPage(settings_page, wxT(" Settings "));

    main_sizer->Add(notebook, 1, wxEXPAND | wxALL, 10);

    wxFont section_font = file_sizer->GetStaticBox()->GetFont();
    section_font.SetWeight(wxFONTWEIGHT_BOLD);
    file_sizer->GetStaticBox()->SetFont(section_font);
    api_sizer->GetStaticBox()->SetFont(section_font);
    layers_sizer->GetStaticBox()->SetFont(section_font);

    // build choices for scalars and vectors based on selected APIs
    RebuildScalarChoices();
    RebuildVectorChoices();
    RebuildSymbolChoices();

    // toggle visibility of sections at init
    ToggleApiSection(false);
    ToggleVisSection(false);

    SetSizerAndFit(main_sizer);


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

    m_btn_process->Bind(wxEVT_BUTTON, &MrControlDialog::OnProcessFiles, this);
    m_btn_export->Bind(wxEVT_BUTTON, &MrControlDialog::OnExportTracks, this);

    m_chk_api_basic->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnApiSelectionChanged, this);
    m_chk_api_marine->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnApiSelectionChanged, this);
    m_btn_fetch->Bind(wxEVT_BUTTON, &MrControlDialog::OnFetchTrack, this);

    m_choice_scalar1->Bind(wxEVT_COMBOBOX_DROPDOWN, &MrControlDialog::OnScalarDropdown, this);
    m_choice_scalar2->Bind(wxEVT_COMBOBOX_DROPDOWN, &MrControlDialog::OnScalarDropdown, this);
    m_choice_scalar1->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnVisSelectionChanged, this);
    m_choice_scalar2->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnVisSelectionChanged, this);
    m_choice_vector->Bind(wxEVT_COMBOBOX, &MrControlDialog::OnVisSelectionChanged, this);
    m_chk_weather_code->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnVisSelectionChanged, this);

    m_btn_info->Bind(wxEVT_BUTTON, &MrControlDialog::OnInfo, this);
}

/* Destructor */
MrControlDialog::~MrControlDialog()
{
}


/* UI Event Handlers */

void MrControlDialog::OnClose(wxCloseEvent& event)
{
    Hide(); // keeps dialog state on next Show() call
    
    if (m_plugin && m_plugin->m_btpDialog) {
        m_plugin->ToggleToolbarIcon();
    }
}

void MrControlDialog::OnAddFile(wxCommandEvent& event)
{
    if (!m_plugin) return;

    wxFileDialog dlg(
        this,
        wxT("Select GPX File"),
        wxEmptyString,
        wxEmptyString,
        wxT("GPX Files (*.gpx)|*.gpx|All Files (*.*)|*.*"),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);

    if (dlg.ShowModal() != wxID_OK) return;

    // request file adding from controller; read error
    const FileError error = m_plugin->AddFile(dlg.GetPath());

    if (error != FileError::OK) {
        ShowFileOpError(FileOpMode::Parse, error);
    }
}

void MrControlDialog::OnRemoveFile(wxCommandEvent& event)
{
    // get selected file index from file list
    long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (idx < 0) return;

    // get file id stored in item data
    int file_id = m_file_list->GetItemData(idx);

    // request file removal from controller
    m_plugin->RemoveFile(file_id);

    m_btn_remove_file->Enable(false);
}

void MrControlDialog::OnFileSelectionChanged(wxListEvent& event)
{
    // get selected file index from file list
    long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);

    // manage actions for selected file
    m_btn_remove_file->Enable(idx >= 0);
}

void MrControlDialog::OnFileCheckToggle(wxListEvent& event)
{
    // get toggled file index from event
    int idx = event.GetIndex();

    int file_id = m_file_list->GetItemData(idx);
    bool is_checked = m_file_list->IsItemChecked(idx);

    // update file checked state in controller
    m_plugin->FileCheckToggle(file_id, is_checked);

    UpdateTracksSummary();
    UpdateDateRange();
    ToggleProcessButton();
}

void MrControlDialog::OnProcessFiles(wxCommandEvent& event)
{
    if (!m_plugin) return;

    // read date range from pickers and pass to trim fields before parsing
    wxDateTime dt_from = m_date_from->GetValue();
    wxDateTime dt_to   = m_date_to->GetValue();

    // trim_max covers the full selected day (end of day = 23:59:59)
    dt_to.SetHour(23); dt_to.SetMinute(59); dt_to.SetSecond(59);

    const std::time_t t_min = dt_from.IsValid() ? (std::time_t)dt_from.GetTicks() : 0;
    const std::time_t t_max = dt_to.IsValid() ? (std::time_t)dt_to.GetTicks() : 0;

    // request file processing from controller; read error
    const FileError error = m_plugin->ProcessFiles(t_min, t_max);
    if (error == FileError::OK) return;

    ShowFileOpError(FileOpMode::Process, error);
}

void MrControlDialog::OnExportTracks(wxCommandEvent& event)
{
    if (!m_plugin) return;

    wxFileDialog dlg(
        this,
        wxT("Save GPX file"),
        wxEmptyString,
        wxEmptyString,
        wxT("GPX files (*.gpx)|*.gpx"),
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);

    if (dlg.ShowModal() == wxID_CANCEL) return;

    // request track export from controller; read error
    const FileError error = m_plugin->ExportTracks(dlg.GetPath());
    if (error == FileError::OK) return;

    ShowFileOpError(FileOpMode::Export, error);
}

void MrControlDialog::OnApiSelectionChanged(wxCommandEvent& event)
{
    ToggleFetchButton();
}

void MrControlDialog::OnFetchTrack(wxCommandEvent& event)
{
    if (!m_plugin) return;

    // "cancel button" behaviour
    if (m_plugin->IsFetching()) {
        m_plugin->CancelFetch();
        return;
    }

    std::vector<ApiSource> sources;

    // preserve the order in which APIs are selected for the request
    if (m_chk_api_basic->GetValue()) {
        sources.push_back(ApiSource::Basic);
    }
    if (m_chk_api_marine->GetValue()) {
        sources.push_back(ApiSource::Marine);
    }

    m_plugin->FetchTrack(std::move(sources));
}

void MrControlDialog::OnScalarDropdown(wxCommandEvent& event)
{
    auto* choice = static_cast<wxBitmapComboBox*>(event.GetEventObject());
    RebuildScalarChoices(choice);

    event.Skip();
}

void MrControlDialog::OnVisSelectionChanged(wxCommandEvent& event)
{
    if (!m_plugin) return;

    VisParams params;

    int sel1 = m_choice_scalar1->GetSelection();
    params.scalar1 = (sel1 != wxNOT_FOUND)
        ? static_cast<ScalarParam>((intptr_t)m_choice_scalar1->GetClientData(sel1))
        : ScalarParam::None;

    int sel2 = m_choice_scalar2->GetSelection();
    params.scalar2 = (sel2 != wxNOT_FOUND)
        ? static_cast<ScalarParam>((intptr_t)m_choice_scalar2->GetClientData(sel2))
        : ScalarParam::None;

    int sel_vec = m_choice_vector->GetSelection();
    params.vector = (sel_vec != wxNOT_FOUND)
        ? static_cast<VectorParam>((intptr_t)m_choice_vector->GetClientData(sel_vec))
        : VectorParam::None;

    params.weather_code = m_chk_weather_code->GetValue();

    m_plugin->UpdateVis(params);
}

void MrControlDialog::OnInfo(wxCommandEvent& event)
{
    wxMessageBox(
        wxT("TODO: Add plugin information..."),
        wxT("MeteoRewind Info"),
        wxOK | wxICON_INFORMATION,
        this);
}


/* Controller Callbacks */

void MrControlDialog::OnFileListChanged()
{
    UpdateFileList();
    UpdateTracksSummary();
    UpdateDateRange();
    ToggleProcessButton();

    // show or hide Add button based on file count limit
    m_btn_add_file->Show((int)m_model.GetFiles().entries.size() < MAX_FILE_COUNT);
    GetSizer()->Layout();
}

void MrControlDialog::OnFileOpStarted(FileOpMode op_mode)
{
    ToggleFileControls(false);
    m_btn_fetch->Enable(false);
    m_btn_export->Enable(false);
    ToggleApiCheckboxes(false);

    if (op_mode == FileOpMode::Parse) {
        m_btn_add_file->SetLabel(wxT("Importing..."));
        return;
    }
    else if (op_mode == FileOpMode::Process) {
        m_btn_process->SetLabel(wxT("Processing..."));
        return;
    }
    else if (op_mode == FileOpMode::Export) {
        m_btn_export->SetLabel(wxT("Exporting..."));
        return;
    }
}

void MrControlDialog::OnFileOpCompleted(FileOpMode op_mode, FileError error)
{
    m_btn_add_file->SetLabel(wxT("(+) Add File..."));
    m_btn_process->SetLabel(wxT("Process Files"));

    if ((op_mode == FileOpMode::Parse) && (error == FileError::OK)) {
        OnFileListChanged();
    }

    ToggleFileControls(true);

    const bool has_track = !m_model.GetTrack().segments.empty();
    m_btn_export->Enable(has_track);

    if ((op_mode == FileOpMode::Process) && (error == FileError::OK)) {
        ToggleApiSection(has_track);
        m_btn_fetch->SetLabel(wxT("Fetch Data"));
        ResetVisSelections();
        ToggleVisSection(false);
    }

    if (error != FileError::OK) {
        ShowFileOpError(op_mode, error);
    }
}

void MrControlDialog::OnTrackFetchStarted()
{
    ResetVisSelections();
    ToggleFileControls(false);
    m_btn_fetch->SetLabel(wxT("Cancel"));
    m_btn_fetch->Enable(true);
    m_btn_process->Enable(false);
    ToggleApiCheckboxes(false);
    ToggleVisSection(false);
}

void MrControlDialog::OnTrackFetchCompleted(FetchError error)
{
    ToggleFileControls(true);
    ToggleApiCheckboxes(false);
    ToggleVisSection(true);
    RebuildScalarChoices();
    RebuildVectorChoices();
    RebuildSymbolChoices();

    // handle fetch errors
    wxString err_msg;
    wxString title = wxT("Fetch Error");
    int icon = wxICON_ERROR;

    switch (error) {
        case FetchError::OK:
            title = wxT("Fetch Completed");
            err_msg = wxT("All points fetched successfully.");
            icon = wxICON_INFORMATION;
            break;
        case FetchError::ERR_CONNECTION:
            err_msg = wxT("Could not connect to API.\nCheck your connection and try again.");
            break;
        case FetchError::ERR_ALL_FAILED:
            err_msg = wxT("Could not fetch any points.\nError could be caused by API limits, monitor your usage.\nYou can retry by clicking 'Fetch Again' later.");
            break;
        case FetchError::ERR_PARTIAL_FETCH:
            err_msg = wxT("Some points could not be fetched.\nError could be caused by API limits, monitor your usage.\nYou can retry by clicking 'Fetch Again'.");
            icon = wxICON_WARNING;
            break;
        case FetchError::ERR_CANCELLED:
            err_msg = wxT("Fetch was cancelled.\nIt can be resumed by clicking 'Fetch Again' button.");
            icon = wxICON_INFORMATION;
            break;
        case FetchError::ERR_INTERNAL:
            err_msg = wxT("An internal error occurred.\nYou can retry by clicking 'Fetch Again'.");
            break;
        default: 
            err_msg = wxT("How did we get here?");
            break;
    }
    wxMessageBox(err_msg, title, wxOK | icon, this);

    if (m_model.HasMissingWeatherData()) {
        m_btn_fetch->SetLabel(wxT("Fetch Again"));
        m_btn_fetch->Enable(true);
    }
    else {
        m_btn_fetch->SetLabel(wxT("Fetch Data"));
        m_btn_fetch->Enable(false);
    }
}

void MrControlDialog::OnMeteogramFetchCompleted(FetchError error)
{
    ToggleFileControls(true);
    m_btn_export->Enable(!m_model.GetTrack().segments.empty());
    ToggleFetchButton();

    if (error == FetchError::OK) return;

    wxString err_msg;
    wxString title = wxT("Meteogram Error");
    int icon = wxICON_ERROR;

    switch (error) {
        case FetchError::ERR_CONNECTION:
            err_msg = wxT("Could not connect to API. Try again later.");
            break;
        case FetchError::ERR_ALL_FAILED:
            err_msg = wxT("Could not fetch meteogram data. Try again later.");
            break;
        case FetchError::ERR_PARTIAL_FETCH:
            err_msg = wxT("Meteogram data is incomplete. You can retry fetching this point.");
            icon = wxICON_WARNING;
            break;
        case FetchError::ERR_CANCELLED:
            err_msg = wxT("Meteogram fetch was cancelled.");
            icon = wxICON_INFORMATION;
            break;
        case FetchError::ERR_INTERNAL:
            err_msg = wxT("An internal error occurred while fetching meteogram data.");
            break;
        default:
            err_msg = wxT("How did we get here?");
            break;
    }

    wxMessageBox(err_msg, title, wxOK | icon, this);
}

void MrControlDialog::OnMeteogramFetchStarted()
{
    ToggleFileControls(false);
    m_btn_fetch->Enable(false);
    m_btn_export->Enable(false);
}


/* Helpers */

void MrControlDialog::UpdateFileList()
{
    // remove all previous items from file list
    m_file_list->DeleteAllItems();

    // iterate over all files in plugin and add them, restore checked state
    for (const auto& entry : m_model.GetFiles().entries) {
        wxFileName fn(wxString::FromUTF8(entry.filepath.c_str()));
        long idx = m_file_list->InsertItem(m_file_list->GetItemCount(), fn.GetFullName());

        // store file id for identification in events
        m_file_list->SetItemData(idx, entry.id);

        // build file list based on plugin's file entries
        m_file_list->CheckItem(idx, entry.is_checked);
        m_file_list->SetItem(idx, 1, wxString::FromUTF8(TimestampToIso(entry.stats.time_min, "%d-%m-%Y").c_str()));
        m_file_list->SetItem(idx, 2, wxString::FromUTF8(TimestampToIso(entry.stats.time_max, "%d-%m-%Y").c_str()));
        m_file_list->SetItem(idx, 3, wxString::Format(wxT("%d"), entry.stats.pt_count));
    }
}

void MrControlDialog::UpdateTracksSummary()
{
    // aggregate scan stats from checked files only
    int total_points   = 0;
    std::time_t range_min = 0;
    std::time_t range_max = 0;

    bool any_checked = false;

    // loop over files, look for checked, sum stats and find time ranges
    for (const auto& entry : m_model.GetFiles().entries) {
        if (!entry.is_checked) continue;

        any_checked = true;

        const FileParseStats& s = entry.stats;

        // sum stats
        total_points += s.pt_count;

        // find max time range
        if (range_min == 0 || (s.time_min < range_min)) {
            range_min = s.time_min;
        }
        if (range_max == 0 || (s.time_max > range_max)) {
            range_max = s.time_max;
        }
    }

    if (!any_checked) {
        m_txt_tracks_summary->SetValue(wxT("No files selected..."));
        return;
    }

    // format time range
    wxString time_min_str = wxString::FromUTF8(TimestampToIso(range_min, "%d.%m.%Y %H:%M").c_str());
    wxString time_max_str = wxString::FromUTF8(TimestampToIso(range_max, "%d.%m.%Y %H:%M").c_str());

    // build tracks summary
    wxString summary = wxString::Format(wxT("Points: %d\nTime range: %s - %s"),
                                        total_points,
                                        time_min_str,
                                        time_max_str);

    // set tracks summary
    m_txt_tracks_summary->SetValue(summary);
}

void MrControlDialog::UpdateDateRange()
{
    // find min/max time across all checked files and reset date pickers
    std::time_t range_min = 0;
    std::time_t range_max = 0;

    for (const auto& entry : m_model.GetFiles().entries) {
        if (!entry.is_checked) continue;

        const FileParseStats& s = entry.stats;
        if (range_min == 0 || (s.time_min != 0 && s.time_min < range_min))
            range_min = s.time_min;
        if (s.time_max > range_max)
            range_max = s.time_max;
    }

    if (range_min == 0) return;

    wxDateTime dt_from((time_t)range_min);
    wxDateTime dt_to((time_t)range_max);

    m_date_from->SetValue(dt_from);
    m_date_to->SetValue(dt_to);
}

void MrControlDialog::ToggleFileControls(bool is_enabled)
{
    m_file_list->Enable(is_enabled);
    m_date_from->Enable(is_enabled);
    m_date_to->Enable(is_enabled);
    m_btn_add_file->Enable(is_enabled);

    if (!is_enabled) {
        m_btn_remove_file->Enable(false);
        m_btn_process->Enable(false);
        return;
    }

    const long idx = m_file_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    m_btn_remove_file->Enable(idx >= 0);

    ToggleProcessButton();
}

void MrControlDialog::ToggleProcessButton()
{
    m_btn_process->Enable(m_model.HasCheckedFiles());
}

void MrControlDialog::ToggleFetchButton()
{
    // fetch enabled when plugin has sampled data
    const bool has_data = m_plugin && !m_model.GetTrack().segments.empty();
    const bool has_api  = m_chk_api_basic->GetValue() || m_chk_api_marine->GetValue();
    m_btn_fetch->Enable(has_data && has_api);
}

void MrControlDialog::ToggleApiSection(bool is_enabled)
{
    ToggleApiCheckboxes(is_enabled);
    ToggleFetchButton();
}

void MrControlDialog::ToggleApiCheckboxes(bool is_enabled)
{
    m_chk_api_basic->Enable(is_enabled);
    m_chk_api_marine->Enable(is_enabled);
}

void MrControlDialog::ToggleVisSection(bool is_enabled)
{
    m_choice_scalar1->Enable(is_enabled);
    m_choice_scalar2->Enable(is_enabled);
    m_choice_vector->Enable(is_enabled);
    m_chk_weather_code->Enable(is_enabled);
}

void MrControlDialog::RebuildScalarChoices(wxBitmapComboBox* choice)
{
    // if no choice specified, rebuild both scalar lists
    if (!choice) {
        RebuildScalarChoices(m_choice_scalar1);
        RebuildScalarChoices(m_choice_scalar2);
        return;
    }

    const bool show_basic = m_chk_api_basic->GetValue();
    const bool show_marine = m_chk_api_marine->GetValue();
    const VisParams& params = m_model.GetVisParams();
    const bool is_primary = choice == m_choice_scalar1;

    const ScalarParam selected = is_primary ? params.scalar1 : params.scalar2;
    const ScalarParam excluded = is_primary ? params.scalar2 : params.scalar1;

    choice->Clear();
    int selected_idx = wxNOT_FOUND;

    for (const auto& def : SCALAR_PARAMS) {

        // skip if API not selected or scalar is selected in other list
        if (def.source == ApiSource::Basic && !show_basic) continue;
        if (def.source == ApiSource::Marine && !show_marine) continue;
        if (def.id != ScalarParam::None && def.id == excluded) continue;

        // add to list, store id as client data
        int idx = choice->Append(def.label, m_img_engine.GetParamIcon(def.id), (void*)(intptr_t)def.id);

        // check if this scalar was previously selected
        if (def.id == selected) selected_idx = idx;
    }

    // restore user's selection, fallback to 0 (None)
    choice->SetSelection(selected_idx != wxNOT_FOUND ? selected_idx : 0);
}

void MrControlDialog::RebuildVectorChoices()
{
    bool show_basic = m_chk_api_basic->GetValue();
    bool show_marine = m_chk_api_marine->GetValue();

    // get current selection by id
    int sel_idx = m_choice_vector->GetSelection();
    VectorParam sel_id = (sel_idx != wxNOT_FOUND)
        ? static_cast<VectorParam>((intptr_t)m_choice_vector->GetClientData(sel_idx))
        : VectorParam::None;

    // rebuild vector choices
    m_choice_vector->Clear();
    sel_idx = wxNOT_FOUND;

    for (const auto& def : VECTOR_PARAMS) {

        // skip if API not selected
        if (def.source == ApiSource::Basic && !show_basic) continue;
        if (def.source == ApiSource::Marine && !show_marine) continue;

        // add to list, store id as client data
        int idx = m_choice_vector->Append(def.label, m_img_engine.GetParamIcon(def.id), (void*)(intptr_t)def.id);

        // check if this vector was previously selected
        if (def.id == sel_id) sel_idx = idx;
    }

    // restore user's selection, fallback to 0 (None)
    m_choice_vector->SetSelection(sel_idx != wxNOT_FOUND ? sel_idx : 0);
}

void MrControlDialog::RebuildSymbolChoices()
{
    bool show_basic = m_chk_api_basic->GetValue();

    m_chk_weather_code->Enable(show_basic);
    if (!show_basic) {
        m_chk_weather_code->SetValue(false);
    }
}

void MrControlDialog::ResetVisSelections()
{
    m_choice_scalar1->SetSelection(0);
    m_choice_scalar2->SetSelection(0);
    m_choice_vector->SetSelection(0);
    m_chk_weather_code->SetValue(false);

    if (m_plugin) m_plugin->UpdateVis(VisParams());
}

void MrControlDialog::ShowFileOpError(FileOpMode op_mode, FileError error)
{
    wxString title = wxT("File Error");

    switch (op_mode) {
        case FileOpMode::Parse:
            title = wxT("Import Error");
            break;

        case FileOpMode::Process:
            title = wxT("Process Error");
            break;

        case FileOpMode::Export:
            title = wxT("Export Error");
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
            if (op_mode == FileOpMode::Parse) {
                err_msg = wxT("No usable track points were found. Check that the GPX contains a track points with lat, lon, and time.");
            }
            else if (op_mode == FileOpMode::Process) {
                err_msg = wxT("No track points remain in the selected date range. Select a wider range or different files.");
            }
            else if (op_mode == FileOpMode::Export) {
                err_msg = wxT("No processed track is available to export. Process the selected files first.");
            }
            break;

        case FileError::ERR_EXPORT_FAILED:
            err_msg = wxT("The GPX file could not be exported. Try again or choose another file path.");
            break;

        case FileError::ERR_OUT_OF_MEMORY:
            if (op_mode == FileOpMode::Parse) {
                err_msg = wxT("This GPX file is too large to import. Split it into smaller files or try different file.");
            }
            else if (op_mode == FileOpMode::Process) {
                err_msg = wxT("There is not enough memory to process these tracks. Select fewer files or shorter time range.");
            }
            else if (op_mode == FileOpMode::Export) {
                err_msg = wxT("There is not enough memory to export the GPX file. Select fewer files or shorter time range.");
            }
            break;

        case FileError::ERR_OPERATION_IN_PROGRESS:
            err_msg = wxT("Another operation is still running. Wait for it to finish and try again.");
            title = wxT("Operation In Progress");
            icon = wxICON_INFORMATION;
            break;

        case FileError::ERR_INTERNAL:
            err_msg = wxT("The operation could not be completed. Try again. If the problem continues, restart OpenCPN.");
            break;
    }

    wxMessageBox(err_msg, title, wxOK | icon, this);
}
