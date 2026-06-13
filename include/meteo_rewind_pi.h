/******************************************************************************
 * $Id: meteo_rewind_pi.h,v 1.0 2015/01/28 01:54:37 jongough Exp $
 *
 * Project:  OpenCPN
 * Purpose:  MeteoRewind Plugin
 * Author:   Grzegorz Wójcik
 *
 ***************************************************************************
 *   Copyright (C) 2010 by David S. Register   *
 *   $EMAIL$   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */
#ifndef _METEO_REWINDPI_H_
#define _METEO_REWINDPI_H_

#ifdef __WXMSW__
#ifdef _DEBUG
#define _CRTDBG_MAP_ALLOC
#include <stdlib.h>
#include <crtdbg.h>
#include <sstream>
#include <cstdint>
#  define DEBUGSL(x) do { \
std::ostringstream oss; \
oss << x; \
time_t now = time(0); \
tm* localtm = localtime(&now); \
char *stime = asctime(localtm); \
stime[strlen(stime) - 1 ] = 0; \
std::string s1(oss.str()); \
std::string s = stime; \
s += " :: "; \
s += s1; \
s += "\n"; \
std::wstring stemp = std::wstring(s.begin(), s.end()); \
LPCWSTR sw = stemp.c_str(); \
OutputDebugString(sw); } while (0)

#  define DEBUGST(x) do { \
std::string s(""); \
std::ostringstream oss; \
oss << x; \
time_t now = time(0); \
tm* localtm = localtime(&now); \
char *stime = asctime(localtm); \
stime[strlen(stime) - 1 ] = 0; \
do { \
std::string s1(oss.str()); \
s += stime; \
s += " :: "; \
s += s1; } while (0);

#  define DEBUGCONT(x) do { \
std::ostringstream oss; \
oss << x; \
std::string s1(oss.str()); \
s += s1 ; } while (0);

#  define DEBUGEND(x) do { \
std::string s1(""); \
std::ostringstream oss; \
oss << x; \
s1 = oss.str(); \
s += s1; } while (0); \
s += "\n" ; \
std::wstring stemp = std::wstring(s.begin(), s.end()); \
LPCWSTR sw = stemp.c_str(); \
OutputDebugString(sw); } while (0)
#else
#  define DEBUGSL(x) do {} while (0)
#  define DEBUGST(x) do {} while (0)
#  define DEBUGCONT(x) do {} while (0)
#  define DEBUGEND(x) do {} while (0)
#endif
#else
#ifdef DEBUG_BUILD
#  define DEBUGSL(x) do { \
time_t now = time(0); \
tm* localtm = localtime(&now); \
char *stime = asctime(localtm); \
stime[strlen(stime) - 1 ] = 0; \
std::cout << stime << " :: "; \
std::cout << x << std::endl ;} while (0)

#  define DEBUGST(x) do { \
time_t now = time(0); \
tm* localtm = localtime(&now); \
char *stime = asctime(localtm); \
stime[strlen(stime) - 1 ] = 0; \
std::cout << stime << " :: " ; \
std::cout << x; } while (0)

#  define DEBUGCONT(x) do { \
std::cout << x ; } while (0)

#  define DEBUGEND(x) do { \
std::cout << x  << std::endl ; } while (0)
#else
#  define DEBUGSL(x) do {} while (0)
#  define DEBUGST(x) do {} while (0)
#  define DEBUGCONT(x) do {} while (0)
#  define DEBUGEND(x) do {} while (0)
#endif
#endif

#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

#ifdef __OCPN__ANDROID__
#include "qopengl.h"                  // this gives us the qt runtime gles2.h
#endif

#include "wxWTranslateCatalog.h"

#include <cstdint>
#include <stdint.h>
#include "ocpn_plugin.h"

#include <wx/string.h>
#include <wx/fileconf.h>
#include <wx/timer.h>

#include <vector>

#include "mr_types.h"
#include "mr_globals.h"
#include "mr_control_dialog.h"
#include "mr_gpx_parser.h"
#include "mr_weather_fetcher.h"

// ApiSource - categorizes parameters by their API source for UI filtering
enum class ApiSource {
    Any,
    Basic, // Open-Meteo Historical Weather API (/v1/archive)
    Marine // Open-Meteo Marine API (/v1/marine)
};

// ScalarParam - visualization parameter for scalar data, should be used with `ScalarParams` registry
enum class ScalarParam {
    None = 0,
    Temperature,
    WindSpeed,
    WindGusts,
    SeaLevelPressure,
    CloudCover,
    Precipitation,
    WaveHeight,
    WavePeriod,
    WindWaveHeight,
    SwellWaveHeight,
    OceanCurrentVelocity,
};

// VectorParam - visualization parameter for vector data, should be used with `VectorParams` registry
enum class VectorParam {
    None = 0,
    WindDirection,
    WaveDirection,
    WindWaveDirection,
    SwellWaveDirection,
    OceanCurrentDirection,
};

// ScalarParams - definition entry for a scalar visualization parameter
struct ScalarParams {
    ScalarParam   id;
    const wxChar* label;
    ApiSource     source;
};

// VectorParams - definition entry for a vector visualization parameter
struct VectorParams {
    VectorParam   id;
    const wxChar* label;
    ApiSource     source;
};

// Parameter registries, contains all available parameters and their data for UI and filtering
extern const ScalarParams SCALAR_PARAMS[];
extern const int SCALAR_PARAMS_COUNT;
extern const VectorParams VECTOR_PARAMS[];
extern const int VECTOR_PARAMS_COUNT;

// VisParams - current visualization parameter selections
struct VisParams {
    ScalarParam scalar1      = ScalarParam::None;
    ScalarParam scalar2      = ScalarParam::None;
    VectorParam vector       = VectorParam::None;
    bool        weather_code = false;
};

// FileEntry - per-file entry managed by the plugin after scanning
struct FileEntry {
    int           id;                   // id assigned by plugin, used for managing file (removal, check toggle)
    wxString      filepath;             // full path to file  
    FileScanStats scan_res;             // results of quick scan, contains basic stats for UI
    bool          scan_ok    = false;   // flag whether scan was successful
    bool          is_checked = true;    // flag whether file is selected for processing
};

// Files - container for all files managed by plugin
struct Files {
    std::vector<FileEntry> entries;
    std::time_t trim_start = 0;
    std::time_t trim_end   = 0;
};

class meteo_rewind_pi : public opencpn_plugin_118
{
public:
    meteo_rewind_pi(void *ppimgr);
    ~meteo_rewind_pi();

    wxWindow        *m_parent_window;
    wxFileConfig    *m_pTPConfig;
    wxTimer         *m_timer;

    int  Init(void);
    bool DeInit(void);
    void LateInit(void);

    int      GetPlugInVersionMajor();
    int      GetPlugInVersionMinor();
    int      GetPlugInVersionPatch();
    int      GetPlugInVersionPost();
    int      GetAPIVersionMajor();
    int      GetAPIVersionMinor();
    wxBitmap *GetPlugInBitmap();
    wxString GetCommonName();
    wxString GetShortDescription();
    wxString GetLongDescription();

    int  GetToolbarToolCount(void);
    void ShowPreferencesDialog(wxWindow* parent);
    void OnToolbarToolCallback(int id);
    void OnToolbarToolDownCallback(int id);
    void OnToolbarToolUpCallback(int id);
    void SetPluginMessage(wxString &message_id, wxString &message_body);

    bool KeyboardEventHook(wxKeyEvent &event);
    bool MouseEventHook(wxMouseEvent &event);
    void SetCursorLatLon(double lat, double lon);

    void SetColorScheme(PI_ColorScheme cs);
    void SetCurrentViewPort(PlugIn_ViewPort &vp);
    bool RenderGLOverlayMultiCanvas(wxGLContext *pcontext, PlugIn_ViewPort *vp, int canvasIndex, int priority = -1);
    bool RenderOverlayMultiCanvas(wxDC &dc, PlugIn_ViewPort *vp, int canvasIndex, int priority = -1);

    void appendOSDirSlash(wxString* pString);
    void SetToolbarTool(void);
    void ToggleToolbarIcon(void);

    // Scans filepath, creates `FileEntry` and appends to `m_files.entries`; returns scan error or OK
    FileError AddFile(const wxString& filepath);

    // Quickly scans gpx file, returns FileScanStats, do not build `Tracks`
    FileError ScanFile(const wxString& filepath, FileScanStats& out_result);

    // Removes file with given id from `m_files.entries`
    void RemoveFile(int file_id);

    // Toggles whether file is selected for parsing based on passed status
    void FileCheckToggle(int file_id, bool new_state);

    // Parses checked gpx files from `m_files.entries`, merges into `m_tracks`, samples, notifies UI
    void ParseFiles();

    // Applies visual parameters and refreshes chart
    void ApplyVis(const VisParams& params);

    // Samples points using distance and time thresholds, sets `is_relevant` flag
    // (TODO 1: points in less than 0.25 mile apart could mean we are in a port, maybe deduplicate them somehow...)
    bool SampleTracks();

    // Runs `MrWeatherFetcher` with given mode
    // (TODO 1: should also get API selection to know what to fetch, how to behave with meteogram mode ???)
    // (TODO 2: fetch should be cancellable)
    // (TODO 3: handle fetch errors better, maybe like in `AddFile` - `FetchError`)
    void FetchData(FetchRequest request);

    tpicons *m_ptpicons;
    bool     eventsEnabled;
    bool     m_btpDialog;
    int      m_meteo_rewind_button_id;

    PI_ColorScheme   m_color_scheme;
    PlugIn_ViewPort  m_current_vp;
    bool             m_viewport_valid;

    Tracks           m_tracks;
    Files            m_files;

    FileParseStats   m_file_parse_stats;
    DataFetchStats   m_data_fetch_stats;
    VisParams        m_vis_params;

    MrControlDialog* m_control_dialog;

private:
    void OnTimer(wxTimerEvent& ev);
    void SaveConfig(void);
    void LoadConfig(void);

    // Handles writing fetched data to `m_tracks` after each point is fetched
    void PointFetched(wxCommandEvent& event);

    // Handles actions after fetch is completed
    void FetchCompleted(wxCommandEvent& event);

    MrWeatherFetcher m_fetcher;
    wxEvtHandler*    m_fetch_handler;

    double  m_cursor_lat;
    double  m_cursor_lon;

    int     m_next_file_id = 1;
};

#endif