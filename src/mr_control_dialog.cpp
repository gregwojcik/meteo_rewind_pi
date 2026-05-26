#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/filedlg.h>
#include <wx/log.h>
#include <wx/msgdlg.h>

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"

MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin)
    : wxDialog(parent, wxID_ANY, _("MeteoRewind"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin),
      m_txt_filepath(nullptr),
      m_btn_parse_gpx(nullptr),
      m_btn_fetch_route(nullptr)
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
    m_btn_parse_gpx = new wxButton(this, wxID_ANY, wxT("Parse File"));
    m_btn_parse_gpx->Enable(false);
    btn_row->Add(
        m_btn_parse_gpx,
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

    // fetch route button
    m_btn_fetch_route = new wxButton(this, wxID_ANY, wxT("Fetch Route"));
    m_btn_fetch_route->Enable(false);
    main_sizer->Add(
        m_btn_fetch_route,
        0,
        wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
        8
    );

    SetSizerAndFit(main_sizer);

    /* Bind UI events */
    btn_import->Bind(wxEVT_BUTTON, &MrControlDialog::OnImportGpx,  this);
    m_btn_parse_gpx->Bind(wxEVT_BUTTON, &MrControlDialog::OnParseGpx, this);
    m_btn_fetch_route->Bind(wxEVT_BUTTON, &MrControlDialog::OnFetchRoute, this);

    Bind(wxEVT_CLOSE_WINDOW, &MrControlDialog::OnClose, this);
}

MrControlDialog::~MrControlDialog()
{
}

void MrControlDialog::OnClose(wxCloseEvent& event)
{
    Hide(); // keeps dialog state on next Show() call
    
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
        m_btn_parse_gpx->Enable(true);
    }
}

void MrControlDialog::OnParseGpx(wxCommandEvent& event)
{
    if (!m_plugin || m_gpx_filepath.IsEmpty()) return;
    
    m_plugin->ParseGpx(m_gpx_filepath);
}

void MrControlDialog::OnGpxSampled(bool success)
{
    if (success) {
        m_btn_fetch_route->Enable(true);
    } else {
        wxMessageBox(wxT("GPX Sampling failed"), wxT("GPX Sampling Error"), wxOK | wxICON_ERROR, this);
        m_btn_fetch_route->Enable(false);
    }
}

void MrControlDialog::OnGpxParsed(bool success, const wxString& error_msg)
{
    if (!success) {
        wxMessageBox(error_msg, wxT("GPX Parse Error"), wxOK | wxICON_ERROR, this);
    }
}

void MrControlDialog::OnFetchRoute(wxCommandEvent& event)
{
    if (!m_plugin) return;
    
    m_plugin->FetchApi(FetchRequest{ FetchMode::Route });
}

void MrControlDialog::OnFetchStarted()
{
    m_btn_fetch_route->Enable(false);
}

void MrControlDialog::OnFetchCompleted()
{
    m_btn_fetch_route->Enable(true);
}
