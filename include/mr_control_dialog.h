#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <wx/dialog.h>
#include <wx/button.h>
#include <wx/textctrl.h>

#include "mr_weather_fetcher.h"

class meteo_rewind_pi;

class MrControlDialog : public wxDialog {
public:
    MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin);
    virtual ~MrControlDialog();

private:
    meteo_rewind_pi* m_plugin;

    MrWeatherFetcher m_fetcher;

    wxString m_gpx_filepath;
    
    wxTextCtrl* m_txt_filepath;
    wxButton*   m_btn_parse;
    wxButton*   m_btn_try_api;

    void OnClose(wxCloseEvent& event);

    void OnImportGpx(wxCommandEvent& event);
    void OnParseFile(wxCommandEvent& event);
    void OnTryApi(wxCommandEvent& event);
    void OnFetchComplete(wxCommandEvent& event);
    void OnPointFetched(wxCommandEvent& event);
};

#endif // MR_CONTROL_DIALOG_H
