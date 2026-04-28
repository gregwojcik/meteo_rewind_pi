#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"

#include <wx/sizer.h>
#include <wx/stattext.h>

MrControlDialog::MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin)
    : wxDialog(parent, wxID_ANY, _("MeteoRewind"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_plugin(plugin)
{
    wxBoxSizer* vbox = new wxBoxSizer(wxVERTICAL);
    
    // TODO: Implement control dialog

    SetSizerAndFit(vbox);

    Bind(wxEVT_CLOSE_WINDOW, &MrControlDialog::OnClose, this);
}

MrControlDialog::~MrControlDialog()
{
}

void MrControlDialog::OnClose(wxCloseEvent& event)
{
    Hide();
    
    if (m_plugin && m_plugin->m_btpDialog) {
        m_plugin->ToggleToolbarIcon();
    }
}
