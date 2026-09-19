#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <cstddef>
#include <ctime>
#include <utility>

#include <wx/dialog.h>
#include <wx/button.h>
#include <wx/listctrl.h>
#include <wx/choice.h>
#include <wx/bmpcbox.h>
#include <wx/checkbox.h>
#include <wx/radiobut.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/string.h>
#include <wx/textctrl.h>
#include <wx/datectrl.h>
#include <wx/timectrl.h>

class meteo_rewind_pi;
class MrModel;
class MrImgEngine;
class MrSettings;
class wxNotebook;

template <typename Unit>
struct UnitDef;

enum class FileOpMode;
enum class FileError;
enum class ExportMode;
enum class FetchError;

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
    void OnFetchStarted();
    void OnPointFetched();
    void OnFetchCompleted(FetchError error);

    // Helper; returns time trim range in UTC
    std::pair<std::time_t, std::time_t> GetTrimRange() const;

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

    wxNotebook* m_notebook;

    // Page 1 - Tracks & Weather
    wxListCtrl*       m_file_list;
    wxButton*         m_btn_add_file;
    wxButton*         m_btn_remove_file;
    wxStaticText*     m_txt_files_summary;
    wxCheckBox*       m_chk_trim_start;
    wxCheckBox*       m_chk_trim_end;
    wxDatePickerCtrl* m_date_trim_start;
    wxDatePickerCtrl* m_date_trim_end;
    wxTimePickerCtrl* m_time_trim_start;
    wxTimePickerCtrl* m_time_trim_end;
    wxButton*         m_btn_trim_reset;
    wxButton*         m_btn_process;
    wxStaticBitmap*   m_bmp_weather_indctr;
    wxStaticText*     m_txt_weather_status;
    wxButton*         m_btn_fetch;

    // Page 2 - Visualization
    wxBitmapComboBox* m_choice_scalar1;
    wxBitmapComboBox* m_choice_scalar2;
    wxBitmapComboBox* m_choice_vector;
    wxCheckBox*       m_chk_weather_code;

    // Page 3 - Export
    wxRadioButton* m_radbtn_exp_prc_mode;
    wxRadioButton* m_radbtn_exp_src_mode;
    wxCheckBox* m_chk_exp_name;
    wxTextCtrl* m_txt_exp_name;
    wxCheckBox* m_chk_exp_weather;
    wxStaticText* m_txt_exp_status;
    wxStaticText* m_txt_exp_tracks;
    wxStaticText* m_txt_exp_segments;
    wxStaticText* m_txt_exp_points;
    wxStaticText* m_txt_exp_time_range;
    wxStaticText* m_txt_exp_weather_points;
    wxButton*   m_btn_export;

    // Page 4 - Settings
    wxChoice* m_choice_unit_preset;
    wxChoice* m_choice_temp_unit;
    wxChoice* m_choice_speed_unit;
    wxChoice* m_choice_dist_unit;
    wxChoice* m_choice_height_unit;
    wxChoice* m_choice_rain_unit;
    wxChoice* m_choice_snow_unit;
    wxChoice* m_choice_press_unit;
    wxCheckBox* m_chk_open_vis_after_fetch;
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

    // Handles file list column click, updates sorting
    void OnFileColumnClick(wxListEvent& event);

    // Handles trim boundary toggle, enables or disables corresponding controls
    void OnTrimToggle(wxCommandEvent& event);

    // Handles trim range reset, restores range from checked files
    void OnTrimReset(wxCommandEvent& event);

    // Handles `Process` button, triggers GPX parsing and processing in controller
    void OnProcessFiles(wxCommandEvent& event);

    // Handles `Fetch` button, triggers data fetching in controller    
    void OnFetchWeather(wxCommandEvent& event);

    // Handles visualization options change, updates UI and notifies controller
    void OnScalarChanged(wxCommandEvent& event);
    void OnVisSelectionChanged(wxCommandEvent& event);

    // Handles export mode and options changes
    void OnExportModeChanged(wxCommandEvent& event);
    void OnExportWeatherToggle(wxCommandEvent& event);
    void OnExportNameToggle(wxCommandEvent& event);

    // Handles `Export Tracks` button, opens save dialog and exports selected tracks
    void OnExportTracks(wxCommandEvent& event);

    // Handles unit options change (sinle & preset);
    void OnUnitChanged(wxCommandEvent& event);
    void OnUnitPresetChanged(wxCommandEvent& event);

    // Handles behavior settings change
    void OnOpenVisAfterFetchChanged(wxCommandEvent& event);

    // Handles `More Info` button, shows additional info about plugin
    // (TODO 1: fill content)
    // (TODO 2: maybe move button somewhere else)
    void OnInfo(wxCommandEvent& event);

    /* **************************************** */
    /*            UI Update Helpers             */
    /* **************************************** */

    void UpdateFileListContent();
    void UpdateFileListHeight();
    void UpdateFileListSort();
    void UpdateFilesSummary();
    void UpdateTrimRange(bool reset = false);
    void UpdateWeatherStatus();
    void UpdateExportMode();
    void UpdateExportPreview();
    void UpdateUnitSelection();

    void ToggleFileControls(bool state);
    void ToggleTrimControls(bool state);
    void ToggleProcessButton(bool state = true);
    void ToggleFetchButton(bool state = true);
    void ToggleVisSection(bool state);
    void ToggleExportSection(bool state = true);

    ExportMode GetSelectedExportMode() const;

    template <typename Unit, std::size_t N>
    void BuildUnitChoices(wxChoice* choice, const UnitDef<Unit> (&unit_defs)[N]);
    void BuildScalarChoices();
    void BuildVectorChoices();

    void ResetVisSelections();

    void ShowFileOpError(FileOpMode op_mode, FileError error);
    void ShowFetchError(FetchError error);

    static int wxCALLBACK CompareFileListItems(wxIntPtr first_id, wxIntPtr second_id, wxIntPtr sort_data);
};

#endif // MR_CONTROL_DIALOG_H
