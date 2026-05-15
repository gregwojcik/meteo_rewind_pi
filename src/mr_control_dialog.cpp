#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/filedlg.h>
#include <wx/log.h>

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"
#include "mr_gpx_parser.h"

MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin)
    : wxDialog(parent, wxID_ANY, _("MeteoRewind"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin),
      m_txt_filepath(nullptr),
      m_btn_parse(nullptr),
      m_btn_try_api(nullptr)
{
    /* Create main sizer */
    wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);
    
    // gpx file path
    main_sizer->Add(
        new wxStaticText(this, wxID_ANY, wxT("GPX File:")),
        0,
        wxLEFT | wxRIGHT | wxTOP,
        8
    );
    m_txt_filepath = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
    main_sizer->Add(
        m_txt_filepath,
        0,
        wxEXPAND | wxLEFT | wxRIGHT | wxTOP,
        8
    );

    // import button
    wxBoxSizer* btn_row = new wxBoxSizer(wxHORIZONTAL);
    wxButton* btn_import = new wxButton(this, wxID_ANY, wxT("Load GPX..."));
    btn_row->Add(
        btn_import,
        1,
        wxRIGHT,
        4
    );
    
    // parse button
    m_btn_parse = new wxButton(this, wxID_ANY, wxT("Parse File"));
    m_btn_parse->Enable(false);
    btn_row->Add(
        m_btn_parse,
        1,
        wxLEFT,
        4
    );

    /* Add components to sizer */
    main_sizer->Add(
        btn_row,
        0,
        wxEXPAND | wxALL,
        8
    );

    // try api button
    m_btn_try_api = new wxButton(this, wxID_ANY, wxT("Try API"));
    m_btn_try_api->Enable(false);
    main_sizer->Add(
        m_btn_try_api,
        0,
        wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
        8
    );

    SetSizerAndFit(main_sizer);

    /* Bind events */
    btn_import->Bind(wxEVT_BUTTON, &MrControlDialog::OnImportGpx, this);
    m_btn_parse->Bind(wxEVT_BUTTON, &MrControlDialog::OnParseFile, this);
    m_btn_try_api->Bind(wxEVT_BUTTON, &MrControlDialog::OnTryApi, this);

    Bind(wxEVT_CLOSE_WINDOW, &MrControlDialog::OnClose, this);
    Bind(EVT_FETCH_COMPLETE, &MrControlDialog::OnFetchComplete, this);
    Bind(EVT_FETCH_POINT_READY, &MrControlDialog::OnPointFetched, this);
}

MrControlDialog::~MrControlDialog()
{
}

void MrControlDialog::OnClose(wxCloseEvent& event)
{
    Hide(); // instead of Destroy() - keeps dialog state on next Show() call
    
    if (m_plugin && m_plugin->m_btpDialog) {
        m_plugin->ToggleToolbarIcon();
    }
}

void MrControlDialog::OnImportGpx(wxCommandEvent& event)
{
    wxFileDialog dlg(
        this,
        wxT("Select GPX File"),
        wxEmptyString,
        wxEmptyString,
        wxT("GPX Files (*.gpx)|*.gpx|All Files (*.*)|*.*"),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST
    );

    // show file dialog and check for selected file
    if (dlg.ShowModal() == wxID_OK) {
        m_gpx_filepath = dlg.GetPath();
        m_txt_filepath->SetValue(m_gpx_filepath);
        m_btn_parse->Enable(true);
    }
}

void MrControlDialog::OnParseFile(wxCommandEvent& event)
{
    if (m_gpx_filepath.IsEmpty() || !m_plugin) return;

    m_plugin->m_tracks = Tracks();
    m_plugin->m_stats = GpxParseStats();

    MrGpxParser parser;
    GpxParseError status = parser.Parse(
        m_gpx_filepath.ToStdString(),
        m_plugin->m_tracks,
        m_plugin->m_stats
    );

    // log status and handle errors
    if (status == GpxParseError::OK) {
        wxLogMessage("MeteoRewind: [UI] GPX parsed successfully");
        m_btn_try_api->Enable(true);
    } 
    else {
        wxString msg;
        switch (status) {
            case GpxParseError::FILE_NOT_FOUND: msg = wxT("File not found"); break;
            case GpxParseError::XML_MALFORMED:  msg = wxT("Invalid XML/GPX"); break;
            case GpxParseError::NO_TRACKS:      msg = wxT("No tracks in file"); break;
            default:                            msg = wxT("Unknown error"); break;
        }
        wxLogMessage("MeteoRewind: [UI] ERROR parsing GPX: %s", msg.c_str());
    }
}

void MrControlDialog::OnTryApi(wxCommandEvent& event)
{
    if (!m_plugin) return;
    
    m_plugin->m_api_stats = ApiFetchStats();
    m_fetcher.TryFetch(this, &m_plugin->m_tracks, &m_plugin->m_api_stats);
}

void MrControlDialog::OnFetchComplete(wxCommandEvent& event)
{
    m_btn_try_api->Enable(true);
}

void MrControlDialog::OnPointFetched(wxCommandEvent& event)
{
    // TODO: move payload managing from UI
    
    if (!m_plugin) return;

    auto* payload = static_cast<FetchResultPayload*>(event.GetClientData());
    
    if (!payload) return;

    TrackPoint& pt = m_plugin->m_tracks
        .tracks[payload->track_idx]
        .segments[payload->segment_idx]
        .points[payload->point_idx];

    pt.weather = std::move(payload->data);

    delete payload;
}
