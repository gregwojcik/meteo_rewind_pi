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
 * Copyright (C) Grzegorz Wójcik (MeteoRewind) 2026                         *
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

#include "wx/wxprec.h"

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include <memory>
#include <new>

#include <wx/event.h>
#include <wx/filename.h>
#include <wx/timer.h>

#include "wxWTranslateCatalog.h"

#include "meteo_rewind_pi.h"
#include "mr_control_dialog.h"
#include "mr_file_parser.h"
#include "mr_utils.h"
#include "version.h"

namespace {

/* Returns full path of plugin's icon (<PLUGIN DIR>/data/plugin/<filename>). */
wxString GetPluginIconPath(const wxString& plugin_dir, const wxString& filename)
{
    wxFileName path(plugin_dir, wxEmptyString);
    path.AppendDir(wxS("data"));
    path.AppendDir(wxS("plugin"));
    path.SetFullName(filename);

    return path.GetFullPath();
}

/* Returns path of toolbar icon for given color scheme and toggle state. */
wxString GetToolbarIconPath(const wxString& plugin_dir, PI_ColorScheme cs, bool toggled)
{
    wxString scheme;
    switch (cs) {
        case PI_GLOBAL_COLOR_SCHEME_DUSK:  scheme = wxS("dusk"); break;
        case PI_GLOBAL_COLOR_SCHEME_NIGHT: scheme = wxS("night"); break;
        default:                           scheme = wxS("day"); break;
    }

    const wxString state = toggled ? wxS("toggled_") : wxS("");
    return GetPluginIconPath(plugin_dir, wxS("toolbar_") + state + scheme + wxS(".svg"));
}

} // namespace

extern "C" DECL_EXP opencpn_plugin* create_pi(void* ppimgr)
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

meteo_rewind_pi::meteo_rewind_pi(void* ppimgr)
    : opencpn_plugin_118(ppimgr)
{
    // plugin data directories; private holds settings.json; install holds data/ (icons)
    wxFileName dir = wxFileName::DirName(*GetpPrivateApplicationDataLocation());
    dir.AppendDir(wxS("plugins"));
    dir.AppendDir(wxS("meteo_rewind_pi"));
    if (!dir.DirExists()) dir.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);

    m_private_data_dir = dir.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR);
    m_install_data_dir = GetPluginDataDir("meteo_rewind_pi");

    // plugin icon; on failure -> invalid bitmap, default OpenCPN's icon
    const wxString icon_path = GetPluginIconPath(m_install_data_dir, wxS("panel.svg"));
    m_plugin_icon = GetBitmapFromSVGFile(icon_path, PLUGIN_ICON_SIZE, PLUGIN_ICON_SIZE);
    if (!m_plugin_icon.IsOk()) {
        wxLogMessage("MeteoRewind: [IMG] ERROR: Failed to load plugin icon '%s'", icon_path.c_str());
    }
}

meteo_rewind_pi::~meteo_rewind_pi()
{
    m_process_timer.Stop();
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnProcessTimer, this, m_process_timer.GetId());

    m_zoom_timer.Stop();
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

    m_file_parser.Shutdown();
    m_api_fetcher.Shutdown();

    delete m_worker_handler;
    m_worker_handler = nullptr;
}

int meteo_rewind_pi::Init()
{
    m_dialog_shown = false;
    m_cursor_lat = 0.0;
    m_cursor_lon = 0.0;
    m_viewport_valid = false;

    m_parent_window = GetOCPNCanvasWindow();

    AddLocaleCatalog(PLUGIN_CATALOG_NAME);

    LoadConfig();

    // initialize image engine
    m_img_engine.Init(m_install_data_dir);

    // create worker handler and bind its events
    m_worker_handler = new wxEvtHandler();
    m_worker_handler->Bind(EVT_FILE_OP_COMPLETE, &meteo_rewind_pi::FileOpCompleted, this);
    m_worker_handler->Bind(EVT_FETCH_READY, &meteo_rewind_pi::PointFetched, this);
    m_worker_handler->Bind(EVT_FETCH_COMPLETE, &meteo_rewind_pi::FetchCompleted, this);

    // create point tooltip
    m_point_tooltip = new MrPointTooltip(m_parent_window, m_img_engine, m_settings);

    // create control dialog
    m_control_dialog = new MrControlDialog(m_parent_window, this, m_model, m_img_engine, m_settings);

    // timers for zoom and process events
    m_process_timer.SetOwner(this);
    m_zoom_timer.SetOwner(this);

    Bind(wxEVT_TIMER, &meteo_rewind_pi::OnProcessTimer, this, m_process_timer.GetId());
    Bind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

    // start cyclic process timer
    m_process_timer.Start(PROCESS_TIMER_INTERVAL_MS);

    // insert toolbar button
    m_toolbar_tool_id = InsertPlugInToolSVG(
        _("MeteoRewind"),
        GetToolbarIconPath(m_install_data_dir, m_color_scheme, false),
        GetToolbarIconPath(m_install_data_dir, m_color_scheme, false),
        GetToolbarIconPath(m_install_data_dir, m_color_scheme, true),
        wxITEM_CHECK,
        _("MeteoRewind"), wxS(""), nullptr,
        TOOLBAR_PLUGIN_POSITION, 0, this);

    // clang-format off
    return (
        //WANTS_CURSOR_LATLON         |
        WANTS_TOOLBAR_CALLBACK        |
        INSTALLS_TOOLBAR_TOOL         |
        //WANTS_LATE_INIT             |
        WANTS_MOUSE_EVENTS            |
        WANTS_OPENGL_OVERLAY_CALLBACK |
        WANTS_OVERLAY_CALLBACK
    );
    // clang-format on
}

void meteo_rewind_pi::LateInit()
{
}

bool meteo_rewind_pi::DeInit()
{
    // stop and unbind timers
    m_process_timer.Stop();
    m_zoom_timer.Stop();
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnProcessTimer, this, m_process_timer.GetId());
    Unbind(wxEVT_TIMER, &meteo_rewind_pi::OnZoomTimer, this, m_zoom_timer.GetId());

    // shutdown worker threads; stop the fetcher, wait for parser (no cancel mechanism yet)
    m_file_parser.Shutdown();
    m_api_fetcher.Shutdown();

    // flush pending log records from workers
    wxLog::FlushActive();

    // delete worker handler
    delete m_worker_handler;
    m_worker_handler = nullptr;

    // delete point tooltip
    delete m_point_tooltip;
    m_point_tooltip = nullptr;

    // delete control dialog
    delete m_control_dialog;
    m_control_dialog = nullptr;

    // save plugin's current config for next session
    SaveConfig();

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
    return wxS(PLUGIN_COMMON_NAME);
}

wxString meteo_rewind_pi::GetShortDescription()
{
    return _(PLUGIN_SHORT_DESCRIPTION);
}

wxString meteo_rewind_pi::GetLongDescription()
{
    return _(PLUGIN_LONG_DESCRIPTION);
}

int meteo_rewind_pi::GetToolbarToolCount()
{
    return 1;
}

void meteo_rewind_pi::ShowPreferencesDialog(wxWindow* parent)
{
}

void meteo_rewind_pi::OnToolbarToolCallback(int /*id*/)
{
    ShowDialog(!m_dialog_shown);
}

void meteo_rewind_pi::OnToolbarToolDownCallback(int id)
{
}

void meteo_rewind_pi::OnToolbarToolUpCallback(int /*id*/)
{
}

void meteo_rewind_pi::SetPluginMessage(wxString& message_id, wxString& message_body)
{
}

bool meteo_rewind_pi::KeyboardEventHook(wxKeyEvent& /*event*/)
{
    return false;
}

bool meteo_rewind_pi::MouseEventHook(wxMouseEvent& event)
{
    // hide tooltip when cursor leaves canvas, is dragging, or is over different canvas (!= 0)
    if ((event.Leaving()) || (event.Dragging()) || (GetCanvasIndexUnderMouse() != 0)) {
        m_point_tooltip->Hide();
        if (m_vis_engine.SetHoveredPoint(std::nullopt)) RequestRefresh(m_parent_window);
        return false;
    }

    // ignore hit test when cursor is not moving
    if (!event.Moving()) return false;

    const auto& params = m_model.GetVisParams();
    const auto& track = m_model.GetTrack();

    const bool has_vis_param = (params.GetScalarCount() > 0)
                            || (params.GetVectorCount() > 0)
                            || (params.GetSymbolCount() > 0);

    const bool can_hit_test = (m_dialog_shown)
                           && (m_model.HasTrack())
                           && (has_vis_param);

    std::optional<PointIndex> hovered_point;
    if (can_hit_test) {
        hovered_point = m_vis_engine.HitTestPoint(event.GetPosition(), m_gui_scale);
    }

    const bool hover_changed = m_vis_engine.SetHoveredPoint(hovered_point);

    if (!hovered_point.has_value()) {
        m_point_tooltip->Hide();
    }
    else {
        if (hover_changed) {
            const auto& index = hovered_point.value();
            const auto& point = track.segments[index.segment_idx].points[index.point_idx];
            const WeatherData* data = m_model.GetWeather().Find(point);
            m_point_tooltip->SetPoint(point, data, params);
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

wxBitmap* meteo_rewind_pi::GetPlugInBitmap()
{
    return &m_plugin_icon;
}

/* Shows or hides control dialog. Single place that changes dialog visibility; keeps toolbar tool state in sync. */
void meteo_rewind_pi::ShowDialog(bool show)
{
    SetToolbarItemState(m_toolbar_tool_id, show);

    m_control_dialog->Show(show);
    m_dialog_shown = show;
}

void meteo_rewind_pi::OnZoomTimer(wxTimerEvent&)
{
    m_vis_engine.InvalidateSelection();
    RequestRefresh(m_parent_window);
}

/* Runs on process timer tick. Performs track processing if there is no ongoing file/fetch operation and process input has changed. */
void meteo_rewind_pi::OnProcessTimer(wxTimerEvent&)
{
    if ((m_file_parser.IsWorking()) || (m_api_fetcher.IsFetching())) return;

    // return if no input change
    if (!HasProcessInputChanged()) return;

    const auto [trim_min, trim_max] = m_control_dialog->GetTrimRange();

    // set process options of current input (goes to worker as single source of truth)
    ProcessOptions process_opts;
    process_opts.file_ids = m_control_dialog->GetCheckedFilesIds();
    process_opts.trim_min = trim_min;
    process_opts.trim_max = trim_max;

    // check for invalid trim range when files are selected
    if ((!process_opts.file_ids.empty()) && (process_opts.trim_min >= process_opts.trim_max)) return;

    // run processing in worker thread
    if (!m_file_parser.TryProcess(m_worker_handler, m_model.GetFiles(), m_model.GetWeather(), std::move(process_opts))) return;

    m_control_dialog->OnFileOpStarted(FileOpMode::PROCESS);
}

void meteo_rewind_pi::SaveConfig()
{
    m_settings.SaveSettings(m_private_data_dir);
}

void meteo_rewind_pi::LoadConfig()
{
    m_settings.LoadSettings(m_private_data_dir);
}

bool meteo_rewind_pi::SetSettings(const MrSettings& settings)
{
    if (m_settings == settings) return false;

    m_settings = settings;

    if (m_parent_window) RequestRefresh(m_parent_window);

    return true;
}

void meteo_rewind_pi::SetColorScheme(PI_ColorScheme cs)
{
    m_color_scheme = cs;

    // sync toolbar icon with current color scheme
    SetToolbarToolBitmapsSVG(m_toolbar_tool_id,
        GetToolbarIconPath(m_install_data_dir, cs, false),
        GetToolbarIconPath(m_install_data_dir, cs, false),
        GetToolbarIconPath(m_install_data_dir, cs, true));

    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::SetCurrentViewPort(PlugIn_ViewPort& vp)
{
    const bool viewport_changed = (!m_viewport_valid)
                               || (m_current_vp.clat != vp.clat)
                               || (m_current_vp.clon != vp.clon)
                               || (m_current_vp.view_scale_ppm != vp.view_scale_ppm)
                               || (m_current_vp.pix_width != vp.pix_width)
                               || (m_current_vp.pix_height != vp.pix_height);

    const bool projection_changed = (!m_viewport_valid)
                                 || (m_current_vp.m_projection_type != vp.m_projection_type);

    const bool scale_level_changed = (!m_viewport_valid)
                                  || m_vis_engine.ScaleLevelChanged(m_current_vp.chart_scale, vp.chart_scale);

    const float obj_scale = GetOCPNChartScaleFactor_Plugin();
    const double gui_scale = GetOCPNGUIToolScaleFactor_PlugIn();
    const bool obj_scale_changed = m_obj_scale != obj_scale;

    const bool zoom_changed = (m_viewport_valid)
                           && (m_current_vp.view_scale_ppm != vp.view_scale_ppm);

    // request viewport update and remove hovered point
    if ((viewport_changed) || (projection_changed)) {
        m_vis_engine.InvalidateViewport();
        m_vis_engine.SetHoveredPoint(std::nullopt);
        m_point_tooltip->Hide();
    }

    // update point selection after chart scale level change
    if ((projection_changed) || ((scale_level_changed) && (!zoom_changed))) {
        m_vis_engine.InvalidateSelection();
    }

    // update point selection and backend resources after chart object scale change
    if (obj_scale_changed) {
        m_vis_engine.InvalidateSelection();
        m_img_engine.InvalidateTextures();
        m_img_engine.InvalidateBitmaps();
    }

    // delay point selection while zoom change detected; start timer to trigger update after it stops
    if (zoom_changed) m_zoom_timer.StartOnce(ZOOM_TIMER_DELAY_MS);

    m_current_vp = vp;
    m_viewport_valid = true;
    m_obj_scale = obj_scale;
    m_gui_scale = gui_scale;
}

bool meteo_rewind_pi::RenderGLOverlayMultiCanvas(wxGLContext* /*pcontext*/, PlugIn_ViewPort* vp, int canvas_index, int priority)
{

    // skip rendering if:
    if (!m_dialog_shown                 // dialog is not shown, or
        || !m_model.HasTrack()          // model has no track, or
        || !vp                          // viewport is null, or
        || !vp->bValid                  // viewport is invalid, or
        || (priority != OVERLAY_LEGACY) // priority is not legacy, or
        || (canvas_index != 0))         // canvas index is not 0 (main canvas)
    {
        return false;
    }

    SetCurrentViewPort(*vp);

    m_vis_engine.RenderTrackGL(*vp, m_obj_scale, m_gui_scale, m_api_fetcher.IsFetching());

    return true;
}

bool meteo_rewind_pi::RenderOverlayMultiCanvas(wxDC& dc, PlugIn_ViewPort* vp, int canvas_index, int priority)
{
    // skip rendering if:
    if (!m_dialog_shown                 // dialog is not shown, or
        || !m_model.HasTrack()          // model has no track, or
        || !vp                          // viewport is null, or
        || !vp->bValid                  // viewport is invalid, or
        || (priority != OVERLAY_LEGACY) // priority is not legacy, or
        || (canvas_index != 0))         // canvas index is not 0 (main canvas)
    {
        return false;
    }

    SetCurrentViewPort(*vp);

    m_vis_engine.RenderTrackDC(dc, *vp, m_obj_scale, m_gui_scale, m_api_fetcher.IsFetching());

    return true;
}

FileError meteo_rewind_pi::AddFile(const wxString& path_in)
{
    if ((m_file_parser.IsWorking()) || (m_api_fetcher.IsFetching())) {
        return FileError::ERR_OPERATION_IN_PROGRESS;
    }

    // check file count limit
    if (m_model.GetFiles().entries.size() >= MAX_FILE_COUNT) {
        return FileError::ERR_FILE_LIMIT_REACHED;
    }

    const std::string file_path = path_in.ToStdString();

    // check for duplicate file
    for (const auto& entry : m_model.GetFiles().entries) {
        if (entry.file_path == file_path) {
            return FileError::ERR_DUPLICATED_FILE;
        }
    }

    // run parsing in worker thread
    if (!m_file_parser.TryParse(m_worker_handler, ParseOptions{file_path})) {
        return FileError::ERR_INTERNAL;
    }

    m_control_dialog->OnFileOpStarted(FileOpMode::PARSE);

    return FileError::OK;
}

void meteo_rewind_pi::RemoveFile(int file_id)
{
    if ((m_file_parser.IsWorking()) || (m_api_fetcher.IsFetching())) {
        wxLogMessage("MeteoRewind: [GPX] INFO: RemoveFile ignored, worker operation is active");
        return;
    }

    // request file removal from model
    m_model.RemoveFileEntry(file_id);

    // notify UI to rebuild file list
    m_control_dialog->OnFileListChanged();
}

/* Checks if current process input differs from input of track in model. Model's input is updated when processing completes. */
bool meteo_rewind_pi::HasProcessInputChanged() const
{
    const auto& process_opts = m_model.GetProcessOpts();

    // check trim time range
    const auto [trim_min, trim_max] = m_control_dialog->GetTrimRange();
    if ((trim_min != process_opts.trim_min) || (trim_max != process_opts.trim_max)) return true;

    // check file IDs list
    if (m_control_dialog->GetCheckedFilesIds() != process_opts.file_ids) return true;

    return false;
}

FileError meteo_rewind_pi::ExportTracks(const wxString& path_out, ExportMode exp_mode, const wxString& track_name, bool add_weather)
{
    if ((m_file_parser.IsWorking()) || (m_api_fetcher.IsFetching())) {
        return FileError::ERR_OPERATION_IN_PROGRESS;
    }

    ExportOptions exp_opts;
    exp_opts.mode = exp_mode;

    // validate export input and set options for the selected mode
    switch (exp_mode) {

        case ExportMode::SOURCE: {

            exp_opts.file_ids = m_control_dialog->GetCheckedFilesIds();
            if (exp_opts.file_ids.empty()) {
                return FileError::ERR_TRACKS_NOT_FOUND;
            }

            break;
        }

        case ExportMode::PROCESSED: {

            if (HasProcessInputChanged()) {
                return FileError::ERR_OPERATION_IN_PROGRESS;
            }

            if (!m_model.HasTrack()) {
                return FileError::ERR_TRACKS_NOT_FOUND;
            }

            exp_opts.track_name = track_name.ToStdString(wxConvUTF8);
            exp_opts.add_weather = add_weather;

            break;
        }

        default:
            return FileError::ERR_INTERNAL;
    }

    exp_opts.path_out = path_out.ToStdString();

    // run exporting in worker thread
    if (!m_file_parser.TryExport(m_worker_handler, m_model.GetFiles(), m_model.GetTrack(), m_model.GetWeather(), std::move(exp_opts))) {
        return FileError::ERR_INTERNAL;
    }

    m_control_dialog->OnFileOpStarted(FileOpMode::EXPORT);

    return FileError::OK;
}

bool meteo_rewind_pi::StartFetch()
{
    // return if there is ongoing file op or current track is outdated (shouldn't happen but to be sure)
    if ((m_file_parser.IsWorking()) || (HasProcessInputChanged())) return false;

    // prepare sampled points with no weather data
    std::vector<Point> pts;
    try {
        pts = m_model.GetMissingWeatherPoints();
    }
    catch (const std::bad_alloc&) {
        wxLogMessage("MeteoRewind: [NET] ERROR: Failed to prepare weather request");
        return false;
    }

    if (pts.empty()) return false;

    // build fetch request and start fetch
    FetchRequest request;
    request.points = std::move(pts);

    if (!m_api_fetcher.TryFetch(m_worker_handler, std::move(request))) return false;

    // notify control dialog (UI)
    m_control_dialog->OnFetchStarted();

    return true;
}

void meteo_rewind_pi::CancelFetch()
{
    if (!m_api_fetcher.IsFetching()) return;

    wxLogMessage("MeteoRewind: [NET] Cancelling fetch request...");

    m_api_fetcher.CancelFetch();
}

void meteo_rewind_pi::PointFetched(wxThreadEvent& event)
{
    const WeatherRecord record = event.GetPayload<WeatherRecord>();

    // save fetched weather record to model
    if (!m_model.StoreWeather(record)) {
        wxLogMessage("MeteoRewind: [CACHE] ERROR: Weather data could not be saved");
        return;
    }

    m_control_dialog->OnPointFetched();

    RequestRefresh(m_parent_window);
}

void meteo_rewind_pi::FetchCompleted(wxThreadEvent& event)
{
    const FetchResult result = event.GetPayload<FetchResult>();

    // update stats; trigger vis rebuilding; release fetch slot and reset cancel flag
    m_model.SetFetchStats(result.stats);
    m_vis_engine.InvalidateWeather();
    m_api_fetcher.FinishFetch();

    RequestRefresh(m_parent_window);

    // notify control dialog (UI)
    m_control_dialog->OnFetchCompleted(result.error);
}

void meteo_rewind_pi::FileOpCompleted(wxThreadEvent& event)
{
    // get file operation result and error
    const auto result = event.GetPayload<std::shared_ptr<FileResult>>();
    FileError error = result->error;

    if (error == FileError::OK) {
        try {
            switch (result->mode) {

                case FileOpMode::PARSE:
                    m_model.AddFileEntry(std::move(result->entry));
                    m_model.StoreWeatherBatch(result->weather);
                    m_vis_engine.InvalidateWeather(); // new file may contain new weather data
                    break;

                case FileOpMode::PROCESS:
                    m_model.SetTrack(std::move(result->track));
                    m_model.SetProcessStats(result->process_stats);
                    m_vis_engine.ResetData(); // new track resets all vis data
                    break;

                case FileOpMode::EXPORT:
                default:
                    break;
            }
        }
        catch (const std::bad_alloc&) {
            error = FileError::ERR_OUT_OF_MEMORY;
            wxLogMessage("MeteoRewind: [GPX] ERROR: Main thread ran out of memory while committing file result");
        }
    }

    // invalidate track and vis data if processing failed; necessary to clear outdated track from model and vis data
    if ((result->mode == FileOpMode::PROCESS) && (error != FileError::OK)) {
        m_model.InvalidateTrack();
        m_vis_engine.ResetData();
    }

    if (result->mode == FileOpMode::PROCESS) {

        // save input of finished processing; process opts in model are synchronized with current track; prevents processing loop
        m_model.SetProcessOpts(m_file_parser.GetActiveRequest().process_opts);

        // update automatic UTC offset from track start (nautical zone time); without track falls back to UTC
        const auto& track = m_model.GetTrack();
        m_settings.SetAutoUtcOffset(m_model.HasTrack() ? GetNauticalZoneOffset(track.segments.front().points.front().lon) : 0);
    }

    m_file_parser.FinishFileOp();

    RequestRefresh(m_parent_window);
    m_control_dialog->OnFileOpCompleted(result->mode, error);
}

void meteo_rewind_pi::UpdateVis(const VisParams& params)
{
    const VisParams prev = m_model.GetVisParams();

    const bool prev_needs_normals = (prev.GetScalarCount() == 2)
                                 || (prev.GetVectorCount() == 1)
                                 || (prev.GetSymbolCount() == 1);

    const bool curr_needs_normals = (params.GetScalarCount() == 2)
                                 || (params.GetVectorCount() == 1)
                                 || (params.GetSymbolCount() == 1);

    // recalculate scalar data if either scalar param was changed
    if ((prev.scalar1 != params.scalar1) || (prev.scalar2 != params.scalar2)) {
        m_vis_engine.InvalidateScalar();
    }

    const bool vector_changed = prev.vector != params.vector;
    const bool symbol_changed = prev.weather_code != params.weather_code;

    if (vector_changed) m_vis_engine.InvalidateVector();
    if (symbol_changed) m_vis_engine.InvalidateSymbol();

    // both data types use one sequence of deduplicated points
    if ((vector_changed) || (symbol_changed)) m_vis_engine.InvalidateSelection();

    // recalculate viewport data if the need for normals changed
    if (prev_needs_normals != curr_needs_normals) {
        m_vis_engine.InvalidateViewport();
    }

    m_model.SetVisParams(params);

    RequestRefresh(m_parent_window);
}
