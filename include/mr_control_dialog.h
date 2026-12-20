#ifndef MR_CONTROL_DIALOG_H
#define MR_CONTROL_DIALOG_H

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <utility>
#include <vector>

#include <wx/bmpcbox.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/datectrl.h>
#include <wx/dateevt.h>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/radiobut.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/string.h>
#include <wx/textctrl.h>
#include <wx/timectrl.h>

class meteo_rewind_pi;
class MrModel;
class MrImgEngine;
class MrSettings;
class wxNotebook;

template <typename Unit>
struct UnitDef;

enum class FileOpMode : std::uint8_t;
enum class FileError : std::uint8_t;
enum class ExportMode : std::uint8_t;
enum class FetchError : std::uint8_t;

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

    /* **************************************** */
    /*                UI Getters                */
    /* **************************************** */

    // Returns IDs of checked files in ascending order; empty in none checked
    std::vector<int> GetCheckedFilesIds() const;

    // Returns the current trim range; {time_min, time_max} if files are checked
    std::pair<std::time_t, std::time_t> GetTrimRange() const;

    // Returns currently selected export mode (Source / Processed)
    ExportMode GetSelectedExportMode() const;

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
    // clang-format off

    wxNotebook* m_notebook = nullptr;

    // Page 1 - Tracks & Weather
    wxListCtrl*       m_file_list          = nullptr;
    wxButton*         m_btn_add_file       = nullptr;
    wxButton*         m_btn_remove_file    = nullptr;
    wxCheckBox*       m_chk_trim_start     = nullptr;
    wxCheckBox*       m_chk_trim_end       = nullptr;
    wxDatePickerCtrl* m_date_trim_start    = nullptr;
    wxDatePickerCtrl* m_date_trim_end      = nullptr;
    wxTimePickerCtrl* m_time_trim_start    = nullptr;
    wxTimePickerCtrl* m_time_trim_end      = nullptr;
    wxButton*         m_btn_trim_reset     = nullptr;
    wxStaticBox*      m_box_trim           = nullptr;
    wxStaticText*     m_txt_track_summary  = nullptr;
    wxStaticBitmap*   m_bmp_weather_indctr = nullptr;
    wxStaticText*     m_txt_weather_status = nullptr;
    wxButton*         m_btn_fetch          = nullptr;

    // Page 2 - Visualization
    wxBitmapComboBox* m_choice_scalar1 = nullptr;
    wxBitmapComboBox* m_choice_scalar2 = nullptr;
    wxBitmapComboBox* m_choice_vector  = nullptr;
    wxBitmapComboBox* m_choice_symbol  = nullptr;

    // Page 3 - Export
    wxRadioButton* m_radbtn_exp_prc_mode    = nullptr;
    wxRadioButton* m_radbtn_exp_src_mode    = nullptr;
    wxCheckBox*    m_chk_exp_name           = nullptr;
    wxTextCtrl*    m_txt_exp_name           = nullptr;
    wxCheckBox*    m_chk_exp_weather        = nullptr;
    wxStaticText*  m_txt_exp_status         = nullptr;
    wxStaticText*  m_txt_exp_tracks         = nullptr;
    wxStaticText*  m_txt_exp_segments       = nullptr;
    wxStaticText*  m_txt_exp_points         = nullptr;
    wxStaticText*  m_txt_exp_time_start     = nullptr;
    wxStaticText*  m_txt_exp_time_end       = nullptr;
    wxStaticText*  m_txt_exp_weather_points = nullptr;
    wxButton*      m_btn_export             = nullptr;

    // Page 4 - Settings
    wxChoice*   m_choice_unit_preset       = nullptr;
    wxChoice*   m_choice_temp_unit         = nullptr;
    wxChoice*   m_choice_wind_unit         = nullptr;
    wxChoice*   m_choice_speed_unit        = nullptr;
    wxChoice*   m_choice_dist_unit         = nullptr;
    wxChoice*   m_choice_height_unit       = nullptr;
    wxChoice*   m_choice_rain_unit         = nullptr;
    wxChoice*   m_choice_snow_unit         = nullptr;
    wxChoice*   m_choice_press_unit        = nullptr;
    wxChoice*   m_choice_manual_utc_offset = nullptr;
    wxCheckBox* m_chk_auto_utc_offset      = nullptr;
    wxCheckBox* m_chk_open_vis_after_fetch = nullptr;
    wxCheckBox* m_chk_draw_day_night       = nullptr;
    wxCheckBox* m_chk_tooltip_time         = nullptr;
    wxCheckBox* m_chk_tooltip_position     = nullptr;
    wxCheckBox* m_chk_tooltip_course       = nullptr;
    wxCheckBox* m_chk_tooltip_speed        = nullptr;
    wxButton*   m_btn_info                 = nullptr;

    // clang-format on

    /* **************************************** */
    /*                 UI State                 */
    /* **************************************** */

    // Trim range in UTC; checked boundary holds user's value, unchecked mirrors checked files' range.
    // Trim pickers only display it (UTC + offset); written in UpdateTrimRange, read in OnTrimChanged.
    std::time_t m_trim_start = 0;
    std::time_t m_trim_end = 0;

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

    // Handles file check toggle in file list, updates dependent controls
    void OnFileCheckToggle(wxListEvent& event);

    // Handles file list column click, updates sorting
    void OnFileColumnClick(wxListEvent& event);

    // Handles file list column resize by user, reserves or frees line for horizontal scrollbar
    void OnFileColumnResize(wxListEvent& event);

    // Handles trim boundary toggle, enables or disables corresponding controls
    void OnTrimToggle(wxCommandEvent& event);

    // Handles trim range reset, restores range from checked files
    void OnTrimReset(wxCommandEvent& event);

    // Updates action availability after date/time edits; processing is started only by the timer
    void OnTrimChanged(wxDateEvent& event);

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

    // Handles settings changes
    void OnUnitChanged(wxCommandEvent& event);
    void OnUnitPresetChanged(wxCommandEvent& event);
    void OnOpenVisAfterFetchChanged(wxCommandEvent& event);
    void OnDrawDayNightChanged(wxCommandEvent& event);
    void OnManualUtcOffsetChanged(wxCommandEvent& event);
    void OnAutoUtcOffsetToggle(wxCommandEvent& event);
    void OnTooltipHeaderChanged(wxCommandEvent& event);

    // Handles `More Info` button, shows additional info about plugin
    // (TODO 2: maybe move button somewhere else)
    void OnInfo(wxCommandEvent& event);

    /* **************************************** */
    /*            UI Update Helpers             */
    /* **************************************** */

    bool IsFileChecked(int file_id) const;
    bool IsTrimRangeValid() const;

    bool HasCheckedFiles() const;

    void FitDialogHeight();

    void UpdateFileListContent();
    void UpdateFileListTime();
    void UpdateFileListSize();
    void UpdateFileListWidth();
    void UpdateFileListHeight();
    void UpdateFileListSort();
    void UpdateTrimRange(bool reset = false);
    void UpdateTrackSummary();
    void UpdateWeatherStatus();
    void UpdateExportMode();
    void UpdateExportPreview();
    void UpdateSettingsSelection();
    void UpdateTimeDisplay();

    void ToggleFileControls(bool state);
    void ToggleTrimControls(bool state);
    void ToggleFetchButton(bool state = true);
    void ToggleVisSection(bool state);
    void ToggleExportSection(bool state = true);

    template <typename Unit, std::size_t N>
    void BuildUnitChoices(wxChoice* choice, const UnitDef<Unit> (&unit_defs)[N]);
    void BuildScalarChoices();
    void BuildVectorChoices();
    void BuildSymbolChoices();

    void ShowFileOpError(FileOpMode op_mode, FileError error);
    void ShowFetchError(FetchError error);

    static int wxCALLBACK CompareFileListItems(wxIntPtr first_id, wxIntPtr second_id, wxIntPtr sort_data);
};

#endif // MR_CONTROL_DIALOG_H
