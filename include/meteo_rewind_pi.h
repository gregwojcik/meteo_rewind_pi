/****************************************************************************
 * Project:  MeteoRewind - OpenCPN plugin                                   *
 * Purpose:  Plugin entry point and controller                              *
 * Author:   Grzegorz Wójcik                                                *
 *                                                                          *
 * Based on the Frontend2 plugin template by Jon Gough                      *
 * (jongough/testplugin_pi).                                                *
 ****************************************************************************
 * Copyright (C) 2010 by David S. Register                                  *
 * Copyright (C) Jon Gough (Frontend2 template)                             *
 * Copyright (C) Grzegorz Wójcik (MeteoRewind) 2026                        *
 *                                                                          *
 * This program is free software; you can redistribute it and/or modify     *
 * it under the terms of the GNU General Public License as published by     *
 * the Free Software Foundation; either version 3 of the License, or        *
 * (at your option) any later version.                                      *
 *                                                                          *
 * This program is distributed in the hope that it will be useful,          *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of           *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the             *
 * GNU General Public License for more details.                             *
 *                                                                          *
 * You should have received a copy of the GNU General Public License        *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.    *
 ***************************************************************************/

#ifndef METEO_REWIND_PI_H
#define METEO_REWIND_PI_H

#ifdef __OCPN__ANDROID__
#include "qopengl.h" // this gives us the qt runtime gles2.h
#endif

#include <wx/string.h>
#include <wx/timer.h>

#include "ocpn_plugin.h"

#include "mr_api_fetcher.h"
#include "mr_control_dialog.h"
#include "mr_file_parser.h"
#include "mr_globals.h"
#include "mr_img_engine.h"
#include "mr_model.h"
#include "mr_point_tooltip.h"
#include "mr_settings.h"
#include "mr_vis_engine.h"

// NOLINTNEXTLINE(misc-multiple-inheritance)
class meteo_rewind_pi : public opencpn_plugin_118, public wxEvtHandler {
public:
    meteo_rewind_pi(void* ppimgr);
    ~meteo_rewind_pi();

    int Init() override;
    bool DeInit() override;
    void LateInit() override;

    int GetPlugInVersionMajor() override;
    int GetPlugInVersionMinor() override;
    int GetPlugInVersionPatch() override;
    int GetPlugInVersionPost() override;
    int GetAPIVersionMajor() override;
    int GetAPIVersionMinor() override;
    wxBitmap* GetPlugInBitmap() override;
    wxString GetCommonName() override;
    wxString GetShortDescription() override;
    wxString GetLongDescription() override;

    int GetToolbarToolCount() override;
    void ShowPreferencesDialog(wxWindow* parent) override;
    void OnToolbarToolCallback(int id) override;
    void OnToolbarToolDownCallback(int id) override;
    void OnToolbarToolUpCallback(int id) override;
    void SetPluginMessage(wxString& message_id, wxString& message_body) override;

    bool KeyboardEventHook(wxKeyEvent& event) override;
    bool MouseEventHook(wxMouseEvent& event) override;
    void SetCursorLatLon(double lat, double lon) override;

    void SetColorScheme(PI_ColorScheme cs) override;
    void SetCurrentViewPort(PlugIn_ViewPort& vp) override;
    bool RenderGLOverlayMultiCanvas(wxGLContext* pcontext, PlugIn_ViewPort* vp, int canvas_index, int priority = -1) override;
    bool RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* vp, int canvas_index, int priority = -1) override;

    /* Settings */
    const MrSettings& GetSettings() const { return m_settings; }
    bool SetSettings(const MrSettings& settings);

    /* Files */
    bool IsFileWorking() const { return m_file_parser.IsWorking(); }

    FileError AddFile(const wxString& path_in);
    void RemoveFile(int file_id);

    bool HasProcessInputChanged() const;

    FileError ExportTracks(const wxString& path_out, ExportMode exp_mode, const wxString& track_name = wxEmptyString, bool add_weather = false);

    /* Fetching */
    bool StartFetch();
    void CancelFetch();
    bool IsFetching() const { return m_api_fetcher.IsFetching(); }

    /* Visualization & UI */
    void UpdateVis(const VisParams& params);

    void ShowDialog(bool show);

private:
    /* Timers */
    void OnZoomTimer(wxTimerEvent&);    // Handles zoom timer to avoid excessive viewport updates while zooming
    void OnProcessTimer(wxTimerEvent&); // Starts processing when inputs change and both workers are idle

    void SaveConfig();
    void LoadConfig();

    // Commits a complete parse/process/export result received from the file worker
    void FileOpCompleted(wxThreadEvent& event);

    /* API Fetch */
    void PointFetched(wxThreadEvent& event);   // Handles actions after single point is fetched; updates model with fetched weather data
    void FetchCompleted(wxThreadEvent& event); // Handles actions after fetch is completed

    /* OpenCPN Integration */
    wxWindow* m_parent_window = nullptr; // OpenCPN chart canvas; target of refresh requests

    PI_ColorScheme m_color_scheme = PI_GLOBAL_COLOR_SCHEME_RGB; // plugin color scheme: rgb/day/dusk/night

    wxString m_install_data_dir; // plugin's install dir (holds data/); resolved once in constructor
    wxString m_private_data_dir; // plugin's private data directory; settings.json is saved there

    wxBitmap m_plugin_icon;    // plugin icon (visible in settings); created in constructor, returned by GetPlugInBitmap()
    int m_toolbar_tool_id = 0; // id of plugin's toolbar tool; returned by InsertPlugInToolSVG()

    /* Chart State */
    PlugIn_ViewPort m_current_vp;  // current viewport; updated on each render call
    bool m_viewport_valid = false; // true if m_current_vp is valid

    float m_obj_scale = 0.0f; // object scale factor (points, lines, symbols ...)
    double m_gui_scale = 1.0; // GUI scale factor (fonts, legend, tooltip ...)

    double m_cursor_lat = 0.0;
    double m_cursor_lon = 0.0;

    /* Settings & Model */
    MrSettings m_settings; // plugin's current user settings; manages configurable parameters; saves and loads config to/from file
    MrModel m_model;       // plugin's main data model; contains track, files, and stats; exposes set/get methods for controller and view

    /* Workers */
    MrFileParser m_file_parser;
    MrApiFetcher m_api_fetcher;
    wxEvtHandler* m_worker_handler = nullptr;

    wxTimer m_zoom_timer;
    wxTimer m_process_timer;

    /* Visualization & UI */
    MrImgEngine m_img_engine;
    MrVisEngine m_vis_engine{m_model, m_img_engine, m_settings};

    MrPointTooltip* m_point_tooltip = nullptr;

    MrControlDialog* m_control_dialog = nullptr;
    bool m_dialog_shown = false;
};

#endif // METEO_REWIND_PI_H
