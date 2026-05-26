#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <wx/dialog.h>
#include <wx/button.h>
#include <wx/textctrl.h>
#include <wx/string.h>

class meteo_rewind_pi;

class MrControlDialog : public wxDialog {
public:
    MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin);
    ~MrControlDialog();

    // handlers for controller callbacks, updates UI state
    void OnGpxParsed(bool success, const wxString& error_msg);
    void OnGpxSampled(bool success);
    void OnFetchStarted();
    void OnFetchCompleted();

private:
    meteo_rewind_pi* m_plugin;

    wxString    m_gpx_filepath;

    wxTextCtrl* m_txt_filepath;
    wxButton*   m_btn_parse_gpx;
    wxButton*   m_btn_fetch_route;

    // handlers for UI events, calls controller methods
    void OnClose(wxCloseEvent& event);
    void OnImportGpx(wxCommandEvent& event);
    void OnParseGpx(wxCommandEvent& event);
    void OnFetchRoute(wxCommandEvent& event);
};

#endif // MR_CONTROL_DIALOG_H
