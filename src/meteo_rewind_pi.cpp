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
#include "mr_file_parser.h"
#include "mr_control_dialog.h"
#include "mr_utils.h"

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
    m_fetch_handler->Bind(EVT_FETCH_READY, &meteo_rewind_pi::PointFetched, this);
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
            m_control_dialog = new MrControlDialog(m_parent_window, this, m_model);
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
    if (!m_btpDialog || m_model.GetTrack().segments.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glPushMatrix();

    // opengl setup
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(2.0f);
    glPointSize(5.0f);

    /* Track Visualization */
    for (const auto& segment : m_model.GetTrack().segments) {
        const auto& pts = segment.points;

        if (pts.empty()) continue;

        GLubyte r = 128, g = 128, b = 128;

        // draw points
        // glColor4ub(r, g, b, 200);
        glBegin(GL_POINTS);

        for (size_t i = 0; i < pts.size(); i++) {
            if (pts[i].weather.has_value()) {
                glColor4ub(255, 0, 0, 200);
                wxPoint pp;
                GetCanvasPixLL(vp, &pp, pts[i].lat, pts[i].lon);
                glVertex2i(pp.x, pp.y);
            }
            else if (pts[i].is_relevant) {
                glColor4ub(0, 0, 0, 255);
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

    glPopMatrix();
    glPopAttrib();

    return true;
}

bool meteo_rewind_pi::RenderOverlayMultiCanvas(wxDC &dc, PlugIn_ViewPort *vp, int canvasIndex, int priority)
{
    // check if rendering is safe and on correct layer
    if (!m_btpDialog || m_model.GetTrack().segments.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    /* Track Visualization */
    for (const auto& segment : m_model.GetTrack().segments) {
        const auto& pts = segment.points;

        if (pts.empty()) continue;

        wxColour trackColor(0, 0, 0);

        // draw points
        for (size_t i = 0; i < pts.size(); i++) {

            if (pts[i].weather.has_value()) {
                dc.SetPen(wxPen(wxColour(255, 0, 0), 1));
                dc.SetBrush(wxBrush(wxColour(255, 0, 0)));
                wxPoint pp;
                GetCanvasPixLL(vp, &pp, pts[i].lat, pts[i].lon);
                dc.DrawCircle(pp, 2);
            }
            else if (pts[i].is_relevant) {
                dc.SetPen(wxPen(wxColour(0, 0, 0), 1));
                dc.SetBrush(wxBrush(wxColour(0, 0, 0)));
                wxPoint pp;
                GetCanvasPixLL(vp, &pp, pts[i].lat, pts[i].lon);
                dc.DrawCircle(pp, 2);
            }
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

    return true;
}

FileError meteo_rewind_pi::AddFile(const wxString& filepath)
{
    // check file count limit
    if ((int)m_model.GetFiles().entries.size() >= MAX_FILE_COUNT) {
        return FileError::ERR_FILE_LIMIT_REACHED;
    }

    // check for duplicate file
    for (const auto& entry : m_model.GetFiles().entries) {
        if (entry.filepath == filepath.ToStdString()) {
            return FileError::ERR_DUPLICATED_FILE;
        }
    }

    FileEntry entry;
    entry.filepath = filepath.ToStdString();

    // parse file into track points
    MrFileParser parser;
    FileError status = parser.Parse(entry.filepath, entry);

    // if parse ok, add file to model
    if (status == FileError::OK) {
        m_model.AddFileEntry(std::move(entry));

        // notify UI to rebuild file list
        if (m_control_dialog) {
            m_control_dialog->OnFileListChanged();
        }
    }

    return status;
}

void meteo_rewind_pi::RemoveFile(int file_id)
{
    // request file removal from model
    m_model.RemoveFileEntry(file_id);

    // notify UI to rebuild file list
    if (m_control_dialog) {
        m_control_dialog->OnFileListChanged();
    }
}

void meteo_rewind_pi::FileCheckToggle(int file_id, bool new_state)
{
    m_model.UpdateFileChecked(file_id, new_state);
}

FileError meteo_rewind_pi::ProcessFiles(std::time_t trim_min, std::time_t trim_max)
{
    Track out_track;
    FileProcessStats out_stats;

    // process checked files into a single track
    MrFileParser parser;
    FileError status = parser.Process(m_model.GetFiles(), out_track, out_stats, trim_min, trim_max);
    
    // if processing ok -> update `m_track`, `m_process_stats`, and sample relevant points
    if (status == FileError::OK) {
        m_model.SetTrack(std::move(out_track));
        m_model.SetProcessStats(out_stats);
        SampleTracks();
    }

    return status;
}

void meteo_rewind_pi::SampleTracks()
{
    if (m_model.GetTrack().segments.empty()) {
        wxLogMessage("MeteoRewind: [GPX] Sample Failed: No tracks found.");
        return;
    }

    m_model.UpdateRelevantPoints();
    
    wxLogMessage("MeteoRewind: [GPX] Sample OK - relevant points: %d/%d", m_model.GetTrack().relevant_count, m_model.GetProcessStats().pt_count);

    RequestRefresh(m_parent_window);
}

FileError meteo_rewind_pi::ExportTracks(const wxString& filepath)
{
    if (m_model.GetTrack().segments.empty()) return FileError::ERR_TRACKS_NOT_FOUND;

    MrFileParser parser;
    return parser.Export(m_model.GetTrack(), filepath.ToStdString());
}

bool meteo_rewind_pi::IsFetching() const
{
    return m_fetcher.IsFetching();
}

void meteo_rewind_pi::CancelFetch()
{
    m_fetcher.CancelFetch();
}

bool meteo_rewind_pi::FetchTrack(std::vector<ApiSource> sources)
{
    // prepare points to fetch (`is_relevant` with no weather data)
    std::vector<FetchPoint> pts = m_model.GetFetchPoints();
    if ((pts.empty()) || (sources.empty())) return false;

    // build fetch request and start fetch
    FetchRequest request;
    request.mode    = FetchMode::Track;
    request.sources = std::move(sources);
    request.points  = std::move(pts);

    if (!StartFetch(std::move(request))) return false;

    // notify control dialog (UI)
    if (m_control_dialog) m_control_dialog->OnTrackFetchStarted();

    return true;
}

bool meteo_rewind_pi::FetchMeteogram(size_t segment_idx, size_t point_idx, std::vector<ApiSource> sources)
{
    if (sources.empty()) return false;

    // prepare point to fetch (`is_relevant` with weather data)
    const TrackPoint* pt = m_model.GetTrackPoint(segment_idx, point_idx);
    if (!pt) return false;
    if ((!pt->is_relevant) || (!pt->is_weather_complete)) return false;

    // build fetch request and start fetch
    FetchRequest request;
    request.mode = FetchMode::Meteogram;
    request.sources = std::move(sources);
    request.points.push_back({ segment_idx, point_idx, pt->lat, pt->lon, pt->timestamp });

    return StartFetch(std::move(request));
}

bool meteo_rewind_pi::StartFetch(FetchRequest request)
{
    if (!m_fetch_handler) return false;

    return m_fetcher.TryFetch(m_fetch_handler, std::move(request));
}

void meteo_rewind_pi::PointFetched(wxCommandEvent& event)
{
    // reads the payload from `FetchPayload` after receiving event `EVT_FETCH_READY`
    auto* payload = static_cast<FetchPayload*>(event.GetClientData());

    if (payload) {
        if ((payload->weather.has_value())) {
            m_model.UpdateTrackPointWeather(payload->segment_idx,
                                            payload->point_idx,
                                            std::move(payload->weather),
                                            payload->is_weather_complete);
        }

        if ((!payload->meteogram.empty())) {
            m_model.UpdateTrackPointMeteogram(payload->segment_idx,
                                              payload->point_idx,
                                              std::move(payload->meteogram),
                                              payload->is_meteogram_complete);
        }

        delete payload;
    }

    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::FetchCompleted(wxCommandEvent& event)
{
    auto* result = static_cast<FetchResult*>(event.GetClientData());
    if (!result) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Fetch completed without result payload");
        return;
    }

    // read fetch completed result
    const FetchMode mode = result->mode;
    const FetchError error = result->error;
    if (mode == FetchMode::Track) m_model.SetFetchStats(result->stats);

    delete result;

    RequestRefresh(m_parent_window);

    if (!m_control_dialog) return;

    switch (mode) {
        case FetchMode::Track:
            m_control_dialog->OnTrackFetchCompleted(error);
            break;
        case FetchMode::Meteogram:
            m_control_dialog->OnMeteogramFetchCompleted(error);
            break;
    }
}

void meteo_rewind_pi::ApplyVis(const VisParams& params)
{
    m_model.SetVisParams(params);
    
    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::OnTimer(wxTimerEvent& ev)
{
}
