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
#include <wx/thread.h>

#include <wx/aui/aui.h>

#include <memory>
#include <new>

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

meteo_rewind_pi::meteo_rewind_pi(void *ppimgr) : opencpn_plugin_118(ppimgr)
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
    m_zoom_timer.Stop();
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

    m_file_parser.Shutdown();
    m_fetcher.Shutdown();

    delete m_worker_handler;
    m_worker_handler = nullptr;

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

    eventsEnabled = true;

    AddLocaleCatalog( PLUGIN_CATALOG_NAME );

    m_parent_window = GetOCPNCanvasWindow();
    m_pTPConfig = GetOCPNConfigObject();

    LoadConfig();

    // create worker handler and bind its events
    m_worker_handler = new wxEvtHandler();
    m_worker_handler->Bind(EVT_FILE_OP_COMPLETE, &meteo_rewind_pi::FileOpCompleted, this);
    m_worker_handler->Bind(EVT_FETCH_READY, &meteo_rewind_pi::PointFetched, this);
    m_worker_handler->Bind(EVT_FETCH_COMPLETE, &meteo_rewind_pi::FetchCompleted, this);

    // create point tooltip
    m_point_tooltip = new MrPointTooltip(m_parent_window);

    // other events
    m_zoom_timer.SetOwner(this);
    Bind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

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
        WANTS_MOUSE_EVENTS               |
        WANTS_OPENGL_OVERLAY_CALLBACK    |
        WANTS_OVERLAY_CALLBACK
    );
}

void meteo_rewind_pi::LateInit(void)
{
}

bool meteo_rewind_pi::DeInit(void)
{
    m_zoom_timer.Stop();
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

    // shutdown worker threads; stop the fetcher, wait for parser (no cancel mechanism yet)
    m_file_parser.Shutdown();
    m_fetcher.Shutdown();

    // flush pending log records from workers
    wxLog::FlushActive();

    // delete worker handler 
    delete m_worker_handler;
    m_worker_handler = nullptr;

    // delete point tooltip
    m_point_tooltip->Destroy();
    m_point_tooltip = nullptr;

    // delete control dialog
    if (m_control_dialog) {
        m_control_dialog->Close(true);
        m_control_dialog->Destroy();
        m_control_dialog = nullptr;
    }
    
    // save plugin's current config for next session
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
    if ((event.Leaving()) || (event.Dragging())) {
        m_point_tooltip->Hide();
        if (m_vis.SetHoveredPoint(std::nullopt)) RequestRefresh(m_parent_window);
        return false;
    }

    // ignore hit test when cursor is not moving
    if (!event.Moving()) return false;

    const auto& params = m_model.GetVisParams();
    const auto& track = m_model.GetTrack();

    const bool has_vis_param =
        (params.GetScalarCount() > 0)
        || (params.GetVectorCount() > 0)
        || (params.GetSymbolCount() > 0);

    const bool has_track = (!track.segments.empty());

    const bool can_hit_test =
        (m_btpDialog)
        && (has_track)
        && (has_vis_param);

    std::optional<TrackPointIndex> hovered_point;
    if (can_hit_test) {
        hovered_point = m_vis.HitTestPoint(event.GetPosition(), m_gui_scale);
    }

    const bool hover_changed = m_vis.SetHoveredPoint(hovered_point);

    if (!hovered_point.has_value()) {
        m_point_tooltip->Hide();
    }
    else {
        if (hover_changed) {
            const auto& index = hovered_point.value();
            const auto& pt = track.segments[index.segment_idx].points[index.point_idx];
            m_point_tooltip->SetPoint(pt, params);
        }

        m_point_tooltip->ShowAtCursor(event.GetPosition(), m_gui_scale);
    }

    if (hover_changed) RequestRefresh(m_parent_window);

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

void meteo_rewind_pi::OnZoomTimer(wxTimerEvent&)
{
    m_vis.InvalidateSelection();
    RequestRefresh(m_parent_window);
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
    const bool viewport_changed =
        (!m_viewport_valid)
        || (m_current_vp.clat != vp.clat)
        || (m_current_vp.clon != vp.clon)
        || (m_current_vp.view_scale_ppm != vp.view_scale_ppm)
        || (m_current_vp.pix_width != vp.pix_width)
        || (m_current_vp.pix_height != vp.pix_height);

    const bool projection_changed =
        (!m_viewport_valid)
        || (m_current_vp.m_projection_type != vp.m_projection_type);

    const bool scale_level_changed =
        (!m_viewport_valid)
        || m_vis.ScaleLevelChanged(m_current_vp.chart_scale, vp.chart_scale);

    const float obj_scale = GetOCPNChartScaleFactor_Plugin();
    const double gui_scale = GetOCPNGUIToolScaleFactor_PlugIn();
    const bool obj_scale_changed = m_obj_scale != obj_scale;

    const bool zoom_changed =
        (m_viewport_valid)
        && (m_current_vp.view_scale_ppm != vp.view_scale_ppm);

    // request viewport update and remove hovered point
    if ((viewport_changed) || (projection_changed)) {
        m_vis.InvalidateViewport();
        m_vis.SetHoveredPoint(std::nullopt);
        m_point_tooltip->Hide();
    }

    // update point selection after chart scale level change
    if ((projection_changed) || ((scale_level_changed) && (!zoom_changed))) {
        m_vis.InvalidateSelection();
    }

    // update point selection and backend resources after chart object scale change
    if (obj_scale_changed) {
        m_vis.InvalidateSelection();
        m_vis.InvalidateTextures();
        m_vis.InvalidateBitmaps();
    }

    // delay point selection while zoom change detected; start timer to trigger update after it stops
    if (zoom_changed) m_zoom_timer.StartOnce(ZOOM_TIMER_DELAY_MS);

    m_current_vp = vp;
    m_viewport_valid = true;
    m_obj_scale = obj_scale;
    m_gui_scale = gui_scale;
}

bool meteo_rewind_pi::RenderGLOverlayMultiCanvas(wxGLContext *pcontext, PlugIn_ViewPort *vp, int canvasIndex, int priority){

    // check if rendering is safe and on correct layer
    if (!m_btpDialog || m_model.GetTrack().segments.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    SetCurrentViewPort(*vp);
    m_vis.RenderTrackGL(*vp, m_model.GetTrack(), m_model.GetVisParams(), m_obj_scale, m_gui_scale);

    return true;
}

bool meteo_rewind_pi::RenderOverlayMultiCanvas(wxDC &dc, PlugIn_ViewPort *vp, int canvasIndex, int priority)
{
    // check if rendering is safe and on correct layer
    if (!m_btpDialog || m_model.GetTrack().segments.empty() || !vp || !vp->bValid) return false;
    if (priority != OVERLAY_LEGACY) return false;

    SetCurrentViewPort(*vp);
    m_vis.RenderTrackDC(dc, *vp, m_model.GetTrack(), m_model.GetVisParams(), m_obj_scale, m_gui_scale);

    return true;
}

FileError meteo_rewind_pi::AddFile(const wxString& filepath)
{
    if ((m_file_parser.IsWorking()) || (m_fetcher.IsFetching())) {
        return FileError::ERR_OPERATION_IN_PROGRESS;
    }

    // check file count limit
    if ((int)m_model.GetFiles().entries.size() >= MAX_FILE_COUNT) {
        return FileError::ERR_FILE_LIMIT_REACHED;
    }

    const std::string fp = filepath.ToStdString();

    // check for duplicate file
    for (const auto& entry : m_model.GetFiles().entries) {
        if (entry.filepath == fp) {
            return FileError::ERR_DUPLICATED_FILE;
        }
    }

    // run parsing in worker thread
    if (!m_file_parser.TryParse(m_worker_handler, fp)) {
        return FileError::ERR_INTERNAL;
    }

    if (m_control_dialog) {
        m_control_dialog->OnFileOpStarted(FileOpMode::Parse);
    }

    return FileError::OK;
}

void meteo_rewind_pi::RemoveFile(int file_id)
{
    if ((m_file_parser.IsWorking()) || (m_fetcher.IsFetching())) {
        wxLogMessage("MeteoRewind: [GPX] INFO: RemoveFile ignored, worker operation is active");
        return;
    }

    // request file removal from model
    m_model.RemoveFileEntry(file_id);

    // notify UI to rebuild file list
    if (m_control_dialog) {
        m_control_dialog->OnFileListChanged();
    }
}

void meteo_rewind_pi::FileCheckToggle(int file_id, bool new_state)
{
    if ((m_file_parser.IsWorking()) || (m_fetcher.IsFetching())) {
        wxLogMessage("MeteoRewind: [GPX] INFO: FileCheckToggle ignored, worker operation is active");
        return;
    }

    m_model.UpdateFileChecked(file_id, new_state);
}

FileError meteo_rewind_pi::ProcessFiles(std::time_t trim_min, std::time_t trim_max)
{
    if ((m_file_parser.IsWorking()) || (m_fetcher.IsFetching())) {
        return FileError::ERR_OPERATION_IN_PROGRESS;
    }

    // run processing in worker thread
    if (!m_file_parser.TryProcess(m_worker_handler, m_model.GetFiles(), trim_min, trim_max)) {
        return FileError::ERR_INTERNAL;
    }

    if (m_control_dialog) {
        m_control_dialog->OnFileOpStarted(FileOpMode::Process);
    }

    return FileError::OK;
}

FileError meteo_rewind_pi::ExportTracks(const wxString& filepath)
{
    if ((m_file_parser.IsWorking()) || (m_fetcher.IsFetching())) {
        return FileError::ERR_OPERATION_IN_PROGRESS;
    }

    if (m_model.GetTrack().segments.empty()) {
        return FileError::ERR_TRACKS_NOT_FOUND;
    }

    try {
        return m_file_parser.Export(m_model.GetTrack(), filepath.ToStdString());
    }
    catch (const std::bad_alloc&) {
        wxLogMessage("MeteoRewind: [GPX] ERROR: Export ran out of memory");
        return FileError::ERR_OUT_OF_MEMORY;
    }
}

bool meteo_rewind_pi::IsFetching() const
{
    return m_fetcher.IsFetching();
}

void meteo_rewind_pi::CancelFetch()
{
    if (!m_fetcher.IsFetching()) return;

    wxLogMessage("MeteoRewind: [NET] Cancelling fetch request...");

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

bool meteo_rewind_pi::FetchMeteogram(const TrackPointIndex& index, std::vector<ApiSource> sources)
{
    if (sources.empty()) return false;

    // prepare point to fetch (`is_relevant` with weather data)
    const TrackPoint* pt = m_model.GetTrackPoint(index);
    if (!pt) return false;
    if ((!pt->is_relevant) || (!pt->is_weather_complete)) return false;

    // build fetch request and start fetch
    FetchRequest request;
    request.mode = FetchMode::Meteogram;
    request.sources = std::move(sources);
    request.points.push_back({ index, pt->lat, pt->lon, pt->timestamp });

    if (!StartFetch(std::move(request))) return false;

    if (m_control_dialog) {
        m_control_dialog->OnMeteogramFetchStarted();
    }

    return true;
}

bool meteo_rewind_pi::StartFetch(FetchRequest request)
{
    if (m_file_parser.IsWorking()) return false;

    return m_fetcher.TryFetch(m_worker_handler, std::move(request));
}

void meteo_rewind_pi::PointFetched(wxThreadEvent& event)
{
    FetchPayload payload = event.GetPayload<FetchPayload>();

    if (payload.weather.has_value()) {
        m_model.UpdateTrackPointWeather(payload.index,
                                        std::move(payload.weather),
                                        payload.is_weather_complete);
    }

    if (!payload.meteogram.empty()) {
        m_model.UpdateTrackPointMeteogram(payload.index,
                                          std::move(payload.meteogram),
                                          payload.is_meteogram_complete);
    }

    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::FetchCompleted(wxThreadEvent& event)
{
    const FetchResult result = event.GetPayload<FetchResult>();

    // read fetch completed result
    const FetchMode mode = result.mode;
    const FetchError error = result.error;
    if (mode == FetchMode::Track) m_model.SetFetchStats(result.stats);

    // release the logical fetch slot only after all preceding point payloads were handled
    m_fetcher.FinishFetch();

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

void meteo_rewind_pi::FileOpCompleted(wxThreadEvent& event)
{
    const auto result = event.GetPayload<std::shared_ptr<FileResult>>();
    FileError error = result->error;

    if (error == FileError::OK) {
        try {
            switch (result->mode) {
                case FileOpMode::Parse:
                    m_model.AddFileEntry(std::move(result->entry));
                    break;

                case FileOpMode::Process:
                    m_model.SetTrack(std::move(result->track));
                    m_model.SetProcessStats(result->process_stats);
                    m_model.SetVisParams(VisParams());
                    m_vis.ResetData(m_model.GetTrack());
                    break;
            }
        }
        catch (const std::bad_alloc&) {
            if (result->mode == FileOpMode::Process) {
                m_model.SetTrack(Track());
                m_model.SetVisParams(VisParams());
                m_vis.ResetData(m_model.GetTrack());
            }

            error = FileError::ERR_OUT_OF_MEMORY;
            wxLogMessage("MeteoRewind: [GPX] ERROR: Main thread ran out of memory while committing file result");
        }
    }

    m_file_parser.FinishFileOp();

    RequestRefresh(m_parent_window);

    if (m_control_dialog) {
        m_control_dialog->OnFileOpCompleted(result->mode, error);
    }
}

void meteo_rewind_pi::UpdateVis(const VisParams& params)
{
    const VisParams prev = m_model.GetVisParams();

    const bool prev_needs_normals =
        (prev.GetScalarCount() == 2)
        || (prev.GetVectorCount() == 1)
        || (prev.GetSymbolCount() == 1);

    const bool curr_needs_normals =
        (params.GetScalarCount() == 2)
        || (params.GetVectorCount() == 1)
        || (params.GetSymbolCount() == 1);

    // recalculate scalar data if either scalar param was changed
    if ((prev.scalar1 != params.scalar1) || (prev.scalar2 != params.scalar2)) {
        m_vis.InvalidateScalar();
    }

    const bool vector_changed = prev.vector != params.vector;
    const bool symbol_changed = prev.weather_code != params.weather_code;

    if (vector_changed) m_vis.InvalidateVector();
    if (symbol_changed) m_vis.InvalidateSymbol();

    // both data types use one sequence of deduplicated points
    if ((vector_changed) || (symbol_changed)) m_vis.InvalidateSelection();

    // recalculate viewport data if the need for normals changed
    if (prev_needs_normals != curr_needs_normals) {
        m_vis.InvalidateViewport();
    }

    m_model.SetVisParams(params);
    
    RequestRefresh(m_parent_window);
}
