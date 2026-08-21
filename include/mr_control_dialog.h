#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <cstddef>

#include <wx/dialog.h>
#include <wx/button.h>
#include <wx/textctrl.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/bmpcbox.h>
#include <wx/checkbox.h>
#include <wx/stattext.h>
#include <wx/string.h>
#include <wx/datectrl.h>

class meteo_rewind_pi;
class MrModel;
class MrImgEngine;
class MrSettings;

template <typename Unit>
struct UnitDef;

enum class FetchError;
enum class FileError;
enum class FileOpMode;

class MrControlDialog : public wxDialog {
public:
    MrControlDialog(wxWindow* parent, meteo_rewind_pi* plugin, const MrModel& model, const MrImgEngine& img_engine, const MrSettings& settings);
    ~MrControlDialog();

    /* **************************************** */
    /*            Controller Callbacks          */
    /* **************************************** */

    void OnFileListChanged();
    void OnFileOpStarted(FileOpMode op_mode);
    void OnFileOpCompleted(FileOpMode op_mode, FileError error);
    void OnTrackFetchStarted();
    void OnTrackFetchCompleted(FetchError error);
    void OnMeteogramFetchStarted();
    void OnMeteogramFetchCompleted(FetchError error);

private:
    // Pointer to the main plugin (read/write)
    meteo_rewind_pi* m_plugin;

    // Reference to the data model (read-only)
    const MrModel& m_model;

    // Reference to prepared parameter icons (read-only)
    const MrImgEngine& m_img_engine;

    // Reference to the current user settings (read-only)
    const MrSettings& m_settings;

    /* **************************************** */
    /*              UI Components               */
    /* **************************************** */

    // Page 1 - Data & Fetch
    wxListCtrl*       m_file_list;
    wxButton*         m_btn_add_file;
    wxButton*         m_btn_remove_file;
    wxTextCtrl*       m_txt_tracks_summary;
    wxDatePickerCtrl* m_date_from;
    wxDatePickerCtrl* m_date_to;
    wxButton*         m_btn_process;
    wxCheckBox*       m_chk_api_basic;
    wxCheckBox*       m_chk_api_marine;
    wxButton*         m_btn_fetch;
    wxButton*         m_btn_export;

    // Page 2 - Visualization
    wxBitmapComboBox* m_choice_scalar1;
    wxBitmapComboBox* m_choice_scalar2;
    wxBitmapComboBox* m_choice_vector;
    wxCheckBox*       m_chk_weather_code;

    // Page 3 - Settings
    wxChoice* m_choice_unit_preset;
    wxChoice* m_choice_temp_unit;
    wxChoice* m_choice_speed_unit;
    wxChoice* m_choice_dist_unit;
    wxChoice* m_choice_height_unit;
    wxChoice* m_choice_rain_unit;
    wxChoice* m_choice_snow_unit;
    wxChoice* m_choice_press_unit;
    wxButton* m_btn_info;

    /* **************************************** */
    /*            UI Event Handlers             */
    /* **************************************** */

    // Handles dialog close event, calls plugin's cleanup and hides dialog
    void OnClose(wxCloseEvent& event);

    // Opens file dialog, passes new file to controller, handles warnings/errors
    void OnAddFile(wxCommandEvent& event);

    // Requests file removal by controller
    void OnRemoveFile(wxCommandEvent& event);

    // Handles file selection change in file list, allows for actions on selected file
    void OnFileSelectionChanged(wxListEvent& event);

    // Handles file check toggle in file list, updates controller and UI state
    void OnFileCheckToggle(wxListEvent& event);

    // Handles `Process` button, triggers GPX parsing and processing in controller
    void OnProcessFiles(wxCommandEvent& event);

    // Handles `Export Tracks` button, opens save dialog and exports merged GPX
    void OnExportTracks(wxCommandEvent& event);

    // Handles API selection change, updates UI
    // (TODO: fills APIs in fetch request)
    void OnApiSelectionChanged(wxCommandEvent& event);

    // Handles `Fetch` button, triggers data fetching in controller    
    void OnFetchTrack(wxCommandEvent& event);

    // Handles visualization options change, updates UI and notifies controller
    void OnScalarChanged(wxCommandEvent& event);
    void OnVisSelectionChanged(wxCommandEvent& event);

    // Handles unit options change (sinle & preset);
    void OnUnitChanged(wxCommandEvent& event);
    void OnUnitPresetChanged(wxCommandEvent& event);

    // Handles `More Info` button, shows additional info about plugin
    // (TODO 1: fill content)
    // (TODO 2: maybe move button somewhere else)
    void OnInfo(wxCommandEvent& event);

    /* **************************************** */
    /*            UI Update Helpers             */
    /* **************************************** */

    void UpdateFileList();
    void UpdateTracksSummary();
    void UpdateDateRange();

    void UpdateUnitSelection();

    void ToggleFileControls(bool is_enabled);
    void ToggleProcessButton();
    void ToggleFetchButton();
    void ToggleApiSection(bool is_enabled);
    void ToggleApiCheckboxes(bool is_enabled);
    void ToggleVisSection(bool is_enabled);

    void RebuildScalarChoices();
    void RebuildVectorChoices();
    void RebuildSymbolChoices();
    
    void ResetVisSelections();

    void ShowFileOpError(FileOpMode op_mode, FileError error);

    /* **************************************** */
    /*             Settings Helpers             */
    /* **************************************** */

    // Builds unit choices; uses `UnitDef` arrays to populate wxChoice; order must match the enum order
    template <typename Unit, std::size_t N>
    static void BuildUnitChoices(wxChoice* choice, const UnitDef<Unit> (&unit_defs)[N]);
};

#endif // MR_CONTROL_DIALOG_H
