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

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"
#include "mr_utils.h"


/* Constructor */
MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin, const MrModel& model)
    : wxDialog(parent, wxID_ANY, _("Meteo Rewind"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin),
      m_model(model),
      m_file_list(nullptr),
      m_btn_add_file(nullptr),
      m_btn_remove_file(nullptr),
      m_txt_tracks_summary(nullptr),
      m_date_from(nullptr),
      m_date_to(nullptr),
      m_btn_process(nullptr),
      m_txt_fetch_info(nullptr),
      m_chk_api_basic(nullptr),
      m_chk_api_marine(nullptr),
      m_btn_fetch(nullptr),
      m_choice_scalar1(nullptr),
      m_choice_scalar2(nullptr),
      m_choice_vector(nullptr),
      m_chk_weather_code(nullptr),
      m_btn_apply(nullptr),
      m_btn_save(nullptr),
      m_btn_load(nullptr),
      m_btn_info(nullptr),
      m_btn_export(nullptr)
{

    /* Main sizer */
    wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);


    /* ************************* */
    /* SECTION 1 - Track Files   */
    /* ************************* */
    wxStaticBoxSizer* files_sizer = new wxStaticBoxSizer(wxVERTICAL, this, wxT("Step 1: Choose Tracks to Analyze"));

    // `Add` and `Remove` buttons row
    {
        wxBoxSizer* file_btn_row = new wxBoxSizer(wxHORIZONTAL);
        
        m_btn_add_file = new wxButton(this, wxID_ANY, wxT("(+) Add File..."));
        
        m_btn_remove_file = new wxButton(this, wxID_ANY, wxT("(-) Remove File"));
        m_btn_remove_file->Enable(false);
        
        file_btn_row->Add(m_btn_add_file, 0, wxRIGHT, 4);
        file_btn_row->Add(m_btn_remove_file, 0, wxLEFT, 4);
        
        files_sizer->Add(file_btn_row, 0, wxALL, 6);
    }

    // `File list`, scrollable, fixed size (maybe to change later)
    {
        m_file_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 120), wxLC_REPORT | wxLC_SINGLE_SEL);
        m_file_list->EnableCheckBoxes(true);

        m_file_list->InsertColumn(0, wxT("Filename"), wxLIST_FORMAT_LEFT, 170);
        m_file_list->InsertColumn(1, wxT("Start Date"), wxLIST_FORMAT_LEFT, 110);
        m_file_list->InsertColumn(2, wxT("End Date"), wxLIST_FORMAT_LEFT, 110);
        m_file_list->InsertColumn(3, wxT("Points"), wxLIST_FORMAT_LEFT, 80);

        files_sizer->Add(m_file_list, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // `Tracks Summary`, read-only text box, shows aggregated scan info from checked files
    {
        files_sizer->AddSpacer(6);
        files_sizer->Add(new wxStaticText(this, wxID_ANY, wxT("Tracks Summary:")), 0, wxLEFT | wxRIGHT | wxTOP, 6);

        m_txt_tracks_summary = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(-1, 56), wxTE_MULTILINE | wxTE_READONLY | wxTE_NO_VSCROLL);
        
        files_sizer->Add(m_txt_tracks_summary, 0, wxEXPAND | wxLEFT | wxRIGHT, 6);
    }

    // `Analysis range` date pickers row
    {
        files_sizer->AddSpacer(6);
        wxBoxSizer* date_row = new wxBoxSizer(wxHORIZONTAL);

        date_row->Add(new wxStaticText(this, wxID_ANY, wxT("From:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        m_date_from = new wxDatePickerCtrl(this, wxID_ANY);
        date_row->Add(m_date_from, 0, wxRIGHT, 12);

        date_row->Add(new wxStaticText(this, wxID_ANY, wxT("To:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        m_date_to = new wxDatePickerCtrl(this, wxID_ANY);
        date_row->Add(m_date_to, 0);

        files_sizer->Add(date_row, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }

    // `Process Files` button, parses checked files and triggers sampling
    {
        m_btn_process = new wxButton(this, wxID_ANY, wxT("Process Files"));
        m_btn_process->Enable(false);

        files_sizer->Add(m_btn_process, 0, wxEXPAND | wxALL, 6);
    }


    /* ************************* */
    /* SECTION 2 - API           */
    /* ************************* */
    wxStaticBoxSizer* api_sizer = new wxStaticBoxSizer(wxVERTICAL, this, wxT("Step 2: Configure API and Fetch Data"));

    // `Fetch Info`, read-only text box, shows relevant points and API call estimates
    {
        m_txt_fetch_info = new wxTextCtrl(this, wxID_ANY, wxT("No files processed..."), wxDefaultPosition, wxSize(-1, 82), wxTE_MULTILINE | wxTE_READONLY | wxTE_NO_VSCROLL);
        
        api_sizer->Add(m_txt_fetch_info, 0, wxEXPAND | wxALL, 6);
    }

    // API selection checkboxes row
    {
        wxBoxSizer* api_row = new wxBoxSizer(wxHORIZONTAL);

        api_row->Add(new wxStaticText(this, wxID_ANY, wxT("APIs:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

        m_chk_api_basic = new wxCheckBox(this, wxID_ANY, wxT("Basic"));
        m_chk_api_basic->SetValue(true);

        m_chk_api_marine = new wxCheckBox(this, wxID_ANY, wxT("Marine"));
        m_chk_api_marine->SetValue(true);

        api_row->Add(m_chk_api_basic, 0, wxRIGHT, 8);
        api_row->Add(m_chk_api_marine, 0);

        api_sizer->Add(api_row, 0, wxALL, 6);
    }

    // `Fetch Data` button, enabled after file processing, triggers data fetching
    {
        m_btn_fetch = new wxButton(this, wxID_ANY, wxT("Fetch Data"));
        m_btn_fetch->Enable(false);

        api_sizer->Add(m_btn_fetch, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    }


    /* ************************* */
    /* SECTION 3 - Visualization */
    /* ************************* */
    wxStaticBoxSizer* vis_sizer = new wxStaticBoxSizer(wxVERTICAL, this, wxT("Step 3: Manage Visualization"));

    // Grid for parameter selection (2 cols, 4 rows)
    wxFlexGridSizer* param_grid = new wxFlexGridSizer(2, 6, 10);
    param_grid->AddGrowableCol(1, 1);

    // `Primary` parameter, lets to choose main scalar
    {
        param_grid->Add(new wxStaticText(this, wxID_ANY, wxT("Primary:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_scalar1 = new wxChoice(this, wxID_ANY);

        param_grid->Add(m_choice_scalar1, 1, wxEXPAND);
    }

    // `Secondary` parameter, lets to choose additional scalar
    {
        param_grid->Add(new wxStaticText(this, wxID_ANY, wxT("Secondary:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_scalar2 = new wxChoice(this, wxID_ANY);

        param_grid->Add(m_choice_scalar2, 1, wxEXPAND);
    }

    // `Arrows` parameter, lets to choose vector field
    {
        param_grid->Add(new wxStaticText(this, wxID_ANY, wxT("Arrows:")), 0, wxALIGN_CENTER_VERTICAL);

        m_choice_vector = new wxChoice(this, wxID_ANY);

        param_grid->Add(m_choice_vector, 1, wxEXPAND);
    }

    // `Symbols` parameter, checkboxes for discrete parameters (for now only WeatherCode)
    {
        param_grid->Add(new wxStaticText(this, wxID_ANY, wxT("Symbols:")), 0, wxALIGN_CENTER_VERTICAL);

        m_chk_weather_code = new wxCheckBox(this, wxID_ANY, wxT("Weather Code"));

        param_grid->Add(m_chk_weather_code, 0, wxALIGN_CENTER_VERTICAL);
    }
    
    // `Apply` button, applies the selected visualization parameters to the map, enabled after fetch
    {
        m_btn_apply = new wxButton(this, wxID_ANY, wxT("Apply"));
    }

    /* Add controls to visualization sizer */
    vis_sizer->Add(param_grid, 0, wxEXPAND | wxALL, 6);
    vis_sizer->Add(m_btn_apply, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);    


    /* ************************* */
    /* SECTION 4 - Actions       */
    /* ************************* */
    wxStaticBoxSizer* actions_sizer = new wxStaticBoxSizer(wxVERTICAL, this, wxT("Additional Actions"));
    wxGridSizer* actions_grid = new wxGridSizer(2, 2, 6, 6);

    // `Save`, `Load`, `Export` and `Info` buttons
    {
        m_btn_save = new wxButton(this, wxID_ANY, wxT("Save to File"));
        m_btn_save->Enable(false); // temporary

        m_btn_load = new wxButton(this, wxID_ANY, wxT("Load from File"));
        m_btn_load->Enable(false); // temporary

        m_btn_export = new wxButton(this, wxID_ANY, wxT("Export to GPX"));
        m_btn_export->Enable(false);

        m_btn_info = new wxButton(this, wxID_ANY, wxT("More Info"));
    }

    /* Add buttons to actions grid */
    actions_grid->Add(m_btn_save, 1, wxEXPAND);
    actions_grid->Add(m_btn_load, 1, wxEXPAND);
    actions_grid->Add(m_btn_export, 1, wxEXPAND);
    actions_grid->Add(m_btn_info, 1, wxEXPAND);

    actions_sizer->Add(actions_grid, 1, wxEXPAND | wxALL, 6);


    /* ************************* */
    /*          Layout           */
    /* ************************* */
    main_sizer->Add(files_sizer, 0, wxEXPAND | wxALL, 10);
    main_sizer->Add(api_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    main_sizer->Add(vis_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    main_sizer->Add(actions_sizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    SetSizerAndFit(main_sizer);

    wxFont section_font = files_sizer->GetStaticBox()->GetFont();
    section_font.SetWeight(wxFONTWEIGHT_BOLD);
    files_sizer->GetStaticBox()->SetFont(section_font);
    api_sizer->GetStaticBox()->SetFont(section_font);
    vis_sizer->GetStaticBox()->SetFont(section_font);
    actions_sizer->GetStaticBox()->SetFont(section_font);

    // build choices for scalars and vectors based on selected APIs
    RebuildScalarChoices();
    RebuildVectorChoices();
    RebuildSymbolChoices();

    // toggle visibility of sections at init
    ToggleApiSection(false);
    ToggleVisSection(false);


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

    m_choice_scalar1->Bind(wxEVT_CHOICE, &MrControlDialog::OnScalarChanged, this);
    m_choice_scalar2->Bind(wxEVT_CHOICE, &MrControlDialog::OnScalarChanged, this);
    m_btn_apply->Bind(wxEVT_BUTTON, &MrControlDialog::OnApplyVis, this);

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
    UpdateFetchInfo();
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

void MrControlDialog::OnScalarChanged(wxCommandEvent& event)
{
    RebuildScalarChoices();
}

void MrControlDialog::OnApplyVis(wxCommandEvent& event)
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

    m_plugin->ApplyVis(params);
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
    ToggleApiSection(has_track);

    if ((op_mode == FileOpMode::Process) && (error == FileError::OK)) {
        UpdateFetchInfo();
        ToggleVisSection(false);
    }

    if (error != FileError::OK) {
        ShowFileOpError(op_mode, error);
    }
}

void MrControlDialog::OnTrackFetchStarted()
{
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
    if (error != FetchError::OK) {
        wxString err_msg;
        wxString title = wxT("Fetch Error");
        int icon = wxICON_ERROR;

        switch (error) {
            case FetchError::ERR_CONNECTION:
                err_msg = wxT("Could not connect to API. Try again later.");
                break;
            case FetchError::ERR_ALL_FAILED:
                err_msg = wxT("Could not fetch any points.\nYou can retry by clicking again 'Fetch Data'. Error could be caused by API limits, monitor your usage.");
                break;
            case FetchError::ERR_PARTIAL_FETCH:
                err_msg = wxT("Some points could not be fetched.\nYou can retry by clicking 'Fetch Remaining'. Error could be caused by API limits, monitor your usage..");
                icon = wxICON_WARNING;
                break;
            case FetchError::ERR_CANCELLED:
                err_msg = wxT("Fetch was cancelled.\nIt can be resumed by clicking 'Fetch Remaining' or chosen tracks can by changed again in 'Files' section.");
                icon = wxICON_INFORMATION;
                break;
            case FetchError::ERR_INTERNAL:
                err_msg = wxT("An internal fetcher error occurred.\nYou can retry by clicking 'Fetch Remaining'.");
                break;
            default: 
                err_msg = wxT("How did we get here?");
                break;
        }
        wxMessageBox(err_msg, title, wxOK | icon, this);
    }

    if (m_model.HasMissingWeatherData()
        && ((error == FetchError::ERR_PARTIAL_FETCH)
            || (error == FetchError::ERR_CANCELLED)
            || (error == FetchError::ERR_INTERNAL))) {
        m_btn_fetch->SetLabel(wxT("Fetch Remaining"));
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

void MrControlDialog::UpdateFetchInfo()
{
    if (!m_plugin) return;

    int relevant = m_model.GetTrack().relevant_count;
    int segments = m_model.GetTrack().segments.size();

    int api_count = 0;
    if (m_chk_api_basic->GetValue()) api_count++;
    if (m_chk_api_marine->GetValue()) api_count++;

    int est_calls = relevant * api_count;

    wxString info = wxString::Format(
        wxT("Points to fetch: %d in %d segments\n"
            "API calls: %d x %d API(s) = %d\n"
            "API limits: -/600 min, -/5000 hr, -/10000 day"),
        relevant, segments, relevant, api_count, est_calls
    );

    m_txt_fetch_info->SetValue(info);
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
    m_txt_fetch_info->Enable(is_enabled);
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
    m_btn_apply->Enable(is_enabled);
}

void MrControlDialog::RebuildScalarChoices()
{
    bool show_basic = m_chk_api_basic->GetValue();
    bool show_marine = m_chk_api_marine->GetValue();

    // get current selections by id
    int sel1_idx = m_choice_scalar1->GetSelection();
    ScalarParam sel1_id = (sel1_idx != wxNOT_FOUND)
        ? static_cast<ScalarParam>((intptr_t)m_choice_scalar1->GetClientData(sel1_idx))
        : ScalarParam::None;

    int sel2_idx = m_choice_scalar2->GetSelection();
    ScalarParam sel2_id = (sel2_idx != wxNOT_FOUND)
        ? static_cast<ScalarParam>((intptr_t)m_choice_scalar2->GetClientData(sel2_idx))
        : ScalarParam::None;

    // rebuild primary scalar
    m_choice_scalar1->Clear();
    sel1_idx = wxNOT_FOUND;

    for (int i = 0; i < SCALAR_PARAMS_COUNT; i++) {
        const ScalarParams& def = SCALAR_PARAMS[i];

        // skip if API not selected or scalar is selected as secondary
        if (def.source == ApiSource::Basic && !show_basic) continue;
        if (def.source == ApiSource::Marine && !show_marine) continue;
        if (def.id != ScalarParam::None && def.id == sel2_id) continue;

        // add to list, store id as client data
        int idx = m_choice_scalar1->Append(def.label, (void*)(intptr_t)def.id);

        // check if this scalar was previously selected
        if (def.id == sel1_id) sel1_idx = idx;
    }

    // restore user's selection, fallback to 0 (None)
    m_choice_scalar1->SetSelection(sel1_idx != wxNOT_FOUND ? sel1_idx : 0);

    // rebuild secondary scalar
    m_choice_scalar2->Clear();
    sel2_idx = wxNOT_FOUND;

    for (int i = 0; i < SCALAR_PARAMS_COUNT; i++) {
        const ScalarParams& def = SCALAR_PARAMS[i];

        // skip if API not selected or scalar is selected as primary
        if (def.source == ApiSource::Basic && !show_basic) continue;
        if (def.source == ApiSource::Marine && !show_marine) continue;
        if (def.id != ScalarParam::None && def.id == sel1_id) continue;

        // add to list, store id as client data
        int idx = m_choice_scalar2->Append(def.label, (void*)(intptr_t)def.id);

        // check if this scalar was previously selected
        if (def.id == sel2_id) sel2_idx = idx;
    }

    // restore user's selection, fallback to 0 (None)
    m_choice_scalar2->SetSelection(sel2_idx != wxNOT_FOUND ? sel2_idx : 0);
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

    for (int i = 0; i < VECTOR_PARAMS_COUNT; i++) {
        const VectorParams& def = VECTOR_PARAMS[i];

        // skip if API not selected
        if (def.source == ApiSource::Basic && !show_basic) continue;
        if (def.source == ApiSource::Marine && !show_marine) continue;

        // add to list, store id as client data
        int idx = m_choice_vector->Append(def.label, (void*)(intptr_t)def.id);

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
