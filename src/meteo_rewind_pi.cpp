/******************************************************************************
 * Project:  OpenCPN
 * Purpose:  MeteoRewind Plugin
 * Author:   Grzegorz Wójcik
 *
 ***************************************************************************
 *   Copyright (C) 2010 by David S. Register   *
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

#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
  #include "wx/wx.h"
#endif

#include <wx/stdpaths.h>
#include <wx/timer.h>
#include <wx/event.h>
#include <wx/dir.h>
#include <wx/filefn.h>

#include <wx/aui/aui.h>

#ifdef __OCPN__ANDROID__
#include "qopengl.h"
#else
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>
#endif

#include "meteo_rewind_pi.h"
#include "version.h"
#include "wxWTranslateCatalog.h"

#include "tpicons.h"
#include "mr_gpx_parser.h"
#include "mr_control_dialog.h"
#include "mr_utils.h"

/* Visualization parameter registries */
const ScalarParams SCALAR_PARAMS[] = {
    { ScalarParam::None,                 wxT("(None)"),                 ApiSource::Any    },
    { ScalarParam::Temperature,          wxT("Temperature"),            ApiSource::Basic  },
    { ScalarParam::WindSpeed,            wxT("Wind Speed"),             ApiSource::Basic  },
    { ScalarParam::WindGusts,            wxT("Wind Gusts"),             ApiSource::Basic  },
    { ScalarParam::SeaLevelPressure,     wxT("Sea Level Pressure"),     ApiSource::Basic  },
    { ScalarParam::CloudCover,           wxT("Cloud Cover"),            ApiSource::Basic  },
    { ScalarParam::Precipitation,        wxT("Precipitation"),          ApiSource::Basic  },
    { ScalarParam::WaveHeight,           wxT("Wave Height"),            ApiSource::Marine },
    { ScalarParam::WavePeriod,           wxT("Wave Period"),            ApiSource::Marine },
    { ScalarParam::WindWaveHeight,       wxT("Wind Wave Height"),       ApiSource::Marine },
    { ScalarParam::SwellWaveHeight,      wxT("Swell Wave Height"),      ApiSource::Marine },
    { ScalarParam::OceanCurrentVelocity, wxT("Ocean Current Velocity"), ApiSource::Marine },
};
const int SCALAR_PARAMS_COUNT = sizeof(SCALAR_PARAMS) / sizeof(SCALAR_PARAMS[0]);

const VectorParams VECTOR_PARAMS[] = {
    { VectorParam::None,                  wxT("(None)"),                  ApiSource::Any    },
    { VectorParam::WindDirection,         wxT("Wind Direction"),          ApiSource::Basic  },
    { VectorParam::WaveDirection,         wxT("Wave Direction"),          ApiSource::Marine },
    { VectorParam::WindWaveDirection,     wxT("Wind Wave Direction"),     ApiSource::Marine },
    { VectorParam::SwellWaveDirection,    wxT("Swell Wave Direction"),    ApiSource::Marine },
    { VectorParam::OceanCurrentDirection, wxT("Ocean Current Direction"), ApiSource::Marine },
};
const int VECTOR_PARAMS_COUNT = sizeof(VECTOR_PARAMS) / sizeof(VECTOR_PARAMS[0]);

#ifndef DECL_EXP
#ifdef __WXMSW__
#define DECL_EXP     __declspec(dllexport)
#else
#define DECL_EXP
#endif
#endif

#if !defined(NAN)
static const long long lNaN = 0xfff8000000000000;
#define NAN (*(double*)&lNaN)
#endif

meteo_rewind_pi  *g_meteo_rewind_pi;
wxString         *g_PrivateDataDir;
wxString         *g_pData;
wxString         *g_SData_Locn;
void             *g_ppimgr;

float g_GLMinSymbolLineWidth;


extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr)
{
    return new meteo_rewind_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p)
{
    delete p;
}


//---------------------------------------------------------------------------------------------------------
//
//    meteo_rewind PlugIn Implementation
//
//---------------------------------------------------------------------------------------------------------

meteo_rewind_pi::meteo_rewind_pi(void *ppimgr)
:opencpn_plugin_118(ppimgr)
{
    g_ppimgr = ppimgr;
    g_meteo_rewind_pi = this;

    wxString *l_pDir = new wxString(*GetpPrivateApplicationDataLocation());
    appendOSDirSlash( l_pDir );
    l_pDir->Append(_T("plugins"));
    appendOSDirSlash( l_pDir );
    if ( !wxDir::Exists(*l_pDir))
        wxMkdir( *l_pDir );
    l_pDir->Append(_T("meteo_rewind_pi"));
    appendOSDirSlash( l_pDir );
    if ( !wxDir::Exists(*l_pDir))
        wxMkdir( *l_pDir );

    g_PrivateDataDir = new wxString;
    g_PrivateDataDir->Append(*l_pDir);

    g_pData = new wxString(*l_pDir);
    g_pData->append( wxS("data") );
    appendOSDirSlash( g_pData );
    if ( !wxDir::Exists(*g_pData))
        wxMkdir( *g_pData );

    m_ptpicons = new tpicons();

    delete l_pDir;
}

meteo_rewind_pi::~meteo_rewind_pi()
{
    delete g_PrivateDataDir;
    g_PrivateDataDir = NULL;

    delete g_pData;
    g_pData = NULL;
}

int meteo_rewind_pi::Init(void)
{
    m_btpDialog = false;
    m_cursor_lat = 0.0;
    m_cursor_lon = 0.0;
    m_color_scheme = PI_GLOBAL_COLOR_SCHEME_RGB;
    m_viewport_valid = false;
    m_control_dialog = nullptr;
    m_fetch_handler  = nullptr;

    eventsEnabled = true;

    AddLocaleCatalog( PLUGIN_CATALOG_NAME );

    m_parent_window = GetOCPNCanvasWindow();
    m_pTPConfig = GetOCPNConfigObject();

    LoadConfig();

    // event handler for fetch events
    m_fetch_handler = new wxEvtHandler();
    m_fetch_handler->Bind(EVT_FETCH_POINT_READY, &meteo_rewind_pi::PointFetched, this);
    m_fetch_handler->Bind(EVT_FETCH_COMPLETE, &meteo_rewind_pi::FetchCompleted, this);

#ifdef PLUGIN_USE_SVG
    m_meteo_rewind_button_id = InsertPlugInToolSVG(
        _("MeteoRewind"),
        m_ptpicons->m_s_meteo_rewind_grey_pi,
        m_ptpicons->m_s_meteo_rewind_pi,
        m_ptpicons->m_s_meteo_rewind_toggled_pi,
        wxITEM_CHECK,
        _("MeteoRewind"), wxS(""), NULL,
        meteo_rewind_POSITION, 0, this);
#else
    m_meteo_rewind_button_id = InsertPlugInTool(
        _("MeteoRewind"),
        &m_ptpicons->m_bm_meteo_rewind_grey_pi,
        &m_ptpicons->m_bm_meteo_rewind_pi,
        wxITEM_CHECK,
        _("MeteoRewind"), wxS(""), NULL,
        meteo_rewind_POSITION, 0, this);
#endif

    return (
        //WANTS_CURSOR_LATLON            |
        WANTS_TOOLBAR_CALLBACK           |
        INSTALLS_TOOLBAR_TOOL            |
        //WANTS_LATE_INIT                |
        //WANTS_MOUSE_EVENTS             |
        WANTS_OPENGL_OVERLAY_CALLBACK    |
        WANTS_OVERLAY_CALLBACK
    );
}

void meteo_rewind_pi::LateInit(void)
{
}

bool meteo_rewind_pi::DeInit(void)
{
    if (m_fetch_handler) {
        delete m_fetch_handler;
        m_fetch_handler = nullptr;
    }

    if (m_control_dialog) {
        m_control_dialog->Close(true);
        m_control_dialog->Destroy();
        m_control_dialog = nullptr;
    }
    
    if (m_pTPConfig) {
        SaveConfig();
    }
    
    return true;
}

int meteo_rewind_pi::GetAPIVersionMajor()
{
    return OCPN_API_VERSION_MAJOR;
}

int meteo_rewind_pi::GetAPIVersionMinor()
{
    return OCPN_API_VERSION_MINOR;
}

int meteo_rewind_pi::GetPlugInVersionMajor()
{
    return PLUGIN_VERSION_MAJOR;
}

int meteo_rewind_pi::GetPlugInVersionMinor()
{
    return PLUGIN_VERSION_MINOR;
}

int meteo_rewind_pi::GetPlugInVersionPatch()
{
    return PLUGIN_VERSION_PATCH;
}

int meteo_rewind_pi::GetPlugInVersionPost()
{
    return PLUGIN_VERSION_TWEAK;
}

wxString meteo_rewind_pi::GetCommonName()
{
    return _T(PLUGIN_COMMON_NAME);
}

wxString meteo_rewind_pi::GetShortDescription()
{
    return _(PLUGIN_SHORT_DESCRIPTION);
}

wxString meteo_rewind_pi::GetLongDescription()
{
    return _(PLUGIN_LONG_DESCRIPTION);
}

int meteo_rewind_pi::GetToolbarToolCount(void)
{
    return 1;
}

void meteo_rewind_pi::ShowPreferencesDialog( wxWindow* parent )
{
}

void meteo_rewind_pi::OnToolbarToolCallback(int id)
{
    ToggleToolbarIcon();
}

void meteo_rewind_pi::OnToolbarToolDownCallback(int id)
{
}

void meteo_rewind_pi::OnToolbarToolUpCallback(int id)
{
    m_ptpicons->SetScaleFactor();
}

void meteo_rewind_pi::SetPluginMessage(wxString &message_id, wxString &message_body)
{
}

bool meteo_rewind_pi::KeyboardEventHook( wxKeyEvent &event )
{
    return false;
}

bool meteo_rewind_pi::MouseEventHook( wxMouseEvent &event )
{
    return false;
}

void meteo_rewind_pi::SetCursorLatLon(double lat, double lon)
{
    m_cursor_lat = lat;
    m_cursor_lon = lon;
}

wxBitmap *meteo_rewind_pi::GetPlugInBitmap()
{
    return &m_ptpicons->m_bm_meteo_rewind_pi;
}

void meteo_rewind_pi::appendOSDirSlash(wxString* pString)
{
    wxChar sep = wxFileName::GetPathSeparator();
    if (pString->Last() != sep)
        pString->Append(sep);
}

void meteo_rewind_pi::SetToolbarTool( void )
{
}

void meteo_rewind_pi::ToggleToolbarIcon( void )
{
    if (m_btpDialog) {
        m_btpDialog = false;
        SetToolbarItemState( m_meteo_rewind_button_id, false );
        if (m_control_dialog) {
            m_control_dialog->Hide();
        }
    } 
    else {
        m_btpDialog = true;
        SetToolbarItemState( m_meteo_rewind_button_id, true );
        if (!m_control_dialog) {
            m_control_dialog = new MrControlDialog(m_parent_window, this);
        }
        m_control_dialog->Show();
    }
}

void meteo_rewind_pi::SaveConfig()
{
    wxFileConfig *pConf = m_pTPConfig;
    if (pConf) {
        pConf->SetPath( wxS("/Settings/meteo_rewind_pi") );
    }
}

void meteo_rewind_pi::LoadConfig()
{
    wxFileConfig *pConf = m_pTPConfig;
    if (pConf) {
        pConf->SetPath( wxS("/Settings/meteo_rewind_pi") );
    }
}

void meteo_rewind_pi::SetColorScheme(PI_ColorScheme cs)
{
    m_color_scheme = cs;
    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::SetCurrentViewPort(PlugIn_ViewPort &vp)
{
    m_current_vp = vp;
    m_viewport_valid = true;
}

bool meteo_rewind_pi::RenderGLOverlayMultiCanvas(wxGLContext *pcontext, PlugIn_ViewPort *vp, int canvasIndex, int priority){

    // check if rendering is safe and on correct layer
    if (!m_btpDialog || m_tracks.tracks.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    // opengl setup
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(2.0f);
    glPointSize(5.0f);

    /* Tracks Visualization */
    for (size_t t = 0; t < m_tracks.tracks.size(); t++) {
        const auto& track = m_tracks.tracks[t];

        for (const auto& segment : track.segments) {
            const auto& pts = segment.points;

            if (pts.empty()) continue;

            GLubyte r = 128, g = 128, b = 128;

            // draw points
            // glColor4ub(r, g, b, 200);
            glBegin(GL_POINTS);

            for (size_t i = 0; i < pts.size(); i++) {
                if (pts[i].weather != nullptr) {
                    glColor4ub(255, 0, 0, 200);
                    wxPoint pp;
                    GetCanvasPixLL(vp, &pp, pts[i].lat, pts[i].lon);
                    glVertex2i(pp.x, pp.y);
                }
            }

            glEnd();

            // draw lines
            glColor4ub(r, g, b, 200);
            glBegin(GL_LINES);

            for (size_t i = 0; i + 1 < pts.size(); i++) {
                wxPoint p0, p1;
                GetCanvasPixLL(vp, &p0, pts[i].lat, pts[i].lon);
                GetCanvasPixLL(vp, &p1, pts[i + 1].lat, pts[i + 1].lon);
                glVertex2i(p0.x, p0.y);
                glVertex2i(p1.x, p1.y);
            }

            glEnd();
        }
    }

    glPopMatrix();
    glPopAttrib();

    return true;
}

bool meteo_rewind_pi::RenderOverlayMultiCanvas(wxDC &dc, PlugIn_ViewPort *vp, int canvasIndex, int priority)
{
    // check if rendering is safe and on correct layer
    if (!m_btpDialog || m_tracks.tracks.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    /* Tracks Visualization */
    for (size_t t = 0; t < m_tracks.tracks.size(); t++) {
        const auto& track = m_tracks.tracks[t];

        for (const auto& segment : track.segments) {
            const auto& pts = segment.points;

            if (pts.empty()) continue;

            wxColour trackColor(0, 0, 0);

            // draw points
            dc.SetPen(wxPen(trackColor, 1));
            dc.SetBrush(wxBrush(trackColor));

            for (size_t i = 0; i < pts.size(); i++) {
                wxPoint pp;
                GetCanvasPixLL(vp, &pp, pts[i].lat, pts[i].lon);
                dc.DrawCircle(pp, 2);
            }

            // draw lines
            dc.SetPen(wxPen(trackColor, 2));

            for (size_t i = 0; i + 1 < pts.size(); i++) {
                wxPoint p0, p1;
                GetCanvasPixLL(vp, &p0, pts[i].lat, pts[i].lon);
                GetCanvasPixLL(vp, &p1, pts[i + 1].lat, pts[i + 1].lon);
                dc.DrawLine(p0, p1);
            }
        }
    }

    return true;
}

FileError meteo_rewind_pi::AddFile(const wxString& filepath)
{
    // check file count limit
    if ((int)m_files.entries.size() >= MAX_FILE_COUNT) {
        return FileError::LIMIT_REACHED;
    }

    // check for duplicate file
    for (const auto& entry : m_files.entries) {
        if (entry.filepath == filepath) {
            return FileError::DUPLICATE_FILE;
        }
    }

    FileEntry entry;
    entry.id       = m_next_file_id++;
    entry.filepath = filepath;

    // run quick scan to check if file is valid and get basic statistics
    FileError status = ScanFile(filepath, entry.scan_res);
    entry.scan_ok = (status == FileError::OK);

    // if scan ok, add file to list
    if (entry.scan_ok) {
        m_files.entries.push_back(entry);

        // notify UI to rebuild file list
        if (m_control_dialog) {
            m_control_dialog->OnFileListChanged();
        }
    }

    return status;
}

void meteo_rewind_pi::RemoveFile(int file_id)
{
    // loop through files, match id, remove entry
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
            m_files.entries.erase(m_files.entries.begin() + i);

            // notify UI to rebuild file list
            if (m_control_dialog) {
                m_control_dialog->OnFileListChanged();
            }
            break;
        }
    }
}

void meteo_rewind_pi::FileCheckToggle(int file_id, bool new_state)
{
    // loop through files, match id, update checked state
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
            m_files.entries[i].is_checked = new_state;
            break;
        }
    }
}

FileError meteo_rewind_pi::ScanFile(const wxString& filepath, FileScanStats& out_result)
{
    MrGpxParser parser;
    return parser.Scan(filepath.ToStdString(), out_result);
}

void meteo_rewind_pi::ParseFiles()
{
    // init new containers for parsed data
    m_tracks = Tracks();
    m_file_parse_stats = FileParseStats();

    // loop over all files, skip unchecked or invalid ones
    for (const auto& entry : m_files.entries) {
        if (!entry.is_checked || !entry.scan_ok) continue;

        wxString filepath = entry.filepath;
        Tracks file_tracks;
        FileParseStats file_stats;

        // parse file, get tracks, stats and error
        MrGpxParser parser;
        FileError status = parser.Parse(filepath.ToStdString(), file_tracks, file_stats);

        if (status != FileError::OK) {
            wxLogMessage("MeteoRewind: [GPX] Parse error for: %s", filepath.c_str());
            continue;
        }

        // append parsed tracks to m_tracks
        for (auto& track : file_tracks.tracks) {
            m_tracks.tracks.push_back(std::move(track));
        }

        // accumulate stats
        m_file_parse_stats.tracks_count   += file_stats.tracks_count;
        m_file_parse_stats.segments_count += file_stats.segments_count;
        m_file_parse_stats.points_count   += file_stats.points_count;
        m_file_parse_stats.points_raw     += file_stats.points_raw;

        m_file_parse_stats.skipped_missing_latlon   += file_stats.skipped_missing_latlon;
        m_file_parse_stats.skipped_invalid_coords   += file_stats.skipped_invalid_coords;
        m_file_parse_stats.skipped_missing_time     += file_stats.skipped_missing_time;
        m_file_parse_stats.skipped_time_parse_error += file_stats.skipped_time_parse_error;
        m_file_parse_stats.skipped_not_monotonic    += file_stats.skipped_not_monotonic;

        if (m_file_parse_stats.time_start == 0 || (file_stats.time_start != 0 && file_stats.time_start < m_file_parse_stats.time_start)) {
            m_file_parse_stats.time_start = file_stats.time_start;
        }  
        if (file_stats.time_end > m_file_parse_stats.time_end) {
            m_file_parse_stats.time_end = file_stats.time_end;
        }  
    }

    if (m_tracks.tracks.empty()) {
        wxLogMessage("MeteoRewind: [GPX] No tracks loaded from any file.");
        if (m_control_dialog) {
            m_control_dialog->OnGpxParsed(false);
        }
        return;
    }

    wxLogMessage("MeteoRewind: [GPX] Merged tracks - tracks=%d, segments=%d, points=%d",
                 m_file_parse_stats.tracks_count,
                 m_file_parse_stats.segments_count,
                 m_file_parse_stats.points_count);

    // sample the merged tracks and store relevant count
    bool sample_ok = SampleTracks();

    // notify UI
    if (m_control_dialog) {
        m_control_dialog->OnGpxParsed(sample_ok);
    }
}

void meteo_rewind_pi::ApplyVis(const VisParams& params)
{
    m_vis_params = params;
    RequestRefresh(m_parent_window);
}

bool meteo_rewind_pi::SampleTracks()
{
    if (m_tracks.tracks.empty()) return false;

    // mark points as relevant based on metrics
    m_tracks.relevant_count = MarkRelevantPoints(m_tracks);
    
    wxLogMessage("MeteoRewind: [GPX] Sampling complete — relevant points: %d/%d", m_tracks.relevant_count, m_file_parse_stats.points_count);
    
    return true;
}

void meteo_rewind_pi::FetchData(FetchRequest request)
{
    // TODO: add error handling when TryFetch couldn't start fetching

    if (m_tracks.tracks.empty()) return;

    // try to fetch data, uses `m_fetch_handler` to manage events posted by worker thread
    m_data_fetch_stats = DataFetchStats();
    m_fetcher.TryFetch(m_fetch_handler, &m_tracks, request, &m_data_fetch_stats);

    // notify control dialog (UI)
    if (m_control_dialog) m_control_dialog->OnFetchStarted();
}

void meteo_rewind_pi::PointFetched(wxCommandEvent& event)
{
    // reads the payload from `FetchResultPayload` after receiving event `EVT_FETCH_POINT_READY`
    auto* payload = static_cast<FetchResultPayload*>(event.GetClientData());
    if (!payload) return;

    // finds the point in `m_tracks` and updates its weather data
    TrackPoint& pt = m_tracks
        .tracks[payload->track_idx]
        .segments[payload->segment_idx]
        .points[payload->point_idx];

    // ensure that point is marked as relevant
    pt.is_relevant = true;

    // update weather data if provided
    if (payload->data) {
        pt.weather = std::move(payload->data);
    }

    // update meteogram if provided
    if (!payload->meteogram.empty()) {
        pt.meteogram    = std::move(payload->meteogram);
    }

    delete payload;
}

void meteo_rewind_pi::FetchCompleted(wxCommandEvent& event)
{
    // logging final statistics
    wxLogMessage("MeteoRewind: [NET] Fetch complete. Total: %d, OK: %d, Failed: %d",
        m_data_fetch_stats.points_total,
        m_data_fetch_stats.fetch_success,
        m_data_fetch_stats.fetch_failed);

    // requests refresh of main window
    RequestRefresh(m_parent_window);

    // notify control dialog (UI)
    if (m_control_dialog) m_control_dialog->OnFetchCompleted();
}

void meteo_rewind_pi::OnTimer(wxTimerEvent& ev)
{
}