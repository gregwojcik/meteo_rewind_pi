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
 * the Free Software Foundation; either version 2 of the License, or        *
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

#ifndef METEO_REWINDPI_H
#define METEO_REWINDPI_H

#ifdef __WXMSW__
#ifdef _DEBUG
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#include <cstdint>
#include <sstream>
#include <stdlib.h>
#define DEBUGSL(x)                                             \
    do {                                                       \
        std::ostringstream oss;                                \
        oss << x;                                              \
        time_t now = time(0);                                  \
        tm* localtm = localtime(&now);                         \
        char* stime = asctime(localtm);                        \
        stime[strlen(stime) - 1] = 0;                          \
        std::string s1(oss.str());                             \
        std::string s = stime;                                 \
        s += " :: ";                                           \
        s += s1;                                               \
        s += "\n";                                             \
        std::wstring stemp = std::wstring(s.begin(), s.end()); \
        LPCWSTR sw = stemp.c_str();                            \
        OutputDebugString(sw);                                 \
    } while (0)

#define DEBUGST(x)                      \
    do {                                \
        std::string s("");              \
        std::ostringstream oss;         \
        oss << x;                       \
        time_t now = time(0);           \
        tm* localtm = localtime(&now);  \
        char* stime = asctime(localtm); \
        stime[strlen(stime) - 1] = 0;   \
        do {                            \
            std::string s1(oss.str());  \
            s += stime;                 \
            s += " :: ";                \
            s += s1;                    \
        } while (0);

#define DEBUGCONT(x)               \
    do {                           \
        std::ostringstream oss;    \
        oss << x;                  \
        std::string s1(oss.str()); \
        s += s1;                   \
    } while (0);

#define DEBUGEND(x)                                        \
    do {                                                   \
        std::string s1("");                                \
        std::ostringstream oss;                            \
        oss << x;                                          \
        s1 = oss.str();                                    \
        s += s1;                                           \
    } while (0);                                           \
    s += "\n";                                             \
    std::wstring stemp = std::wstring(s.begin(), s.end()); \
    LPCWSTR sw = stemp.c_str();                            \
    OutputDebugString(sw);                                 \
    }                                                      \
    while (0)
#else
#define DEBUGSL(x) \
    do {           \
    } while (0)
#define DEBUGST(x) \
    do {           \
    } while (0)
#define DEBUGCONT(x) \
    do {             \
    } while (0)
#define DEBUGEND(x) \
    do {            \
    } while (0)
#endif
#else
#ifdef DEBUG_BUILD
#define DEBUGSL(x)                      \
    do {                                \
        time_t now = time(0);           \
        tm* localtm = localtime(&now);  \
        char* stime = asctime(localtm); \
        stime[strlen(stime) - 1] = 0;   \
        std::cout << stime << " :: ";   \
        std::cout << x << std::endl;    \
    } while (0)

#define DEBUGST(x)                      \
    do {                                \
        time_t now = time(0);           \
        tm* localtm = localtime(&now);  \
        char* stime = asctime(localtm); \
        stime[strlen(stime) - 1] = 0;   \
        std::cout << stime << " :: ";   \
        std::cout << x;                 \
    } while (0)

#define DEBUGCONT(x)    \
    do {                \
        std::cout << x; \
    } while (0)

#define DEBUGEND(x)                  \
    do {                             \
        std::cout << x << std::endl; \
    } while (0)
#else
#define DEBUGSL(x) \
    do {           \
    } while (0)
#define DEBUGST(x) \
    do {           \
    } while (0)
#define DEBUGCONT(x) \
    do {             \
    } while (0)
#define DEBUGEND(x) \
    do {            \
    } while (0)
#endif
#endif

#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

#ifdef __OCPN__ANDROID__
#include "qopengl.h" // this gives us the qt runtime gles2.h
#endif

#include <cstdint>
#include <stdint.h>
#include <vector>

#include <wx/string.h>
#include <wx/timer.h>

#include "ocpn_plugin.h"
#include "wxWTranslateCatalog.h"

#include "mr_api_fetcher.h"
#include "mr_control_dialog.h"
#include "mr_file_parser.h"
#include "mr_globals.h"
#include "mr_img_engine.h"
#include "mr_model.h"
#include "mr_point_tooltip.h"
#include "mr_settings.h"
#include "mr_vis_engine.h"

class meteo_rewind_pi : public opencpn_plugin_118, public wxEvtHandler {
public:
    meteo_rewind_pi(void* ppimgr);
    ~meteo_rewind_pi();

    wxWindow* m_parent_window = nullptr;

    int Init(void) override;
    bool DeInit(void) override;
    void LateInit(void) override;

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

    int GetToolbarToolCount(void) override;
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
    bool RenderGLOverlayMultiCanvas(wxGLContext* pcontext, PlugIn_ViewPort* vp, int canvasIndex, int priority = -1) override;
    bool RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* vp, int canvasIndex, int priority = -1) override;

    void appendOSDirSlash(wxString* pString);
    void SetToolbarTool(void);
    void ToggleToolbarIcon(void);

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

    /* Visualization */
    void UpdateVis(const VisParams& params);

    tpicons* m_ptpicons;
    bool eventsEnabled = false;
    bool m_btpDialog = false;
    int m_meteo_rewind_button_id = 0;

    PI_ColorScheme m_color_scheme = PI_GLOBAL_COLOR_SCHEME_RGB;

    PlugIn_ViewPort m_current_vp;
    bool m_viewport_valid = false;

    float m_obj_scale = 0.0;
    double m_gui_scale = 1.0;

    // Plugin's main control dialog - View
    MrControlDialog* m_control_dialog = nullptr;

    // Text tooltip for currently hovered track point
    MrPointTooltip* m_point_tooltip = nullptr;

private:
    /* Timers */
    void OnZoomTimer(wxTimerEvent&);    // Handles zoom timer to avoid excessive viewport updates while zooming
    void OnProcessTimer(wxTimerEvent&); // Starts processing when inputs change and both workers are idle

    void SaveConfig(void);
    void LoadConfig(void);

    // Commits a complete parse/process/export result received from the file worker
    void FileOpCompleted(wxThreadEvent& event);

    /* API Fetch */
    void PointFetched(wxThreadEvent& event);   // Handles actions after single point is fetched; updates model with fetched weather data
    void FetchCompleted(wxThreadEvent& event); // Handles actions after fetch is completed


    // Plugin's current user settings; manages configurable parameters; saves and loads config to/from file
    MrSettings m_settings;

    // Plugin's main data model; contains track, files, and stats; exposes set/get methods for controller and view
    MrModel m_model;

    MrFileParser m_file_parser;
    MrApiFetcher m_api_fetcher;
    wxEvtHandler* m_worker_handler = nullptr;

    wxTimer m_zoom_timer;
    wxTimer m_process_timer;

    MrImgEngine m_img_engine;
    MrVisEngine m_vis_engine{m_model, m_img_engine, m_settings};

    double m_cursor_lat = 0.0;
    double m_cursor_lon = 0.0;
};

#endif // METEO_REWINDPI_H
