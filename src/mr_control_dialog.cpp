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
MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin)
    : wxDialog(parent, wxID_ANY, _(wxT("MeteoRewind")), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin),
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
      m_btn_info(nullptr)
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
    wxStaticBoxSizer* actions_sizer = new wxStaticBoxSizer(wxHORIZONTAL, this, wxT("Additional Actions"));

    // `Save`, `Load` and `Info` buttons
    {
        m_btn_save = new wxButton(this, wxID_ANY, wxT("Save to File"));
        m_btn_save->Enable(false); // temporary

        m_btn_load = new wxButton(this, wxID_ANY, wxT("Load from File"));
        m_btn_load->Enable(false); // temporary

        m_btn_info = new wxButton(this, wxID_ANY, wxT("More Info"));
    }

    /* Add buttons to actions sizer */
    actions_sizer->Add(m_btn_save, 1, wxALL, 6);
    actions_sizer->Add(m_btn_load, 1, wxALL, 6);
    actions_sizer->Add(m_btn_info, 1, wxALL, 6);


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

    m_btn_process->Bind(wxEVT_BUTTON, &MrControlDialog::OnParseFiles, this);

    m_chk_api_basic->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnApiSelectionChanged, this);
    m_chk_api_marine->Bind(wxEVT_CHECKBOX, &MrControlDialog::OnApiSelectionChanged, this);
    m_btn_fetch->Bind(wxEVT_BUTTON, &MrControlDialog::OnFetchData, this);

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
        wxFD_OPEN | wxFD_FILE_MUST_EXIST
    );

    if (dlg.ShowModal() != wxID_OK) return;

    // pass filepath to controller to scan and add to file list
    FileError status = m_plugin->AddFile(dlg.GetPath());

    // handle file errors, show message box to user
    if (status != FileError::OK) {
        wxString err_msg;
        wxString title = wxT("File Error");
        int icon = wxICON_ERROR;

        switch (status) {
            case FileError::FILE_NOT_FOUND: 
                err_msg = wxT("File was not found.");
                break;
            case FileError::XML_MALFORMED:  
                err_msg = wxT("Invalid file format.");
                break;
            case FileError::NO_TRACKS:      
                err_msg = wxT("No tracks in file.");
                break;
            case FileError::DUPLICATE_FILE:
                err_msg = wxT("This file is already in the list.");
                icon = wxICON_INFORMATION;
                break;
            case FileError::LIMIT_REACHED:
                err_msg = wxT("Maximum number of files reached.");
                icon = wxICON_INFORMATION;
                break;
            default:
                err_msg = wxT("Unknown error");
                break;
        }
        wxMessageBox(err_msg, title, wxOK | icon, this);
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

void MrControlDialog::OnParseFiles(wxCommandEvent& event)
{
    if (m_plugin) {
        m_plugin->ParseFiles();
    }
}

void MrControlDialog::OnApiSelectionChanged(wxCommandEvent& event)
{
    UpdateFetchInfo();
}

void MrControlDialog::OnFetchData(wxCommandEvent& event)
{
    if (m_plugin){
        m_plugin->FetchData(FetchRequest{ FetchMode::Track });
    }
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
        this
    );
}


/* Controller Callbacks */

void MrControlDialog::OnFileListChanged()
{
    UpdateFileList();
    UpdateTracksSummary();
    UpdateDateRange();
    ToggleProcessButton();

    // show or hide Add button based on file count limit
    m_btn_add_file->Show((int)m_plugin->m_files.entries.size() < MAX_FILE_COUNT);
    GetSizer()->Layout();
}

void MrControlDialog::OnGpxParsed(bool success)
{
    if (!success) {
        wxMessageBox(wxT("Failed to process track files."),
                     wxT("Process Error"), wxOK | wxICON_ERROR, this);
        m_btn_fetch->Enable(false);
        return;
    }

    UpdateFetchInfo();
    ToggleFetchButton();
    ToggleApiSection(true);
    ToggleVisSection(false);
}

void MrControlDialog::OnFetchStarted()
{
    m_btn_fetch->Enable(false);
    m_btn_process->Enable(false);
    ToggleApiSection(false);
    ToggleVisSection(false);
}

void MrControlDialog::OnFetchCompleted()
{
    ToggleProcessButton();
    ToggleApiSection(false);
    ToggleVisSection(true);
    RebuildScalarChoices();
    RebuildVectorChoices();
    RebuildSymbolChoices();
}


/* Helpers */

void MrControlDialog::UpdateFileList()
{
    // remove all previous items from file list
    m_file_list->DeleteAllItems();

    // iterate over all files in plugin and add them, restore checked state
    for (const auto& entry : m_plugin->m_files.entries) {
        wxFileName fn(entry.filepath);
        long idx = m_file_list->InsertItem(m_file_list->GetItemCount(), fn.GetFullName());

        // store file id for identification in events
        m_file_list->SetItemData(idx, entry.id);

        // build file list based on plugin's file entries
        m_file_list->CheckItem(idx, entry.is_checked);
        m_file_list->SetItem(idx, 1, wxString::FromUTF8(FormatTimestamp(entry.scan_res.time_start, "%d-%m-%Y").c_str()));
        m_file_list->SetItem(idx, 2, wxString::FromUTF8(FormatTimestamp(entry.scan_res.time_end, "%d-%m-%Y").c_str()));
        m_file_list->SetItem(idx, 3, wxString::Format(wxT("%d"), entry.scan_res.points_count));
    }
}

void MrControlDialog::UpdateTracksSummary()
{
    // aggregate scan stats from checked files only
    int total_tracks   = 0;
    int total_segments = 0;
    int total_points   = 0;
    std::time_t range_start = 0;
    std::time_t range_end   = 0;

    bool any_checked = false;

    // loop over files, look for checked and scanned ok, sum stats and find time ranges
    for (const auto& entry : m_plugin->m_files.entries) {
        if (!entry.is_checked) continue;
        if (!entry.scan_ok) continue;

        any_checked = true;

        const FileScanStats& s = entry.scan_res;

        // sum stats
        total_tracks   += s.tracks_count;
        total_segments += s.segments_count;
        total_points   += s.points_count;

        // find max time range
        if (range_start == 0 || (s.time_start < range_start)) {
            range_start = s.time_start;
        }
        if (range_end == 0 || (s.time_end > range_end)) {
            range_end = s.time_end;
        }
    }

    if (!any_checked) {
        m_txt_tracks_summary->SetValue(wxT("No files selected..."));
        return;
    }

    // format time range
    wxString time_start_str = wxString::FromUTF8(FormatTimestamp(range_start, "%d.%m.%Y %H:%M").c_str());
    wxString time_end_str = wxString::FromUTF8(FormatTimestamp(range_end, "%d.%m.%Y %H:%M").c_str());

    // build tracks summary
    wxString summary = wxString::Format(
        wxT("Tracks: %d | Segments: %d | Points: %d\n"
            "Time range: %s - %s"),
        total_tracks, total_segments, total_points,
        time_start_str, time_end_str
    );

    // set tracks summary
    m_txt_tracks_summary->SetValue(summary);
}

void MrControlDialog::UpdateDateRange()
{
    // find min/max time across all checked files and reset date pickers
    std::time_t range_start = 0;
    std::time_t range_end   = 0;

    for (const auto& entry : m_plugin->m_files.entries) {
        if (!entry.is_checked) continue;
        if (!entry.scan_ok) continue;

        const FileScanStats& s = entry.scan_res;
        if (range_start == 0 || (s.time_start != 0 && s.time_start < range_start))
            range_start = s.time_start;
        if (s.time_end > range_end)
            range_end = s.time_end;
    }

    if (range_start == 0) return;

    wxDateTime dt_from((time_t)range_start);
    wxDateTime dt_to((time_t)range_end);

    m_date_from->SetValue(dt_from);
    m_date_to->SetValue(dt_to);
}

void MrControlDialog::UpdateFetchInfo()
{
    if (!m_plugin) return;

    int relevant = m_plugin->m_tracks.relevant_count;

    int api_count = 0;
    if (m_chk_api_basic->GetValue()) api_count++;
    if (m_chk_api_marine->GetValue()) api_count++;

    int est_calls = relevant * api_count;

    wxString info = wxString::Format(
        wxT("Relevant points: %d\n"
            "API calls: %d x %d API(s) = %d\n"
            "API limits: -/600 min, -/5000 hr, -/10000 day"),
        relevant, relevant, api_count, est_calls
    );

    m_txt_fetch_info->SetValue(info);
}

void MrControlDialog::ToggleProcessButton()
{
    bool any_checked = false;

    // loop over files, if any is checked and scanned ok, enable process button
    for (const auto& entry : m_plugin->m_files.entries) {
        if (entry.is_checked && entry.scan_ok) {
            any_checked = true;
            break;
        }
    }

    m_btn_process->Enable(any_checked);
}

void MrControlDialog::ToggleFetchButton()
{
    // fetch enabled when plugin has sampled data
    bool has_data = m_plugin && !m_plugin->m_tracks.tracks.empty();
    m_btn_fetch->Enable(has_data);
}

void MrControlDialog::ToggleApiSection(bool is_enabled)
{
    m_txt_fetch_info->Enable(is_enabled);
    m_chk_api_basic->Enable(is_enabled);
    m_chk_api_marine->Enable(is_enabled);
    m_btn_fetch->Enable(is_enabled);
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
