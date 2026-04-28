#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <wx/dialog.h>

class meteo_rewind_pi;

class MrControlDialog : public wxDialog {
public:
    MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin);
    virtual ~MrControlDialog();

private:
    meteo_rewind_pi* m_plugin;

    void OnClose(wxCloseEvent& event);
};

#endif // MR_CONTROL_DIALOG_H
